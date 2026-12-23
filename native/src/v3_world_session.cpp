#include "content_registry/fluid_binding.hpp"
#include "content_registry/spill_catalogue.hpp"
#include "v3_world_session.hpp"
#include "clean_hydraulics/scout_session.hpp"
#include "clean_hydraulics/scout_receiver.hpp"
#include "clean_hydraulics/scout_dom.hpp"
#include "clean_hydraulics/spill_shell_witness.hpp"
#include "clean_hydraulics/spill_cut_witness.hpp"
#include "clean_hydraulics/spill_independent_basin.hpp"
#include "clean_hydraulics/scout_geo_lease.hpp"
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include "domain_snapshot_probe.hpp"
#include "hydraulic_preview_binding.hpp"
#include "world_bootstrap.hpp"
#include <godot_cpp/classes/voxel_lod_terrain.hpp>
#include <godot_cpp/classes/voxel_stream.hpp>
#include <godot_cpp/classes/voxel_stream_sq_lite.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include "persistence/checkpoint.hpp"
#include "content_registry/geology.hpp"
#include "content_registry/caves.hpp"
#include <godot_cpp/classes/voxel_buffer.hpp>
#include <godot_cpp/classes/voxel_tool.hpp>
#include <godot_cpp/classes/voxel_format.hpp>
#include <godot_cpp/variant/vector3i.hpp>

namespace godot {
namespace sc = sandbox::core;
namespace ct = sandbox::content;
namespace ps = sandbox::persistence;
namespace fs = std::filesystem;

namespace {
std::string narrow(const String &s) { return s.utf8().get_data(); }
fs::path path_of(const String &s) { return fs::u8path(narrow(s)); }
String gd_path(const fs::path &p) {
    const auto utf8=p.generic_u8string();
    return String::utf8(reinterpret_cast<const char *>(utf8.c_str()));
}
bool same_path(const String &p,const fs::path &expected) {
    const auto actual=fs::absolute(path_of(p)).lexically_normal();
    return actual==expected && ct::checked_root(actual.parent_path())==expected.parent_path();
}
// Read-modify-paste both authoritative voxel channels together. Only newly
// solid samples receive the selected material; carving preserves geology.
sc::ApplyResult material_brush(WorldBootstrap *world,const sc::Brush &b) {
    if (!world->can_edit_sphere(Vector3(b.center.x,b.center.y,b.center.z),b.radius_m))
        return sc::ApplyResult::deferred;
    auto *terrain=Object::cast_to<VoxelLodTerrain>(world->get_node_or_null(NodePath("Terrain")));
    if(!terrain) return sc::ApplyResult::rejected;
    auto tool=terrain->get_voxel_tool();
    if(tool.is_null()) return sc::ApplyResult::rejected;
    const Vector3 center(b.center.x,b.center.y,b.center.z);
    const Vector3 extent(b.radius_m+1,b.radius_m+1,b.radius_m+1);
    const Vector3i origin((center-extent).floor());
    const Vector3i end((center+extent).ceil());
    const Vector3i size=end-origin+Vector3i(1,1,1);
    if(!tool->is_area_editable(AABB(Vector3(origin),Vector3(size)))) return sc::ApplyResult::deferred;
    Ref<VoxelBuffer> buffer;
    buffer.instantiate();
    buffer->set_channel_depth(VoxelBuffer::CHANNEL_INDICES,VoxelBuffer::DEPTH_8_BIT);
    buffer->create(size.x,size.y,size.z);
    constexpr int sdf=VoxelBuffer::CHANNEL_SDF, indices=VoxelBuffer::CHANNEL_INDICES;
    constexpr int mask=(1<<sdf)|(1<<indices);
    tool->copy(origin,buffer,mask,false);
    bool changed=false;
    for(int z=0;z<size.z;++z) for(int x=0;x<size.x;++x) for(int y=0;y<size.y;++y) {
        const double shape=Vector3(origin+Vector3i(x,y,z)).distance_to(center)-b.radius_m;
        if(shape>1) continue;
        const double old=buffer->get_voxel_f(x,y,z,sdf);
        const double next=b.add?std::min(old,shape):std::max(old,-shape);
        if(next==old) continue;
        const auto raw=buffer->get_voxel(x,y,z,sdf);
        buffer->set_voxel_f(next,x,y,z,sdf);
        if(buffer->get_voxel(x,y,z,sdf)!=raw) {
            changed=true;
            if(b.add && old>=0 && buffer->get_voxel_f(x,y,z,sdf)<0)
                buffer->set_voxel(b.material_slot,x,y,z,indices);
        }
    }
    if(!changed) return sc::ApplyResult::no_effect;
    tool->paste(origin,buffer,mask);
    return sc::ApplyResult::applied;
}
class VoxelAdapter : public sc::TerrainAdapter {
public:
    WorldBootstrap *world=nullptr;
    sc::ApplyResult apply(const sc::Brush &b) noexcept override {
        if (!world) return sc::ApplyResult::rejected;
        if(b.material_slot>=0) return material_brush(world,b);
        const Vector3 center(b.center.x,b.center.y,b.center.z);
        if (!world->can_edit_sphere(center,b.radius_m)) return sc::ApplyResult::deferred;
        return world->edit_sphere(center,b.add,b.radius_m)
            ? sc::ApplyResult::applied : sc::ApplyResult::deferred;
    }
};
const char *status_name(sc::CommandResult r) {
    switch(r) {
        case sc::CommandResult::accepted: return "accepted";
        case sc::CommandResult::no_effect: return "no_effect";
        case sc::CommandResult::deferred: return "deferred";
        case sc::CommandResult::rejected: return "rejected";
        case sc::CommandResult::duplicate: return "duplicate";
        case sc::CommandResult::out_of_order: return "out_of_order";
        case sc::CommandResult::backpressure: return "backpressure";
    }
    return "rejected";
}
}
namespace {
struct SpillRuntimeAssessment {
    using Epoch=sandbox::clean_hydraulics::SpillTraceEpoch;
    Epoch epoch;
    uint64_t owner;
    const sandbox::clean_hydraulics::DomainPublication* topology;
    uint64_t topology_version;
    std::shared_ptr<const sandbox::clean_hydraulics::IncrementalProbe> probe;
    std::shared_ptr<const sandbox::clean_hydraulics::SpillLevel> level;
    sandbox::clean_hydraulics::ScoutGeoLease lease;
    std::unique_ptr<sandbox::clean_hydraulics::SpillContinuousTrace> trace;
    std::unique_ptr<sandbox::clean_hydraulics::SpillShellWitness> shell;
    std::unique_ptr<sandbox::clean_hydraulics::SpillCutWitness> cut;
    std::vector<std::unique_ptr<sandbox::clean_hydraulics::SpillIndependentBasin>> basins;
    size_t basin_cursor=0,basin_positive=0,basin_inconclusive=0,basin_shell_rejected=0;
    int64_t basin_capacity=0,rest_basin_capacity=0;
    int64_t rest_basin_index=-1;
    bool source_basin_only=false;
    bool source_member=false;
    sandbox::clean_hydraulics::TickPoint source_seed{};
    bool retired=false;
    bool pinned_catalogue=false;
    bool preview_profile=false;
    SpillRuntimeAssessment(Epoch e,uint64_t o,sandbox::clean_hydraulics::DomainPublication& dom,
        std::shared_ptr<const sandbox::clean_hydraulics::IncrementalProbe> p,
        std::shared_ptr<const sandbox::clean_hydraulics::SpillLevel> l):
        epoch(e),owner(o),topology(&dom),topology_version(dom.version()),probe(std::move(p)),level(std::move(l)),
        lease(o,e.revision,e.generation){}
};
}
struct V3WorldSession::State {
    std::shared_ptr<const ct::Snapshot> snapshot;
    std::string world_id;
    int64_t seed=0;
    ps::CheckpointStore store;
    VoxelAdapter adapter;
    sc::InterestWindow interest;
    std::optional<ct::GeologyPalette> geology;
    ct::Json caves;
    std::unique_ptr<sc::WorldCore<>> core;
    uint64_t bound_world=0;
    std::unique_ptr<sandbox::clean_hydraulics::ScoutSession> hydraulics;
    std::unique_ptr<SpillRuntimeAssessment> spill_assessment;
};
V3WorldSession::V3WorldSession()=default;
V3WorldSession::~V3WorldSession()=default;
void V3WorldSession::_bind_methods() {
    ClassDB::bind_method(D_METHOD("open","first_party","external","world_root","world_id","seed"), &V3WorldSession::open);
    ClassDB::bind_method(D_METHOD("open_geology","first_party","external","world_root","world_id","seed","geology_root","profile"), &V3WorldSession::open_geology);
    ClassDB::bind_method(D_METHOD("open_caves","first_party","external","world_root","world_id","seed","geology_root","profile","cave_root","cave_profile"), &V3WorldSession::open_caves);
    ClassDB::bind_method(D_METHOD("get_cave_json"), &V3WorldSession::get_cave_json);
    ClassDB::bind_method(D_METHOD("get_geology_json"), &V3WorldSession::get_geology_json);
    ClassDB::bind_method(D_METHOD("submit_material","world","command","center","add","radius","material_id"), &V3WorldSession::submit_material);
    ClassDB::bind_method(D_METHOD("bind_world","world"), &V3WorldSession::bind_world);
    ClassDB::bind_method(D_METHOD("get_last_error"), &V3WorldSession::get_last_error);
    ClassDB::bind_method(D_METHOD("get_world_path"), &V3WorldSession::get_world_path);
    ClassDB::bind_method(D_METHOD("get_fluid_id","id"), &V3WorldSession::get_fluid_id);
    ClassDB::bind_method(D_METHOD("get_fluid_properties","id"), &V3WorldSession::get_fluid_properties);
    ClassDB::bind_method(D_METHOD("get_content_ids"), &V3WorldSession::get_content_ids);
    ClassDB::bind_method(D_METHOD("get_record_json","id"), &V3WorldSession::get_record_json);
    ClassDB::bind_method(D_METHOD("advance_scout_publication","capture","current","limit"), &V3WorldSession::advance_scout_publication);
    ClassDB::bind_method(D_METHOD("step_scout_job","capture","current","retain","owner"), &V3WorldSession::step_scout_job);
    ClassDB::bind_method(D_METHOD("drain_scout_session","release","limit","retire"), &V3WorldSession::drain_scout_session);
    ClassDB::bind_method(D_METHOD("begin_scout_scan","source","lo","hi","owner","generation"), &V3WorldSession::begin_scout_scan);
    ClassDB::bind_method(D_METHOD("step_scout_scan","capture","current","retain","limit"), &V3WorldSession::step_scout_scan);
    ClassDB::bind_method(D_METHOD("prepare_hybrid_mouth","index","material","speed","capture","current","retain"), &V3WorldSession::prepare_hybrid_mouth);
    ClassDB::bind_method(D_METHOD("submit_scout_mouth","index","material","speed","capture","current","retain"), &V3WorldSession::submit_scout_mouth);
    ClassDB::bind_method(D_METHOD("begin_scout_publication","probe","generation"), &V3WorldSession::begin_scout_publication);
    ClassDB::bind_method(D_METHOD("admit_scout_stock","command","owner","material","volume","generation"), &V3WorldSession::admit_scout_stock);
    ClassDB::bind_method(D_METHOD("get_spill_catalogue","revision","generation"), &V3WorldSession::get_spill_catalogue);
    ClassDB::bind_method(D_METHOD("begin_spill_assessment","probe","spec","declarations","revision","generation","serial","material","owner"), &V3WorldSession::begin_spill_assessment);
    ClassDB::bind_method(D_METHOD("advance_spill_assessment","capture","current","retain","live","serial","budget"), &V3WorldSession::advance_spill_assessment);
    ClassDB::bind_method(D_METHOD("retire_spill_assessment"), &V3WorldSession::retire_spill_assessment);
    ClassDB::bind_method(D_METHOD("drain_spill_assessment","release","limit"), &V3WorldSession::drain_spill_assessment);
    ClassDB::bind_method(D_METHOD("prepare_unpublished_spill_epoch","revision","generation"), &V3WorldSession::prepare_unpublished_spill_epoch);
    ClassDB::bind_method(D_METHOD("prepare_empty_hydraulic_preview_epoch","revision","generation"), &V3WorldSession::prepare_empty_hydraulic_preview_epoch);
    ClassDB::bind_method(D_METHOD("inspect_unpublished_spill_segment","from","to","revision","generation"), &V3WorldSession::inspect_unpublished_spill_segment);
    ClassDB::bind_method(D_METHOD("inspect_scout_segment","from","to","source","material","revision"), &V3WorldSession::inspect_scout_segment);
    ClassDB::bind_method(D_METHOD("inspect_scout_domain","owner","height"), &V3WorldSession::inspect_scout_domain);
    ClassDB::bind_method(D_METHOD("inspect_scout_stock","owner","material"), &V3WorldSession::inspect_scout_stock);
    ClassDB::bind_method(D_METHOD("inspect_scout_motion"), &V3WorldSession::inspect_scout_motion);
    ClassDB::bind_method(D_METHOD("get_scout_session_state"), &V3WorldSession::get_scout_session_state);
    ClassDB::bind_method(D_METHOD("begin_scout_recovery","current"), &V3WorldSession::begin_scout_recovery);
    ClassDB::bind_method(D_METHOD("finish_scout_recovery","current"), &V3WorldSession::finish_scout_recovery);
    ClassDB::bind_method(D_METHOD("abort_scout_recovery"), &V3WorldSession::abort_scout_recovery);
    ClassDB::bind_method(D_METHOD("recertify_scout_domain","owner","capture","current","limit"), &V3WorldSession::recertify_scout_domain);
    ClassDB::bind_method(D_METHOD("restore_scout_intent","intent","mouth","capture","current","retain"), &V3WorldSession::restore_scout_intent);
    ClassDB::bind_method(D_METHOD("observe_scout_session","generation"), &V3WorldSession::observe_scout_session);
    ClassDB::bind_method(D_METHOD("get_state"), &V3WorldSession::get_state);
    ClassDB::bind_method(D_METHOD("submit","world","command","center","add","radius"), &V3WorldSession::submit);
    ClassDB::bind_method(D_METHOD("peek_terrain_event"), &V3WorldSession::peek_terrain_event);
    ClassDB::bind_method(D_METHOD("ack_terrain_event","revision"), &V3WorldSession::ack_terrain_event);
    ClassDB::bind_method(D_METHOD("update_interest","position"), &V3WorldSession::update_interest);
    ClassDB::bind_method(D_METHOD("advance_ticks","elapsed_ns","budget"), &V3WorldSession::advance_ticks);
    ClassDB::bind_method(D_METHOD("finish","terrain_saved","rocks_saved"), &V3WorldSession::finish);
}
bool V3WorldSession::open(const String &first_party,const String &external,
                         const String &world_root,const String &world_id,int64_t seed) {
    return open_impl(first_party,external,world_root,world_id,seed,String(),String(),String(),String());
}
bool V3WorldSession::open_geology(const String &first_party,const String &external,
                         const String &world_root,const String &world_id,int64_t seed,
                         const String &geology_root,const String &profile) {
    if(geology_root.is_empty() || profile.is_empty()) return false;
    return open_impl(first_party,external,world_root,world_id,seed,geology_root,profile,String(),String());
}
bool V3WorldSession::open_caves(const String &first_party,const String &external,
                         const String &world_root,const String &world_id,int64_t seed,
                         const String &geology_root,const String &profile,
                         const String &cave_root,const String &cave_profile) {
    if(geology_root.is_empty() || profile.is_empty() || cave_root.is_empty() || cave_profile.is_empty()) return false;
    return open_impl(first_party,external,world_root,world_id,seed,geology_root,profile,cave_root,cave_profile);
}
bool V3WorldSession::open_impl(const String &first_party,const String &external,
                         const String &world_root,const String &world_id,int64_t seed,
                         const String &geology_root,const String &profile,
                         const String &cave_root,const String &cave_profile) {
    try {
        ct::require(!state_ && seed>=0,"invalid or already initialized session");
        auto next=std::make_unique<State>();
        std::vector<fs::path> roots{path_of(first_party),path_of(external)};
        if(!geology_root.is_empty()) roots.push_back(path_of(geology_root));
        if(!cave_root.is_empty()) roots.push_back(path_of(cave_root));
        next->snapshot=ct::load(roots,ct::initial_registry());
        next->world_id=narrow(world_id);next->seed=seed;
        std::string generator(ps::generator_version);
        if(!geology_root.is_empty()) {
            next->geology=ct::compile_geology(*next->snapshot,narrow(profile));
            generator="v3_2_single_s4_v1:"+next->geology->profile_id;
        }
        if(!cave_root.is_empty()) {
            next->caves=ct::compile_caves(*next->snapshot,narrow(cave_profile),static_cast<uint64_t>(seed));
            generator="v3_3_caves_v3:"+next->geology->profile_id+":"+narrow(cave_profile);
        }
        next->store.begin(path_of(world_root),narrow(world_id),static_cast<uint64_t>(seed),next->snapshot->pins,generator);
        const auto c=next->store.header().core;
        constexpr auto limit=static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
        ct::require(c.last_command<limit && c.terrain_revision<limit && c.completed_tick<limit &&
                    c.pending_ns<=limit && next->store.header().generation<limit,
                    "checkpoint exceeds signed Godot API range");
        next->core=std::make_unique<sc::WorldCore<>>(next->adapter,c);
        next->hydraulics=std::make_unique<sandbox::clean_hydraulics::ScoutSession>(next->core->revision());
        state_=std::move(next);
        last_error_=String();
        return true;
    } catch(const std::exception &e) {last_error_=String::utf8(e.what());return false;}
}
bool V3WorldSession::bind_world(WorldBootstrap *world) {
    try {
        ct::require(state_ && state_->store.is_open() && world && world->is_voxel_ready() &&
                    !state_->bound_world,"invalid world binding");
        auto *terrain=Object::cast_to<VoxelLodTerrain>(world->get_node_or_null(NodePath("Terrain")));
        ct::require(terrain!=nullptr,"terrain missing");
        if(state_->geology) {
            const Ref<VoxelFormat> format=terrain->get_format();
            ct::require(format.is_valid() && format->get_channel_depth(VoxelBuffer::CHANNEL_INDICES)==VoxelBuffer::DEPTH_8_BIT,"wrong geology voxel format");
        }
        const Ref<VoxelStream> stream=terrain->get_stream();
        auto *sqlite=Object::cast_to<VoxelStreamSQLite>(stream.ptr());
        ct::require(sqlite && same_path(sqlite->get_database_path(),state_->store.path()/"terrain.sqlite"),
                    "wrong terrain save path");
        ct::require(static_cast<int64_t>(terrain->get("world_seed"))==static_cast<int64_t>(state_->store.header().seed),
                    "world seed mismatch");
        auto *rocks=world->get_node_or_null(NodePath("RockManager"));
        ct::require(rocks && same_path(static_cast<String>(rocks->get("_save_path")),state_->store.path()/"rocks.json"),
                    "wrong rock save path");
        state_->bound_world=world->get_instance_id();
        last_error_=String();
        return true;
    } catch(const std::exception &e) {last_error_=String::utf8(e.what());return false;}
}
String V3WorldSession::get_cave_json() const {
    if(!state_ || state_->caves.is_null()) return {};
    return String::utf8(state_->caves.dump().c_str());
}
String V3WorldSession::get_geology_json() const {
    if(!state_ || !state_->geology) return {};
    return String::utf8(state_->geology->config.dump().c_str());
}
String V3WorldSession::get_last_error() const {return last_error_;}
String V3WorldSession::get_world_path() const {return state_?gd_path(state_->store.path()):String();}
int64_t V3WorldSession::get_fluid_id(const String &id) const {
    return state_?static_cast<int64_t>(ct::fluid_id(*state_->snapshot,narrow(id))):0;
}
Dictionary V3WorldSession::get_fluid_properties(int64_t id) const {
    Dictionary out;
    if(!state_||id<=0)return out;
    const auto p=ct::fluid_properties(*state_->snapshot,static_cast<uint64_t>(id));
    if(p){out["density"]=p->density;out["viscosity"]=p->viscosity;}
    return out;
}
Array V3WorldSession::get_content_ids() const {
    Array a;
    if(state_) for(const auto &r:state_->snapshot->records) a.push_back(String::utf8(r.id.c_str()));
    return a;
}
String V3WorldSession::get_record_json(const String &id) const {
    if(!state_) return {};
    auto it=state_->snapshot->indices.find(narrow(id));
    if(it==state_->snapshot->indices.end()) return {};
    const auto &r=state_->snapshot->records[it->second];
    const auto value=ct::Json{{"id",r.id},{"type",r.type},{"data",r.data}}.dump();
    return String::utf8(value.c_str());
}
Dictionary V3WorldSession::advance_scout_publication(Callable capture,Callable current,int64_t limit){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["authorized"]=false;out["status"]=int(DependencyState::Changed);out["domain"]=int64_t(0);
    if(!state_||!state_->store.is_open()||!state_->bound_world||!capture.is_valid()||!current.is_valid()||limit<1||limit>256)return out;
    auto gen=[&]()->uint64_t{const int64_t g=current.call();return g>0?uint64_t(g):0;};
    const auto revision=state_->core->revision();
    auto& h=*state_->hydraulics;
    if(!h.observe(revision,gen())){out["status"]=int(DependencyState::Stale);return out;}
    auto read=[&](const DependencyRoot& root){
        const Dictionary d=capture.call(Vector3i(root[0],root[1],root[2]),int64_t(revision));
        const PackedByteArray bytes=d.get("bytes",PackedByteArray());
        const Vector3i origin=d.get("origin",Vector3i());
        const int64_t rev=d.get("revision",-1),g=d.get("generation",0);
        const bool available=d.get("available",false);
        if(rev<0||g<=0||uint64_t(g)!=gen())return FieldCell{};
        return scout_geo_cell(ScoutGeoCapture{{origin.x,origin.y,origin.z},uint64_t(rev),available,
            std::span<const uint8_t>(bytes.ptr(),size_t(bytes.size())),uint64_t(g)},root,revision);
    };
    // Explicit slice for structural integration. Shared runtime frame ownership
    // and dependency lease scheduling are required before operational use.
    h.budget().begin_frame(ScoutBudget::Clock::now());
    uint64_t id=0;
    const auto status=h.advance_probe_publication(id,read,gen,size_t(limit));
    out["status"]=int(status);out["domain"]=int64_t(id);return out;
}
namespace {
struct ScoutCallbacks {
    Callable capture,current,retain;
    uint64_t revision;
    PackedByteArray bytes;
    uint64_t generation(){const int64_t g=current.call();return g>0?uint64_t(g):0;}
    sandbox::clean_hydraulics::ScoutGeoCapture read(const sandbox::clean_hydraulics::DependencyRoot& root){
        const Dictionary d=capture.call(Vector3i(root[0],root[1],root[2]),int64_t(revision));
        bytes=d.get("bytes",PackedByteArray());
        const Vector3i origin=d.get("origin",Vector3i());
        const int64_t rev=d.get("revision",-1),g=d.get("generation",0);
        const bool available=d.get("available",false);
        return {{origin.x,origin.y,origin.z},uint64_t(rev),available&&rev>=0,
            std::span<const uint8_t>(bytes.ptr(),size_t(bytes.size())),g>0?uint64_t(g):0};
    }
    bool register_root(uint64_t owner,const sandbox::clean_hydraulics::DependencyRoot& root,uint64_t gen){
        return bool(retain.call(int64_t(owner),Vector3i(root[0],root[1],root[2]),int64_t(gen)));
    }
};
}
Dictionary V3WorldSession::step_scout_job(Callable capture,Callable current,Callable retain,int64_t owner){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["authorized"]=false;out["status"]="INVALID";
    if(!state_||owner<=0||!capture.is_valid()||!current.is_valid()||!retain.is_valid())return out;
    ScoutCallbacks cb{capture,current,retain,state_->core->revision(),{}};
    if(!observe_scout_session(int64_t(cb.generation()))){out["status"]="STALE";return out;}
    auto& h=*state_->hydraulics;
    h.budget().begin_frame(ScoutBudget::Clock::now());
    auto& scout=h.scout();
    const bool worked=scout.advance_owned([&](const auto& root){return cb.read(root);},
        [&]{return cb.generation();},[&](auto id,const auto& root,auto gen){return cb.register_root(id,root,gen);},
        {},cb.revision,uint64_t(owner));
    out["status"]=worked?"PENDING":"IDLE";
    if(scout.result_ready()){
        const auto destination=scout.take_destination(cb.revision,[&]{return cb.generation();});
        out["destination_id"]=int64_t(destination.id);
        out["destination_kind"]=int(destination.kind);
        out["status"]="OBSERVED";
    }
    out["worked"]=worked;
    out["geometry_ops"]=int64_t(scout.job_geometry_ops());
    out["contact_ops"]=int64_t(scout.job_contact_ops());
    out["arbitration_ops"]=int64_t(scout.job_arbitration_ops());
    out["revalidation_ops"]=int64_t(scout.job_revalidation_ops());
    out["validating"]=scout.job_validating();
    out["steps"]=int64_t(scout.job_steps());out["roots"]=int64_t(scout.job_roots());
    out["active"]=scout.active();out["pending"]=int64_t(scout.pending());
    out["cleanup"]=scout.cleanup_pending();out["waiting"]=int64_t(scout.waiting());
    return out;
}
Dictionary V3WorldSession::drain_scout_session(Callable release,int64_t limit,bool retire){
    Dictionary out;out["ready"]=false;out["used"]=int64_t(0);
    if(!state_||!release.is_valid()||limit<1||limit>256)return out;
    auto& h=*state_->hydraulics;
    if(retire)h.begin_close();
    h.budget().begin_frame(sandbox::clean_hydraulics::ScoutBudget::Clock::now());
    auto unregister=[&](uint64_t owner,const auto& root){
        return bool(release.call(int64_t(owner),Vector3i(root[0],root[1],root[2])));
    };
    auto& scout=h.scout();
    const auto used=scout.drain_owned(unregister,size_t(limit));
    const auto scan_used=scout.drain_scan(unregister,size_t(limit)-used);
    out["used"]=int64_t(used+scan_used);out["ready"]=h.close_ready();return out;
}
bool V3WorldSession::begin_scout_scan(int64_t source,Vector3i lo,Vector3i hi,int64_t owner,int64_t generation){
    using namespace sandbox::clean_hydraulics;
    if(source<=0||owner<=0||generation<=0||!observe_scout_session(generation))return false;
    for(int axis=0;axis<3;++axis)if(hi[axis]<lo[axis]||int64_t(hi[axis])-lo[axis]>30)return false;
    return state_->hydraulics->scout().begin_owned_scan(uint64_t(source),Envelope{{lo.x,lo.y,lo.z},{hi.x,hi.y,hi.z}},uint64_t(owner));
}
Dictionary V3WorldSession::step_scout_scan(Callable capture,Callable current,Callable retain,int64_t limit){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["authorized"]=false;out["status"]=int(BoundaryState::Stale);
    if(!state_||!capture.is_valid()||!current.is_valid()||!retain.is_valid()||limit<1||limit>256)return out;
    ScoutCallbacks cb{capture,current,retain,state_->core->revision(),{}};
    if(!observe_scout_session(int64_t(cb.generation())))return out;
    auto& h=*state_->hydraulics;
    h.budget().begin_frame(ScoutBudget::Clock::now());
    out["status"]=int(h.scout().advance_owned_scan([&](const auto& root){return cb.read(root);},
        [&]{return cb.generation();},[&](auto owner,const auto& root,auto gen){return cb.register_root(owner,root,gen);},size_t(limit)));
    out["mouth_count"]=int64_t(h.scout().mouth_count());
    return out;
}
Dictionary V3WorldSession::prepare_hybrid_mouth(int64_t index,int64_t material,double speed,Callable capture,Callable current,Callable retain){
    using namespace sandbox::clean_hydraulics;
    Dictionary d; d["valid"]=false; d["authorized"]=false;
    if(!state_||index<0||material<=0||!capture.is_valid()||!current.is_valid()||!retain.is_valid())return d;
    ScoutCallbacks cb{capture,current,retain,state_->core->revision(),{}};
    if(!observe_scout_session(int64_t(cb.generation())))return d;
    auto& h=*state_->hydraulics;
    h.budget().begin_frame(ScoutBudget::Clock::now());
    const auto r=h.scout().prepare_observation_owned(size_t(index),uint64_t(material),speed,ScoutParameters{},
        [&](const auto& root){return cb.read(root);},[&]{return cb.generation();},
        [&](auto owner,const auto& root,auto gen){return cb.register_root(owner,root,gen);},
        [&](uint64_t id){return ct::fluid_properties(*state_->snapshot,id);});
    if(!r)return d;
    d["valid"]=true;
    d["source"]=int64_t(r->source); d["mouth"]=int64_t(r->mouth);
    d["material"]=int64_t(r->material); d["revision"]=int64_t(r->revision);
    d["generation"]=int64_t(cb.generation());
    d["start"]=Vector3(r->start[0]/16.0,r->start[1]/16.0,r->start[2]/16.0);
    d["velocity"]=Vector3(r->outward[0]*r->speed,r->outward[1]*r->speed,r->outward[2]*r->speed);
    d["gravity"]=r->params.gravity; d["friction"]=r->params.friction;
    h.scout().end_mouth_scan(); // retire only scan lease, preserve DOM identity
    return d;
}
int64_t V3WorldSession::submit_scout_mouth(int64_t index,int64_t material,double speed,Callable capture,Callable current,Callable retain){
    using namespace sandbox::clean_hydraulics;
    if(!state_||index<0||material<=0||!capture.is_valid()||!current.is_valid()||!retain.is_valid())return int64_t(ScoutSubmit::Invalid);
    ScoutCallbacks cb{capture,current,retain,state_->core->revision(),{}};
    if(!observe_scout_session(int64_t(cb.generation())))return int64_t(ScoutSubmit::Invalid);
    auto& h=*state_->hydraulics;
    h.budget().begin_frame(ScoutBudget::Clock::now());
    return int64_t(h.scout().submit_owned(size_t(index),uint64_t(material),speed,ScoutParameters{},
        [&](const auto& root){return cb.read(root);},[&]{return cb.generation();},
        [&](auto owner,const auto& root,auto gen){return cb.register_root(owner,root,gen);},
        [&](uint64_t id){return ct::fluid_properties(*state_->snapshot,id);}));
}
int64_t V3WorldSession::begin_scout_publication(DomainSnapshotProbe* probe,int64_t generation){
    using namespace sandbox::clean_hydraulics;
    if(!probe||!probe->publication_probe()||generation<=0||!observe_scout_session(generation))
        return static_cast<int64_t>(ClaimState::Invalid);
    return static_cast<int64_t>(state_->hydraulics->begin_probe_publication(probe->publication_probe(),state_->core->revision(),static_cast<uint64_t>(generation)));
}
int64_t V3WorldSession::admit_scout_stock(int64_t command,int64_t owner,int64_t material,int64_t volume,int64_t generation){
    using namespace sandbox::clean_hydraulics;
    if(command<=0||owner<=0||material<=0||volume<=0||generation<=0||!observe_scout_session(generation))
        return static_cast<int64_t>(LedgerResult::Invalid);
    return static_cast<int64_t>(state_->hydraulics->admit_stock(static_cast<uint64_t>(command),static_cast<uint64_t>(owner),static_cast<uint64_t>(material),volume,
        [&](uint64_t id){return ct::fluid_properties(*state_->snapshot,id);}));
}
// Metadata enumeration only; admission independently re-derives this
// list and binds the actual GEO generation and native topology.
Dictionary V3WorldSession::get_spill_catalogue(int64_t revision,int64_t generation)const{
    Dictionary result;result["valid"]=false;result["authorized"]=false;
    if(!state_||revision<0||generation<=0||state_->core->revision()!=uint64_t(revision))return result;
    const auto loaded=ct::spill_catalogue(*state_->snapshot,state_->world_id,state_->seed,uint64_t(revision),uint64_t(generation));
    if(!loaded)return result;
    Array items;
    for(const auto& d:*loaded){
        Dictionary item;
        item["id"]=int64_t(d.id);item["material"]=int64_t(d.material);
        item["revision"]=int64_t(d.revision);item["generation"]=int64_t(d.generation);
        item["root"]=Vector3i(d.cell.root[0],d.cell.root[1],d.cell.root[2]);
        item["offset"]=Vector3i(d.cell.offset[0],d.cell.offset[1],d.cell.offset[2]);
        item["level"]=int64_t(d.cell.level);item["authorized"]=d.authorized;item["available"]=d.available;
        items.push_back(item);
    }
    result["valid"]=true;result["declarations"]=items;result["provenance"]="PINNED_MOD_SNAPSHOT";return result;
}
// Experimental single-slot evidence producer. No stock, publication or
// fabricated source owner. The caller owns the authenticated declaration
// snapshot and supplies its live serial; retained GEO reads use the existing
// world dependency index and are drained even on cancellation/staleness.
bool V3WorldSession::begin_spill_assessment(DomainSnapshotProbe* probe,Dictionary spec,Array declarations,
    int64_t revision,int64_t generation,int64_t serial,int64_t material,int64_t owner){
    using namespace sandbox::clean_hydraulics;
    if(!state_||!state_->hydraulics||state_->spill_assessment||!probe||revision<0||generation<=0||
       serial<=0||material<=0||owner<=0||declarations.size()>256||!bool(spec.get("complete_snapshot",false))||
       state_->core->revision()!=uint64_t(revision)||!ct::fluid_properties(*state_->snapshot,uint64_t(material)))return false;
    auto& h=*state_->hydraulics;
    if(!h.prepare_unpublished_observation(uint64_t(revision),uint64_t(generation)))return false;
    auto level=probe->spill_level_snapshot();auto retained=probe->spill_probe_snapshot();
    if(!level||!retained||!level->matches(uint64_t(revision),uint64_t(generation)))return false;
    auto& dom=h.domains();
    if(dom.publication_pending()||!dom.version())return false;
    try{
        std::vector<ScoutSinkDeclaration> sinks;
        const bool pinned_catalogue=bool(spec.get("pinned_catalogue",false));
        if(pinned_catalogue){
            if(!declarations.is_empty())return false;
            auto loaded=ct::spill_catalogue(*state_->snapshot,state_->world_id,state_->seed,uint64_t(revision),uint64_t(generation));
            if(!loaded)return false;
            sinks=std::move(*loaded);
        }
        for(int64_t i=0;i<declarations.size();++i){
            if(declarations[i].get_type()!=Variant::DICTIONARY)return false;
            const Dictionary d=declarations[i];
            const int64_t id=d.get("id",0),mat=d.get("material",0),rev=d.get("revision",-1),gen=d.get("generation",0),l=d.get("level",-1);
            if(id<=0||mat<=0||rev<0||gen<=0||l<0||l>4||
               d.get("root",Variant()).get_type()!=Variant::VECTOR3I||
               d.get("offset",Variant()).get_type()!=Variant::VECTOR3I||
               d.get("authorized",Variant()).get_type()!=Variant::BOOL||
               d.get("available",Variant()).get_type()!=Variant::BOOL||
               !ct::fluid_properties(*state_->snapshot,uint64_t(mat)))return false;
            const Vector3i root=d["root"],offset=d["offset"];
            const CellKey cell{{root.x,root.y,root.z},{offset.x,offset.y,offset.z},int(l)};
            (void)edge(cell);
            sinks.push_back({uint64_t(id),uint64_t(mat),uint64_t(rev),uint64_t(gen),cell,bool(d["authorized"]),bool(d["available"])});
        }
        const SpillTraceEpoch epoch{uint64_t(revision),uint64_t(generation),uint64_t(serial),true};
        auto assessment=std::make_unique<SpillRuntimeAssessment>(epoch,uint64_t(owner),dom,retained,level);
        assessment->pinned_catalogue=pinned_catalogue;
        assessment->preview_profile=bool(spec.get("preview_profile",false));
        assessment->source_seed=probe->spill_seed();
        const String kind=spec.get("kind","");
        if(kind=="COMPONENT"){
            if(spec.get("target",Variant()).get_type()!=Variant::VECTOR3I)return false;
            const Vector3i target=spec["target"];
            const auto* discovery=retained->observation_discovery(uint64_t(revision),true);
            if(!discovery)return false;
            assessment->trace=std::make_unique<SpillContinuousTrace>(*level,dom,*discovery,
                TickPoint{target.x,target.y,target.z},epoch,uint64_t(material),std::move(sinks));
        }else if(kind=="TRACE"||kind=="TRACE_LINKED"){
            const int64_t index=spec.get("tile",-1);
            if(index<0||spec.get("points",Variant()).get_type()!=Variant::PACKED_VECTOR3_ARRAY)return false;
            const auto* tiles=level->boundary()->result();
            if(!tiles||uint64_t(index)>=tiles->size())return false;
            const PackedVector3Array positions=spec["points"];
            if(positions.size()<2||positions.size()>4096)return false;
            std::vector<SpillPosition> points;points.reserve(size_t(positions.size()));
            for(int64_t i=0;i<positions.size();++i){const Vector3 p=positions[i];points.push_back({p.x,p.y,p.z});}
            if(kind=="TRACE_LINKED"){
                const auto* discovery=retained->observation_discovery(uint64_t(revision),true);
                if(!discovery)return false;
                assessment->trace=SpillContinuousTrace::linked(*level,dom,*discovery,(*tiles)[size_t(index)],epoch,
                    uint64_t(material),std::move(sinks),points,0.027);
            }else assessment->trace=std::make_unique<SpillContinuousTrace>(*level,dom,(*tiles)[size_t(index)],epoch,
                uint64_t(material),std::move(sinks),std::move(points),false,0.027);
        }else if(kind=="LOWER"||kind=="LOWER_CUT"){
            if(spec.get("lo",Variant()).get_type()!=Variant::VECTOR3I||spec.get("hi",Variant()).get_type()!=Variant::VECTOR3I)return false;
            const Vector3i lo=spec["lo"],hi=spec["hi"];
            for(int i=0;i<3;++i)if(lo[i]<-134217728||hi[i]>134217726||int64_t(hi[i])-lo[i]<2||int64_t(hi[i])-lo[i]>30)return false;
            const int64_t ceiling=spec.get("ceiling",0);
            const Envelope envelope{{lo.x,lo.y,lo.z},{hi.x,hi.y,hi.z}};
            if(kind=="LOWER_CUT")assessment->cut=std::make_unique<SpillCutWitness>(envelope,
                probe->spill_seed(),ceiling,epoch,uint64_t(material),sinks,bool(spec.get("complete_snapshot",false)));
            else assessment->shell=std::make_unique<SpillShellWitness>(envelope,
                probe->spill_seed(),ceiling,epoch,uint64_t(material),sinks,bool(spec.get("complete_snapshot",false)));
        }else if(kind=="SOURCE_BASIN"){
            assessment->source_basin_only=true;
        }else return false;
        // Optional independently revalidated nomination; no caller assertion
        // of containment or ownership is accepted.
        Array nominations;
        if(spec.has("natural_basins")){
            if(spec["natural_basins"].get_type()!=Variant::ARRAY||spec.has("natural_basin"))return false;
            nominations=spec["natural_basins"];
        }else if(spec.has("natural_basin"))nominations.append(spec["natural_basin"]);
        if(nominations.size()>16||(assessment->source_basin_only&&nominations.size()!=1))return false;
        if(spec.has("rest_basin_index")){
            if(kind!="TRACE_LINKED"||spec["rest_basin_index"].get_type()!=Variant::INT)return false;
            assessment->rest_basin_index=spec["rest_basin_index"];
            if(assessment->rest_basin_index<0||assessment->rest_basin_index>=nominations.size())return false;
        }
        for(int64_t n=0;n<nominations.size();++n){
            if((!assessment->trace&&!assessment->source_basin_only)||nominations[n].get_type()!=Variant::DICTIONARY)return false;
            const Dictionary b=nominations[n];
            for(const char* key:{"origin","size","seed","lo","hi"})
                if(b.get(key,Variant()).get_type()!=Variant::VECTOR3I)return false;
            if(b.get("bytes",Variant()).get_type()!=Variant::PACKED_BYTE_ARRAY||
               b.get("ceiling",Variant()).get_type()!=Variant::INT)return false;
            const Vector3i origin=b["origin"],size=b["size"],seed=b["seed"],lo=b["lo"],hi=b["hi"];
            const PackedByteArray bytes=b["bytes"];
            const int64_t ceiling=b["ceiling"];
            for(int i=0;i<3;++i){
                if(size[i]<2||size[i]>32||origin[i]<-134217728||origin[i]>134217694||
                   lo[i]<origin[i]||hi[i]<lo[i]||int64_t(hi[i])>=int64_t(origin[i])+size[i]-1||
                   int64_t(hi[i])-lo[i]>30||int64_t(seed[i])<int64_t(lo[i])*16||
                   int64_t(seed[i])>= (int64_t(hi[i])+1)*16)return false;
            }
            if(bytes.size()!=int64_t(size.x)*size.y*size.z*2||
               ceiling<=seed.y||ceiling>(int64_t(hi.y)+1)*16)return false;
            if(assessment->source_basin_only&&
               (TickPoint{seed.x,seed.y,seed.z}!=assessment->source_seed||ceiling>level->ceiling()))return false;
            const Sdf16Capture c{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},epoch.revision,true,
                std::span<const uint8_t>(bytes.ptr(),size_t(bytes.size()))};
            assessment->basins.push_back(std::make_unique<SpillIndependentBasin>(c,TickPoint{seed.x,seed.y,seed.z},
                Envelope{{lo.x,lo.y,lo.z},{hi.x,hi.y,hi.z}},ceiling,epoch));
        }
        // Bound this additional producer using the existing session reservation
        // mechanism. This is an estimate, not qualification of peak memory.
        if(!h.budget().reserve(uint64_t(owner),(8u+8u*assessment->basins.size())*1024u*1024u,true))return false;
        state_->spill_assessment=std::move(assessment);return true;
    }catch(const std::exception&){return false;}
}
Dictionary V3WorldSession::advance_spill_assessment(Callable capture,Callable current,Callable retain,Callable live,int64_t serial,int64_t budget){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INVALID";out["authorized"]=false;out["certified"]=false;
    if(!state_||!state_->spill_assessment||!capture.is_valid()||!current.is_valid()||!retain.is_valid()||!live.is_valid()||serial<=0||budget<1||budget>256)return out;
    auto& a=*state_->spill_assessment;auto& h=*state_->hydraulics;
    if(a.retired)return out;
    ScoutCallbacks cb{capture,current,retain,a.epoch.revision,{}};
    auto identity=[&](){
        const auto g=cb.generation();
        const bool valid=bool(live.call())&&state_->core->revision()==a.epoch.revision&&
            h.domain_visible_at(a.epoch.revision,g)&& &h.domains()==a.topology&&
            h.domains().version()==a.topology_version&&!h.domains().publication_pending();
        return SpillTraceEpoch{state_->core->revision(),g,uint64_t(serial),valid};
    };
    if(identity()!=a.epoch){out["status"]="STALE";retire_spill_assessment();return out;}
    auto provider=[&](const DependencyRoot& root){
        return a.lease.read([&](const auto& r){return cb.read(r);},[&]{return identity()==a.epoch?a.epoch.generation:0;},
            [&](auto id,const auto& r,auto gen){return cb.register_root(id,r,gen);},root);
    };
    try{
        if(a.basin_cursor<a.basins.size()){
            auto& basin=*a.basins[a.basin_cursor];
            const auto b=basin.advance(provider,identity,size_t(budget),1);
            out["status"]="PENDING";
            if(b==SpillBasinState::LocalStorage||b==SpillBasinState::Inconclusive){
                const bool positive=b==SpillBasinState::LocalStorage;
                // An inconclusive contact is still possible storage. Retain
                // its conservative envelope in chronological arbitration;
                // it must NOT abort later independent basin discovery or
                // clear a route through that envelope.
                if(a.trace&&!a.trace->nominate_natural_storage(basin.envelope(),identity())){
                    out["status"]="UNKNOWN";
                }else{
                    if(positive){
                        a.source_member=a.source_member||spill_local_source_member(*a.level,basin,a.source_seed,basin.seed(),a.epoch);
                        a.basin_capacity=std::max(a.basin_capacity,basin.capacity_ml());
                        if(int64_t(a.basin_cursor)==a.rest_basin_index)a.rest_basin_capacity=basin.capacity_ml();
                        ++a.basin_positive;
                    }else{
                        ++a.basin_inconclusive;
                        if(basin.shell_rejected())++a.basin_shell_rejected;
                    }
                    ++a.basin_cursor;
                    if(a.source_basin_only)out["status"]=a.source_member?"LOCAL_SOURCE_MEMBER":"INCONCLUSIVE";
                }
            }else if(b!=SpillBasinState::Pending){
                // Contradictory/unavailable live data and stale epochs are
                // hard failures, not merely geometric uncertainty.
                out["status"]=b==SpillBasinState::Stale?"STALE":"UNKNOWN";
            }
        }else if(a.source_basin_only){
            out["status"]=a.source_member?"LOCAL_SOURCE_MEMBER":"INCONCLUSIVE";
        }else if(a.trace){
            const auto r=a.trace->advance(provider,identity,size_t(budget));
            switch(r.state){
                case SpillTraceState::Pending:out["status"]="PENDING";break;
                case SpillTraceState::Clear:out["status"]="CLEAR";break;
                case SpillTraceState::SinkCandidate:out["status"]="SINK_CANDIDATE";break;
                case SpillTraceState::RestCandidate:out["status"]="REST_CANDIDATE";break;
                case SpillTraceState::PossibleStorage:out["status"]="POSSIBLE_STORAGE";break;
                case SpillTraceState::ComponentOverlap:out["status"]="COMPONENT_OVERLAP";break;
                case SpillTraceState::Unknown:out["status"]="UNKNOWN";break;
                case SpillTraceState::Inconclusive:out["status"]="INCONCLUSIVE";break;
                case SpillTraceState::Stale:out["status"]="STALE";break;
            }
            out["sink"]=int64_t(r.sink);out["clear_segments"]=int64_t(r.clear_segments);
            if(r.connectivity_upper_ticks)out["connectivity_upper_ticks"]=*r.connectivity_upper_ticks;
        }else if(a.shell||a.cut){
            const auto r=a.cut?a.cut->advance(provider,identity,size_t(budget)):a.shell->advance(provider,identity,size_t(budget));
            switch(r.state){
                case SpillShellState::Pending:out["status"]="PENDING";break;
                case SpillShellState::Excluded:out["status"]="LOWER_EXCLUSION";break;
                case SpillShellState::Inconclusive:out["status"]="INCONCLUSIVE";break;
                case SpillShellState::Unknown:out["status"]="UNKNOWN";break;
                case SpillShellState::Stale:out["status"]="STALE";break;
            }
            if(r.lower_ticks)out["connectivity_lower_ticks"]=*r.lower_ticks;
        }
    }catch(const std::exception&){out.clear();out["status"]="UNKNOWN";out["authorized"]=false;out["certified"]=false;}
    if(!a.basins.empty()){
        const String terminal=out["status"];
        const bool valid=terminal!="UNKNOWN"&&terminal!="STALE"&&terminal!="INVALID";
        out["natural_basin_capacity_ml"]=valid?a.basin_capacity:0;
        out["natural_basin_ready"]=valid&&a.basin_positive==a.basins.size();
        out["natural_basin_count"]=int64_t(a.basin_positive);
        out["natural_basin_processed"]=int64_t(a.basin_cursor);
        out["natural_basin_inconclusive"]=int64_t(a.basin_inconclusive);
        out["natural_basin_total"]=int64_t(a.basins.size());
        out["natural_basin_shell_rejected"]=int64_t(a.basin_shell_rejected);
        out["natural_basin_phase"]=a.basin_cursor<a.basins.size()?a.basins[a.basin_cursor]->phase():"DONE";
        out["local_source_intersection"]=valid&&a.source_member;
        if(a.rest_basin_index>=0){
            out["rest_basin_capacity_ml"]=valid?a.rest_basin_capacity:0;
            if(a.preview_profile&&valid&&terminal!="PENDING"&&a.rest_basin_capacity>0){
                const auto& basin=*a.basins[size_t(a.rest_basin_index)];
                try{
                    if(const auto* cells=basin.preview_cells(identity())){
                        auto profile=hydraulic_preview_binding::profile(*cells,basin.preview_ceiling(),a.epoch.revision,int64_t(a.epoch.generation));
                        if(int64_t(profile.get("capacity_ml",0))==a.rest_basin_capacity)out["rest_profile"]=profile;
                    }
                }catch(const std::exception&){}
            }
        }
    }
    if(a.trace||a.source_basin_only)out["natural_storage_exclusion"]=false;
    out["declaration_provenance"]=a.pinned_catalogue?"PINNED_MOD_SNAPSHOT":"EXPERIMENTAL_CALLER";
    out["roots"]=int64_t(a.lease.size());
    out["topology_version"]=int64_t(a.topology_version);
    out["revision"]=int64_t(a.epoch.revision);out["generation"]=int64_t(a.epoch.generation);out["declarations"]=int64_t(a.epoch.declarations);
    return out;
}
void V3WorldSession::retire_spill_assessment(){
    if(!state_||!state_->spill_assessment)return;
    auto& a=*state_->spill_assessment;a.retired=true;a.lease.retire();
}
Dictionary V3WorldSession::drain_spill_assessment(Callable release,int64_t limit){
    Dictionary out;out["ready"]=false;out["used"]=int64_t(0);
    if(!state_||!release.is_valid()||limit<1||limit>256)return out;
    if(!state_->spill_assessment){out["ready"]=true;return out;}
    auto& a=*state_->spill_assessment;
    if(!a.retired)return out;
    const auto n=a.lease.drain([&](auto owner,const auto& r){
        return bool(release.call(int64_t(owner),Vector3i(r[0],r[1],r[2])));
    },size_t(limit));
    out["used"]=int64_t(n);
    if(a.lease.drained()){
        if(!state_->hydraulics->budget().release(a.owner))return out;
        state_->spill_assessment.reset();out["ready"]=true;
    }
    return out;
}
bool V3WorldSession::prepare_unpublished_spill_epoch(int64_t revision,int64_t generation) {
    if(!state_||!state_->hydraulics||revision<0||generation<=0||
       state_->core->revision()!=static_cast<uint64_t>(revision))return false;
    return state_->hydraulics->prepare_unpublished_observation(static_cast<uint64_t>(revision),static_cast<uint64_t>(generation));
}
bool V3WorldSession::prepare_empty_hydraulic_preview_epoch(int64_t revision,int64_t generation) {
    if(!state_||!state_->store.is_open()||!state_->bound_world||!state_->hydraulics||
       state_->spill_assessment||revision<0||generation<=0||
       state_->core->revision()!=static_cast<uint64_t>(revision))return false;
    return state_->hydraulics->prepare_empty_preview_observation(static_cast<uint64_t>(revision),static_cast<uint64_t>(generation));
}
Dictionary V3WorldSession::inspect_unpublished_spill_segment(Vector3 from,Vector3 to,int64_t revision,int64_t generation) const {
    Dictionary d;d["authorized"]=false;d["status"]="UNKNOWN";
    if(!state_||!state_->hydraulics||revision<0||generation<=0)return d;
    auto& session=*state_->hydraulics;
    if(!session.domain_visible_at(static_cast<uint64_t>(revision),static_cast<uint64_t>(generation)))return d;
    auto& dom=session.domains();
    // A staged domain is not in the published broad phase yet.
    if(dom.publication_pending()||!dom.observe(static_cast<uint64_t>(revision)))return d;
    std::array<double,3> a{from.x,from.y,from.z},b{to.x,to.y,to.z};
    for(int i=0;i<3;++i)if(!std::isfinite(a[i])||!std::isfinite(b[i]))return d;
    d["status"]=dom.may_intersect_other(a,b,0)?"POSSIBLE_STORAGE":"CLEAR";
    d["topology_version"]=int64_t(dom.version());
    return d;
}
Dictionary V3WorldSession::inspect_scout_segment(Vector3 from,Vector3 to,int64_t source,int64_t material,int64_t revision) const {
    namespace h = sandbox::clean_hydraulics;
    Dictionary d;
    d["authorized"]=false;
    d["status"]="UNKNOWN";
    d["owner"]=0;
    if(!state_||!state_->hydraulics||source<=0||material<=0||revision<0)return d;
    auto& session=*state_->hydraulics;
    if(!session.domain_visible())return d;
    auto& dom=session.domains();
    const auto rev=static_cast<uint64_t>(revision);
    const auto src=dom.token(static_cast<uint64_t>(source));
    if(!src||src->revision!=rev)return d;
    h::ScoutMotion a{},b{};
    a.position={from.x,from.y,from.z};
    b.position={to.x,to.y,to.z};
    auto level=[&](uint64_t id,h::DomainLifecycle::Token)->std::optional<int64_t>{
        return h::scout_ledger_level(dom,session.ledger(),id,static_cast<uint64_t>(material),rev);
    };
    if(!dom.observe(rev))return d;
    if(!dom.may_intersect_other(a.position,b.position,static_cast<uint64_t>(source))){
        d["status"]="CLEAR";
        d["triggered"]=false;
        return d;
    }
    d["triggered"]=true;
    const auto hit=h::scout_receiver_segment(dom,a,b,static_cast<uint64_t>(source),rev,level);
    if(hit.state==h::ScoutReceiverState::None)d["status"]="CLEAR";
    if(hit.state==h::ScoutReceiverState::Candidate){d["status"]="CANDIDATE";d["owner"]=static_cast<int64_t>(hit.owner);}
    return d;
}
Dictionary V3WorldSession::inspect_scout_domain(int64_t owner,int64_t height) const {
    Dictionary d;
    d["valid"]=false;
    d["authorized"]=false;
    if(!state_||!state_->hydraulics||owner<=0)return d;
    auto& domains=state_->hydraulics->domains();
    const auto id=static_cast<uint64_t>(owner);
    if(!state_->hydraulics->domain_visible())return d;
    const auto token=domains.token(id);
    if(!token)return d;
    const auto capacity=domains.capacity(id,*token,height);
    if(!capacity)return d;
    d["valid"]=true;
    d["capacity_ml"]=*capacity;
    return d;
}
Dictionary V3WorldSession::inspect_scout_stock(int64_t owner,int64_t material) const {
    Dictionary d;
    if(!state_||!state_->hydraulics||owner<=0||material<=0)return d;
    auto& h=*state_->hydraulics;
    const auto o=static_cast<uint64_t>(owner),m=static_cast<uint64_t>(material);
    const auto audit=h.ledger().audit(m);
    d["balance_ml"]=h.ledger().balance({m,o,sandbox::clean_hydraulics::LedgerOwner::Stock});
    d["incoming_ml"]=audit.incoming;
    d["outgoing_ml"]=audit.outgoing;
    d["total_ml"]=audit.total;
    d["ledger_version"]=static_cast<int64_t>(h.ledger().version());
    d["domain_valid"]=h.domain_visible()&&bool(h.domains().token(o));
    d["authorized"]=false;
    return d;
}
Dictionary V3WorldSession::inspect_scout_motion() const {
    Dictionary out;out["valid"]=false;
    if(!state_||!state_->hydraulics)return out;
    auto& scout=state_->hydraulics->scout();
    const auto* m=scout.debug_motion();
    if(!m)return out;
    out["valid"]=true;
    out["position"]=Vector3(m->position[0],m->position[1],m->position[2]);
    out["velocity"]=Vector3(m->velocity[0],m->velocity[1],m->velocity[2]);
    out["steps"]=int64_t(scout.job_steps());
    return out;
}
Dictionary V3WorldSession::get_scout_session_state() const {
    Dictionary d;
    if(!state_||!state_->hydraulics)return d;
    const auto& h=*state_->hydraulics;
    d["revision"]=static_cast<int64_t>(h.revision());
    d["accounts"]=static_cast<int64_t>(h.ledger().accounts());
    d["recovery_intents"]=int64_t(h.recovery_intent_count());
    d["recovery_source"]=int64_t(h.recovery_source(0));
    d["close_ready"]=h.close_ready();
    d["authorized"]=false;
    return d;
}
bool V3WorldSession::begin_scout_recovery(Callable current){
    if(!state_||!state_->hydraulics||!current.is_valid())return false;
    ScoutCallbacks cb{Callable{},current,Callable{},state_->core->revision(),{}};
    auto& h=*state_->hydraulics;
    const auto generation=cb.generation();
    return h.retarget_availability_recovery(state_->core->revision(),generation)||h.begin_availability_recovery(state_->core->revision(),generation);
}
bool V3WorldSession::finish_scout_recovery(Callable current){
    if(!state_||!state_->hydraulics||!current.is_valid())return false;
    ScoutCallbacks cb{Callable{},current,Callable{},state_->core->revision(),{}};
    return state_->hydraulics->finish_availability_recovery(state_->core->revision(),cb.generation());
}
void V3WorldSession::abort_scout_recovery(){
    if(state_&&state_->hydraulics)state_->hydraulics->abort_availability_recovery();
}
int64_t V3WorldSession::recertify_scout_domain(int64_t owner,Callable capture,Callable current,int64_t limit){
    using namespace sandbox::clean_hydraulics;
    if(!state_||!state_->hydraulics||owner<=0||limit<1||limit>256||!capture.is_valid()||!current.is_valid())return int64_t(DependencyState::Stale);
    ScoutCallbacks cb{capture,current,Callable{},state_->core->revision(),{}};
    auto& h=*state_->hydraulics;
    if(h.revision()!=state_->core->revision())return int64_t(DependencyState::Stale);
    h.budget().begin_frame(ScoutBudget::Clock::now());
    return int64_t(h.recertify_domain(uint64_t(owner),[&](const auto& root){return scout_geo7_read([&](const auto& key){return cb.read(key);},[&]{return cb.generation();},root,cb.revision,cb.generation());},[&]{return cb.generation();},size_t(limit)));
}
int64_t V3WorldSession::restore_scout_intent(int64_t intent,int64_t mouth,Callable capture,Callable current,Callable retain){
    using namespace sandbox::clean_hydraulics;
    if(!state_||!state_->hydraulics||intent<0||mouth<0||!capture.is_valid()||!current.is_valid()||!retain.is_valid())return int64_t(ScoutSubmit::Invalid);
    ScoutCallbacks cb{capture,current,retain,state_->core->revision(),{}};
    auto& h=*state_->hydraulics;
    if(h.revision()!=state_->core->revision())return int64_t(ScoutSubmit::Invalid);
    h.budget().begin_frame(ScoutBudget::Clock::now());
    return int64_t(h.restore_owned_intent(size_t(intent),size_t(mouth),[&](const auto& root){return cb.read(root);},[&]{return cb.generation();},[&](auto owner,const auto& root,auto gen){return cb.register_root(owner,root,gen);},[&](uint64_t id){return ct::fluid_properties(*state_->snapshot,id);}));
}
bool V3WorldSession::observe_scout_session(int64_t generation){
    if(!state_||!state_->store.is_open()||!state_->bound_world||generation<0)return false;
    return state_->hydraulics->observe(state_->core->revision(),static_cast<uint64_t>(generation));
}
Dictionary V3WorldSession::get_state() const {
    Dictionary d;
    if(!state_) return d;
    const auto &core=*state_->core;
    d["terrain_revision"]=static_cast<int64_t>(core.revision());
    d["last_command"]=static_cast<int64_t>(core.last_command());
    d["completed_tick"]=static_cast<int64_t>(core.scheduler().completed());
    d["backlog_ticks"]=static_cast<int64_t>(core.scheduler().backlog());
    d["queued_events"]=static_cast<int64_t>(core.queued_events());
    d["checkpoint_generation"]=static_cast<int64_t>(state_->store.header().generation);
    const auto &regions=state_->interest.regions();
    d["active_regions"]=static_cast<int64_t>(regions.active_count());
    d["aggregate_regions"]=static_cast<int64_t>(regions.aggregate_count());
    d["dormant_regions"]=static_cast<int64_t>(regions.dormant_count());
    d["open"]=state_->store.is_open();
    return d;
}
String V3WorldSession::submit(WorldBootstrap *world,int64_t command,const Vector3 &center,bool add,double radius) {
    if(state_ && state_->geology) return "rejected";
    return submit_impl(world,command,center,add,radius,-1);
}
String V3WorldSession::submit_material(WorldBootstrap *world,int64_t command,const Vector3 &center,bool add,double radius,const String &material_id) {
    if(!state_ || !state_->geology) return "rejected";
    const auto slot=state_->geology->slot(narrow(material_id));
    if(slot<0) return "rejected";
    return submit_impl(world,command,center,add,radius,slot);
}
String V3WorldSession::submit_impl(WorldBootstrap *world,int64_t command,const Vector3 &center,bool add,double radius,int slot) {
    if(!state_ || !state_->store.is_open() || !world || !state_->bound_world ||
       state_->bound_world!=world->get_instance_id() || command<=0) return "rejected";
    state_->adapter.world=world;
    const auto r=state_->core->submit({static_cast<uint64_t>(command),{center.x,center.y,center.z},radius,add,slot});
    state_->adapter.world=nullptr;
    return String(status_name(r));
}
Dictionary V3WorldSession::peek_terrain_event() const {
    Dictionary d;
    if(!state_) return d;
    const auto e=state_->core->peek();
    if(!e) return d;
    const auto a=e->bounds.min,b=e->bounds.max;
    d["revision"]=static_cast<int64_t>(e->revision);
    d["command"]=static_cast<int64_t>(e->command);
    d["bounds"]=AABB(Vector3(a.x,a.y,a.z),Vector3(b.x-a.x,b.y-a.y,b.z-a.z));
    return d;
}
bool V3WorldSession::ack_terrain_event(int64_t revision) {
    return state_ && state_->store.is_open() && revision>0 &&
           state_->core->acknowledge(static_cast<uint64_t>(revision));
}
bool V3WorldSession::update_interest(const Vector3 &position) {
    if(!state_ || !state_->store.is_open()) return false;
    try {
        state_->interest.update({position.x,position.y,position.z});
        return true;
    } catch(const std::exception &e) {last_error_=String::utf8(e.what());return false;}
}
int64_t V3WorldSession::advance_ticks(int64_t elapsed_ns,int64_t budget) {
    if(!state_ || !state_->store.is_open() || elapsed_ns<0 || budget<0 || budget>64) return -1;
    try {
        auto &s=state_->core->scheduler();
        constexpr auto limit=static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
        ct::require(static_cast<uint64_t>(elapsed_ns)<=limit-s.pending_ns() &&
                    static_cast<uint64_t>(budget)<=limit-s.completed(),"scheduler signed API limit");
        s.accrue(static_cast<uint64_t>(elapsed_ns));
        // No simulation consumers yet; only scheduler cadence.
        return static_cast<int64_t>(s.drain(static_cast<size_t>(budget),[](uint64_t,bool){return true;}));
    } catch(const std::exception &e) {last_error_=String::utf8(e.what());return -1;}
}
bool V3WorldSession::finish(bool terrain_saved,bool rocks_saved) {
    try {
        ct::require(state_ && state_->bound_world,"unbound session");
        ct::require(!state_->spill_assessment,"spill evidence cleanup pending");
        state_->hydraulics->begin_close();
        ct::require(state_->hydraulics->close_ready(),"scout cleanup pending");
        state_->store.finish(state_->core->checkpoint(),terrain_saved,rocks_saved);
        last_error_=String();
        return true;
    } catch(const std::exception &e) {last_error_=String::utf8(e.what());return false;}
}
}
