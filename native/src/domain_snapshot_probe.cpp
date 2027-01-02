#include "domain_snapshot_probe.hpp"
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include "clean_hydraulics/snapshot_probe.hpp"
#include "clean_hydraulics/implicit_basin_view.hpp"
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include "clean_hydraulics/scout_section.hpp"
#include "hydraulic_preview_binding.hpp"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/vector2.hpp>
namespace godot {
void DomainSnapshotProbe::_bind_methods(){
    ClassDB::bind_method(D_METHOD("begin_implicit","bytes","origin","size","revision","generation","seed","ceiling"),&DomainSnapshotProbe::begin_implicit);
    ClassDB::bind_method(D_METHOD("begin_implicit_cut","bytes","origin","size","revision","generation","seed","ceiling","bank_z","minimum"),&DomainSnapshotProbe::begin_implicit_cut);
    ClassDB::bind_method(D_METHOD("begin_implicit_sections","bytes","origin","size","revision","generation","seed","ceiling","sections","terminal_m"),&DomainSnapshotProbe::begin_implicit_sections,DEFVAL(std::numeric_limits<double>::quiet_NaN()));
    ClassDB::bind_method(D_METHOD("step_implicit","revision","generation","budget","time_us"),&DomainSnapshotProbe::step_implicit);
    ClassDB::bind_method(D_METHOD("extend_implicit","bytes","origin","size","revision","generation"),&DomainSnapshotProbe::extend_implicit);
    ClassDB::bind_method(D_METHOD("implicit_geometry_page","revision","generation","cursor","budget"),&DomainSnapshotProbe::implicit_geometry_page);
    ClassDB::bind_method(D_METHOD("implicit_profile","revision","generation"),&DomainSnapshotProbe::implicit_profile);
    ClassDB::bind_method(D_METHOD("implicit_water_model","revision","generation"),&DomainSnapshotProbe::implicit_water_model);
    ClassDB::bind_method(D_METHOD("implicit_network_model","revision","generation"),&DomainSnapshotProbe::implicit_network_model);
    ClassDB::bind_method(D_METHOD("network_edit_copy","revision","generation"),&DomainSnapshotProbe::network_edit_copy);
    ClassDB::bind_method(D_METHOD("network_cut_receipts","revision","generation"),&DomainSnapshotProbe::network_cut_receipts);
    ClassDB::bind_method(D_METHOD("network_sync_water","revision","generation"),&DomainSnapshotProbe::network_sync_water);
    ClassDB::bind_method(D_METHOD("network_partition_models","revision","generation"),&DomainSnapshotProbe::network_partition_models);
    ClassDB::bind_method(D_METHOD("network_cap_family_patch","children","stocks","bytes","origin","size","revision","generation","dirty_lo","dirty_hi","slab_bytes","slab_origin","slab_size"),&DomainSnapshotProbe::network_cap_family_patch);
    ClassDB::bind_method(D_METHOD("network_rejoin_models","children","stocks","bytes","origin","size","revision","generation","dirty_lo","dirty_hi"),&DomainSnapshotProbe::network_rejoin_models);
    ClassDB::bind_method(D_METHOD("network_wet_saddle_patch","children","stocks","bytes","origin","size","revision","generation","dirty_lo","dirty_hi"),&DomainSnapshotProbe::network_wet_saddle_patch);
    ClassDB::bind_method(D_METHOD("network_storage_patch","bytes","origin","size","revision","generation","dirty_lo","dirty_hi","stock_ml"),&DomainSnapshotProbe::network_storage_patch);
    ClassDB::bind_method(D_METHOD("network_rebase_disjoint","lo","hi","revision","generation"),&DomainSnapshotProbe::network_rebase_disjoint);
    ClassDB::bind_method(D_METHOD("implicit_editable_model","revision","generation"),&DomainSnapshotProbe::implicit_editable_model);
    ClassDB::bind_method(D_METHOD("storage_profile","revision","generation"),&DomainSnapshotProbe::storage_profile);
    ClassDB::bind_method(D_METHOD("storage_patch","bytes","origin","size","revision","generation","dirty_lo","dirty_hi","stock_ml","resolve_partition","reconcile_cuts","reconcile_banks","reconcile_outlets"),&DomainSnapshotProbe::storage_patch,DEFVAL(int64_t(-1)),DEFVAL(false),DEFVAL(false),DEFVAL(false),DEFVAL(false));
    ClassDB::bind_method(D_METHOD("storage_patch_extended","bytes","origin","size","revision","generation","dirty_lo","dirty_hi","slab_bytes","slab_origin","slab_size","stock_ml","resolve_partition"),&DomainSnapshotProbe::storage_patch_extended,DEFVAL(int64_t(-1)),DEFVAL(false));
    ClassDB::bind_method(D_METHOD("storage_disjoint","dirty_lo","dirty_hi","revision","generation"),&DomainSnapshotProbe::storage_disjoint);
    ClassDB::bind_method(D_METHOD("storage_section","revision","generation","height"),&DomainSnapshotProbe::storage_section);
    ClassDB::bind_method(D_METHOD("water_profile","revision","generation"),&DomainSnapshotProbe::water_profile);
    ClassDB::bind_method(D_METHOD("water_section","revision","generation","height"),&DomainSnapshotProbe::water_section);
    ClassDB::bind_method(D_METHOD("water_contains","revision","generation","point"),&DomainSnapshotProbe::water_contains);
    ClassDB::bind_method(D_METHOD("water_covers","revision","generation","point"),&DomainSnapshotProbe::water_covers);
    ClassDB::bind_method(D_METHOD("water_retains_wet_connection","old","old_head","new_head"),&DomainSnapshotProbe::water_retains_wet_connection);
    ClassDB::bind_method(D_METHOD("water_overlaps","other"),&DomainSnapshotProbe::water_overlaps);
    ClassDB::bind_method(D_METHOD("begin_surface","bytes","origin","size","revision","generation","seed","ceiling"),&DomainSnapshotProbe::begin_surface);
    ClassDB::bind_method(D_METHOD("step_surface","revision","generation","budget","time_us"),&DomainSnapshotProbe::step_surface);
    ClassDB::bind_method(D_METHOD("surface_cells","revision","generation","profile"),&DomainSnapshotProbe::surface_cells);
    ClassDB::bind_method(D_METHOD("surface_contains","point","revision","generation"),&DomainSnapshotProbe::surface_contains);
    ClassDB::bind_method(D_METHOD("preview_discovery_cells","revision","generation","limit"),&DomainSnapshotProbe::preview_discovery_cells);
    ClassDB::bind_method(D_METHOD("spill_preview_mouths","revision","generation","cursor","budget"),&DomainSnapshotProbe::spill_preview_mouths);
    ClassDB::bind_method(D_METHOD("spill_preview_profile","revision","generation"),&DomainSnapshotProbe::spill_preview_profile);
    ClassDB::bind_method(D_METHOD("preview_section","bytes","origin","size","anchor","axis","revision","generation"),&DomainSnapshotProbe::preview_section);
    ClassDB::bind_method(D_METHOD("spill_component_may_overlap","lo","hi","revision","generation"), &DomainSnapshotProbe::spill_component_may_overlap);
    ClassDB::bind_method(D_METHOD("raise_spill_level","ceiling","revision","generation"), &DomainSnapshotProbe::raise_spill_level);
    ClassDB::bind_method(D_METHOD("begin_session","bytes","origin","size","revision","seed_ticks","envelope_hi","ceiling_ticks","prove_shell","adaptive","witness","clip_free_at_ceiling","compact_lab"), &DomainSnapshotProbe::begin_session, DEFVAL(false), DEFVAL(false), DEFVAL(false), DEFVAL(false), DEFVAL(false));
    ClassDB::bind_method(D_METHOD("step_adaptive","allowed_lo","allowed_hi","revision","available","budget","time_us"), &DomainSnapshotProbe::step_adaptive);
    ClassDB::bind_method(D_METHOD("spill_chain","target","revision","generation","available"), &DomainSnapshotProbe::spill_chain);
    ClassDB::bind_method(D_METHOD("spill_tile","index","revision","generation"), &DomainSnapshotProbe::spill_tile);
    ClassDB::bind_method(D_METHOD("step_spill_level","bytes","origin","size","revision","generation","available","budget"), &DomainSnapshotProbe::step_spill_level);
    ClassDB::bind_method(D_METHOD("begin_growth","bytes","origin","size","revision"), &DomainSnapshotProbe::begin_growth);
    ClassDB::bind_method(D_METHOD("step_growth","revision","available","budget","time_us"), &DomainSnapshotProbe::step_growth);
    ClassDB::bind_method(D_METHOD("step_session","revision","available","budget","time_us"), &DomainSnapshotProbe::step_session);
    ClassDB::bind_method(D_METHOD("drain_session","budget","time_us"), &DomainSnapshotProbe::drain_session);
    ClassDB::bind_method(D_METHOD("cancel_session"), &DomainSnapshotProbe::cancel_session);
    ClassDB::bind_method(D_METHOD("inspect","bytes","origin","size","available","revision","current","seed_ticks","envelope_lo","envelope_hi","ceiling_ticks","budget"), &DomainSnapshotProbe::inspect);
}
namespace {
using Implicit=sandbox::clean_hydraulics::ImplicitBasin;
const char* implicit_status(Implicit::State state){
    using S=Implicit::State;
    switch(state){
        case S::Pending:return "PENDING";
        case S::Ready:return "READY";
        case S::CaptureRequired:return "CAPTURE_REQUIRED";
        case S::Unknown:return "UNKNOWN";
        case S::Stale:return "STALE";
        case S::Invalid:return "INVALID";
        case S::SeedBlocked:return "SEED_BLOCKED";
        case S::ResourceLimit:return "RESOURCE_LIMIT";
        case S::Cancelled:return "CANCELLED";
    }
    return "INVALID";
}
sandbox::clean_hydraulics::Sdf16Capture implicit_capture(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision){
    return {{origin.x,origin.y,origin.z},{size.x,size.y,size.z},uint64_t(revision),true,std::span<const uint8_t>(bytes.ptr(),std::size_t(bytes.size()))};
}
Dictionary implicit_observation(int64_t revision,int64_t generation){
    Dictionary out;out["status"]="STALE";out["authorized"]=false;out["certified"]=false;
    out["revision"]=revision;out["generation"]=generation;return out;
}
}
Dictionary DomainSnapshotProbe::begin_implicit(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3 seed,int64_t ceiling){
    auto out=implicit_observation(revision,generation);out["status"]="INVALID";
    if(water_model_||session_||surface_||implicit_||revision<0||generation<=0)return out;
    try{
        implicit_=std::make_unique<Implicit>(implicit_capture(bytes,origin,size,revision),uint64_t(generation),Implicit::Point{double(seed.x),double(seed.y),double(seed.z)},ceiling);
        implicit_revision_=revision;implicit_generation_=generation;implicit_partitioned_=false;
        out["status"]=implicit_status(implicit_->state());
    }catch(const std::exception&){implicit_.reset();out["status"]="RESOURCE_LIMIT";}
    return out;
}
Dictionary DomainSnapshotProbe::begin_implicit_cut(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3 seed,int64_t ceiling,Vector2i bank_z,int64_t minimum){
    auto out=implicit_observation(revision,generation);out["status"]="INVALID";
    if(water_model_||session_||surface_||implicit_||revision<0||generation<=0||size.x<2||
       int64_t(origin.x)+size.x-1>INT32_MAX)return out;
    try{
        const Implicit::OutletCuts cuts{origin.x,int(int64_t(origin.x)+size.x-1),bank_z.x,bank_z.y,minimum};
        implicit_=std::make_unique<Implicit>(implicit_capture(bytes,origin,size,revision),uint64_t(generation),Implicit::Point{double(seed.x),double(seed.y),double(seed.z)},ceiling,Implicit::Limits{},cuts);
        implicit_revision_=revision;implicit_generation_=generation;implicit_partitioned_=true;
        out["status"]=implicit_status(implicit_->state());
    }catch(const std::exception&){implicit_.reset();out["status"]="RESOURCE_LIMIT";}
    return out;
}
static Dictionary implicit_failure_receipt(const Implicit& basin){
    const auto& f=basin.failure();
    Dictionary out;
    out["reason"]=String(f.reason);out["cut"]=f.cut;
    out["root"]=Vector3i(f.root[0],f.root[1],f.root[2]);
    out["point"]=Vector3(real_t(f.point[0]),real_t(f.point[1]),real_t(f.point[2]));
    out["part"]=f.part;out["left_m"]=f.left;out["right_m"]=f.right;out["bottom_m"]=f.bottom;
    Array face;for(const auto& v:f.face)face.push_back(Vector3i(v[0],v[1],v[2]));out["face"]=face;
    out["u_m"]=f.u;out["activation_m"]=f.activation;
    out["ceiling_ticks"]=basin.ceiling_ticks();out["ceiling_m"]=basin.ceiling_m();
    return out;
}
Dictionary DomainSnapshotProbe::begin_implicit_sections(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3 seed,int64_t ceiling,const PackedFloat64Array& sections,double terminal_m){
    auto out=implicit_observation(revision,generation);out["status"]="INVALID";
    if(water_model_||session_||surface_||implicit_||revision<0||generation<=0||sections.is_empty()||sections.size()%7||sections.size()>112)return out;
    try{
        std::vector<Implicit::SectionCut> cuts;
        for(int64_t i=0;i<sections.size();i+=7)cuts.push_back({sections[i],sections[i+1],sections[i+2],sections[i+3],sections[i+4],sections[i+5],sections[i+6]});
        implicit_=std::make_unique<Implicit>(implicit_capture(bytes,origin,size,revision),uint64_t(generation),Implicit::Point{double(seed.x),double(seed.y),double(seed.z)},ceiling,Implicit::Limits{},std::nullopt,std::move(cuts),terminal_m);
        implicit_revision_=revision;implicit_generation_=generation;implicit_partitioned_=true;
        out["status"]=implicit_status(implicit_->state());
        if(implicit_->state()==Implicit::State::Invalid)out["failure"]=implicit_failure_receipt(*implicit_);
    }catch(const std::exception&){implicit_.reset();out["status"]="RESOURCE_LIMIT";}
    return out;
}
Dictionary DomainSnapshotProbe::step_implicit(int64_t revision,int64_t generation,int64_t budget,int64_t time_us){
    auto out=implicit_observation(revision,generation);
    if(!implicit_||revision!=implicit_revision_||generation!=implicit_generation_)return out;
    if(budget<1||budget>4096||time_us<1||time_us>2000){out["status"]="INVALID";return out;}
    try{
        out["operations"]=int64_t(implicit_->advance(uint64_t(revision),uint64_t(generation),true,std::size_t(budget),int(time_us)));
        out["status"]=implicit_status(implicit_->state());
        if(implicit_->state()==Implicit::State::Invalid)out["failure"]=implicit_failure_receipt(*implicit_);
        const auto& m=implicit_->metrics();
        out["admitted"]=int64_t(m.settled_parts);out["roots"]=int64_t(m.root_reads);out["full_roots"]=int64_t(m.free_roots);
        out["mixed_roots"]=int64_t(m.mixed_roots);out["non_affine_roots"]=int64_t(m.non_affine_roots);
        out["generated_parts"]=int64_t(m.generated_parts);out["queue_pops"]=int64_t(m.queue_pops);
        out["queue_peak"]=int64_t(m.queue_peak);out["expansions"]=int64_t(m.expansions);
        out["level_m"]=std::isfinite(implicit_->settled_level())?implicit_->settled_level():0.0;
        out["ceiling_ticks"]=implicit_->ceiling_ticks();out["ceiling_m"]=implicit_->ceiling_m();
        out["cut_left"]=int64_t(m.cut_left);out["cut_right"]=int64_t(m.cut_right);
        PackedFloat64Array areas;for(const auto area:implicit_->section_cut_areas())areas.push_back(area);out["section_cut_areas"]=areas;
        if(implicit_->state()==Implicit::State::Ready&&!implicit_->section_cut_faces().empty()){
            Array faces;
            for(const auto& records:implicit_->section_cut_faces()){
                PackedFloat64Array packed;
                if(packed.resize(int64_t(records.size()))!=0){out["status"]="RESOURCE_LIMIT";return out;}
                auto* ptr=packed.ptrw();
                for(std::size_t i=0;i<records.size();++i)ptr[i]=records[i];
                faces.push_back(packed);
            }
            out["section_cut_faces"]=faces;
        }
        const auto edge=implicit_->boundary();
        if(edge){
            out["target"]=Vector3i(edge->target[0],edge->target[1],edge->target[2]);
            out["boundary_activation_m"]=edge->activation;
            Array face;
            for(const auto& v:edge->face)face.push_back(Vector3i(v[0],v[1],v[2]));
            out["boundary_face"]=face;
        }
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";}
    return out;
}
bool DomainSnapshotProbe::extend_implicit(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation){
    if(!implicit_||revision!=implicit_revision_||generation!=implicit_generation_)return false;
    try{return implicit_->extend(implicit_capture(bytes,origin,size,revision),uint64_t(generation));}
    catch(const std::exception&){return false;}
}
Dictionary DomainSnapshotProbe::implicit_geometry_page(int64_t revision,int64_t generation,int64_t cursor,int64_t budget)const{
    auto out=implicit_observation(revision,generation);
    if(!implicit_||revision!=implicit_revision_||generation!=implicit_generation_)return out;
    if(cursor<0||budget<1||budget>512){out["status"]="INVALID";return out;}
    try{
        const auto p=sandbox::clean_hydraulics::implicit_view::page(*implicit_,std::size_t(cursor),std::size_t(budget));
        if(!p){out["status"]="INVALID";return out;}
        PackedVector3Array shell,top;
        if(shell.resize(int64_t(p->shell.size()))!=0||top.resize(int64_t(p->top.size()))!=0){out["status"]="RESOURCE_LIMIT";return out;}
        auto* shell_ptr=shell.ptrw();auto* top_ptr=top.ptrw();
        for(std::size_t i=0;i<p->shell.size();++i){const auto& v=p->shell[i];shell_ptr[i]=Vector3(real_t(v[0]),real_t(v[1]),real_t(v[2]));}
        for(std::size_t i=0;i<p->top.size();++i){const auto& v=p->top[i];top_ptr[i]=Vector3(real_t(v[0]),real_t(v[1]),real_t(v[2]));}
        out["status"]="OBSERVED_GEOMETRY";out["cursor"]=int64_t(p->cursor);out["total"]=int64_t(p->total);
        out["shell"]=shell;out["top"]=top;out["ceiling_ticks"]=implicit_->ceiling_ticks();out["ceiling_m"]=implicit_->ceiling_m();
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";}
    return out;
}
Dictionary DomainSnapshotProbe::implicit_profile(int64_t revision,int64_t generation)const{
    auto out=implicit_observation(revision,generation);
    if(!implicit_||revision!=implicit_revision_||generation!=implicit_generation_)return out;
    try{
        const char* failure=nullptr;
        const auto p=implicit_->profile(&failure);
        if(!p){out["status"]="INCONCLUSIVE";out["profile_reason"]=failure;return out;}
        PackedInt64Array curve;for(const auto v:p->ml)curve.push_back(v);
        out["floor_ticks"]=p->floor_ticks;out["ceiling_ticks"]=p->ceiling_ticks;out["ceiling_m"]=p->ceiling();
        out["capacity_ml"]=p->ml.back();out["capacity_samples_ml"]=curve;
        out["parts"]=int64_t(implicit_->settled().size());out["implicit_sdf"]=true;
        out["status"]="OBSERVED_PROFILE";out["containment_certified"]=false;out["partitioned_control"]=implicit_partitioned_;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";out["profile_reason"]="PROFILE_ALLOCATION_OR_EXPORT_FAILED";}
    return out;
}
Ref<DomainSnapshotProbe> DomainSnapshotProbe::implicit_water_model(int64_t revision,int64_t generation)const{
    if(!implicit_||revision!=implicit_revision_||generation!=implicit_generation_)return {};
    try{
        auto p=implicit_->profile();if(!p)return {};
        Ref<DomainSnapshotProbe> model;model.instantiate();
        model->water_model_=std::make_unique<sandbox::clean_hydraulics::implicit_view::WaterModel>(*implicit_,std::move(*p));
        model->implicit_revision_=revision;model->implicit_generation_=generation;model->implicit_partitioned_=implicit_partitioned_;
        const auto field=implicit_->retained_capture();
        model->water_origin_=Vector3i(field.origin[0],field.origin[1],field.origin[2]);
        model->water_size_=Vector3i(field.size[0],field.size[1],field.size[2]);
        return model;
    }catch(const std::exception&){return {};}
}
Ref<DomainSnapshotProbe> DomainSnapshotProbe::implicit_editable_model(int64_t revision,int64_t generation)const{
    if(implicit_partitioned_)return {};
    auto model=implicit_water_model(revision,generation);
    if(model.is_null())return {};
    try{
        model->editable_storage_=std::make_unique<sandbox::clean_hydraulics::ImplicitStorageRevision>(*implicit_);
        return model;
    }catch(const std::exception&){return {};}
}
// The automatic network alone opts into retained cut-control editing.
// A legacy control remains readable, but cannot accept patches.
Ref<DomainSnapshotProbe> DomainSnapshotProbe::implicit_network_model(int64_t revision,int64_t generation)const{
    auto model=implicit_water_model(revision,generation);
    if(model.is_null())return {};
    try{model->editable_storage_=std::make_unique<sandbox::clean_hydraulics::ImplicitStorageRevision>(*implicit_,true);}
    catch(const std::exception&){}
    return model;
}
Ref<DomainSnapshotProbe> DomainSnapshotProbe::network_edit_copy(int64_t revision,int64_t generation)const{
    if(!editable_storage_||!water_model_||revision!=implicit_revision_||generation!=implicit_generation_||
       editable_storage_->revision()!=uint64_t(revision))return {};
    try{
        Ref<DomainSnapshotProbe> out;out.instantiate();
        out->editable_storage_=std::make_unique<sandbox::clean_hydraulics::ImplicitStorageRevision>(*editable_storage_);
        out->implicit_revision_=revision;out->implicit_generation_=generation;out->implicit_partitioned_=implicit_partitioned_;
        out->water_origin_=water_origin_;out->water_size_=water_size_;return out;
    }catch(const std::exception&){return {};}
}
bool DomainSnapshotProbe::network_sync_water(int64_t revision,int64_t generation){
    if(!editable_storage_||editable_storage_->partition()||!editable_storage_->network_children().empty()||generation!=implicit_generation_||
       revision!=implicit_revision_+1||editable_storage_->revision()!=uint64_t(revision))return false;
    try{
        auto model=std::make_unique<sandbox::clean_hydraulics::implicit_view::WaterModel>(*editable_storage_,editable_storage_->profile(),0);
        const auto& o=editable_storage_->origin();const auto& s=editable_storage_->size();
        water_model_=std::move(model);water_origin_=Vector3i(o[0],o[1],o[2]);water_size_=Vector3i(s[0],s[1],s[2]);
        implicit_revision_=revision;return true;
    }catch(const std::exception&){return false;}
}
static Array wet_links_receipt(const std::vector<sandbox::clean_hydraulics::ImplicitStorageRevision::WetLink>& links){
    Array out;
    for(const auto& link:links){
        Dictionary d;d["a"]=int64_t(link.a);d["b"]=int64_t(link.b);d["cut_a"]=int64_t(link.ca);d["cut_b"]=int64_t(link.cb);
        d["sill_m"]=link.sill;d["closed"]=link.closed;out.append(d);
    }
    return out;
}
Dictionary DomainSnapshotProbe::network_partition_models(int64_t revision,int64_t generation)const{
    auto out=implicit_observation(revision,generation);
    if(!editable_storage_||revision!=implicit_revision_+1||generation!=implicit_generation_||
       editable_storage_->revision()!=uint64_t(revision)||editable_storage_->generation()!=uint64_t(generation))return out;
    const auto& children=editable_storage_->network_children();
    const auto& stocks=editable_storage_->network_child_stocks();
    if(children.size()<2||children.size()!=stocks.size())return out;
    try{
        Array models;PackedInt64Array amounts;
        for(std::size_t i=0;i<children.size();++i){
            const auto& child=children[i];
            Ref<DomainSnapshotProbe> model;model.instantiate();
            model->editable_storage_=std::make_unique<sandbox::clean_hydraulics::ImplicitStorageRevision>(child);
            model->water_model_=std::make_unique<sandbox::clean_hydraulics::implicit_view::WaterModel>(child,child.profile(),0);
            model->implicit_revision_=revision;model->implicit_generation_=generation;model->implicit_partitioned_=!child.cuts().empty();
            const auto& o=child.origin();const auto& s=child.size();
            model->water_origin_=Vector3i(o[0],o[1],o[2]);model->water_size_=Vector3i(s[0],s[1],s[2]);
            models.append(model);amounts.push_back(stocks[i]);
        }
        if(const auto& sill=editable_storage_->network_wet_sill();sill){
            out["status"]="OBSERVED_WET_CHILDREN";out["sill_m"]=*sill;out["wet_links"]=wet_links_receipt(editable_storage_->network_wet_links());
        }else out["status"]="OBSERVED_CAP_CHILDREN";
        out["models"]=models;out["stock_ml"]=amounts;
        return out;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";return out;}
}
bool DomainSnapshotProbe::network_rebase_disjoint(Vector3i lo,Vector3i hi,int64_t revision,int64_t generation){
    if(!water_model_||revision!=implicit_revision_+1||generation!=implicit_generation_||water_size_.x<2)return false;
    bool apart=false;
    for(int a=0;a<3;++a){
        if(lo[a]>hi[a])return false;
        apart=apart||hi[a]<water_origin_[a]||int64_t(lo[a])>=int64_t(water_origin_[a])+water_size_[a];
    }
    if(!apart)return false;
    if(editable_storage_){
        const auto r=editable_storage_->disjoint({lo.x,lo.y,lo.z},{hi.x,hi.y,hi.z},uint64_t(revision),uint64_t(generation));
        if(std::string_view(r.status)!="PATCHED")return false;
    }
    implicit_revision_=revision;return true;
}
Dictionary DomainSnapshotProbe::network_cut_receipts(int64_t revision,int64_t generation)const{
    auto out=implicit_observation(revision,generation);
    if(!editable_storage_||!editable_storage_->network_children().empty()||revision<0||generation<=0||editable_storage_->revision()!=uint64_t(revision)||editable_storage_->generation()!=uint64_t(generation))return out;
    try{
        const auto cuts=editable_storage_->cut_receipts();
        Array sections;
        const auto& definitions=editable_storage_->cuts();
        for(const auto i:editable_storage_->owned_cuts()){
            const auto& c=definitions[i];
            Dictionary receipt;receipt["anchor_xz"]=Vector2(real_t(c.x),real_t(c.z));receipt["forward"]=Vector2(real_t(c.nx),real_t(c.nz));
            receipt["cut_id"]=int64_t(i);receipt["left_m"]=c.left;receipt["right_m"]=c.right;receipt["bottom_m"]=c.bottom;receipt["local_face"]=c.local_face;
            PackedFloat64Array faces;for(const auto v:cuts.faces[i])faces.push_back(v);
            receipt["area_m2"]=cuts.areas[i];receipt["faces"]=faces;sections.push_back(receipt);
        }
        out["status"]="OBSERVED_NATIVE_CUTS";out["sections"]=sections;
        return out;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";return out;}
}
Dictionary DomainSnapshotProbe::storage_profile(int64_t revision,int64_t generation)const{
    auto out=implicit_observation(revision,generation);
    if(!editable_storage_||!editable_storage_->network_children().empty()||revision<0||generation<=0||editable_storage_->revision()!=uint64_t(revision)||editable_storage_->generation()!=uint64_t(generation))return out;
    const auto& p=editable_storage_->profile();
    PackedInt64Array curve;for(auto v:p.ml)curve.push_back(v);
    const auto& o=editable_storage_->origin();const auto& s=editable_storage_->size();
    out["status"]="OBSERVED_STORAGE";out["partitioned_control"]=implicit_partitioned_;out["floor_ticks"]=p.floor_ticks;out["ceiling_ticks"]=p.ceiling_ticks;out["ceiling_m"]=p.ceiling();
    out["capacity_ml"]=p.ml.back();out["capacity_samples_ml"]=curve;out["parts"]=int64_t(editable_storage_->parts());
    out["origin"]=Vector3i(o[0],o[1],o[2]);out["size"]=Vector3i(s[0],s[1],s[2]);
    const auto& partition=editable_storage_->partition();
    out["partitioned_water"]=bool(partition);
    if(partition){
        PackedFloat64Array levels;PackedInt64Array stocks;
        for(const auto& pool:partition->pools){levels.push_back(pool.level);stocks.push_back(pool.stock_ml);}
        out["pool_levels_m"]=levels;out["pool_stock_ml"]=stocks;out["partition_stock_ml"]=partition->stock_ml;
        out["primary_level_m"]=partition->primary_level;
    }
    const auto& a=editable_storage_->anchor();out["hydraulic_anchor"]=Vector3(real_t(a[0]),real_t(a[1]),real_t(a[2]));return out;
}
namespace {
Dictionary storage_receipt(Dictionary out,const sandbox::clean_hydraulics::ImplicitStorageRevision::Receipt& r){
    out["status"]=r.status;out["reason"]=r.reason;out["roots"]=int64_t(r.roots);out["terminals"]=int64_t(r.terminals);
    out["removed"]=int64_t(r.removed);out["inserted"]=int64_t(r.inserted);out["reused"]=int64_t(r.reused);
    out["old_ml"]=r.old_ml;out["new_ml"]=r.new_ml;
    out["changed_samples"]=int64_t(r.changed_samples);out["retained_boundary_samples"]=int64_t(r.retained_boundary_samples);
    out["cut_roots_rebuilt"]=int64_t(r.cut_roots_rebuilt);out["cut_roots_reused"]=int64_t(r.cut_roots_reused);out["banks_widened"]=int64_t(r.banks_widened);out["new_outlets"]=int64_t(r.new_outlets);
    out["exterior_checked"]=int64_t(r.exterior_checked);out["exterior_relabelled"]=int64_t(r.exterior_relabelled);
    out["newly_connected"]=int64_t(r.newly_connected);out["frontier_known"]=r.frontier_known;
    out["frontier"]=Vector3i(r.frontier[0],r.frontier[1],r.frontier[2]);
    out["sample_known"]=r.sample_known;out["sample"]=Vector3i(r.sample[0],r.sample[1],r.sample[2]);out["axis"]=r.axis;
    out["raw_before"]=r.raw_before;out["raw_after"]=r.raw_after;
    out["capture_origin"]=Vector3i(r.capture_origin[0],r.capture_origin[1],r.capture_origin[2]);
    out["capture_size"]=Vector3i(r.capture_size[0],r.capture_size[1],r.capture_size[2]);
    out["slab_origin"]=Vector3i(r.slab_origin[0],r.slab_origin[1],r.slab_origin[2]);
    out["slab_size"]=Vector3i(r.slab_size[0],r.slab_size[1],r.slab_size[2]);
    out["lower_added_m"]=r.lower_added_m;out["added_samples"]=int64_t(r.added_samples);
    out["anchor_changed"]=r.anchor_changed;
    out["anchor_before"]=Vector3(real_t(r.anchor_before[0]),real_t(r.anchor_before[1]),real_t(r.anchor_before[2]));
    out["anchor_after"]=Vector3(real_t(r.anchor_after[0]),real_t(r.anchor_after[1]),real_t(r.anchor_after[2]));
    out["old_floor_ticks"]=r.old_floor_ticks;out["new_floor_ticks"]=r.new_floor_ticks;
    out["old_head"]=r.old_head;out["new_head"]=r.new_head;out["split_sill"]=r.split_sill;out["pool_count"]=int64_t(r.pool_count);out["partition_visits"]=int64_t(r.partition_visits);return out;
}
}
Dictionary DomainSnapshotProbe::network_cap_family_patch(const Array& children,const PackedInt64Array& stocks,const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi,const PackedByteArray& slab_bytes,Vector3i slab_origin,Vector3i slab_size)const{
    auto out=implicit_observation(revision,generation);
    out["status"]="INCONCLUSIVE";out["reason"]="CAP_FAMILY_MODELS_UNAVAILABLE";
    if(!editable_storage_||!water_model_||revision!=implicit_revision_+1||generation!=implicit_generation_||
       children.size()<2||children.size()>8||children.size()!=stocks.size())return out;
    try{
        using R=sandbox::clean_hydraulics::ImplicitStorageRevision;
        std::vector<const R*> native;std::vector<std::int64_t> amounts;
        for(int64_t i=0;i<children.size();++i){
            Ref<DomainSnapshotProbe> child(children[i]);
            if(child.is_null()||(i==0&&child.ptr()!=this)||!child->editable_storage_||!child->water_model_||
               child->implicit_revision_!=revision-1||child->implicit_generation_!=generation)return out;
            native.push_back(child->editable_storage_.get());amounts.push_back(stocks[i]);
        }
        const auto slab=implicit_capture(slab_bytes,slab_origin,slab_size,revision);
        R::Receipt r;
        auto next=editable_storage_->reconcile_cap_family(native,amounts,implicit_capture(bytes,origin,size,revision),
            uint64_t(generation),{dirty_lo.x,dirty_lo.y,dirty_lo.z},{dirty_hi.x,dirty_hi.y,dirty_hi.z},r,slab_bytes.is_empty()?nullptr:&slab);
        out=storage_receipt(out,r);
        if(next.models.empty())return out;
        Array models,parents;PackedInt64Array amounts_out;
        for(std::size_t k=0;k<next.models.size();++k){
            auto& child=next.models[k];
            Ref<DomainSnapshotProbe> model;model.instantiate();
            model->water_model_=std::make_unique<sandbox::clean_hydraulics::implicit_view::WaterModel>(child,child.profile(),0);
            model->implicit_revision_=revision;model->implicit_generation_=generation;model->implicit_partitioned_=!child.cuts().empty();
            const auto& o=child.origin();const auto& sz=child.size();
            model->water_origin_=Vector3i(o[0],o[1],o[2]);model->water_size_=Vector3i(sz[0],sz[1],sz[2]);
            model->editable_storage_=std::make_unique<R>(std::move(child));models.append(model);
            PackedInt32Array indices;for(const auto i:next.parents[k])indices.append(int32_t(i));
            parents.append(indices);amounts_out.append(next.stocks[k]);
        }
        out["models"]=models;out["parents"]=parents;out["stock_ml"]=amounts_out;return out;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";out["reason"]="CAP_FAMILY_RESOURCE_LIMIT";return out;}
}
Dictionary DomainSnapshotProbe::network_rejoin_models(const Array& children,const PackedInt64Array& stocks,const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi)const{
    auto out=implicit_observation(revision,generation);
    out["status"]="INCONCLUSIVE";out["reason"]="REJOIN_MODELS_UNAVAILABLE";
    if(!editable_storage_||!water_model_||revision!=implicit_revision_+1||generation!=implicit_generation_||
       children.size()<2||children.size()>8||children.size()!=stocks.size())return out;
    try{
        using R=sandbox::clean_hydraulics::ImplicitStorageRevision;
        std::vector<const R*> native;std::vector<std::int64_t> amounts;
        for(int64_t i=0;i<children.size();++i){
            Ref<DomainSnapshotProbe> child(children[i]);
            if(child.is_null()||!child->editable_storage_||!child->water_model_||child->implicit_revision_!=revision-1||child->implicit_generation_!=generation)return out;
            native.push_back(child->editable_storage_.get());amounts.push_back(stocks[i]);
        }
        R::Receipt r;
        auto joined=editable_storage_->rejoin(native,amounts,implicit_capture(bytes,origin,size,revision),uint64_t(generation),
            {dirty_lo.x,dirty_lo.y,dirty_lo.z},{dirty_hi.x,dirty_hi.y,dirty_hi.z},r);
        out=storage_receipt(out,r);
        if(!joined)return out;
        Ref<DomainSnapshotProbe> model;model.instantiate();
        model->water_model_=std::make_unique<sandbox::clean_hydraulics::implicit_view::WaterModel>(*joined,joined->profile(),0);
        model->implicit_revision_=revision;model->implicit_generation_=generation;model->implicit_partitioned_=!joined->cuts().empty();
        const auto& o=joined->origin();const auto& sz=joined->size();
        model->water_origin_=Vector3i(o[0],o[1],o[2]);model->water_size_=Vector3i(sz[0],sz[1],sz[2]);
        model->editable_storage_=std::move(joined);
        out["model"]=model;out["stock_total_ml"]=std::accumulate(amounts.begin(),amounts.end(),std::int64_t{0});
        return out;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";out["reason"]="REJOIN_RESOURCE_LIMIT";return out;}
}
Dictionary DomainSnapshotProbe::network_wet_saddle_patch(const Array& children,const PackedInt64Array& stocks,const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi)const{
    auto out=implicit_observation(revision,generation);
    out["status"]="INCONCLUSIVE";out["reason"]="WET_PAIR_MODELS_UNAVAILABLE";
    if(!editable_storage_||!water_model_||revision!=implicit_revision_+1||generation!=implicit_generation_||
       children.size()<2||children.size()>8||stocks.size()!=children.size())return out;
    try{
        using R=sandbox::clean_hydraulics::ImplicitStorageRevision;
        std::vector<const R*> siblings;std::vector<std::int64_t> amounts;
        for(int64_t i=0;i<children.size();++i){
            Ref<DomainSnapshotProbe> child(children[i]);
            if(child.is_null()||(i==0&&child.ptr()!=this)||!child->editable_storage_||!child->water_model_||
               child->implicit_revision_!=revision-1||child->implicit_generation_!=generation)return out;
            siblings.push_back(child->editable_storage_.get());amounts.push_back(stocks[i]);
        }
        R::Receipt r;std::vector<R::WetLink> links;
        auto next=editable_storage_->patch_wet_family(siblings,amounts,implicit_capture(bytes,origin,size,revision),
            uint64_t(generation),{dirty_lo.x,dirty_lo.y,dirty_lo.z},{dirty_hi.x,dirty_hi.y,dirty_hi.z},r,links);
        if(next.size()==2&&links.size()==1){
            r.status="WET_PAIR_PATCHED";r.reason=links[0].closed?"WET_SADDLE_CLOSED":"WET_SADDLE_OPEN";r.split_sill=links[0].sill;
        }
        out=storage_receipt(out,r);
        if(next.size()!=siblings.size())return out;
        out["wet_links"]=wet_links_receipt(links);
        Array models;
        for(auto& child:next){
            Ref<DomainSnapshotProbe> model;model.instantiate();
            model->water_model_=std::make_unique<sandbox::clean_hydraulics::implicit_view::WaterModel>(child,child.profile(),0);
            model->implicit_revision_=revision;model->implicit_generation_=generation;model->implicit_partitioned_=true;
            const auto& o=child.origin();const auto& sz=child.size();
            model->water_origin_=Vector3i(o[0],o[1],o[2]);model->water_size_=Vector3i(sz[0],sz[1],sz[2]);
            model->editable_storage_=std::make_unique<R>(std::move(child));models.append(model);
        }
        out["models"]=models;out["stock_ml"]=stocks;return out;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";out["reason"]="WET_PAIR_RESOURCE_LIMIT";return out;}
}
Dictionary DomainSnapshotProbe::storage_patch(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi,int64_t stock_ml,bool resolve_partition,bool reconcile_cuts,bool reconcile_banks,bool reconcile_outlets){
    auto out=implicit_observation(revision,generation);
    if(!editable_storage_||revision<0||generation<=0)return out;
    try{return storage_receipt(out,editable_storage_->patch(implicit_capture(bytes,origin,size,revision),uint64_t(generation),{dirty_lo.x,dirty_lo.y,dirty_lo.z},{dirty_hi.x,dirty_hi.y,dirty_hi.z},nullptr,stock_ml,resolve_partition,reconcile_cuts,reconcile_banks,reconcile_outlets));}
    catch(const std::exception&){out["status"]="RESOURCE_LIMIT";return out;}
}
Dictionary DomainSnapshotProbe::network_storage_patch(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi,int64_t stock_ml){
    auto out=implicit_observation(revision,generation);
    if(!editable_storage_||revision<0||generation<=0||stock_ml<0)return out;
    try{return storage_receipt(out,editable_storage_->patch(implicit_capture(bytes,origin,size,revision),uint64_t(generation),{dirty_lo.x,dirty_lo.y,dirty_lo.z},{dirty_hi.x,dirty_hi.y,dirty_hi.z},nullptr,stock_ml,true,true,true,true,true));}
    catch(const std::exception&){out["status"]="RESOURCE_LIMIT";return out;}
}
Dictionary DomainSnapshotProbe::storage_patch_extended(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i dirty_lo,Vector3i dirty_hi,const PackedByteArray& slab_bytes,Vector3i slab_origin,Vector3i slab_size,int64_t stock_ml,bool resolve_partition){
    auto out=implicit_observation(revision,generation);
    if(!editable_storage_||revision<0||generation<=0)return out;
    try{
        const auto slab=implicit_capture(slab_bytes,slab_origin,slab_size,revision);
        return storage_receipt(out,editable_storage_->patch(implicit_capture(bytes,origin,size,revision),uint64_t(generation),{dirty_lo.x,dirty_lo.y,dirty_lo.z},{dirty_hi.x,dirty_hi.y,dirty_hi.z},&slab,stock_ml,resolve_partition));
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";return out;}
}
Dictionary DomainSnapshotProbe::storage_disjoint(Vector3i dirty_lo,Vector3i dirty_hi,int64_t revision,int64_t generation){
    auto out=implicit_observation(revision,generation);
    if(!editable_storage_||revision<0||generation<=0)return out;
    try{return storage_receipt(out,editable_storage_->disjoint({dirty_lo.x,dirty_lo.y,dirty_lo.z},{dirty_hi.x,dirty_hi.y,dirty_hi.z},uint64_t(revision),uint64_t(generation)));}
    catch(const std::exception&){out["status"]="RESOURCE_LIMIT";return out;}
}
Dictionary DomainSnapshotProbe::storage_section(int64_t revision,int64_t generation,double height)const{
    auto out=implicit_observation(revision,generation);
    if(!editable_storage_||!editable_storage_->network_children().empty()||revision<0||generation<=0||editable_storage_->revision()!=uint64_t(revision)||editable_storage_->generation()!=uint64_t(generation))return out;
    try{
        const auto section=editable_storage_->section(height);if(!section)return out;
        PackedVector3Array points;if(points.resize(int64_t(section->size()))!=0){out["status"]="RESOURCE_LIMIT";return out;}
        auto* ptr=points.ptrw();for(std::size_t i=0;i<section->size();++i){const auto& v=(*section)[i];ptr[i]=Vector3(real_t(v[0]),real_t(v[1]),real_t(v[2]));}
        out["status"]="OBSERVED_STORAGE_SECTION";out["vertices"]=points;out["height_m"]=height;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";}return out;
}
Dictionary DomainSnapshotProbe::water_profile(int64_t revision,int64_t generation)const{
    auto out=implicit_observation(revision,generation);
    if(!water_model_||revision!=implicit_revision_||generation!=implicit_generation_)return out;
    const auto& p=water_model_->profile();
    PackedInt64Array curve;for(auto v:p.ml)curve.push_back(v);
    out["status"]="OBSERVED_PROFILE";out["implicit_sdf"]=true;out["floor_ticks"]=p.floor_ticks;
    out["ceiling_ticks"]=p.ceiling_ticks;out["ceiling_m"]=p.ceiling();out["capacity_ml"]=p.ml.back();out["capacity_samples_ml"]=curve;
    out["parts"]=int64_t(water_model_->parts());out["containment_certified"]=false;out["partitioned_control"]=implicit_partitioned_;
    return out;
}
Dictionary DomainSnapshotProbe::water_section(int64_t revision,int64_t generation,double height)const{
    auto out=implicit_observation(revision,generation);
    if(!water_model_||revision!=implicit_revision_||generation!=implicit_generation_)return out;
    try{
        const auto section=water_model_->water(height);
        if(!section){out["status"]="INVALID";return out;}
        PackedVector3Array points;
        if(points.resize(int64_t(section->size()))!=0){out["status"]="RESOURCE_LIMIT";return out;}
        auto* ptr=points.ptrw();
        for(std::size_t i=0;i<section->size();++i){const auto& v=(*section)[i];ptr[i]=Vector3(real_t(v[0]),real_t(v[1]),real_t(v[2]));}
        out["status"]="OBSERVED_WATER_SECTION";out["vertices"]=points;out["height_m"]=height;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";}
    return out;
}
bool DomainSnapshotProbe::water_contains(int64_t revision,int64_t generation,Vector3 point)const{
    return water_model_&&revision==implicit_revision_&&generation==implicit_generation_&&water_model_->contains({double(point.x),double(point.y),double(point.z)});
}
bool DomainSnapshotProbe::water_covers(int64_t revision,int64_t generation,Vector3 point)const{
    return water_model_&&revision==implicit_revision_&&generation==implicit_generation_&&water_model_->covers(double(point.x),double(point.z));
}
Ref<DomainSnapshotProbe> DomainSnapshotProbe::water_coalesce(const Ref<DomainSnapshotProbe>& a,const Ref<DomainSnapshotProbe>& b,int64_t upper)const{
    if(implicit_partitioned_||!water_model_||a.is_null()||b.is_null()||a->implicit_partitioned_||b->implicit_partitioned_||!a->water_model_||!b->water_model_||
       implicit_revision_!=a->implicit_revision_||implicit_revision_!=b->implicit_revision_||
       implicit_generation_!=a->implicit_generation_||implicit_generation_!=b->implicit_generation_)return {};
    try{
        auto joined=water_model_->coalesce(*a->water_model_,*b->water_model_,upper);
        if(!joined)return {};
        Ref<DomainSnapshotProbe> result;result.instantiate();
        result->water_model_=std::make_unique<sandbox::clean_hydraulics::implicit_view::WaterModel>(std::move(*joined));
        result->implicit_revision_=implicit_revision_;result->implicit_generation_=implicit_generation_;
        return result;
    }catch(const std::exception&){return {};}
}
bool DomainSnapshotProbe::water_retains_wet_connection(const Ref<DomainSnapshotProbe>& old,double old_head,double new_head)const{
    if(old.is_null()||!water_model_||!old->water_model_||!implicit_partitioned_||!old->implicit_partitioned_||implicit_generation_!=old->implicit_generation_||implicit_revision_<old->implicit_revision_)return false;
    try{return water_model_->retains_wet_connection(*old->water_model_,old_head,new_head);}
    catch(const std::exception&){return false;}
}
bool DomainSnapshotProbe::water_overlaps(const Ref<DomainSnapshotProbe>& other)const{
    // Unknown or different epoch is treated as overlap for stock admission.
    try{return !water_model_||other.is_null()||!other->water_model_||implicit_revision_!=other->implicit_revision_||
        implicit_generation_!=other->implicit_generation_||water_model_->overlaps(*other->water_model_);}
    catch(const std::exception&){return true;}
}
Dictionary DomainSnapshotProbe::begin_surface(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,Vector3i seed,int64_t ceiling){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INVALID";out["authorized"]=false;
    if(water_model_||session_||surface_||implicit_||revision<0||generation<=0||ceiling<INT32_MIN||ceiling>INT32_MAX)return out;
    try{
        surface_=std::make_unique<SurfaceBasin>(Sdf16Capture{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},uint64_t(revision),true,std::span<const uint8_t>(bytes.ptr(),std::size_t(bytes.size()))},std::array<int64_t,3>{seed.x,seed.y,seed.z},int(ceiling));
        surface_revision_=revision;surface_generation_=generation;out["status"]=surface_->status();
    }catch(const std::exception&){surface_.reset();}
    return out;
}
Dictionary DomainSnapshotProbe::step_surface(int64_t revision,int64_t generation,int64_t budget,int64_t time_us){
    Dictionary out;out["authorized"]=false;out["certified"]=false;out["status"]="STALE";
    if(!surface_||revision!=surface_revision_||generation!=surface_generation_)return out;
    if(budget<1||budget>4096||time_us<1||time_us>2000){out["status"]="INVALID";return out;}
    try{
        out["operations"]=int64_t(surface_->advance(std::size_t(budget),int(time_us)));
        out["status"]=surface_->status();out["revision"]=revision;out["generation"]=generation;
        out["admitted"]=int64_t(surface_->admitted());out["tested_columns"]=int64_t(surface_->tested());
        out["sdf_reads"]=int64_t(surface_->reads());out["vertices_tested"]=int64_t(surface_->vertices_tested());
        out["level_ticks"]=surface_->level();out["cell_m"]=0.125;
        out["edge_axis"]=surface_->edge_axis();out["edge_direction"]=surface_->edge_direction();
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";}
    return out;
}
Dictionary DomainSnapshotProbe::surface_cells(int64_t revision,int64_t generation,bool profile)const{
    Dictionary out;out["authorized"]=false;out["certified"]=false;out["status"]="STALE";
    if(!surface_||revision!=surface_revision_||generation!=surface_generation_)return out;
    try{
        std::vector<int32_t> rows;
        if(profile){
            const auto p=surface_->profile();
            if(!p){out["status"]="INCONCLUSIVE";return out;}
            rows=p->cells;
            PackedInt64Array curve;for(auto v:p->ml)curve.push_back(v);
            out["floor_ticks"]=p->floor_ticks;out["ceiling_ticks"]=p->ceiling_ticks;
            out["capacity_ml"]=p->maximum();out["capacity_samples_ml"]=curve;
            out["status"]="OBSERVED_PROFILE";out["fixed_lab"]=true;out["surface_columns"]=true;
            const auto perimeter=surface_->runs(true);
            PackedInt32Array render;
            if(render.resize(int64_t(perimeter.size()))!=0){out["status"]="RESOURCE_LIMIT";return out;}
            std::copy(perimeter.begin(),perimeter.end(),render.ptrw());
            out["render_boxes"]=render;out["render_stride"]=6;
        }else{
            rows=surface_->runs(true);out["status"]="OBSERVED_CELLS";
        }
        PackedInt32Array cells;if(cells.resize(int64_t(rows.size()))!=0){out["status"]="RESOURCE_LIMIT";return out;}
        std::copy(rows.begin(),rows.end(),cells.ptrw());
        out["cells"]=cells;out["cell_stride"]=6;out["total"]=int64_t(rows.size()/6);
        out["admitted_columns"]=int64_t(surface_->admitted());out["truncated"]=false;
        out["revision"]=revision;out["generation"]=generation;
    }catch(const std::exception&){out["status"]="RESOURCE_LIMIT";}
    return out;
}
bool DomainSnapshotProbe::surface_contains(Vector3i point,int64_t revision,int64_t generation)const{
    return surface_&&revision==surface_revision_&&generation==surface_generation_&&surface_->contains({point.x,point.y,point.z});
}
Dictionary DomainSnapshotProbe::inspect(const PackedByteArray& bytes, Vector3i origin, Vector3i size, bool available, int64_t revision, int64_t current, Vector3i seed_ticks, Vector3i envelope_lo, Vector3i envelope_hi, int64_t ceiling_ticks, int64_t budget) const {
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INVALID";out["authorized"]=false;
    if(revision<0||current<0||budget<1||budget>4096)return out;
    if(revision!=current){out["status"]="STALE";return out;}
    if(!available){out["status"]="UNKNOWN";return out;}
    try {
        const Sdf16Capture capture{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},static_cast<uint64_t>(revision),available,std::span<const uint8_t>(bytes.ptr(),static_cast<size_t>(bytes.size()))};
        const auto p=probe_snapshot(capture,{seed_ticks.x,seed_ticks.y,seed_ticks.z},{{envelope_lo.x,envelope_lo.y,envelope_lo.z},{envelope_hi.x,envelope_hi.y,envelope_hi.z}},static_cast<uint64_t>(current),ceiling_ticks,static_cast<size_t>(budget));
        switch(p.state){case DemandState::Pending:out["status"]="PENDING";break;case DemandState::LevelReached:out["status"]="LEVEL_REACHED";break;case DemandState::Unknown:out["status"]="UNKNOWN";break;case DemandState::Stale:out["status"]="STALE";break;case DemandState::ResourceLimit:out["status"]="RESOURCE_LIMIT";break;}
        out["leaves"]=static_cast<int64_t>(p.leaves);out["reads"]=static_cast<int64_t>(p.reads);out["capacity_ml"]=p.capacity_ml;out["boundary"]=p.boundary;out["boundary_at_level"]=p.boundary_at_level;out["solid_shell_proven"]=p.solid_shell_proven;out["mixed"]=p.mixed;
    }catch(const std::exception&){out["status"]="INVALID";}
    return out;
}
namespace {
void add_telemetry(Dictionary& out, const sandbox::clean_hydraulics::IncrementalProbe& p) {
    const auto& c=p.counters();
    out["peak_bytes"]=static_cast<int64_t>(p.allocation().peak);
    out["live_bytes"]=static_cast<int64_t>(p.allocation().live);
    out["face_tiles"]=static_cast<int64_t>(c.face_tiles);
    out["queue_pops"]=static_cast<int64_t>(c.queue_pops);
    out["queue_cache_hits"]=static_cast<int64_t>(c.queue_cache_hits);
    out["queue_batched_entries"]=static_cast<int64_t>(c.queue_batched_entries);
    out["queue_tree_checks"]=static_cast<int64_t>(c.queue_tree_checks);
    out["classifications"]=static_cast<int64_t>(c.classifications);
    out["root_requests"]=static_cast<int64_t>(c.root_requests);
    out["sdf_reads"]=static_cast<int64_t>(p.sdf_reads());
    out["capacity_ops"]=static_cast<int64_t>(p.capacity_ops());
    out["seen_count"]=static_cast<int64_t>(p.seen_count());
    out["seen_limit"]=static_cast<int64_t>(p.seen_limit());
    out["admitted_count"]=static_cast<int64_t>(p.admitted_count());
    out["pending_count"]=static_cast<int64_t>(p.pending_count());
    out["resolved_count"]=static_cast<int64_t>(p.resolved_count());
    out["outside_count"]=static_cast<int64_t>(p.outside_count());
    if(p.fixed_visual_level()){out["adaptive_leaf_frontier"]=true;out["compact_lab"]=p.compact_lab();out["activation_rewinds"]=int64_t(p.activation_rewinds());}
    if(p.resource_reason()[0])out["resource_reason"]=p.resource_reason();
}
}
void DomainSnapshotProbe::cancel_session(){implicit_.reset();surface_.reset();spill_level_.reset();draining_=bool(session_);}
Dictionary DomainSnapshotProbe::drain_session(int64_t budget,int64_t time_us){
    Dictionary out;out["authorized"]=false;out["status"]="INVALID";
    if(budget<1||budget>4096||time_us<1||time_us>2000)return out;
    const auto start=std::chrono::steady_clock::now();
    if(water_model_||implicit_||surface_||(session_ && !draining_))return out;
    if(session_ && session_.use_count()>1){out["status"]="DRAINING";out["session_live"]=true;return out;}
    if(session_){
        const bool done=session_->drain(static_cast<size_t>(budget),time_us);
        add_telemetry(out,*session_);
        if(done){session_.reset();draining_=false;}
    }
    out["session_live"]=bool(session_);
    out["status"]=session_?"DRAINING":"IDLE";
    out["cleanup_us"]=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
    return out;
}
Dictionary DomainSnapshotProbe::begin_session(const PackedByteArray& bytes, Vector3i origin, Vector3i size, int64_t revision, Vector3i seed_ticks, Vector3i envelope_hi, int64_t ceiling_ticks, bool prove_shell,bool adaptive,bool witness,bool clip_free_at_ceiling,bool compact_lab){
    using namespace sandbox::clean_hydraulics;
    Dictionary out; out["status"]="INVALID"; out["authorized"]=false;
    if(water_model_||session_||surface_||implicit_){out["status"]="BUSY";return out;}
    if(revision<0||(compact_lab&&!clip_free_at_ceiling)||(witness&&!adaptive)||(clip_free_at_ceiling&&(!adaptive||!witness||prove_shell)))return out;
    for(int i=0;i<3;++i){
        const int64_t lo=origin[i], hi=envelope_hi[i];
        if(lo< -134217728 || hi>134217726 || hi<lo || size[i]!=hi-lo+2 || seed_ticks[i]<lo*16 || seed_ticks[i]>=(hi+1)*16)return out;
    }
    if(!IncrementalProbe::snapshot_shape_allowed({size.x,size.y,size.z},clip_free_at_ceiling))return out;
    if(bytes.size()!=int64_t(size.x)*size.y*size.z*2)return out;
    try {
        const Sdf16Capture c{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},static_cast<uint64_t>(revision),true,std::span<const uint8_t>(bytes.ptr(),static_cast<size_t>(bytes.size()))};
        session_=std::make_shared<IncrementalProbe>(c,TickPoint{seed_ticks.x,seed_ticks.y,seed_ticks.z},Envelope{{origin.x,origin.y,origin.z},{envelope_hi.x,envelope_hi.y,envelope_hi.z}},ceiling_ticks,prove_shell,adaptive,adaptive,witness,clip_free_at_ceiling,compact_lab);
        adaptive_=adaptive;
        spill_seed_={seed_ticks.x,seed_ticks.y,seed_ticks.z};
        out["status"]="PENDING";
    }catch(const std::exception&){cancel_session();}
    return out;
}
Dictionary DomainSnapshotProbe::step_session(int64_t revision,bool available,int64_t budget,int64_t time_us){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INVALID";out["authorized"]=false;
    if(!session_||draining_||adaptive_||revision<0||budget<1||budget>4096||time_us<1||time_us>2000){cancel_session();return out;}
    try{
        const auto s=session_->advance(static_cast<uint64_t>(revision),available,static_cast<size_t>(budget),time_us);const auto& p=s.result;
        switch(p.state){case DemandState::Pending:out["status"]="PENDING";break;case DemandState::LevelReached:out["status"]="LEVEL_REACHED";break;case DemandState::Unknown:out["status"]="UNKNOWN";break;case DemandState::Stale:out["status"]="STALE";break;case DemandState::ResourceLimit:out["status"]="RESOURCE_LIMIT";break;}
        out["leaves"]=static_cast<int64_t>(p.leaves);out["reads"]=static_cast<int64_t>(p.reads);out["capacity_ml"]=p.capacity_ml;out["boundary"]=p.boundary;out["boundary_at_level"]=p.boundary_at_level;out["solid_shell_proven"]=p.solid_shell_proven;out["mixed"]=p.mixed;
        out["operations"]=static_cast<int64_t>(s.operations);out["discovery_us"]=s.discovery_us;out["capacity_us"]=s.capacity_us;
        out["seen_count"]=static_cast<int64_t>(session_->seen_count());out["seen_limit"]=static_cast<int64_t>(session_->seen_limit());
        add_telemetry(out,*session_);
        if(p.state!=DemandState::Pending)cancel_session();
    }catch(const std::exception&){cancel_session();out.clear();out["status"]="INVALID";out["authorized"]=false;}
    return out;
}

Dictionary DomainSnapshotProbe::step_adaptive(Vector3i lo,Vector3i hi,int64_t revision,bool available,int64_t budget,int64_t time_us){
 using namespace sandbox::clean_hydraulics;
 Dictionary out;out["authorized"]=false;out["status"]="INVALID";
 if(!session_||draining_||spill_level_||!adaptive_||revision<0||budget<2||budget>4096||time_us<1||time_us>2000)return out;
 for(int i=0;i<3;++i)if(lo[i]<-134217728||hi[i]>134217726||hi[i]<lo[i])return out;
 try{
  Envelope allowed{{lo.x,lo.y,lo.z},{hi.x,hi.y,hi.z}};
  if(!IncrementalProbe::envelope_shape_allowed(allowed,session_->fixed_visual_level()))return out;
  auto a=session_->advance_auto(allowed,revision,available,budget,time_us);
  using A=IncrementalProbe::AutoState;
  out["capacity_ml"]=a.work.result.capacity_ml;out["leaves"]=int64_t(a.work.result.leaves);out["operations"]=int64_t(a.work.operations);
  out["mixed"]=a.work.result.mixed;out["boundary_at_level"]=a.work.result.boundary_at_level;
  switch(a.state){
   case A::Pending:out["status"]="PENDING";break;
   case A::NoFrontier:out["status"]="NO_FRONTIER";break;
   case A::Limit:out["status"]="SEARCH_LIMIT";break;
   case A::CaptureRequired:{auto req=session_->capture_request(allowed,revision,available);if(req){out["status"]="CAPTURE_REQUIRED";out["origin"]=Vector3i(req->lo[0],req->lo[1],req->lo[2]);out["size"]=Vector3i(req->hi[0]-req->lo[0]+2,req->hi[1]-req->lo[1]+2,req->hi[2]-req->lo[2]+2);}break;}
   case A::Failed:out["status"]=a.work.result.state==DemandState::Stale?"STALE":a.work.result.state==DemandState::ResourceLimit?"RESOURCE_LIMIT":"UNKNOWN";break;
   case A::Rejected:break;
  }
  add_telemetry(out,*session_);
 }catch(const std::exception&){cancel_session();}
 return out;
}
bool DomainSnapshotProbe::begin_growth(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision){
 using namespace sandbox::clean_hydraulics;
 if(!session_||draining_||spill_level_||!adaptive_||revision<0)return false;
 try{return session_->begin_capture_growth(Sdf16Capture{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},static_cast<uint64_t>(revision),true,std::span<const uint8_t>(bytes.ptr(),static_cast<size_t>(bytes.size()))});}
 catch(const std::exception&){cancel_session();return false;}
}
Dictionary DomainSnapshotProbe::step_growth(int64_t revision,bool available,int64_t budget,int64_t time_us){
 Dictionary out;out["authorized"]=false;out["status"]="INVALID";
 if(!session_||draining_||spill_level_||!adaptive_||revision<0||budget<1||budget>4096||time_us<1||time_us>2000)return out;
 using G=sandbox::clean_hydraulics::IncrementalProbe::CaptureGrowth;
 try{switch(session_->advance_capture_growth(revision,available,budget,time_us)){
 case G::Pending:out["status"]="PENDING";break;
 case G::Ready:out["status"]="READY";break;
 case G::Stale:out["status"]="STALE";break;
 case G::Changed:out["status"]="UNKNOWN";break;
 case G::Rejected:break;
 }}catch(const std::exception&){cancel_session();}
 return out;
}
Dictionary DomainSnapshotProbe::step_spill_level(const PackedByteArray& bytes,Vector3i origin,Vector3i size,int64_t revision,int64_t generation,bool available,int64_t budget){
 using namespace sandbox::clean_hydraulics;
 Dictionary out;out["status"]="INVALID";out["authorized"]=false;
 if(!session_||draining_||!adaptive_||revision<0||generation<=0||budget<1||budget>4096)return out;
 if(!IncrementalProbe::snapshot_shape_allowed({size.x,size.y,size.z},session_->fixed_visual_level()))return out;
 if(bytes.size()!=int64_t(size.x)*size.y*size.z*2)return out;
 try{
  const Sdf16Capture capture{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},static_cast<uint64_t>(revision),available,std::span<const uint8_t>(bytes.ptr(),static_cast<size_t>(bytes.size()))};
  if(!available){cancel_session();out["status"]="UNKNOWN";return out;}
  if(!session_->observation_capture_matches(capture)){cancel_session();out["status"]="STALE";return out;}
  if(!spill_level_)spill_level_=std::make_shared<SpillLevel>(*session_,revision,generation,available);
  auto field=[&](Root root){return capture.read(root,revision);};
  switch(spill_level_->advance(field,revision,generation,available,budget)){
   case SpillLevelState::Pending:out["status"]="PENDING";break;
   case SpillLevelState::Ready:out["status"]="READY";out["ceiling"]=spill_level_->ceiling();out["mouths"]=int64_t(spill_level_->mouths()->size());break;
   case SpillLevelState::Stale:out["status"]="STALE";break;
   case SpillLevelState::Inconclusive:out["status"]="INCONCLUSIVE";out["resource_reason"]=spill_level_->failure_reason();break;
  }
 }catch(const std::exception&){cancel_session();}
 return out;
}
Dictionary DomainSnapshotProbe::preview_discovery_cells(int64_t revision,int64_t generation,int64_t limit)const{
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="UNAVAILABLE";out["authorized"]=false;out["certified"]=false;
    if(!session_||draining_||!adaptive_||revision<0||generation<=0||limit<1||limit>int64_t(session_->preview_cell_limit()))return out;
    const auto* d=session_->preview_discovery(uint64_t(revision),true);
    if(!d)return out;
    PackedInt32Array cells;
    const auto total=int64_t(d->admitted().size());
    // Allocate once and copy directly, not four GDExtension array calls
    // per live cell. Keep the complete original sorted representation.
    const auto count=std::min(total,limit);
    const int stride=session_->compact_lab()?5:4;
    if(cells.resize(count*stride)!=0)return out;
    auto* data=cells.ptrw();
    std::vector<int32_t> runs;
    int64_t i=0;
    for(const auto& item:d->admitted()){
        if(i>=count)break;
        const auto& k=item.second;
        const auto lo=global_lo(k);
        for(int axis=0;axis<3;++axis)data[i*stride+axis]=int32_t(lo[axis]);
        data[i*stride+3]=int32_t(edge(k));if(stride==5){data[i*stride+4]=int32_t(extent(k,1));append_visual_run(runs,k);}++i;
    }
    out["status"]="OBSERVED_CELLS";out["revision"]=revision;out["generation"]=generation;
    if(stride==5){
        PackedInt32Array render;
        if(render.resize(int64_t(runs.size()))!=0){out["status"]="UNAVAILABLE";return out;}
        std::copy(runs.begin(),runs.end(),render.ptrw());
        out["render_boxes"]=render;out["render_stride"]=6;
    }
    out["cells"]=cells;out["cell_stride"]=stride;out["total"]=total;out["truncated"]=total>limit;
    return out;
}
// Export the existing complete MouthScan and the lowest observed lateral
// FREE exterior tile. A bounded adjacency is not a physical spill proof.
Dictionary DomainSnapshotProbe::spill_preview_mouths(int64_t revision,int64_t generation,int64_t cursor,int64_t budget)const{
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="UNAVAILABLE";out["authorized"]=false;out["certified"]=false;
    if(!session_||draining_||!spill_level_||revision<0||generation<=0||cursor<0||budget<1||budget>256||
       !spill_level_->matches(uint64_t(revision),uint64_t(generation)))return out;
    const auto* mouths=spill_level_->mouths();
    const auto* boundary=spill_level_->boundary();
    if(!mouths||!boundary||!boundary->result())return out;
    const auto& tiles=*boundary->result();
    const auto group_count=int64_t(mouths->size());
    const auto end=group_count+int64_t(tiles.size());
    if(cursor>end)return out;
    const auto begin=cursor;
    PackedInt32Array groups;
    int64_t best=-1;
    // Bounded page: each group or boundary tile costs one operation.
    // Group anchors remain unchanged (existing identity contract).
    while(cursor<end&&cursor-begin<budget){
        if(cursor<group_count){
            const auto& m=(*mouths)[std::size_t(cursor)];
            for(const auto v:m.anchor)if(v<INT32_MIN||v>INT32_MAX)return out;
            if(m.sill_lower<INT32_MIN||m.sill_upper>INT32_MAX||m.area_tiles>262144)return out;
            for(const auto v:m.anchor)groups.push_back(int32_t(v));
            groups.push_back(m.axis);groups.push_back(m.direction);
            groups.push_back(int32_t(m.sill_lower));groups.push_back(int32_t(m.sill_upper));
            groups.push_back(int32_t(m.area_tiles));
        }else{
            const auto i=cursor-group_count;
            const auto& t=tiles[std::size_t(i)];
            if(t.kind==BoundaryKind::FreeExterior&&t.axis!=1&&t.inside[1]+1<=spill_level_->ceiling()&&
               (best<0||t.inside[1]<tiles[std::size_t(best)].inside[1]))best=i;
        }
        ++cursor;
    }
    Dictionary candidate;
    if(best>=0){
        candidate=spill_tile(best,revision,generation);
        if(String(candidate.get("status",""))!="CANDIDATE")return out;
        candidate["revision"]=revision;candidate["generation"]=generation;
        candidate["index"]=best;
        candidate["activation_ticks"]=tiles[std::size_t(best)].inside[1]+1;
    }
    out["status"]=cursor==end?"OBSERVED_MOUTHS":"PENDING";out["revision"]=revision;out["generation"]=generation;
    out["ceiling_ticks"]=spill_level_->ceiling();out["groups"]=groups;
    out["count"]=group_count;out["selected"]=candidate;out["cursor"]=cursor;out["operations"]=cursor-begin;
    out["minimum_proven"]=false;
    return out;
}
Dictionary DomainSnapshotProbe::spill_preview_profile(int64_t revision,int64_t generation)const{
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INCONCLUSIVE";out["authorized"]=false;out["certified"]=false;
    if(!session_||draining_||!spill_level_||revision<0||generation<=0||!spill_level_->matches(uint64_t(revision),uint64_t(generation)))return out;
    std::vector<CellKey> cells;int64_t ceiling=0;
    try{
        if(!session_->preview_profile_cells(cells,ceiling,uint64_t(revision),true,session_->preview_cell_limit()))return out;
        return hydraulic_preview_binding::profile(cells,ceiling,uint64_t(revision),generation,session_->fixed_visual_level(),session_->compact_lab());
    }catch(const std::exception&){return out;}
}
Dictionary DomainSnapshotProbe::preview_section(const PackedByteArray& bytes,Vector3i origin,Vector3i size,
        Vector3i anchor,int64_t axis,int64_t revision,int64_t generation)const{
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INCONCLUSIVE";out["authorized"]=false;out["certified"]=false;
    if(axis<0||axis>2||revision<0||generation<=0)return out;
    for(int i=0;i<3;++i)if(size[i]<2||size[i]>8)return out;
    if(bytes.size()!=int64_t(size.x)*size.y*size.z*2)return out;
    try{
        const Sdf16Capture c{{origin.x,origin.y,origin.z},{size.x,size.y,size.z},uint64_t(revision),true,
            std::span<const uint8_t>(bytes.ptr(),size_t(bytes.size()))};
        const auto section=scout_section([&](const Root& r){return c.read(r,uint64_t(revision));},
            TickPoint{anchor.x,anchor.y,anchor.z},int(axis),2,uint64_t(revision));
        if(section.state==ScoutSectionState::Certified&&section.tiles>0){
            out["status"]="LOCAL_AXIAL_SECTION";out["tiles"]=section.tiles;out["anchor"]=anchor;out["axis"]=axis;
            out["revision"]=revision;out["generation"]=generation;
        }else if(section.state==ScoutSectionState::PendingUnknown)out["status"]="UNKNOWN";
        return out;
    }catch(const std::exception&){return out;}
}
bool DomainSnapshotProbe::spill_component_may_overlap(Vector3i lo,Vector3i hi,int64_t revision,int64_t generation)const{
 if(!session_||draining_||!spill_level_||revision<0||generation<=0||!spill_level_->matches(uint64_t(revision),uint64_t(generation)))return true;
 for(int i=0;i<3;++i)if(hi[i]<lo[i])return true;
 return spill_level_->may_cross_admitted({double(lo.x),double(lo.y),double(lo.z)},
    {double(hi.x)+1,double(hi.y)+1,double(hi.z)+1});
}
bool DomainSnapshotProbe::raise_spill_level(int64_t ceiling,int64_t revision,int64_t generation){
 if(!session_||draining_||!adaptive_||!spill_level_||revision<0||generation<=0||
    spill_level_.use_count()!=1||session_.use_count()!=1||!spill_level_->matches(uint64_t(revision),uint64_t(generation)))return false;
 if(!session_->raise_ceiling(ceiling,uint64_t(revision),true))return false;
 spill_level_.reset();return true;
}
Dictionary DomainSnapshotProbe::spill_chain(Vector3i target,int64_t revision,int64_t generation,bool available)const{
 using namespace sandbox::clean_hydraulics;
 Dictionary out;out["authorized"]=false;out["status"]="INCONCLUSIVE";
 if(!session_||draining_||!spill_level_||revision<0||generation<=0||!available||!spill_level_->matches(revision,generation))return out;
 const auto* d=session_->observation_discovery(revision,available);
 if(!d)return out;
 const auto chain=d->observed_chain({target.x,target.y,target.z},revision);
 if(chain.empty())return out;
 Array cells;
 for(const auto& k:chain){
  const auto p=global_lo(k);
  for(int i=0;i<3;++i)if(p[i]<INT32_MIN||p[i]>INT32_MAX)return out;
  Dictionary cell;cell["lo"]=Vector3i(p[0],p[1],p[2]);cell["edge"]=edge(k);if(session_->compact_lab())cell["height_ticks"]=extent(k,1);cells.push_back(cell);
 }
 out["cells"]=cells;out["ceiling"]=spill_level_->ceiling();out["status"]="CONNECTED";
 return out;
}
Dictionary DomainSnapshotProbe::spill_tile(int64_t index,int64_t revision,int64_t generation)const{
 using namespace sandbox::clean_hydraulics;
 Dictionary out;out["status"]="INVALID";out["authorized"]=false;
 if(!spill_level_||draining_||index<0||revision<0||generation<=0)return out;
 if(!spill_level_->matches(revision,generation)){out["status"]="STALE";return out;}
 const auto* tiles=spill_level_->boundary()->result();
 if(!tiles)return out;
 if(static_cast<size_t>(index)>=tiles->size()){out["status"]="EXHAUSTED";return out;}
 const auto& tile=(*tiles)[static_cast<size_t>(index)];
 out["status"]="SKIP";
 if(tile.kind!=BoundaryKind::FreeExterior||tile.inside[1]+1>spill_level_->ceiling())return out;
 // Upward faces are exposed for diagnosis, not silently promoted to drains.
 auto p=tile.inside;p[tile.axis]+=tile.direction>0?1:0;
 auto q=p;q[tile.axis]+=tile.direction;
 auto adjacent=tile.inside;adjacent[tile.axis]+=tile.direction;
 for(int i=0;i<3;++i)if(p[i]<INT32_MIN||p[i]>INT32_MAX||q[i]<INT32_MIN||q[i]>INT32_MAX||adjacent[i]<INT32_MIN||adjacent[i]>INT32_MAX)return out;
 // The adjacent FREE tick box was classified by BoundaryScan; its centre
 // is the diagnostic launch point, not the old far-face corner.
 out["status"]="CANDIDATE";out["face"]=Vector3i(p[0],p[1],p[2]);out["outside"]=Vector3i(q[0],q[1],q[2]);
 out["inside_cell"]=Vector3i(tile.inside[0],tile.inside[1],tile.inside[2]);
 out["outside_cell"]=Vector3i(adjacent[0],adjacent[1],adjacent[2]);
 out["axis"]=int64_t(tile.axis);out["direction"]=int64_t(tile.direction);out["ceiling"]=spill_level_->ceiling();
 return out;
}
}
