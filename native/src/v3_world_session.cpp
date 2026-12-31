#include "v3_world_session.hpp"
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
#include "content_registry/dfl_static.hpp"
#include "content_registry/dfl_materials.hpp"
#include "fluids/dfl3_flow.hpp"
#include "fluids/rpl2_basins.hpp"
#include "fluids/r9g_g2d_corridor_cache.hpp"
#include "fluids/r9g_g2d_activation_policy.hpp"
#include "experimental/r9g_g2d_full_cell_witness.hpp"
#include "fluids/g20_halo_demand.hpp"
#include "fluids/scout_rpl_shadow.hpp"
#include "fluids/scout_rpl_twin.hpp"
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>
#include <map>
#include <tuple>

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
// Main-thread, revision-pinned local SDF reads. This is a short-lived cache
// of VoxelTool samples, not a terrain copy, streamer, or simulation grid.
// Fractional world positions interpolate the authoritative eight voxel corners.
class RevisionedVoxelProbe : public sandbox::fluids::SdfAuthority {
    WorldBootstrap *world_;
    std::uint64_t revision_;
    std::int64_t contact_edit_epoch_=-1;
    Ref<VoxelTool> tool_;
    std::int64_t elapsed_us_=0;
    std::size_t count_=0, resident_hits_=0, unavailable_=0;
    sandbox::rpl::HaloDemandCollector* demand_=nullptr;
    std::array<std::size_t,7> g2a_proof_outcomes_{}; // invalid,size,tile,seam,residency,clearance,Free
    std::array<std::size_t,7> rf22a_contact_proof_outcomes_{}; // same rejection classes; observational only
    std::size_t g2a_proof_interpolations_=0;
    // Bounded diagnostic capture of the exact already-copied LOD0 lattice.
    // No additional terrain reads, no certificate reuse, no solver feedback.
    std::map<std::string,std::uint64_t> rf22_lattices_;
    void rf22_capture_lattice(const char* stage,const sandbox::rpl::Parcel& p,
            const Ref<VoxelBuffer>& tile,Vector3i lo,Vector3i dims,
            std::uint64_t rev,std::int64_t epoch) noexcept {
        auto* t=sandbox::rpl::rf::trace();
        if(!t||!t->live())return;
        const auto started=sandbox::rpl::rf::Clock::now();
        try{
            std::ostringstream row;
            row.imbue(std::locale::classic());
            row<<std::setprecision(17)<<stage<<'|'<<rev<<'|'<<epoch
                <<'|'<<lo.x<<'|'<<lo.y<<'|'<<lo.z
                <<'|'<<dims.x<<'|'<<dims.y<<'|'<<dims.z;
            for(int z=0;z<dims.z;++z)
                for(int y=0;y<dims.y;++y)
                    for(int x=0;x<dims.x;++x)
                        row<<'|'<<tile->get_voxel_f(x,y,z,VoxelBuffer::CHANNEL_SDF);
            // Exact equality, not hash-only identity. Bound the dictionary
            // per probe; after eviction a lattice is emitted in full again.
            const auto lattice=row.str();
            const auto found=rf22_lattices_.find(lattice);
            std::uint64_t capture_id=0;
            if(found!=rf22_lattices_.end())capture_id=found->second;
            else{
                capture_id=t->sequence+1;
                t->emit("RF22_GEOMETRY",lattice);
                if(!t->live())return;
                if(rf22_lattices_.size()>=64)rf22_lattices_.clear();
                rf22_lattices_.emplace(lattice,capture_id);
            }
            sandbox::rpl::rf::witness("RF22_GEOMETRY_REF",p,capture_id,stage,rev,epoch);
            sandbox::rpl::rf::witness("RF22_GEOMETRY_ATTEMPT",p,
                sandbox::rpl::rf::proof_attempt,capture_id,stage,rev,epoch);
        }catch(...){t->failed=true;}
        t->overhead_ns+=sandbox::rpl::rf::ns(started);
    }
    // The VoxelTool API has no exposed strong streaming epoch. The bounded
    // corridor cache is cleared on EVERY Motion tick, not only every edit.
    sandbox::rpl::R9G2dFreeCorridorCache g2d_cache_{64};
    std::uint64_t g2d_local_tick_=0;
    // The full-cell producer is bounded to 32 attempts per physics tick;
    // Core and Native opt-in are unchanged on G2a/UNKNOWN/SOLID fallback.
    static constexpr std::size_t kG2dMaxFullCellProofsPerTick=32;
    std::size_t g2d_cell_attempts_this_tick_=0;
    std::size_t g2d_cell_attempts_=0,g2d_cell_proved_=0;
    std::size_t g2d_cell_rejected_=0,g2d_cell_tile_rejected_=0;
    std::size_t g2d_cell_raw_corners_=0,g2d_cell_budget_skips_=0;
    static constexpr int kTile=8, kSize=10, kMaxTiles=128;
    std::map<std::tuple<int,int,int>,Ref<VoxelBuffer>> tiles_;
    static int tile_axis(int v) {
        return static_cast<int>(std::floor(static_cast<double>(v)/kTile));
    }
    static double lerp(double a,double b,double t) {return a+(b-a)*t;}
    static double interpolated(const Ref<VoxelBuffer>& b,
                               int x,int y,int z,double fx,double fy,double fz) {
        constexpr int channel=VoxelBuffer::CHANNEL_SDF;
        const auto c=[&](int dx,int dy,int dz) {
            return b->get_voxel_f(x+dx,y+dy,z+dz,channel);
        };
        const double c00=lerp(c(0,0,0),c(1,0,0),fx);
        const double c10=lerp(c(0,1,0),c(1,1,0),fx);
        const double c01=lerp(c(0,0,1),c(1,0,1),fx);
        const double c11=lerp(c(0,1,1),c(1,1,1),fx);
        return lerp(lerp(c00,c10,fy),lerp(c01,c11,fy),fz);
    }
public:
    double acquisition_ms() const {return static_cast<double>(elapsed_us_)/1000.0;}
    std::size_t sample_count() const {return count_;}
    std::size_t unavailable_count() const {return unavailable_;}
    std::size_t tile_hits() const {return resident_hits_;}
    std::size_t tile_count() const {return tiles_.size();}
    // G2a: conservative FULL swept-body certificate using the SAME
    // authoritative trilinearly interpolated VoxelTool SDF as sample().
    // A multilinear interpolation is a convex combination of its 8
    // voxel corners. If every corner of the enclosing integer-voxel
    // ROI is above margin, every interpolated point in the swept
    // bounding envelope is free. NO global 1-Lipschitz assumption.
    // A fresh editable-area check is essential: a cached tile alone
    // never proves current LOD0 residency.
    // G2a: only certify a known, revision-pinned, fully resident swept
    // envelope. The body_state() probe cloud is axis aligned and lies
    // inside the +/- half_axes bounding box. Over this conservative
    // swept AABB, the SDF uses trilinear interpolation of VoxelTool
    // lattice values: restricted to any sub-box inside one cell its
    // minimum occurs at one of that sub-box's eight corners. This
    // avoids rejecting an above-floor envelope because an OUTSIDE
    // full lattice corner happens to intersect rock.
    sandbox::rpl::GeometryState prove_free_sweep(
            const sandbox::rpl::Parcel& p,sandbox::rpl::Vec3 from,
            sandbox::rpl::Vec3 to,double margin,std::uint64_t revision,
            bool contact=false){
        using sandbox::rpl::GeometryState;
        const auto reject=[&](std::size_t reason){
            if(contact)++rf22a_contact_proof_outcomes_[reason];
            else ++g2a_proof_outcomes_[reason];
            return GeometryState::Unknown; // no speculative Free or Solid
        };
        if(!world_||revision!=revision_||tool_.is_null()||
           !world_->is_voxel_ready()||!from.finite()||!to.finite()||
           !p.half_axes_m.finite()||!std::isfinite(margin)||
           margin<0.0||p.half_axes_m.x<=0.0||
           p.half_axes_m.y<=0.0||p.half_axes_m.z<=0.0)
            return reject(0);
        // body_state() does not rotate its 17 ellipsoid probe offsets.
        // Each axis-specific extent suffices. Small outward rounding
        // protects the envelope without assuming isotropic radius.
        constexpr double outward=1e-6;
        const double lx=std::min(from.x,to.x)-p.half_axes_m.x-outward;
        const double ly=std::min(from.y,to.y)-p.half_axes_m.y-outward;
        const double lz=std::min(from.z,to.z)-p.half_axes_m.z-outward;
        const double hx=std::max(from.x,to.x)+p.half_axes_m.x+outward;
        const double hy=std::max(from.y,to.y)+p.half_axes_m.y+outward;
        const double hz=std::max(from.z,to.z)+p.half_axes_m.z+outward;
        const auto valid=[](double x){
            return std::isfinite(x)&&std::abs(x)<1000000.0;
        };
        if(!valid(lx)||!valid(ly)||!valid(lz)||
           !valid(hx)||!valid(hy)||!valid(hz))return reject(0);
        const Vector3i lo(static_cast<int>(std::floor(lx)),
                          static_cast<int>(std::floor(ly)),
                          static_cast<int>(std::floor(lz)));
        // +1 lattice point required for interpolation in the final cell.
        const Vector3i hi(static_cast<int>(std::floor(hx))+1,
                          static_cast<int>(std::floor(hy))+1,
                          static_cast<int>(std::floor(hz))+1);
        const Vector3i dims=hi-lo+Vector3i(1,1,1);
        if(dims.x<=0||dims.y<=0||dims.z<=0||
           dims.x>kSize||dims.y>kSize||dims.z>kSize)
            return reject(1);
        // First G2a Native increment only reuses ONE existing cached
        // VoxelTool tile. Do not promote a missing tile to known air.
        // RF22A does not borrow G2a's cached tile or verdict. Read the
        // complete bounded interpolation lattice afresh in this synchronous
        // step; pre/post residency and edit checks fail closed.
        Ref<VoxelBuffer> tile;
        Vector3i tile_origin;
        const auto roi=AABB(Vector3(lo),Vector3(dims));
        if(contact){
            const auto edit_epoch=world_->get_successful_edits();
            if(edit_epoch<0||edit_epoch!=contact_edit_epoch_||
               !tool_->is_area_editable(roi))return reject(4);
            tile.instantiate();
            tile->create(dims.x,dims.y,dims.z);
            tool_->copy(lo,tile,1<<VoxelBuffer::CHANNEL_SDF,false);
            if(!world_->is_voxel_ready()||world_->get_successful_edits()!=edit_epoch||
               !tool_->is_area_editable(roi))return reject(4);
            tile_origin=lo;
            rf22_capture_lattice("SWEEP",p,tile,lo,dims,revision,edit_epoch);
        }else{
            const auto key=std::make_tuple(tile_axis(lo.x),tile_axis(lo.y),
                                           tile_axis(lo.z));
            const auto it=tiles_.find(key);
            if(it==tiles_.end())return reject(2);
            const auto [tx,ty,tz]=key;
            tile_origin=Vector3i(tx*kTile-1,ty*kTile-1,tz*kTile-1);
            const Vector3i offset=lo-tile_origin;
            if(offset.x<0||offset.y<0||offset.z<0||
               offset.x+dims.x>kSize||offset.y+dims.y>kSize||
               offset.z+dims.z>kSize)
                return reject(3);
            if(!tool_->is_area_editable(roi))return reject(4);
            tile=it->second;
        }
        // Positive error budget beyond the exact original sweep margin.
        const double required=margin+0.002;
        const auto clip=[](double v,int cell){
            return std::clamp(v-static_cast<double>(cell),0.0,1.0);
        };
        // For each intersected unit voxel, inspect all corners of
        // the INTERSECTION, not all corners of the larger whole voxel.
        // Trilinear SDF extrema on a box occur at its vertices.
        // If all these values are >required, every point in the
        // swept AABB is Free at the same original collision margin.
        for(int iz=lo.z;iz<hi.z;++iz)
            for(int ix=lo.x;ix<hi.x;++ix)
                for(int iy=lo.y;iy<hi.y;++iy){
                    const double fz0=clip(lz,iz),fz1=clip(hz,iz);
                    const double fx0=clip(lx,ix),fx1=clip(hx,ix);
                    const double fy0=clip(ly,iy),fy1=clip(hy,iy);
                    const int x=ix-tile_origin.x;
                    const int y=iy-tile_origin.y;
                    const int z=iz-tile_origin.z;
                    for(const double fx:{fx0,fx1})
                        for(const double fy:{fy0,fy1})
                            for(const double fz:{fz0,fz1}){
                                if(!contact)++g2a_proof_interpolations_;
                                const double v=interpolated(tile,x,y,z,fx,fy,fz);
                                if(!std::isfinite(v)||v<=required)
                                    return reject(5);
                            }
                }
        if(contact)++rf22a_contact_proof_outcomes_[6];
        else ++g2a_proof_outcomes_[6];
        return GeometryState::Free;
    }
    // RF22B: a bounded, fresh resident ROI for the local vertical bracket.
    // It is separate from the sampled Motion cache and from G20 discovery.
    // The original RF22A full-envelope producer is reused unchanged.
    sandbox::rpl::LocalFloorResult prove_local_floor(
            const sandbox::rpl::Parcel& p,std::uint64_t revision){
        using namespace sandbox::rpl;
        LocalFloorResult unknown(LocalFloorStatus::Unknown);
        if(!world_||tool_.is_null()||!world_->is_voxel_ready()||
           revision!=revision_||p.terrain_revision!=revision||
           !p.position_m.finite()||!p.half_axes_m.finite()||
           p.half_axes_m.x<=0.||p.half_axes_m.y<=0.||p.half_axes_m.z<=0.)
            return unknown;
        const auto epoch=world_->get_successful_edits();
        if(epoch<0||epoch!=contact_edit_epoch_)return unknown;
        const auto lower=p.position_m-p.half_axes_m-Vec3{.001001,.050001,.001001};
        const auto upper=p.position_m+p.half_axes_m+Vec3{.001001,.008001,.001001};
        const auto valid=[](Vec3 v){
            return v.finite()&&std::abs(v.x)<1000000.&&
                std::abs(v.y)<1000000.&&std::abs(v.z)<1000000.;
        };
        if(!valid(lower)||!valid(upper))return unknown;
        const Vector3i lo(static_cast<int>(std::floor(lower.x)),
                          static_cast<int>(std::floor(lower.y)),
                          static_cast<int>(std::floor(lower.z)));
        const Vector3i hi(static_cast<int>(std::floor(upper.x))+1,
                          static_cast<int>(std::floor(upper.y))+1,
                          static_cast<int>(std::floor(upper.z))+1);
        const Vector3i dims=hi-lo+Vector3i(1,1,1);
        if(dims.x<=0||dims.y<=0||dims.z<=0||
           dims.x>kSize||dims.y>kSize||dims.z>kSize)return unknown;
        const auto roi=AABB(Vector3(lo),Vector3(dims));
        if(!tool_->is_area_editable(roi))return unknown;
        Ref<VoxelBuffer> tile;tile.instantiate();
        tile->create(dims.x,dims.y,dims.z);
        tool_->copy(lo,tile,1<<VoxelBuffer::CHANNEL_SDF,false);
        if(!world_->is_voxel_ready()||world_->get_successful_edits()!=epoch||
           !tool_->is_area_editable(roi))return unknown;
        auto read=[&](Vec3 at,std::uint64_t rev)->std::optional<double>{
            if(rev!=revision||!valid(at))return std::nullopt;
            const int x=static_cast<int>(std::floor(at.x));
            const int y=static_cast<int>(std::floor(at.y));
            const int z=static_cast<int>(std::floor(at.z));
            if(x<lo.x||y<lo.y||z<lo.z||x>=hi.x||y>=hi.y||z>=hi.z)
                return std::nullopt;
            const double v=interpolated(tile,x-lo.x,y-lo.y,z-lo.z,
                at.x-x,at.y-y,at.z-z);
            return std::isfinite(v)?std::optional<double>{v}:std::nullopt;
        };
        rf22_capture_lattice("LOCAL_FLOOR",p,tile,lo,dims,revision,epoch);
        auto result=rf22b_local_floor(p,revision,read,
            [&](const Parcel& body,std::uint64_t rev){
                return prove_free_sweep(body,body.position_m,body.position_m,0.,rev,true);
            });
        if(!world_->is_voxel_ready()||world_->get_successful_edits()!=epoch||
           !tool_->is_area_editable(roi)){
            unknown.samples=result.samples;return unknown;
        }
        return result;
    }
    // G2d-2: invalidate even if no edit was observed; a new physics tick may
    // see new LOD0 data with the same terrain revision. This is a tick-only
    // certificate cache, never a cross-frame world/streaming data copy.
    void begin_g2d_tick(std::uint64_t rev){
        g2d_cache_.invalidate_all();
        ++g2d_local_tick_;
        g2d_cell_attempts_this_tick_=0;
        if(!world_||!world_->is_voxel_ready()||rev!=revision_||
           world_->get_successful_edits()<0){
            g2d_cache_.bind({});
            return;
        }
        g2d_cache_.bind({
            static_cast<std::uint64_t>(world_->get_instance_id()),
            rev,
            static_cast<std::uint64_t>(world_->get_successful_edits())+1,
            g2d_local_tick_,3
        });
    }
    // On a hit, independently re-check the WHOLE interpolation halo's LOD0
    // residency, current tool and edit counter. In this synchronous Motion
    // step, the main thread cannot commit scene edits or streamer updates.
    bool g2d_resident(const sandbox::rpl::R9G2dFreeCorridorCache::Box& b,
                      const sandbox::rpl::R9G2dFreeCorridorCache::Context& ctx)
            const {
        if(!world_||tool_.is_null()||!world_->is_voxel_ready()||
           ctx.world!=static_cast<std::uint64_t>(world_->get_instance_id())||
           ctx.revision!=revision_||
           world_->get_successful_edits()<0||
           ctx.edit_epoch!=static_cast<std::uint64_t>(
               world_->get_successful_edits())+1||
           !sandbox::rpl::R9G2dFreeCorridorCache::valid(b))return false;
        const auto finite=[](double v){
            return std::isfinite(v)&&std::abs(v)<1000000.0;
        };
        if(!finite(b.lower.x)||!finite(b.lower.y)||!finite(b.lower.z)||
           !finite(b.upper.x)||!finite(b.upper.y)||!finite(b.upper.z))
            return false;
        const Vector3i lo(static_cast<int>(std::floor(b.lower.x)),
                          static_cast<int>(std::floor(b.lower.y)),
                          static_cast<int>(std::floor(b.lower.z)));
        const Vector3i hi(static_cast<int>(std::floor(b.upper.x))+1,
                          static_cast<int>(std::floor(b.upper.y))+1,
                          static_cast<int>(std::floor(b.upper.z))+1);
        const Vector3i dims=hi-lo+Vector3i(1,1,1);
        if(dims.x<=0||dims.y<=0||dims.z<=0||
           dims.x>kSize||dims.y>kSize||dims.z>kSize)return false;
        const auto key=std::make_tuple(tile_axis(lo.x),tile_axis(lo.y),
                                       tile_axis(lo.z));
        const auto it=tiles_.find(key);
        if(it==tiles_.end()||it->second.is_null())return false;
        const auto [tx,ty,tz]=key;
        const Vector3i origin(tx*kTile-1,ty*kTile-1,tz*kTile-1);
        const Vector3i offset=lo-origin;
        if(offset.x<0||offset.y<0||offset.z<0||
           offset.x+dims.x>kSize||offset.y+dims.y>kSize||
           offset.z+dims.z>kSize)return false;
        return tool_->is_area_editable(AABB(Vector3(lo),Vector3(dims)));
    }
    // Native G2d-3b: after ORIGINAL G2a already certified this precise
    // sweep Free, try a stronger whole-cell witness using ONLY the SAME
    // cached, revision-pinned VoxelTool tile. In the synchronous Motion tick,
    // no brush/LOD streamer update can be committed on the main thread.
    // The authority still must revalidate the entire enlarged ROI, halo,
    // revision, edit count, and one-tile containment BEFORE any corner read.
    std::optional<sandbox::rpl::R9G2dFreeCorridorCache::Box>
    prove_current_full_cells(
            sandbox::rpl::R9G2dFreeCorridorCache::Box request,
            double margin,std::uint64_t rev){
        using Cache=sandbox::rpl::R9G2dFreeCorridorCache;
        using Cells=sandbox::rpl::R9G2dFullCellWitness;
        ++g2d_cell_attempts_;
        ++g2d_cell_attempts_this_tick_;
        const auto domain=Cells::enclosing_cells(request);
        if(!domain||!world_||tool_.is_null()||!world_->is_voxel_ready()||
           rev!=revision_||world_->get_successful_edits()<0){
            ++g2d_cell_rejected_;
            return std::nullopt;
        }
        const Cache::Context ctx{
            static_cast<std::uint64_t>(world_->get_instance_id()),rev,
            static_cast<std::uint64_t>(world_->get_successful_edits())+1,
            g2d_local_tick_,3
        };
        // Includes current LOD0 is_area_editable and the entire
        // enclosing integer-cell interpolation halo; no cross-tile proof.
        if(!g2d_resident(*domain,ctx)){
            ++g2d_cell_rejected_;
            ++g2d_cell_tile_rejected_;
            return std::nullopt;
        }
        const Vector3i lower(
            static_cast<int>(domain->lower.x),
            static_cast<int>(domain->lower.y),
            static_cast<int>(domain->lower.z));
        const auto key=std::make_tuple(tile_axis(lower.x),
                                       tile_axis(lower.y),
                                       tile_axis(lower.z));
        const auto it=tiles_.find(key);
        if(it==tiles_.end()||it->second.is_null()){
            ++g2d_cell_rejected_;
            ++g2d_cell_tile_rejected_;
            return std::nullopt;
        }
        const auto [tx,ty,tz]=key;
        const Vector3i origin(tx*kTile-1,ty*kTile-1,tz*kTile-1);
        const auto& tile=it->second;
        const Cells::Read read=[&](int x,int y,int z)->std::optional<double>{
            ++g2d_cell_raw_corners_;
            const int ix=x-origin.x,iy=y-origin.y,iz=z-origin.z;
            // Fail closed even if earlier area preflight somehow changes.
            if(ix<0||iy<0||iz<0||
               ix>=kSize||iy>=kSize||iz>=kSize)
                return std::nullopt;
            return static_cast<double>(tile->get_voxel_f(
                ix,iy,iz,VoxelBuffer::CHANNEL_SDF));
        };
        const auto result=Cells::prove(request,margin,read);
        if(!result||!Cache::contains(result->box,request)){
            ++g2d_cell_rejected_;
            return std::nullopt;
        }
        ++g2d_cell_proved_;
        return result->box;
    }
    // Positive sweep proofs must use the same exact ±axis envelope as
    // the validated G2a interpolated test (1e-6 rounding). Clearance is
    // tracked SEPARATELY by the certificate, never padded into the box.
    // This avoids overinflation and a duplicate full SDF proof on misses.
    sandbox::rpl::GeometryState cached_free_sweep(
             const sandbox::rpl::Parcel& parcel,sandbox::rpl::Vec3 from,
             sandbox::rpl::Vec3 to,double margin,std::uint64_t rev){
        using Cache=sandbox::rpl::R9G2dFreeCorridorCache;
        using sandbox::rpl::GeometryState;
        constexpr double outward=1e-6; // exactly G2a's conservative pad
        const auto& a=parcel.half_axes_m;
        const Cache::Box footprint{
            {std::min(from.x,to.x)-a.x-outward,
             std::min(from.y,to.y)-a.y-outward,
             std::min(from.z,to.z)-a.z-outward},
            {std::max(from.x,to.x)+a.x+outward,
             std::max(from.y,to.y)+a.y+outward,
             std::max(from.z,to.z)+a.z+outward}
        };
        const auto resident=[&](const Cache::Box& box,
                                const Cache::Context& ctx){
            return g2d_resident(box,ctx);
        };
        if(g2d_cache_.try_reuse_positive(footprint,margin,rev,resident))
            return GeometryState::Free;
        // Original G2a path exactly ONCE on miss. Even if a stronger
        // cell witness fails, preserve the original Free/UNKNOWN verdict.
        const auto verdict=prove_free_sweep(parcel,from,to,margin,rev);
        if(verdict==GeometryState::Free){
            if(g2d_cell_attempts_this_tick_<kG2dMaxFullCellProofsPerTick){
                const auto proved=prove_current_full_cells(footprint,margin,rev);
                if(proved)
                    g2d_cache_.remember_positive(*proved,margin,rev,resident);
            }else{
                ++g2d_cell_budget_skips_;
            }
        }
        return verdict;
    }
    sandbox::rpl::R9G2dFreeCorridorCache::Counters g2d_counters()const{
        return g2d_cache_.counters();
    }
    std::size_t g2d_cell_attempts()const{return g2d_cell_attempts_;}
    std::size_t g2d_cell_proved()const{return g2d_cell_proved_;}
    std::size_t g2d_cell_rejected()const{return g2d_cell_rejected_;}
    std::size_t g2d_cell_tile_rejected()const{return g2d_cell_tile_rejected_;}
    std::size_t g2d_cell_raw_corners()const{return g2d_cell_raw_corners_;}
    std::size_t g2d_cell_budget_skips()const{return g2d_cell_budget_skips_;}
    std::size_t g2a_proof_interpolations()const{
        return g2a_proof_interpolations_;
    }
    const std::array<std::size_t,7>& g2a_proof_outcomes()const{
        return g2a_proof_outcomes_;
    }
    const std::array<std::size_t,7>& rf22a_contact_proof_outcomes()const{
        return rf22a_contact_proof_outcomes_;
    }
    RevisionedVoxelProbe(WorldBootstrap *world,std::uint64_t rev,
            sandbox::rpl::HaloDemandCollector* demand=nullptr)
        :world_(world),revision_(rev),demand_(demand){
        if(world_){
            contact_edit_epoch_=world_->get_successful_edits();
            auto *terrain=Object::cast_to<VoxelLodTerrain>(
                world_->get_node_or_null(NodePath("Terrain")));
            if(terrain)tool_=terrain->get_voxel_tool();
        }
    }
    bool sample(sandbox::fluids::WorldPoint p,std::uint64_t rev,double& result) override {
        const auto started=Time::get_singleton()->get_ticks_usec();
        const bool valid=[&]() ->bool {
            if(!world_ || rev!=revision_ || !world_->is_voxel_ready() ||
               !std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))
                return false;
            // The revisioned tool is stable for this one SDF probe batch.
            // Do not allocate a new VoxelTool Ref for each 15mm sweep query.
            const auto& tool=tool_;
            if(tool.is_null())return false;
            const Vector3i voxel(static_cast<int>(std::floor(p.x)),
                                 static_cast<int>(std::floor(p.y)),
                                 static_cast<int>(std::floor(p.z)));
            const double fx=p.x-voxel.x,fy=p.y-voxel.y,fz=p.z-voxel.z;
            const int tx=tile_axis(voxel.x),ty=tile_axis(voxel.y),
                      tz=tile_axis(voxel.z);
            const auto key=std::make_tuple(tx,ty,tz);
            const Vector3i corner(tx*kTile-1,ty*kTile-1,tz*kTile-1);
            auto it=tiles_.find(key);
            if(it==tiles_.end() && tiles_.size()<kMaxTiles) {
                const Vector3 size(kSize,kSize,kSize);
                if(tool->is_area_editable(AABB(Vector3(corner),size))) {
                    Ref<VoxelBuffer> tile;tile.instantiate();
                    tile->create(kSize,kSize,kSize);
                    tool->copy(corner,tile,1<<VoxelBuffer::CHANNEL_SDF,false);
                    it=tiles_.emplace(key,tile).first;
                }
            }
            if(it!=tiles_.end()) {
                ++resident_hits_;
                const Vector3i o=voxel-corner;
                result=interpolated(it->second,o.x,o.y,o.z,fx,fy,fz);
                return std::isfinite(result);
            }
            // A larger tile may straddle unavailable LOD0. A two-voxel
            // fallback still only reads a valid, local 2x2x2 resident area.
            if(!tool->is_area_editable(AABB(Vector3(voxel),Vector3(2,2,2)))) {
                ++unavailable_;
                if(demand_)demand_->observe({p.x,p.y,p.z},true);
                return false; // UNKNOWN never means air.
            }
            Ref<VoxelBuffer> mini_buffer;mini_buffer.instantiate();
            mini_buffer->create(2,2,2);
            tool->copy(voxel,mini_buffer,1<<VoxelBuffer::CHANNEL_SDF,false);
            result=interpolated(mini_buffer,0,0,0,fx,fy,fz);
            return std::isfinite(result);
        }();
        if(valid&&demand_)demand_->observe({p.x,p.y,p.z},false);
        elapsed_us_+=Time::get_singleton()->get_ticks_usec()-started;
        ++count_;
        return valid;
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
struct V3WorldSession::State {
    std::shared_ptr<const ct::Snapshot> snapshot;
    ps::CheckpointStore store;
    VoxelAdapter adapter;
    sc::InterestWindow interest;
    std::optional<ct::GeologyPalette> geology;
    ct::Json caves;
    ct::Json fluid;
    std::unique_ptr<sandbox::fluids::FlowRuntime> hydro;
    bool hydro_enabled=false;
    std::unique_ptr<sandbox::rpl::ReservoirSystem> rpl;
    bool rpl_enabled=false;
    std::int64_t rpl_pending_ns=0;
    sandbox::rpl::Rpl2Report rpl_report{};
    std::uint64_t rpl_last_revision=0;
    std::size_t rpl_openings_seen=0;
    sandbox::fluids::Frame hydro_frame{};
    std::int64_t hydro_accepted_us=0;
    std::int64_t hydro_last_shore_edit_us=0;
    std::int64_t hydro_first_admitted_us=0;
    std::uint64_t hydro_first_revision=0;
    double hydro_preflight_ms=0;
    double hydro_preflight_acquisition_ms=0;
    std::unique_ptr<sc::WorldCore<>> core;
    uint64_t bound_world=0;
};
V3WorldSession::V3WorldSession()=default;
V3WorldSession::~V3WorldSession()=default;
void V3WorldSession::_bind_methods() {
    ClassDB::bind_method(D_METHOD("open","first_party","external","world_root","world_id","seed"), &V3WorldSession::open);
    ClassDB::bind_method(D_METHOD("open_geology","first_party","external","world_root","world_id","seed","geology_root","profile"), &V3WorldSession::open_geology);
    ClassDB::bind_method(D_METHOD("open_caves","first_party","external","world_root","world_id","seed","geology_root","profile","cave_root","cave_profile"), &V3WorldSession::open_caves);
    ClassDB::bind_method(D_METHOD("get_cave_json"), &V3WorldSession::get_cave_json);
    ClassDB::bind_method(D_METHOD("get_fluid_json"), &V3WorldSession::get_fluid_json);
    ClassDB::bind_method(D_METHOD("enable_rpl2","world"), &V3WorldSession::enable_rpl2);
    ClassDB::bind_method(D_METHOD("rpl2_step","world","elapsed_ns"), &V3WorldSession::rpl2_step);
    ClassDB::bind_method(D_METHOD("rpl2_snapshot","detailed"), &V3WorldSession::rpl2_snapshot,DEFVAL(false));
    ClassDB::bind_method(D_METHOD("rfc123_status","seal"), &V3WorldSession::rfc123_status,DEFVAL(false));
    ClassDB::bind_method(D_METHOD("rfc123_frame","snapshot_us","visual_us","frame_us","ticks"), &V3WorldSession::rfc123_frame);
    ClassDB::bind_method(D_METHOD("rpl3_surface_cells","owner"), &V3WorldSession::rpl3_surface_cells);
    ClassDB::bind_method(D_METHOD("rpl3_batch_probe","world","points"), &V3WorldSession::rpl3_batch_probe);
    ClassDB::bind_method(D_METHOD("scout_shadow_probe","world"), &V3WorldSession::scout_shadow_probe);
    ClassDB::bind_method(D_METHOD("scout_twin_step","world"), &V3WorldSession::scout_twin_step);
    ClassDB::bind_method(D_METHOD("scout_substitute_enabled"), &V3WorldSession::scout_substitute_enabled);
    ClassDB::bind_method(D_METHOD("scout_snapshot","world"), &V3WorldSession::scout_snapshot);
    ClassDB::bind_method(D_METHOD("scout_twin_extrapolate","world","seconds","every_s"), &V3WorldSession::scout_twin_extrapolate);
    ClassDB::bind_method(D_METHOD("rpl2_enabled"), &V3WorldSession::rpl2_enabled);
    ClassDB::bind_method(D_METHOD("enable_dfl3","world"), &V3WorldSession::enable_dfl3);
    ClassDB::bind_method(D_METHOD("dfl4_enable_domains","enabled"), &V3WorldSession::dfl4_enable_domains);
    ClassDB::bind_method(D_METHOD("dfl3_step","world","elapsed_ns"), &V3WorldSession::dfl3_step);
    ClassDB::bind_method(D_METHOD("dfl3_snapshot"), &V3WorldSession::dfl3_snapshot);
    ClassDB::bind_method(D_METHOD("dfl4_sdf_probe","world","position"), &V3WorldSession::dfl4_sdf_probe);
    ClassDB::bind_method(D_METHOD("rpl2_sdf_probe","world","position"), &V3WorldSession::dfl4_sdf_probe);
    ClassDB::bind_method(D_METHOD("dfl3_has_flow"), &V3WorldSession::dfl3_has_flow);
    ClassDB::bind_method(D_METHOD("dfl3_set_gate","owner","open"), &V3WorldSession::dfl3_set_gate);
    ClassDB::bind_method(D_METHOD("open_dfl","first_party","external","world_root","world_id","seed","geology_root","profile","cave_root","cave_profile","fluid_root","fluid_profile"), &V3WorldSession::open_dfl);
    ClassDB::bind_method(D_METHOD("get_geology_json"), &V3WorldSession::get_geology_json);
    ClassDB::bind_method(D_METHOD("submit_material","world","command","center","add","radius","material_id"), &V3WorldSession::submit_material);
    ClassDB::bind_method(D_METHOD("bind_world","world"), &V3WorldSession::bind_world);
    ClassDB::bind_method(D_METHOD("get_last_error"), &V3WorldSession::get_last_error);
    ClassDB::bind_method(D_METHOD("get_world_path"), &V3WorldSession::get_world_path);
    ClassDB::bind_method(D_METHOD("get_content_ids"), &V3WorldSession::get_content_ids);
    ClassDB::bind_method(D_METHOD("get_record_json","id"), &V3WorldSession::get_record_json);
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
    return open_impl(first_party,external,world_root,world_id,seed,String(),String(),String(),String(),String(),String());
}
bool V3WorldSession::open_geology(const String &first_party,const String &external,
                         const String &world_root,const String &world_id,int64_t seed,
                         const String &geology_root,const String &profile) {
    if(geology_root.is_empty() || profile.is_empty()) return false;
    return open_impl(first_party,external,world_root,world_id,seed,geology_root,profile,String(),String(),String(),String());
}
bool V3WorldSession::open_caves(const String &first_party,const String &external,
                         const String &world_root,const String &world_id,int64_t seed,
                         const String &geology_root,const String &profile,
                         const String &cave_root,const String &cave_profile) {
    if(geology_root.is_empty() || profile.is_empty() || cave_root.is_empty() || cave_profile.is_empty()) return false;
    return open_impl(first_party,external,world_root,world_id,seed,geology_root,profile,cave_root,cave_profile,String(),String());
}
bool V3WorldSession::open_dfl(const String &first_party,const String &external,
                         const String &world_root,const String &world_id,int64_t seed,
                         const String &geology_root,const String &profile,
                         const String &cave_root,const String &cave_profile,
                         const String &fluid_root,const String &fluid_profile) {
    if (fluid_root.is_empty() || fluid_profile.is_empty() || geology_root.is_empty() ||
        profile.is_empty() || cave_root.is_empty() || cave_profile.is_empty()) return false;
    return open_impl(first_party,external,world_root,world_id,seed,geology_root,profile,
                     cave_root,cave_profile,fluid_root,fluid_profile);
}
bool V3WorldSession::open_impl(const String &first_party,const String &external,
                         const String &world_root,const String &world_id,int64_t seed,
                         const String &geology_root,const String &profile,
                         const String &cave_root,const String &cave_profile,
                         const String &fluid_root,const String &fluid_profile) {
    try {
        ct::require(!state_ && seed>=0,"invalid or already initialized session");
        auto next=std::make_unique<State>();
        std::vector<fs::path> roots{path_of(first_party),path_of(external)};
        if(!geology_root.is_empty()) roots.push_back(path_of(geology_root));
        if(!cave_root.is_empty()) roots.push_back(path_of(cave_root));
        if(!fluid_root.is_empty()) roots.push_back(path_of(fluid_root));
        next->snapshot=ct::load(roots,ct::initial_registry());
        std::string generator(ps::generator_version);
        if(!geology_root.is_empty()) {
            next->geology=ct::compile_geology(*next->snapshot,narrow(profile));
            generator="v3_2_single_s4_v1:"+next->geology->profile_id;
        }
        if(!cave_root.is_empty()) {
            next->caves=ct::compile_caves(*next->snapshot,narrow(cave_profile),static_cast<uint64_t>(seed));
            generator="v3_3_caves_v3:"+next->geology->profile_id+":"+narrow(cave_profile);
        }
        if(!fluid_root.is_empty()) {
            next->fluid=ct::compile_static_fluid(*next->snapshot,narrow(fluid_profile),
                                                  static_cast<uint64_t>(seed));
            generator="v3_4_dfl_static_v1:"+next->geology->profile_id+":"+
                      narrow(cave_profile)+":"+narrow(fluid_profile);
        }
        next->store.begin(path_of(world_root),narrow(world_id),static_cast<uint64_t>(seed),next->snapshot->pins,generator);
        const auto c=next->store.header().core;
        constexpr auto limit=static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
        ct::require(c.last_command<limit && c.terrain_revision<limit && c.completed_tick<limit &&
                    c.pending_ns<=limit && next->store.header().generation<limit,
                    "checkpoint exceeds signed Godot API range");
        next->core=std::make_unique<sc::WorldCore<>>(next->adapter,c);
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
bool V3WorldSession::enable_rpl2(WorldBootstrap *world) {
    try {
        ct::require(state_ && !state_->fluid.is_null() &&
                    state_->bound_world && world &&
                    state_->bound_world==world->get_instance_id() &&
                    !state_->hydro_enabled && !state_->rpl_enabled,
                    "RPL2 requires an isolated bound static-fluid world");
        const auto& f=state_->fluid;
        sandbox::fluids::StaticRecipe recipe;
        recipe.seed=state_->store.header().seed;
        recipe.period=f.at("period_m").get<double>();
        recipe.center_x=f.at("lake_center_x_m").get<double>();
        recipe.center_z=f.at("lake_center_z_m").get<double>();
        recipe.radius=f.at("lake_radius_m").get<double>();
        recipe.island_radius=f.at("island_radius_m").get<double>();
        recipe.depth=f.at("lake_depth_m").get<double>();
        recipe.head=f.at("lake_head_m").get<double>();
        recipe.rim=f.at("rim_width_m").get<double>();
        recipe.coast_z=f.at("coast_z_m").get<double>();
        recipe.ocean_head=f.at("ocean_head_m").get<double>();
        recipe.ocean_depth=f.at("ocean_depth_m").get<double>();
        ct::require(recipe.capacity_litres(recipe.head)==
                    f.at("initial_volume_litres").get<int64_t>(),
                    "RPL2 pinned static lake capacity mismatch");
        const auto water=ct::compile_fluid_material(*state_->snapshot,"hydro:water");
        const auto lava=ct::compile_fluid_material(*state_->snapshot,"hydro:lava");
        // 10x exists ONLY as an opt-in, isolated human/runner stress
        // experiment. No import from the historical 10x branch.
        const char* scale_env=std::getenv("RPL3_STRESS_SCALE");
        const int stress=(scale_env&&std::string(scale_env)=="10")?10:1;
        state_->rpl=std::make_unique<sandbox::rpl::ReservoirSystem>(
            recipe,sandbox::rpl::Material{water.id,water.density_kg_m3,
                                           water.viscosity_ratio},
            sandbox::rpl::Material{lava.id,lava.density_kg_m3,
                                   lava.viscosity_ratio},512,stress);
        state_->rpl->set_revision(state_->core->revision());
        state_->rpl_enabled=true;
        state_->rpl_last_revision=state_->core->revision();
        state_->rpl_pending_ns=0;
        last_error_=String();
        return true;
    }catch(const std::exception& e){
        last_error_=String::utf8(e.what());return false;
    }
}
bool V3WorldSession::rpl2_enabled() const {
    return state_ && state_->rpl_enabled && state_->rpl!=nullptr;
}
namespace {
std::map<const void*,sandbox::scout::Twin>& twins_a();
std::map<const void*,sandbox::scout::SubstituteStats>& subs_stats(){
    static std::map<const void*,sandbox::scout::SubstituteStats> m;
    return m;
}
}
Dictionary V3WorldSession::rpl2_step(WorldBootstrap *world,int64_t elapsed_ns) {
    Dictionary d;
    d["ok"]=false;
    try {
        ct::require(rpl2_enabled() && world && state_->bound_world &&
                    state_->bound_world==world->get_instance_id() &&
                    elapsed_ns>=0,"RPL2 invalid world/timestep");
        constexpr std::int64_t tick_ns=50000000LL;
        // Limited catch-up; no unbounded burst after window drag or GPU stalls.
        state_->rpl_pending_ns=std::min<std::int64_t>(
            state_->rpl_pending_ns+std::min<std::int64_t>(elapsed_ns,150000000),
            150000000);
        const auto rev=state_->core->revision();
        auto* player=Object::cast_to<Node3D>(world->get_node_or_null(NodePath("Player")));
        const auto camera=player?player->get_global_position():Vector3();
        sandbox::rpl::HaloDemandCollector demand({camera.x,camera.y,camera.z});
        RevisionedVoxelProbe probe(world,rev,&demand);
        auto sample=[&](sandbox::rpl::Vec3 p,std::uint64_t revision)
                ->std::optional<double> {
            double val=0;
            if(!probe.sample({p.x,p.y,p.z},revision,val))return std::nullopt;
            return val;
        };
        // OFF by default. Do not expose a G2a candidate to ordinary
        // players until the exact Native ON/OFF physical focal qualifies.
        const char* g2a_flag=std::getenv("R9G_G2A_FAST_SWEEP");
        const bool g2a_on=g2a_flag && g2a_flag[0]=='1' && g2a_flag[1]==0;
        // Both optimizations are experimental, independently opt-in.
        // G2d can never run without the G2a full-body certificate path.
        const char* g2d_flag=std::getenv("R9G_G2D_CORRIDOR_CACHE");
        const bool g2d_on=g2a_on&&g2d_flag &&
                          g2d_flag[0]=='1'&&g2d_flag[1]==0;
        // Low-load protection: <128 active parcels did not share any
        // positive cache region in the prior real 49-parcel Native focal.
        // This policy prevents extra cache checks; it does NOT prove a
        // speedup for 128+ real parcels or relax the Native speed gate.
        const char* g2c_flag=std::getenv("R9G_G2C_LAZY_MERGE_BRIDGE");
        const char* g2c_profile=std::getenv("R9G_G2C_MERGE_PROFILE");
        const bool g2c_on=g2c_flag && g2c_flag[0]=='1' && g2c_flag[1]==0;
        const bool g2c_profile_on=g2c_profile && g2c_profile[0]=='1' &&
            g2c_profile[1]==0;
        state_->rpl->configure_g2c(g2c_on,g2c_profile_on);
        const char* g2b_flag=std::getenv("R9G_G2B_SMALL_PARCELS");
        const char* g2b_profile=std::getenv("R9G_G2B_PROFILE");
        const bool g2b_on=g2b_flag&&g2b_flag[0]=='1'&&g2b_flag[1]==0;
        const bool g2b_profile_on=g2b_profile&&g2b_profile[0]=='1'&&g2b_profile[1]==0;
        state_->rpl->configure_g2b(g2b_on,g2b_profile_on);
        const char* g2e_flag=std::getenv("R9G_G2E_PREFETCH");
        const char* g2e_early_flag=std::getenv("R9G_G2E_EARLY_PUBLICATION");
        const char* g2e_profile_flag=std::getenv("R9G_G2E_PROFILE");
        const char* g2e_fair_flag=std::getenv("R9G_G2E_FAIR_LOAN");
        const bool g2e_on=g2e_flag&&g2e_flag[0]=='1'&&g2e_flag[1]==0;
        const bool g2e_early_on=g2e_on&&g2e_early_flag&&g2e_early_flag[0]=='1'&&g2e_early_flag[1]==0;
        const bool g2e_profile_on=g2e_profile_flag&&g2e_profile_flag[0]=='1'&&g2e_profile_flag[1]==0;
        const bool g2e_fair_on=g2e_on&&g2e_fair_flag&&g2e_fair_flag[0]=='1'&&g2e_fair_flag[1]==0;
        state_->rpl->configure_g2e(g2e_on,g2e_early_on,g2e_profile_on,g2e_fair_on);
        const char* g2f_flag=std::getenv("R9G_G2F_INTAKE");
        const char* g2f_profile=std::getenv("R9G_G2F_PROFILE");
        const bool g2f_on=g2f_flag&&g2f_flag[0]=='1'&&g2f_flag[1]==0;
        const bool g2f_profile_on=g2f_profile&&g2f_profile[0]=='1'&&g2f_profile[1]==0;
        state_->rpl->configure_g2f(g2f_on,g2f_profile_on);
        bool g2d_active_any=false;
        std::size_t ticks=0;
        while(state_->rpl_pending_ns>=tick_ns && ticks<3) {
            const bool g2d_active=
                sandbox::rpl::R9G2dActivationPolicy::enabled(
                    g2a_on,g2d_on,state_->rpl->core().parcels().size());
            sandbox::rpl::MotionCore::FreeSweepCertificate swept;
            if(g2d_active){
                probe.begin_g2d_tick(rev);
                g2d_active_any=true;
                swept=[&probe](
                        const sandbox::rpl::Parcel& parcel,
                        sandbox::rpl::Vec3 from,sandbox::rpl::Vec3 to,
                        double margin,std::uint64_t revision){
                    return probe.cached_free_sweep(parcel,from,to,margin,revision);
                };
            }else if(g2a_on) swept=[&probe](
                    const sandbox::rpl::Parcel& parcel,
                    sandbox::rpl::Vec3 from,sandbox::rpl::Vec3 to,
                    double margin,std::uint64_t revision){
                return probe.prove_free_sweep(parcel,from,to,margin,revision);
            };
            const auto g2e_samples_before=probe.sample_count();
            // Separate RF22A authority, independent of G2a/G2d flags.
            // The producer still enforces its 2mm positive error reserve.
            const sandbox::rpl::MotionCore::ContactSweepCertificate contact_sweep=
                [&probe](const sandbox::rpl::Parcel& parcel,
                         sandbox::rpl::Vec3 from,sandbox::rpl::Vec3 to,
                         std::uint64_t revision){
                    sandbox::rpl::rf::witness("RF22A_NATIVE_BEGIN",parcel,sandbox::rpl::rf::proof_attempt,revision,
                        from.x,from.y,from.z,to.x,to.y,to.z);
                    const auto before=probe.rf22a_contact_proof_outcomes();
                    const auto result=probe.prove_free_sweep(parcel,from,to,0.0,revision,true);
                    const auto& after=probe.rf22a_contact_proof_outcomes();
                    sandbox::rpl::rf::witness("RF22A_NATIVE_PROOF",parcel,sandbox::rpl::rf::proof_attempt,revision,
                        static_cast<int>(result),
                        after[0]-before[0],after[1]-before[1],after[2]-before[2],
                        after[3]-before[3],after[4]-before[4],after[5]-before[5],
                        after[6]-before[6]);
                    return result;
                };
            const sandbox::rpl::MotionCore::LocalFloorCertificate local_floor=
                [&probe](const sandbox::rpl::Parcel& parcel,std::uint64_t revision){
                    sandbox::rpl::rf::witness("RF22B_NATIVE_BEGIN",parcel,sandbox::rpl::rf::proof_attempt,revision);
                    const auto proof=probe.prove_local_floor(parcel,revision);
                    sandbox::rpl::rf::witness("RF22B_NATIVE_END",parcel,sandbox::rpl::rf::proof_attempt,revision,
                        static_cast<int>(proof.status),proof.samples);
                    return proof;
                };
            state_->rpl_report=state_->rpl->step(0.05,rev,sample,swept,contact_sweep,local_floor);
            if(auto* t=sandbox::rpl::rf::trace();t&&t->live()){
                // Record effective native flags without changing the scheduler.
                if(t->tick==1||t->tick%20==0){
                    try{std::ostringstream f;f<<g2a_on<<'|'<<g2d_on<<'|'<<g2b_on<<'|'<<g2b_profile_on<<'|'<<g2c_on<<'|'<<g2c_profile_on<<'|'<<g2e_on<<'|'<<g2e_early_on<<'|'<<g2e_fair_on<<'|'<<g2e_profile_on<<'|'<<g2f_on<<'|'<<g2f_profile_on;t->emit("A",f.str());}catch(...){t->failed=true;}
                }
            }
            if(g2e_profile_on)
                state_->rpl->g2e_record_native_sdf(probe.sample_count()-g2e_samples_before);
            if(scout_substitute_enabled()){
                // R1 (experimental, default OFF): scout links own the transfer at resolved mouths.
                try{
                    sandbox::scout::scout_substitute_tick(twins_a()[this],*state_->rpl,probe,rev,subs_stats()[this]);
                }catch(const std::exception& e){subs_stats()[this].error=e.what();}
            }
            state_->rpl_pending_ns-=tick_ns;
            ++ticks;
        }
        state_->rpl_last_revision=rev;
        const auto ledger=state_->rpl->core().audit("hydro:water");
        d["ok"]=true;
        d["revision"]=static_cast<int64_t>(rev);
        d["ticks"]=static_cast<int64_t>(ticks);
        d["parcel_count"]=static_cast<int64_t>(
            state_->rpl->core().parcels().size());
        d["basin_count"]=static_cast<int64_t>(state_->rpl->basins().size());
        d["emitted_litres"]=static_cast<int64_t>(
            state_->rpl_report.motion.emission.emitted_litres);
        d["absorbed_litres"]=static_cast<int64_t>(
            state_->rpl_report.absorbed_litres);
        d["relay_litres"]=static_cast<int64_t>(state_->rpl_report.relayed_litres);
        d["topology_remap_litres"]=static_cast<int64_t>(state_->rpl_report.topology_remap_litres);
        d["relay_count"]=static_cast<int64_t>(state_->rpl_report.relayed);
        d["relay_attempts"]=static_cast<int64_t>(state_->rpl_report.relay_attempts);
        d["relay_geometry_cache_hits"]=static_cast<int64_t>(
            state_->rpl_report.relay_geometry_cache_hits);
        d["relay_external_cache_hits"]=static_cast<int64_t>(
            state_->rpl_report.relay_external_cache_hits);
        d["relay_index_builds"]=static_cast<int64_t>(state_->rpl_report.relay_index_builds);
        d["topology_index_builds"]=static_cast<int64_t>(state_->rpl_report.topology_index_builds);
        d["relay_remap_visits"]=static_cast<int64_t>(state_->rpl_report.remap_visits);
        d["relay_remap_pending"]=static_cast<int64_t>(state_->rpl_report.remap_pending);
        d["suspended"]=static_cast<int64_t>(
            state_->rpl_report.motion.suspended);
        d["terrain_conflicts"]=static_cast<int64_t>(
            state_->rpl_report.motion.terrain_conflicts);
        d["rf22a_contact_sweep_trials"]=static_cast<int64_t>(
            state_->rpl_report.motion.rf22a_contact_sweep_trials);
        d["rf22a_contact_sweep_accepted"]=static_cast<int64_t>(
            state_->rpl_report.motion.rf22a_contact_sweep_accepted);
        // RF22A observability: the public motion counter says how often the
        // independent certificate was reached, but previously collapsed
        // every refusal into Unknown. These reason counters do not change
        // its conservative verdict or any physical decision.
        const auto& contact_proofs=probe.rf22a_contact_proof_outcomes();
        d["rf22a_contact_proof_invalid"]=static_cast<int64_t>(contact_proofs[0]);
        d["rf22a_contact_proof_oversize_roi"]=static_cast<int64_t>(contact_proofs[1]);
        d["rf22a_contact_proof_tile_missing"]=static_cast<int64_t>(contact_proofs[2]);
        d["rf22a_contact_proof_tile_seam"]=static_cast<int64_t>(contact_proofs[3]);
        d["rf22a_contact_proof_not_resident_or_edited"]=static_cast<int64_t>(contact_proofs[4]);
        d["rf22a_contact_proof_clearance_rejected"]=static_cast<int64_t>(contact_proofs[5]);
        d["rf22a_contact_proof_free"]=static_cast<int64_t>(contact_proofs[6]);
        d["rf22b_floor_attempts"]=static_cast<int64_t>(state_->rpl_report.motion.rf22b_floor_attempts);
        d["rf22b_floor_accepted"]=static_cast<int64_t>(state_->rpl_report.motion.rf22b_floor_accepted);
        d["rf22b_floor_samples"]=static_cast<int64_t>(state_->rpl_report.motion.rf22b_floor_samples);
        d["rf22b_floor_deferred"]=static_cast<int64_t>(state_->rpl_report.motion.rf22b_floor_deferred);
        d["rf22b_floor_unknown"]=static_cast<int64_t>(state_->rpl_report.motion.rf22b_floor_unknown);
        d["rf22b_floor_body_unproved"]=static_cast<int64_t>(state_->rpl_report.motion.rf22b_floor_body_unproved);
        d["rf22b_floor_no_witness"]=static_cast<int64_t>(state_->rpl_report.motion.rf22b_floor_no_witness);
        const auto& floor_reasons=state_->rpl_report.motion.rf22b_floor_rejection_reasons;
        d["rf22b_floor_reject_vertical_cell"]=static_cast<int64_t>(floor_reasons[0]);
        d["rf22b_floor_reject_horizontal_cell"]=static_cast<int64_t>(floor_reasons[1]);
        d["rf22b_floor_reject_upper_band"]=static_cast<int64_t>(floor_reasons[2]);
        d["rf22b_floor_reject_no_crossing"]=static_cast<int64_t>(floor_reasons[3]);
        d["rf22b_floor_reject_bracket"]=static_cast<int64_t>(floor_reasons[4]);
        d["rf22b_floor_reject_derivative_unknown"]=static_cast<int64_t>(floor_reasons[5]);
        d["rf22b_floor_reject_invalid_vertical_gradient"]=static_cast<int64_t>(floor_reasons[6]);
        d["rf22b_floor_reject_shallow_slope"]=static_cast<int64_t>(floor_reasons[7]);
        d["rf22b_floor_reject_body_unproved"]=static_cast<int64_t>(floor_reasons[8]);
        d["g2a_fast_sweep_enabled"]=g2a_on;
        d["g2a_fast_sweep_trials"]=static_cast<int64_t>(
            state_->rpl_report.motion.fast_sweep_trials);
        d["g2a_fast_sweep_accepted"]=static_cast<int64_t>(
            state_->rpl_report.motion.fast_sweep_accepted);
        d["g2a_fast_sweep_fallbacks"]=static_cast<int64_t>(
            state_->rpl_report.motion.fast_sweep_fallbacks);
        d["g2a_fast_sweep_saved_checks"]=static_cast<int64_t>(
            state_->rpl_report.motion.fast_sweep_saved_body_probes);
        const auto& g2a_outcomes=probe.g2a_proof_outcomes();
        d["g2a_proof_invalid"]=static_cast<int64_t>(g2a_outcomes[0]);
        d["g2a_proof_large_roi"]=static_cast<int64_t>(g2a_outcomes[1]);
        d["g2a_proof_tile_missing"]=static_cast<int64_t>(g2a_outcomes[2]);
        d["g2a_proof_tile_seam"]=static_cast<int64_t>(g2a_outcomes[3]);
        d["g2a_proof_residency_missing"]=static_cast<int64_t>(g2a_outcomes[4]);
        d["g2a_proof_clearance_rejected"]=static_cast<int64_t>(g2a_outcomes[5]);
        d["g2a_proof_free"]=static_cast<int64_t>(g2a_outcomes[6]);
        d["g2a_proof_interpolations"]=static_cast<int64_t>(
            probe.g2a_proof_interpolations());
        const auto g2d=probe.g2d_counters();
        d["g2d_cache_requested"]=g2d_on;
        d["g2d_cache_enabled"]=g2d_active_any;
        d["g2d_screening_min_parcels"]=static_cast<int64_t>(sandbox::rpl::R9G2dActivationPolicy::kMinParcels);
        d["g2d_cache_lookups"]=static_cast<int64_t>(g2d.lookups);
        d["g2d_cache_hits"]=static_cast<int64_t>(g2d.hits);
        d["g2d_cache_misses"]=static_cast<int64_t>(g2d.misses);
        d["g2d_cache_proofs"]=static_cast<int64_t>(g2d.proofs);
        d["g2d_cache_fallbacks"]=static_cast<int64_t>(g2d.fallbacks);
        d["g2d_cache_stale"]=static_cast<int64_t>(g2d.stale_rejections);
        d["g2d_cache_invalidations"]=static_cast<int64_t>(g2d.invalidations);
        d["g2d_cache_evictions"]=static_cast<int64_t>(g2d.evictions);
        d["g2d_residency_checks"]=static_cast<int64_t>(g2d.residency_checks);
        d["g2d_residency_ns"]=static_cast<int64_t>(g2d.residency_check_ns);
        d["g2d_cell_attempts"]=static_cast<int64_t>(probe.g2d_cell_attempts());
        d["g2d_cell_proved"]=static_cast<int64_t>(probe.g2d_cell_proved());
        d["g2d_cell_rejected"]=static_cast<int64_t>(probe.g2d_cell_rejected());
        d["g2d_cell_tile_rejected"]=static_cast<int64_t>(
            probe.g2d_cell_tile_rejected());
        d["g2d_cell_raw_corners"]=static_cast<int64_t>(
            probe.g2d_cell_raw_corners());
        d["g2d_cell_budget_skips"]=static_cast<int64_t>(
            probe.g2d_cell_budget_skips());
        d["unknown"]=static_cast<int64_t>(state_->rpl_report.unknown);
        d["sdf_queries"]=static_cast<int64_t>(probe.sample_count());
        d["sdf_ms"]=probe.acquisition_ms();
        d["g20_residency_unknown_samples"]=static_cast<int64_t>(probe.unavailable_count());
        d["g20_probe_tile_hits"]=static_cast<int64_t>(probe.tile_hits());
        d["g20_probe_tiles"]=static_cast<int64_t>(probe.tile_count());
        if(ticks>0)for(const auto& parcel:state_->rpl->core().parcels())demand.predict(parcel);
        Array requests;
        for(const auto& [key,request]:demand.demands){
            (void)key;
            Dictionary entry;
            entry["point"]=Vector3(request.point.x,request.point.y,request.point.z);
            entry["center"]=Vector3(request.center.x,request.center.y,request.center.z);
            entry["missing"]=request.missing;entry["predicted"]=request.predicted;
            entry["reach_m"]=request.reach;
            requests.append(entry);
        }
        d["g20_halo_demands"]=requests;
        d["g20_halo_demand_deferred"]=static_cast<int64_t>(demand.deferred);
        d["stress_scale"]=state_->rpl->stress_scale();
        d["rpl3_step_ms"]=state_->rpl_report.total_ms;
        d["rpl3_motion_ms"]=state_->rpl_report.motion_ms;
        d["rpl3_absorber_survey_ms"]=state_->rpl_report.absorber_ms;
        d["rpl3_absorber_prepare_ms"]=state_->rpl_report.absorber_prepare_ms;
        d["rpl3_absorber_parcels_ms"]=state_->rpl_report.absorber_parcels_ms;
        d["rpl3_interface_ms"]=state_->rpl_report.interface_ms;
        d["rpl3_owner_turn_ms"]=state_->rpl_report.owner_turn_ms;
        d["rpl3_remap_ms"]=state_->rpl_report.remap_ms;
        d["rpl3_intake_contact_ms"]=state_->rpl_report.intake_contact_ms;
        d["rpl3_relay_ms"]=state_->rpl_report.relay_ms;
        d["rpl3_relay_external_ms"]=state_->rpl_report.relay_external_ms;
        d["rpl3_relay_geometry_lookup_ms"]=state_->rpl_report.relay_geometry_lookup_ms;
        d["rpl3_relay_geometry_proof_ms"]=state_->rpl_report.relay_geometry_proof_ms;
        d["rpl3_relay_external_lookup_ms"]=state_->rpl_report.relay_external_lookup_ms;
        d["rpl3_relay_external_proof_ms"]=state_->rpl_report.relay_external_proof_ms;
        d["rpl3_consolidate_ms"]=state_->rpl_report.consolidate_ms;
        d["rpl3_coalesced"]=static_cast<int64_t>(state_->rpl_report.coalesced);
        d["rpl3_subdivided"]=static_cast<int64_t>(state_->rpl_report.subdivided);
        d["g2f_enabled"]=g2f_on;
        d["g2f_profile_enabled"]=g2f_profile_on;
        if(g2f_profile_on){
            const auto& p=state_->rpl->g2f_profile();
            auto intake=[](const sandbox::rpl::ReservoirSystem::G2fIntakeProfile& a){
                Dictionary row;
                row["candidates"]=static_cast<int64_t>(a.candidates);
                row["dirty_or_material"]=static_cast<int64_t>(a.dirty_or_material);
                row["internal_excluded"]=static_cast<int64_t>(a.internal_excluded);
                row["legacy_rejected"]=static_cast<int64_t>(a.legacy_rejected);
                row["legacy_accepted"]=static_cast<int64_t>(a.legacy_accepted);
                row["limit_evaluations"]=static_cast<int64_t>(a.limit_evaluations);
                row["limit_avoidable"]=static_cast<int64_t>(a.limit_avoidable);
                row["probes"]=static_cast<int64_t>(a.probes);
                row["repeat_opportunities"]=static_cast<int64_t>(a.repeat_opportunities);
                row["reused_probes"]=static_cast<int64_t>(a.reused_probes);
                row["contact_limited"]=static_cast<int64_t>(a.contact_limited);
                row["residual_litres"]=static_cast<int64_t>(a.residual_litres);
                row["zero_headroom"]=static_cast<int64_t>(a.zero_headroom);
                row["accepted_events"]=static_cast<int64_t>(a.accepted_events);
                row["accepted_litres"]=static_cast<int64_t>(a.accepted_litres);
                row["contact_ms"]=a.contact_ms;row["absorb_ms"]=a.absorb_ms;
                for(std::size_t i=0;i<a.reasons.size();++i)
                    row[sandbox::rpl::g20_contact_names[i]]=static_cast<int64_t>(a.reasons[i]);
                return row;
            };
            Dictionary profile=intake(p.intake);
            profile["ticks"]=static_cast<int64_t>(p.ticks);
            profile["suspended"]=static_cast<int64_t>(p.suspended);
            profile["parcel_ticks"]=static_cast<int64_t>(p.parcel_ticks);
            profile["mobile_litre_ticks"]=static_cast<int64_t>(p.mobile_litre_ticks);
            profile["emitted_litres"]=static_cast<int64_t>(p.emitted_litres);
            profile["absorbed_litres"]=static_cast<int64_t>(p.absorbed_litres);
            profile["relay_litres"]=static_cast<int64_t>(p.relay_litres);
            profile["step_ms"]=p.step_ms;profile["absorber_ms"]=p.absorber_ms;
            profile["total_contact_ms"]=p.contact_ms;
            Dictionary owners;
            for(const auto& [id,a]:p.owners)owners[String::utf8(id.c_str())]=intake(a);
            profile["owners"]=owners;
            d["g2f_profile"]=profile;
        }
        d["g2e_enabled"]=g2e_on;
        d["g2e_early_enabled"]=g2e_early_on;
        d["g2e_profile_enabled"]=g2e_profile_on;
        d["g2e_fair_enabled"]=g2e_fair_on;
        if(g2e_profile_on){
            const auto& p=state_->rpl->g2e_profile();
            d["g2e_ticks_total"]=static_cast<int64_t>(p.ticks);
            d["g2e_fair_matched_owner_revisions_total"]=static_cast<int64_t>(p.fair_matched_owner_revisions);
            d["g2e_loan_possible_ticks_total"]=static_cast<int64_t>(p.loan_possible_ticks);
            d["g2e_loan_turns_total"]=static_cast<int64_t>(p.loan_turns);
            d["g2e_ordinary_demand_turns_total"]=static_cast<int64_t>(p.ordinary_demand_turns);
            d["g2e_loan_credit_violations_total"]=static_cast<int64_t>(p.loan_credit_violations);
            const auto& reasons=state_->rpl->survey_reasons();
            {const auto it=reasons.find("g2e4_ready_current_arrival_ticks");d["g2e_ready_current_arrival_ticks_total"]=static_cast<int64_t>(it==reasons.end()?0:it->second);}
            {const auto it=reasons.find("g2e4_veto_idle_cadence");d["g2e_veto_idle_cadence_total"]=static_cast<int64_t>(it==reasons.end()?0:it->second);}
            {const auto it=reasons.find("g2e4_veto_idle_full");d["g2e_veto_idle_full_total"]=static_cast<int64_t>(it==reasons.end()?0:it->second);}
            {const auto it=reasons.find("g2e4_veto_idle_demand");d["g2e_veto_idle_demand_total"]=static_cast<int64_t>(it==reasons.end()?0:it->second);}
            {const auto it=reasons.find("g2e4_veto_idle_region");d["g2e_veto_idle_region_total"]=static_cast<int64_t>(it==reasons.end()?0:it->second);}
            {const auto it=reasons.find("g2e4_veto_loan_mobile");d["g2e_veto_loan_mobile_total"]=static_cast<int64_t>(it==reasons.end()?0:it->second);}
            {const auto it=reasons.find("g2e4_veto_loan_protected");d["g2e_veto_loan_protected_total"]=static_cast<int64_t>(it==reasons.end()?0:it->second);}
            {const auto it=reasons.find("g2e4_veto_loan_credit");d["g2e_veto_loan_credit_total"]=static_cast<int64_t>(it==reasons.end()?0:it->second);}
            Array g2e_owners;
            for(const auto& [key,op]:state_->rpl->g2e_owner_profiles()){
                Dictionary row;
                row["id"]=String::utf8(key.first.c_str());
                row["revision"]=static_cast<int64_t>(key.second);
                row["ready_ticks"]=static_cast<int64_t>(op.ready_ticks);
                row["arrival_ticks"]=static_cast<int64_t>(op.arrival_ticks);
                row["loan_possible_ticks"]=static_cast<int64_t>(op.loan_possible_ticks);
                row["demand_ticks"]=static_cast<int64_t>(op.demand_ticks);
                row["ordinary_turns"]=static_cast<int64_t>(op.ordinary_turns);
                row["loan_turns"]=static_cast<int64_t>(op.loan_turns);
                row["wait_ticks"]=static_cast<int64_t>(op.wait_ticks);
                row["max_wait_ticks"]=static_cast<int64_t>(op.max_wait_ticks);
                row["pressure_events"]=static_cast<int64_t>(op.pressure_events);
                row["residual_litres"]=static_cast<int64_t>(op.residual_litres);
                row["publications"]=static_cast<int64_t>(op.publications);
                g2e_owners.append(row);
            }
            d["g2e_owners"]=g2e_owners;
            d["g2e_parcel_ticks_total"]=static_cast<int64_t>(p.parcel_ticks);
            d["g2e_mobile_litre_ticks_total"]=static_cast<int64_t>(p.mobile_litre_ticks);
            d["g2e_emitted_litres_total"]=static_cast<int64_t>(p.emitted_litres);
            d["g2e_absorbed_litres_total"]=static_cast<int64_t>(p.absorbed_litres);
            d["g2e_relay_litres_total"]=static_cast<int64_t>(p.relay_litres);
            d["g2e_contact_limited_events_total"]=static_cast<int64_t>(p.contact_limited_events);
            d["g2e_contact_residual_litres_total"]=static_cast<int64_t>(p.contact_residual_litres);
            d["g2e_target_limited_events_total"]=static_cast<int64_t>(p.target_limited_events);
            d["g2e_target_residual_litres_total"]=static_cast<int64_t>(p.target_residual_litres);
            d["g2e_ready_owner_ticks_total"]=static_cast<int64_t>(p.ready_owner_ticks);
            d["g2e_idle_owner_ticks_total"]=static_cast<int64_t>(p.idle_owner_ticks);
            d["g2e_idle_arrival_owner_ticks_total"]=static_cast<int64_t>(p.idle_arrival_owner_ticks);
            d["g2e_matched_owner_revisions_total"]=static_cast<int64_t>(p.matched_owner_revisions);
            d["g2e_predictive_turns_total"]=static_cast<int64_t>(p.predictive_turns);
            d["g2e_private_bands_total"]=static_cast<int64_t>(p.private_bands);
            d["g2e_early_eligible_total"]=static_cast<int64_t>(p.early_eligible);
            d["g2e_early_deferred_total"]=static_cast<int64_t>(p.early_deferred);
            d["g2e_early_publications_total"]=static_cast<int64_t>(p.early_publications);
            d["g2e_added_capacity_litres_total"]=static_cast<int64_t>(p.added_capacity_litres);
            d["g2e_prior_headroom_litres_total"]=static_cast<int64_t>(p.prior_headroom_litres);
            d["g2e_owner_sdf_calls_total"]=static_cast<int64_t>(p.owner_sdf_calls);
            d["g2e_native_sdf_calls_total"]=static_cast<int64_t>(p.native_sdf_calls);
            d["g2e_motion_ms_total"]=p.motion_ms;
            d["g2e_step_ms_total"]=p.step_ms;
            d["g2e_owner_turn_ms_total"]=p.owner_turn_ms;
            d["g2e_intake_ms_total"]=p.intake_ms;
        }
        d["g2b_enabled"]=g2b_on;
        d["g2b_profile_enabled"]=g2b_profile_on;
        if(g2b_profile_on){
            const auto& p=state_->rpl->g2b_profile();
            d["g2b_ticks_total"]=static_cast<int64_t>(p.ticks);
            d["g2b_scheduled_total"]=static_cast<int64_t>(p.scheduled);
            d["g2b_priority_turns_total"]=static_cast<int64_t>(p.priority_turns);
            d["g2b_normal_turns_total"]=static_cast<int64_t>(p.normal_turns);
            d["g2b_parcel_ticks_total"]=static_cast<int64_t>(p.parcel_ticks);
            d["g2b_small_ticks_total"]=static_cast<int64_t>(p.small_ticks);
            d["g2b_medium_ticks_total"]=static_cast<int64_t>(p.medium_ticks);
            d["g2b_large_ticks_total"]=static_cast<int64_t>(p.large_ticks);
            d["g2b_small_litre_ticks_total"]=static_cast<int64_t>(p.small_litre_ticks);
            d["g2b_medium_litre_ticks_total"]=static_cast<int64_t>(p.medium_litre_ticks);
            d["g2b_large_litre_ticks_total"]=static_cast<int64_t>(p.large_litre_ticks);
            d["g2b_relay_parcel_ticks_total"]=static_cast<int64_t>(p.relay_parcel_ticks);
            d["g2b_relay_small_ticks_total"]=static_cast<int64_t>(p.relay_small_ticks);
            d["g2b_eligible_small_ticks_total"]=static_cast<int64_t>(p.eligible_small_ticks);
            d["g2b_direct_births_total"]=static_cast<int64_t>(p.direct_births);
            d["g2b_emitted_litres_total"]=static_cast<int64_t>(p.emitted_litres);
            d["g2b_grown_litres_total"]=static_cast<int64_t>(p.grown_litres);
            d["g2b_relay_events_total"]=static_cast<int64_t>(p.relay_events);
            d["g2b_relay_litres_total"]=static_cast<int64_t>(p.relay_litres);
            d["g2b_remap_litres_total"]=static_cast<int64_t>(p.remap_litres);
            d["g2b_absorbed_litres_total"]=static_cast<int64_t>(p.absorbed_litres);
            d["g2b_attempts_total"]=static_cast<int64_t>(p.attempts);
            d["g2b_merges_total"]=static_cast<int64_t>(p.merges);
            d["g2b_splits_total"]=static_cast<int64_t>(p.splits);
            d["g2b_small_pair_merges_total"]=static_cast<int64_t>(p.small_pair_merges);
            d["g2b_volume_rejected_total"]=static_cast<int64_t>(p.volume_rejected);
            d["g2b_provenance_rejected_total"]=static_cast<int64_t>(p.provenance_rejected);
            d["g2b_motion_ms_total"]=p.motion_ms;
            d["g2b_consolidate_ms_total"]=p.consolidate_ms;
            d["g2b_step_ms_total"]=p.step_ms;
        }
        d["g2c_enabled"]=g2c_on;
        d["g2c_profile_enabled"]=g2c_profile_on;
        if(g2c_profile_on){
            const auto& m=state_->rpl->motion().g2c_merge_profile();
            const auto& c=state_->rpl->g2c_consolidate_profile();
            d["g2c_attempts_total"]=static_cast<int64_t>(m.attempts);
            d["g2c_merges_total"]=static_cast<int64_t>(m.accepted);
            d["g2c_bridge_attempts_total"]=static_cast<int64_t>(m.bridge_attempts);
            d["g2c_bridge_reads_total"]=static_cast<int64_t>(m.bridge_reads);
            d["g2c_sdf_reads_total"]=static_cast<int64_t>(m.sdf_reads);
            d["g2c_skips_total"]=static_cast<int64_t>(m.skips);
            d["g2c_skipped_bridge_reads_upper_total"]=static_cast<int64_t>(m.skipped_bridge_reads_upper);
            d["g2c_ticks_total"]=static_cast<int64_t>(c.ticks);
            d["g2c_scheduled_total"]=static_cast<int64_t>(c.scheduled);
            d["g2c_scheduler_attempts_total"]=static_cast<int64_t>(c.attempts);
            d["g2c_scheduler_merges_total"]=static_cast<int64_t>(c.accepted);
            d["g2c_splits_total"]=static_cast<int64_t>(c.splits);
            d["g2c_consolidate_ms_total"]=c.elapsed_ms;
        }
        d["rpl3_dirty_basins"]=static_cast<int64_t>(
            state_->rpl->pending_basins());
        d["rpl3_remapped_basins"]=static_cast<int64_t>(
            state_->rpl->remapped_basins());
        d["pending_ns"]=state_->rpl_pending_ns;
        d["ledger_exact"]=ledger.exact();
        return d;
    }catch(const std::exception &e) {
        last_error_=String::utf8(e.what());
        d["error"]=last_error_;
        return d;
    }
}
namespace {
std::map<const void*,sandbox::scout::Twin>& twins_b(){
    static std::map<const void*,sandbox::scout::Twin> m;
    return m;
}
std::set<const void*>& twins_b_frozen(){
    static std::set<const void*> s;
    return s;
}
}
Dictionary V3WorldSession::scout_twin_extrapolate(WorldBootstrap *world,double seconds,double every_s){
    Dictionary d;
    d["ok"]=false;
    if(!rpl2_enabled()||!world||!state_->bound_world||state_->bound_world!=world->get_instance_id()){
        d["error"]="rpl2 not enabled or world not bound";
        return d;
    }
    if(twins_b_frozen().count(this)){ d["error"]="already_extrapolated"; return d; }
    twins_b_frozen().insert(this);
    const auto rev=state_->core->revision();
    RevisionedVoxelProbe probe(world,rev);
    const auto rep=sandbox::scout::twin_extrapolate(twins_b()[this],probe,rev,seconds,every_s);
    d["ok"]=rep.ok;
    d["error"]=String::utf8(rep.error.c_str());
    Dictionary rates;
    for(const auto& [id,r]:rep.rate_lps) rates[String::utf8(id.c_str())]=r;
    d["rate_lps"]=rates;
    Array rows;
    for(const auto& r:rep.rows){
        Dictionary e;
        e["t_s"]=r.t_s;
        e["ledger_exact"]=r.ledger_exact;
        e["delivered_total"]=r.delivered_total;
        e["in_transit_total"]=r.in_transit_total;
        e["sink_received"]=r.sink_received;
        Array bs;
        for(const auto& b:r.basins){
            Array a;
            a.push_back(String::utf8(b.id.c_str()));
            a.push_back(b.headwater);
            a.push_back(b.twin_litres);
            a.push_back(b.twin_excess);
            a.push_back(b.twin_surface_y);
            bs.push_back(a);
        }
        e["basins"]=bs;
        rows.push_back(e);
    }
    d["rows"]=rows;
    return d;
}
namespace {
std::map<const void*,sandbox::scout::Twin>& twins_a(){
    static std::map<const void*,sandbox::scout::Twin> m;
    return m;
}
}
bool V3WorldSession::scout_substitute_enabled() const {
    // R0: the flag only reports intent; nothing changes behaviour yet (RPL keeps running).
    const char* f=std::getenv("SCOUT_SUBSTITUTE");
    return f&&f[0]=='1'&&f[1]==0;
}
Dictionary V3WorldSession::scout_snapshot(WorldBootstrap *world){
    // R0 snapshot for rendering/diagnostics: basin levels + links with polyline and rate.
    // Backed by the shadow twin (read-only w.r.t. the RPL).
    Dictionary d;
    d["ok"]=false;
    d["substitute_flag"]=scout_substitute_enabled();
    d["shadow_only"]=true;
    if(!rpl2_enabled()||!world||!state_->bound_world||state_->bound_world!=world->get_instance_id()){
        d["error"]="rpl2 not enabled or world not bound";
        return d;
    }
    const auto rev=state_->core->revision();
    RevisionedVoxelProbe probe(world,rev);
    auto& tw=twins_a()[this];
    tw.with_paths=true;
    const auto rep=sandbox::scout::twin_step(tw,*state_->rpl,probe,rev);
    tw.with_paths=false;
    d["ok"]=rep.ok;
    d["error"]=String::utf8(rep.error.c_str());
    d["sim_s"]=rep.sim_s;
    d["ledger_exact"]=rep.ledger_exact;
    Array bs;
    for(const auto& b:rep.basins){
        Dictionary e;
        e["id"]=String::utf8(b.id.c_str());
        e["litres"]=b.twin_litres;
        e["excess"]=b.twin_excess;
        e["surface_y"]=b.twin_surface_y;
        bs.push_back(e);
    }
    d["basins"]=bs;
    Array ls;
    for(const auto& l:rep.links){
        Dictionary e;
        e["mouth"]=String::utf8(l.mouth.c_str());
        e["receiver"]=String::utf8(l.receiver.c_str());
        e["state"]=l.state;
        e["rate_lps"]=l.rate_lps;
        e["flight_lps"]=l.flight_lps;
        e["h_m"]=l.diag_h_m;
        e["sill_y"]=l.diag_sill_y;
        e["src_y"]=l.diag_src_y;
        e["recv_y"]=l.diag_recv_y;
        e["in_transit"]=l.in_transit;
        e["transit_s"]=l.transit_s;
        e["length_m"]=l.length_m;
        PackedVector3Array pts;
        for(const auto& p:l.polyline) pts.push_back(Vector3(static_cast<float>(p.x),static_cast<float>(p.y),static_cast<float>(p.z)));
        e["polyline"]=pts;
        ls.push_back(e);
    }
    d["links"]=ls;
    {
        Array pl;
        for(const auto& line:tw.pit_log) pl.push_back(String::utf8(line.c_str()));
        d["pits"]=pl;
        d["pit_runs"]=static_cast<int64_t>(tw.pit_runs);
        d["merges"]=static_cast<int64_t>(tw.merges);
        {
            Array rl;
            for(const auto& line:tw.rebuild_log) rl.push_back(String::utf8(line.c_str()));
            d["rebuild_log"]=rl;
            d["rebuild_n"]=static_cast<int64_t>(tw.rebuild_n);
            d["blocked_rims"]=static_cast<int64_t>(tw.blocked_rims.size());
            d["delayed_n"]=static_cast<int64_t>(tw.delayed.size());
            Array vis;
            for(const auto& rid:tw.basin_ids)
                vis.push_back(String::utf8((rid+"|"+(tw.absorbed.count(rid)?"ABSORBED|":"rpl|")+sandbox::scout::visual_why(tw,rid)).c_str()));
            for(const auto& [rid,pt]:tw.absorbed)
                if(std::find(tw.basin_ids.begin(),tw.basin_ids.end(),rid)==tw.basin_ids.end())
                    vis.push_back(String::utf8((rid+"|ABSORBED|"+sandbox::scout::visual_why(tw,rid)).c_str()));
            for(const auto& [sid,pt]:tw.scout_points)
                vis.push_back(String::utf8((sid+"|scout|"+sandbox::scout::visual_why(tw,sid)).c_str()));
            d["vis"]=vis;
            Array ops;
            for(const auto& [oid,o]:state_->rpl->core().openings())
                ops.push_back(String::utf8((oid+"|st="+std::to_string(static_cast<int>(o.state))+"|"+o.geometry.source).c_str()));
            d["ops"]=ops;
        }
        d["pit_ms"]=tw.pit_ms;
    }
    {
        const auto& st=subs_stats()[this];
        Dictionary e;
        e["ticks"]=static_cast<int64_t>(st.ticks);
        e["managed"]=static_cast<int64_t>(st.managed);
        e["unmanaged"]=static_cast<int64_t>(st.unmanaged);
        e["debit_req"]=static_cast<int64_t>(st.debit_req);
        e["debit_ok"]=static_cast<int64_t>(st.debit_ok);
        e["credit_req"]=static_cast<int64_t>(st.credit_req);
        e["credit_ok"]=static_cast<int64_t>(st.credit_ok);
        e["flushed_credit"]=static_cast<int64_t>(st.flushed_credit);
        e["fixed_draw"]=static_cast<int64_t>(st.fixed_draw);
        e["inbox_litres"]=static_cast<int64_t>(st.inbox_litres);
        e["go_debit"]=static_cast<int64_t>(st.go_debit);
        e["go_total"]=st.go_total;
        e["lost_litres"]=st.lost_litres;
        e["mismatch_max_l"]=st.mismatch_max_l;
        e["mismatch_sum_l"]=st.mismatch_sum_l;
        e["graph_ledger_exact"]=st.ledger_exact;
        e["rpl_ledger_exact"]=st.rpl_ledger_exact;
        e["error"]=String::utf8(st.error.c_str());
        d["sub"]=e;
    }
    return d;
}
Dictionary V3WorldSession::scout_twin_step(WorldBootstrap *world){
    // Shadow twin: persistent scout graph fed only by RPL inflow; never writes to the RPL.
    auto& twins=twins_a();
    Dictionary d;
    d["ok"]=false;
    if(!rpl2_enabled()||!world||!state_->bound_world||
       state_->bound_world!=world->get_instance_id()){
        d["error"]="rpl2 not enabled or world not bound";
        return d;
    }
    const auto rev=state_->core->revision();
    RevisionedVoxelProbe probe(world,rev);
    const auto rep=sandbox::scout::twin_step(twins[this],*state_->rpl,probe,rev);
    {   // twin B: same inputs, used only for offline extrapolation (frozen once extrapolated)
        if(!twins_b_frozen().count(this)) { twins_b()[this].terminal_sink=true; } if(!twins_b_frozen().count(this)) (void)sandbox::scout::twin_step(twins_b()[this],*state_->rpl,probe,rev);
    }
    d["ok"]=rep.ok;
    d["error"]=String::utf8(rep.error.c_str());
    d["rebuilt"]=rep.rebuilt;
    d["rebuild_reason"]=String::utf8(rep.rebuild_reason.c_str());
    d["mouths_loaded"]=static_cast<int64_t>(rep.mouths_loaded);
    d["pending"]=static_cast<int64_t>(rep.pending);
    d["openings_total"]=static_cast<int64_t>(rep.openings_total);
    d["ledger_exact"]=rep.ledger_exact;
    d["sim_s"]=rep.sim_s;
    d["dt_s"]=rep.dt_s;
    d["twin_now_s"]=rep.twin_now_s;
    d["step_ms"]=rep.step_ms;
    d["sdf_queries"]=static_cast<int64_t>(rep.sdf_queries);
    d["injected_total"]=rep.injected_total;
    Array bs;
    for(const auto& b:rep.basins){
        Dictionary e;
        e["id"]=String::utf8(b.id.c_str());
        e["headwater"]=b.headwater;
        e["twin_litres"]=b.twin_litres;
        e["twin_excess"]=b.twin_excess;
        e["twin_surface_y"]=b.twin_surface_y;
        e["rpl_litres"]=b.rpl_litres;
        e["rpl_surface_y"]=b.rpl_surface_y;
        bs.push_back(e);
    }
    d["basins"]=bs;
    Array ls;
    for(const auto& l:rep.links){
        Dictionary e;
        e["mouth"]=String::utf8(l.mouth.c_str());
        e["receiver"]=String::utf8(l.receiver.c_str());
        e["debited"]=l.debited;
        e["delivered"]=l.delivered;
        e["in_transit"]=l.in_transit;
        e["transit_s"]=l.transit_s;
        e["channel_cap_lps"]=l.channel_cap_lps;
        ls.push_back(e);
    }
    d["links"]=ls;
    return d;
}
Dictionary V3WorldSession::scout_shadow_probe(WorldBootstrap *world) const {
    Dictionary d;
    d["ok"]=false;
    if(!rpl2_enabled()||!world||!state_->bound_world||
       state_->bound_world!=world->get_instance_id()){
        d["error"]="rpl2 not enabled or world not bound";
        return d;
    }
    const auto rev=state_->core->revision();
    RevisionedVoxelProbe probe(world,rev);
    const auto rep=sandbox::scout::run_shadow(*state_->rpl,probe,rev);
    d["ok"]=rep.ok;
    d["error"]=String::utf8(rep.error.c_str());
    d["revision"]=static_cast<int64_t>(rep.revision);
    d["basins"]=static_cast<int64_t>(rep.basins);
    d["skipped_fixed_head"]=static_cast<int64_t>(rep.skipped_fixed_head);
    d["mouths_total"]=static_cast<int64_t>(rep.mouths_total);
    d["mouths_loaded"]=static_cast<int64_t>(rep.mouths_loaded);
    d["skipped_invalid"]=static_cast<int64_t>(rep.skipped_invalid);
    d["unresolved_scouts"]=static_cast<int64_t>(rep.unresolved_scouts);
    d["sdf_queries"]=static_cast<int64_t>(rep.forwarded_queries);
    d["unknown_answers"]=static_cast<int64_t>(rep.unknown_answers);
    d["scout_steps"]=static_cast<int64_t>(rep.total_steps);
    d["elapsed_ms"]=rep.elapsed_ms;
    Array mouths;
    for(const auto& m:rep.mouths){
        Dictionary e;
        e["id"]=String::utf8(m.id.c_str());
        e["source"]=String::utf8(m.source.c_str());
        e["rpl_receiver"]=String::utf8(m.rpl_receiver.c_str());
        e["scout_receiver"]=String::utf8(m.scout_receiver.c_str());
        e["scout_state"]=String::utf8(m.scout_state.c_str());
        e["linked"]=m.linked;
        e["scout_sink"]=m.scout_sink;
        e["receiver_match"]=m.receiver_match;
        e["transit_s"]=m.transit_s;
        e["length_m"]=m.length_m;
        e["min_width_m"]=m.min_width_m;
        e["sill_m"]=m.sill_m;
        e["sdf_queries"]=static_cast<int64_t>(m.sdf_queries);
        e["steps"]=static_cast<int64_t>(m.steps);
        e["rpl_path_points"]=static_cast<int64_t>(m.rpl_path_points);
        e["note"]=String::utf8(m.note.c_str());
        e["law_kind"]=String::utf8(m.law_kind.c_str());
        e["law_area_m2"]=m.law_area_m2;
        e["law_coefficient"]=m.law_coefficient;
        e["law_max_lps"]=m.law_max_lps;
        e["pred_law_lps"]=m.pred_law_lps;
        e["rpl_head_above_sill_m"]=m.rpl_head_above_sill_m;
        e["pred_weir_lps"]=m.pred_weir_lps;
        e["pred_channel_lps"]=m.pred_channel_lps;
        e["pred_rate_lps"]=m.pred_rate_lps;
        e["weir_width_m"]=m.weir_width_m;
        e["rpl_len_m"]=m.rpl_len_m;
        e["end_dist_m"]=m.end_dist_m;
        e["scout_to_rpl_mean"]=m.scout_to_rpl_mean;
        e["scout_to_rpl_max"]=m.scout_to_rpl_max;
        e["rpl_to_scout_mean"]=m.rpl_to_scout_mean;
        e["rpl_to_scout_max"]=m.rpl_to_scout_max;
        e["rpl_end"]=Vector3(m.rpl_end.x,m.rpl_end.y,m.rpl_end.z);
        e["scout_end"]=Vector3(m.scout_end.x,m.scout_end.y,m.scout_end.z);
        e["basin_top_y"]=m.basin_top_y;
        e["shadow_surface_y"]=m.shadow_surface_y;
        e["throat"]=Vector3(m.throat.x,m.throat.y,m.throat.z);
        e["outward"]=Vector3(m.outward.x,m.outward.y,m.outward.z);
        Array pl;
        for(std::size_t i=0;i<m.polyline.size()&&i<256;++i)
            pl.push_back(Vector3(m.polyline[i].x,m.polyline[i].y,m.polyline[i].z));
        e["polyline"]=pl;
        mouths.push_back(e);
    }
    d["mouths"]=mouths;
    Array sweep;
    for(const auto& row:rep.sweep){
        Dictionary r;
        r["friction"]=row.friction;
        r["retention"]=row.retention;
        Array ms;
        for(const auto& m:row.mouths){
            Dictionary e;
            e["id"]=String::utf8(m.id.c_str());
            e["receiver"]=String::utf8(m.receiver.c_str());
            e["transit_s"]=m.transit_s;
            e["length_m"]=m.length_m;
            ms.push_back(e);
        }
        r["mouths"]=ms;
        sweep.push_back(r);
    }
    d["sweep"]=sweep;
    return d;
}
PackedFloat32Array V3WorldSession::rpl3_batch_probe(
        WorldBootstrap *world,const PackedVector3Array &points) const {
    PackedFloat32Array results;
    if(!rpl2_enabled()||!world||!state_->bound_world||
       state_->bound_world!=world->get_instance_id()||
       points.size()>16384)return results;
    const auto rev=state_->core->revision();
    RevisionedVoxelProbe batch(world,rev);
    for(int i=0;i<points.size();++i){
        const auto p=points[i];
        double sdf=0;
        const bool known=batch.sample(
            {p.x,p.y,p.z},rev,sdf);
        results.append(known?static_cast<float>(sdf):
            std::numeric_limits<float>::quiet_NaN());
    }
    return results;
}
Dictionary V3WorldSession::rpl3_surface_cells(const String &owner) const {
    Dictionary result;
    result["known"]=false;
    if(!rpl2_enabled())return result;
    try {
        const auto& simulation=*state_->rpl;
        const auto id=std::string(owner.utf8().get_data());
        const auto found=simulation.basins().find(id);
        if(found==simulation.basins().end()){
            if(scout_substitute_enabled()&&id.rfind("scout:",0)==0){
                const auto& twin=twins_a()[this];
                if(const auto ov=sandbox::scout::visual_override(twin,id,0.0)){
                    Array coords;
                    const std::size_t cap=16384;
                    const auto n=std::min<std::size_t>(ov->cells.size(),cap);
                    for(std::size_t i=0;i<n;++i)coords.push_back(Vector2(ov->cells[i].first,ov->cells[i].second));
                    result["known"]=true;
                    result["owner"]=owner;
                    result["head_m"]=ov->head_m;
                    result["revision"]=static_cast<int64_t>(0);
                    result["spacing_m"]=ov->spacing_m;
                    result["g20_adaptive"]=false;
                    result["capacity_knots"]=static_cast<int64_t>(0);
                    result["surface_generation"]=static_cast<int64_t>(0);
                    result["cells"]=coords;
                    result["truncated"]=ov->cells.size()>n;
                    result["graph_visual"]=true;
                }
            }
            return result;
        }
        const auto& b=found->second;
        const auto& reservoir=simulation.core().reservoir(id);
        // A remote edit does not invalidate this local mesh. A genuinely
        // intersecting edit explicitly marks the basin dirty until surveyed.
        if(scout_substitute_enabled()&&twins_a()[this].absorbed.count(id))
            return result;  // absorbed into a scout body: the RPL pool must not be drawn as a second layer
        if(b.geometry.slices.empty() || simulation.basin_dirty(id))
            return result;
        double head=reservoir.head();
        if(scout_substitute_enabled()){
            const auto& twin=twins_a()[this];
            if(const auto ov=sandbox::scout::visual_override(twin,id,head)){
                Array coords;
                const std::size_t cap=16384;
                const auto n=std::min<std::size_t>(ov->cells.size(),cap);
                for(std::size_t i=0;i<n;++i)coords.push_back(Vector2(ov->cells[i].first,ov->cells[i].second));
                result["known"]=true;
                result["owner"]=owner;
                result["head_m"]=ov->head_m;
                result["revision"]=static_cast<int64_t>(b.revision);
                result["spacing_m"]=ov->spacing_m;
                result["g20_adaptive"]=b.g20.initialized;
                result["capacity_knots"]=static_cast<int64_t>(b.geometry.capacity.size());
                result["surface_generation"]=static_cast<int64_t>(b.surface_generation);
                result["cells"]=coords;
                result["truncated"]=ov->cells.size()>n;
                result["graph_visual"]=true;
                return result;
            }
        }
        const sandbox::fluids::DomainFootprint *footprint=nullptr;
        for(const auto& layer:b.geometry.slices){
            footprint=&layer;
            if(layer.head+1e-6>=head)break;
        }
        if(!footprint)return result;
        Array coords;
        const auto max_cells=std::min<std::size_t>(
            footprint->centers_xz.size(),4096);
        for(std::size_t i=0;i<max_cells;++i)
            coords.push_back(Vector2(footprint->centers_xz[i].first,
                                     footprint->centers_xz[i].second));
        result["known"]=true;
        result["owner"]=owner;
        result["head_m"]=head;
        result["revision"]=static_cast<int64_t>(b.revision);
        result["spacing_m"]=b.spacing_m;
        result["g20_adaptive"]=b.g20.initialized;
        result["capacity_knots"]=static_cast<int64_t>(b.geometry.capacity.size());
        result["surface_generation"]=static_cast<int64_t>(b.surface_generation);
        result["cells"]=coords;
        result["truncated"]=footprint->centers_xz.size()>max_cells;
        return result;
    }catch(const std::exception &e) {
        result["error"]=String::utf8(e.what());
        return result;
    }
}
static Dictionary g20_cut_dictionary(const sandbox::rpl::r14::G20Diagnostic& cut){
    Dictionary d;
    d["initialized"]=cut.initialized;d["minimum_used"]=cut.minimum_used;
    d["seed_reason"]=String::utf8(cut.seed_reason.c_str());
    d["state"]=String::utf8(cut.state.c_str());
    d["anchor"]=Vector3(cut.anchor.x,cut.anchor.y,cut.anchor.z);
    d["floor_m"]=cut.floor_m;d["target_m"]=cut.floor_m+cut.target_cm*0.01;
    d["target_cm"]=cut.target_cm;d["increment_cm"]=cut.increment_cm;
    d["closed_cm"]=cut.closed_cm;d["open_cm"]=cut.open_cm;
    d["local_partition_cm"]=cut.local_cm;
    d["virtual_partition"]=cut.virtual_partition;
    d["virtual_face_count"]=static_cast<int64_t>(cut.virtual_faces);
    d["closed_m"]=cut.floor_m+cut.closed_cm*0.01;
    if(cut.open_cm>=0)d["open_m"]=cut.floor_m+cut.open_cm*0.01;
    d["bracket_refined"]=cut.refined;
    d["certified_top_m"]=cut.certified_top_m;
    d["capacity_litres"]=static_cast<int64_t>(cut.capacity_litres);
    d["capacity_certified_litres"]=static_cast<int64_t>(cut.capacity_litres);
    d["capacity_investigated_litres"]=static_cast<int64_t>(cut.investigated_capacity_litres);
    d["capacity_operational_litres"]=static_cast<int64_t>(cut.operational_capacity_litres);
    d["capacity_limit_state"]=String::utf8(cut.capacity_limit_state.c_str());
    d["physical_sill_capacity_litres"]=static_cast<int64_t>(cut.physical_sill_capacity_litres);
    d["containment_closed_proven"]=cut.containment_closed_proven;
    d["physical_sill"]=cut.physical_sill;
    if(cut.physical_sill)d["physical_sill_m"]=cut.physical_sill_m;
    d["horizontal_spacing_m"]=sandbox::rpl::r14::g20_horizontal_spacing;
    d["horizontal_edge_step_m"]=cut.fine_horizontal_edges?0.025:0.0625;
    d["vertical_band_max_m"]=0.10;
    d["numeric_bracket_cm"]=1;
    d["physical_precision_cm_proven"]=false;
    d["rectangle_radius_cells"]=cut.radius;
    d["rectangle_radius_m"]=cut.radius*sandbox::rpl::r14::g20_horizontal_spacing;
    d["frontier_expansions"]=static_cast<int64_t>(cut.frontier_expansions);
    d["capacity_expansions"]=static_cast<int64_t>(cut.expansions);
    d["trial_starts"]=static_cast<int64_t>(cut.starts);
    d["attempts"]=static_cast<int64_t>(cut.attempts);
    d["visited_nodes"]=static_cast<int64_t>(cut.nodes);
    d["work_pages"]=static_cast<int64_t>(cut.work_pages);
    d["work_page_migrations"]=static_cast<int64_t>(cut.work_page_migrations);
    d["partition_migrating"]=cut.partition_migrating;
    d["owner_recovery"]=cut.owner_recovery;
    d["owner_upper_cm"]=cut.owner_upper_cm;
    d["owner_contact_cuts"]=static_cast<int64_t>(cut.owner_contact_cuts);
    d["owner_lookups"]=static_cast<int64_t>(cut.owner_lookups);
    d["owner_path_proved"]=cut.owner_path_proved;
    d["owner_contact_known"]=cut.owner_contact_known;
    d["owner_passage_m"]=cut.owner_passage_m;
    d["owner_witness_count"]=static_cast<int64_t>(cut.owner_witness_count);
    d["owner_witness_cursor"]=static_cast<int64_t>(cut.owner_witness_cursor);
    Array wet_receipts;
    for(const auto& w:cut.local_wet){
        Dictionary e;
        e["owner"]=String::utf8(w.owner.c_str());e["state"]=String::utf8(w.state.c_str());
        e["focus"]=Vector3(w.focus.x,w.focus.y,w.focus.z);
        e["from"]=Vector3(w.from.x,w.from.y,w.from.z);e["to"]=Vector3(w.to.x,w.to.y,w.to.z);
        e["ceiling_m"]=w.ceiling;e["passage_upper_m"]=w.passage_upper;
        e["section_radius_lower_m"]=w.section_radius;e["endpoints_selected"]=w.endpoints_selected;
        e["revision"]=static_cast<int64_t>(w.revision);
        e["self_generation"]=static_cast<int64_t>(w.self_generation);
        e["other_generation"]=static_cast<int64_t>(w.other_generation);
        e["probes"]=static_cast<int64_t>(w.probes);
        e["active_focus"]=Vector3(w.active_focus.x,w.active_focus.y,w.active_focus.z);
        e["focus_count"]=static_cast<int64_t>(w.focus_count);
        e["focus_cursor"]=static_cast<int64_t>(w.focus_cursor);
        e["endpoint_probes"]=static_cast<int64_t>(w.endpoint_probes);
        e["missing_self"]=static_cast<int64_t>(w.missing_self);
        e["missing_other"]=static_cast<int64_t>(w.missing_other);
        e["fast_turns"]=static_cast<int64_t>(w.fast_turns);e["fallback_turns"]=static_cast<int64_t>(w.fallback_turns);
        e["fast_probes"]=static_cast<int64_t>(w.fast_probes);e["fallback_probes"]=static_cast<int64_t>(w.fallback_probes);
        e["proof_kind"]=String::utf8(w.proof_kind.c_str());
        Array path;for(const auto& p:w.path)path.push_back(Vector3(p.x,p.y,p.z));
        e["path"]=path;wet_receipts.push_back(e);
    }
    d["local_wet_receipts"]=wet_receipts;
    if(cut.joint){
        const auto& j=*cut.joint;
        Dictionary q;q["target_owner"]=String::utf8(j.target.c_str());q["state"]=String::utf8(j.state.c_str());
        q["mass_litres"]=static_cast<int64_t>(j.mass);q["capacity_litres"]=static_cast<int64_t>(j.capacity);
        q["retention_litres"]=static_cast<int64_t>(j.retention);q["displaced_litres"]=static_cast<int64_t>(j.displaced);
        q["imported_cells"]=static_cast<int64_t>(j.imported);q["reused_cells"]=static_cast<int64_t>(j.reused);
        q["rejected_cells"]=static_cast<int64_t>(j.rejected);q["coverage_self"]=static_cast<int64_t>(j.coverage_self);
        q["coverage_other"]=static_cast<int64_t>(j.coverage_other);q["internal_mouths"]=static_cast<int64_t>(j.internal_mouths);
        q["common_head_m"]=j.common_head;
        q["reject_outside"]=static_cast<int64_t>(j.reject_outside);
        q["reject_connector"]=static_cast<int64_t>(j.reject_connector);
        q["reject_owner"]=static_cast<int64_t>(j.reject_owner);
        q["import_bent"]=static_cast<int64_t>(j.import_bent);
        q["coverage_missing_cell_valid"]=j.coverage_missing_cell_valid;
        if(j.coverage_missing_cell_valid){
            q["coverage_missing_owner"]=String::utf8(j.coverage_missing_owner.c_str());
            q["coverage_anchor_x_m"]=j.coverage_anchor_x;q["coverage_anchor_z_m"]=j.coverage_anchor_z;
            q["coverage_missing_old_x_m"]=j.coverage_missing_old_x;q["coverage_missing_old_y_m"]=j.coverage_missing_old_y;
            q["coverage_missing_old_z_m"]=j.coverage_missing_old_z;
            q["coverage_missing_support_x_m"]=j.coverage_missing_support_x;
            q["coverage_missing_support_y_m"]=j.coverage_missing_support_y;
            q["coverage_missing_support_z_m"]=j.coverage_missing_support_z;
            q["coverage_missing_overlap_low_m"]=j.coverage_missing_overlap_low;
            q["coverage_missing_overlap_high_m"]=j.coverage_missing_overlap_high;
            q["coverage_missing_candidate_head_m"]=j.coverage_missing_candidate_head;
            q["coverage_missing_key_x"]=j.coverage_missing_key_x;q["coverage_missing_key_z"]=j.coverage_missing_key_z;
            q["coverage_missing_old_layer"]=static_cast<int64_t>(j.coverage_missing_old_layer);
            q["coverage_missing_old_cell"]=static_cast<int64_t>(j.coverage_missing_old_cell);
            q["coverage_missing_new_layer"]=static_cast<int64_t>(j.coverage_missing_new_layer);
            q["coverage_missing_subarea"]=static_cast<int64_t>(j.coverage_missing_subarea);
            Array candidate_keys,present_keys;
            for(const auto& key:j.coverage_missing_candidate_keys){
                Array item;item.push_back(key.first);item.push_back(key.second);
                candidate_keys.push_back(item);
            }
            for(const auto& key:j.coverage_missing_present_keys){
                Array item;item.push_back(key.first);item.push_back(key.second);
                present_keys.push_back(item);
            }
            q["coverage_missing_candidate_keys"]=candidate_keys;
            q["coverage_missing_present_keys"]=present_keys;
            q["coverage_missing_layer_cells"]=static_cast<int64_t>(j.coverage_missing_layer_cells);
            q["coverage_candidate_slices"]=static_cast<int64_t>(j.coverage_candidate_slices);
            q["coverage_candidate_cells"]=static_cast<int64_t>(j.coverage_candidate_cells);
            q["coverage_candidate_capacity_points"]=static_cast<int64_t>(j.coverage_candidate_capacity_points);
        }
        d["joint_reconstruction"]=q;
    }
    if(cut.owner_boundary){
        const auto& face=*cut.owner_boundary;
        Dictionary hit;hit["owner"]=String::utf8(face.owner.c_str());
        hit["revision"]=static_cast<int64_t>(face.revision);
        hit["generation"]=static_cast<int64_t>(face.generation);
        hit["target"]=Vector3(face.target.x,face.target.y,face.target.z);
        hit["low_m"]=face.low;hit["high_m"]=face.high;hit["head_m"]=face.head;
        hit["bottom_m"]=face.bottom;hit["retained_top_m"]=face.retained_top;
        hit["prism_overlap"]=face.prism_overlap;hit["usable"]=face.usable;
        d["owner_boundary"]=hit;
    }
    Dictionary frontier;
    frontier["pages"]=static_cast<int64_t>(cut.horizontal_pages);
    frontier["edges_admitted"]=static_cast<int64_t>(cut.horizontal_edges);
    frontier["waves"]=static_cast<int64_t>(cut.horizontal_waves);
    frontier["remaining"]=static_cast<int64_t>(cut.frontier_remaining);
    frontier["examined"]=static_cast<int64_t>(cut.frontier_examined);
    frontier["admission_remaining"]=static_cast<int64_t>(cut.frontier_admission_remaining);
    frontier["parked_nodes"]=static_cast<int64_t>(cut.parked_nodes);
    frontier["exhaustions"]=static_cast<int64_t>(cut.frontier_exhaustions);
    frontier["directed_cuts"]=static_cast<int64_t>(cut.directed_frontier_cuts);
    frontier["hint_cm"]=cut.frontier_hint_cm;
    frontier["resumes"]=static_cast<int64_t>(cut.frontier_resumes);
    frontier["rebases"]=static_cast<int64_t>(cut.frontier_rebases);
    frontier["reject_short"]=static_cast<int64_t>(cut.exterior_short);
    frontier["reject_solid"]=static_cast<int64_t>(cut.exterior_solid);
    frontier["reject_floor"]=static_cast<int64_t>(cut.exterior_floor);
    frontier["reject_crest"]=static_cast<int64_t>(cut.exterior_crest);
    frontier["reject_drop"]=static_cast<int64_t>(cut.exterior_drop);
    frontier["accepted"]=static_cast<int64_t>(cut.exterior_accepted);
    frontier["mixed_drop_trial"]=cut.mixed_drop_trial;
    frontier["mixed_drop_guard_limited"]=cut.mixed_drop_guard_limited;
    frontier["mixed_drop_candidates"]=static_cast<int64_t>(cut.mixed_drop_candidates);
    frontier["mixed_drop_peer_rejected"]=static_cast<int64_t>(cut.mixed_drop_peer_rejected);
    frontier["mixed_drop_profile_rejected"]=static_cast<int64_t>(cut.mixed_drop_profile_rejected);
    Array reject_notes;
    for(const auto& note:cut.exterior_rejections){
        Dictionary entry;entry["at"]=Vector3(note.at.x,note.at.y,note.at.z);
        entry["reason"]=note.no_floor?"FLOOR_NOT_FOUND_WITHIN_4M":"BLOCKED_PROJECTED_ROUTE";
        entry["measured_crest_m"]=note.measured_crest;reject_notes.push_back(entry);
    }
    frontier["rejection_sites"]=reject_notes;
    frontier["candidate_priority_base"]=static_cast<int64_t>(cut.exterior_priority_base);
    Array candidate_order;
    for(const auto& note:cut.exterior_candidate_order){
        Dictionary entry;entry["rank"]=static_cast<int64_t>(note.rank);
        entry["frontier_index"]=static_cast<int64_t>(note.frontier_index);
        entry["parent_points"]=static_cast<int64_t>(note.parent_points);
        entry["start"]=Vector3(note.start.x,note.start.y,note.start.z);
        entry["end"]=Vector3(note.end.x,note.end.y,note.end.z);
        entry["high_y_m"]=note.high_y;entry["endpoint_y_m"]=note.endpoint_y;
        entry["descending"]=note.descending;
        entry["has_sill_reference"]=std::isfinite(note.reference_distance);
        entry["reference_distance_cm"]=std::isfinite(note.reference_distance)?note.reference_distance:-1.0;
        candidate_order.push_back(entry);
    }
    frontier["candidate_order"]=candidate_order;
    d["horizontal_frontier"]=frontier;
    d["structural_limit"]=cut.structural_limit;
    d["investigated_capacity_litres"]=static_cast<int64_t>(cut.investigated_capacity_litres);
    d["investigated_top_m"]=cut.investigated_top_m;
    d["queued_nodes"]=static_cast<int64_t>(cut.queue);
    d["geometric_steps"]=static_cast<int64_t>(cut.steps);
    d["sdf_queries"]=static_cast<int64_t>(cut.queries);
    d["cache_hits"]=static_cast<int64_t>(cut.cache_hits);
    d["work_ms"]=cut.work_ms;d["started_sim_s"]=cut.started_sim_s;
    Array history;
    for(const auto& c:cut.cuts){
        Dictionary row;
        row["cm"]=c.cm;row["increment_cm"]=c.increment_cm;
        row["closed_cm"]=c.closed_cm;row["open_cm"]=c.open_cm;
        row["local_partition_cm"]=c.local_cm;
        row["state"]=String::utf8(sandbox::rpl::r14::g20_verdict_name(c.verdict));
        history.push_back(row);
    }
    d["cuts"]=history;
    return d;
}
Dictionary V3WorldSession::rfc123_status(bool seal) const {
    Dictionary d;
    auto* t=sandbox::rpl::rf::trace();
    d["enabled"]=t!=nullptr;
    if(t){
        if(seal&&!t->finished){if(rpl2_enabled())state_->rpl->core().rf_census(true);t->finish();}
        d["failed"]=t->failed;d["finished"]=t->finished;
        d["tick"]=static_cast<int64_t>(t->tick);d["sequence"]=static_cast<int64_t>(t->sequence);
        d["bytes"]=static_cast<int64_t>(t->bytes);d["overhead_ns"]=static_cast<int64_t>(t->overhead_ns);
        d["step_ns"]=static_cast<int64_t>(t->step_ns);
    }
    return d;
}
void V3WorldSession::rfc123_frame(int64_t snapshot_us,int64_t visual_us,int64_t frame_us,int64_t ticks) const {
    if(auto* t=sandbox::rpl::rf::trace();t&&t->live()){
        const auto start=sandbox::rpl::rf::Clock::now();
        try{t->emit("V",std::to_string(snapshot_us)+"|"+std::to_string(visual_us)+"|"+std::to_string(frame_us)+"|"+std::to_string(ticks));}
        catch(...){t->failed=true;}
        t->overhead_ns+=sandbox::rpl::rf::ns(start);
    }
}
Dictionary V3WorldSession::rpl2_snapshot(bool detailed) const {
    sandbox::rpl::rf::Scope rf_export(sandbox::rpl::rf::Export);
    Dictionary d;
    if(!rpl2_enabled())return d;
    try {
        const auto& simulation=*state_->rpl;
        const auto& core=simulation.core();
        const auto water=core.audit("hydro:water");
        const auto lava=core.audit("hydro:lava");
        Array parcels,basins,openings;
        for(const auto& p:core.parcels()) {
            Dictionary item;
            item["id"]=static_cast<int64_t>(p.id);
            item["litres"]=static_cast<int64_t>(p.litres);
            item["material"]=String::utf8(p.material.c_str());
            item["source_opening"]=String::utf8(p.source_opening.c_str());
            item["relay_origin_opening"]=String::utf8(p.relay_origin_opening.c_str());
            item["relay_origin_owner"]=String::utf8(p.relay_origin_owner.c_str());
            item["relay_hops"]=static_cast<int64_t>(p.relay_hops);
            item["position"]=Vector3(p.position_m.x,p.position_m.y,p.position_m.z);
            item["velocity"]=Vector3(p.velocity_mps.x,p.velocity_mps.y,p.velocity_mps.z);
            item["half_axes"]=Vector3(p.half_axes_m.x,p.half_axes_m.y,p.half_axes_m.z);
            item["revision"]=static_cast<int64_t>(p.terrain_revision);
            if(sandbox::rpl::rf::active()){
                item["rf_pose_version"]=static_cast<int64_t>(p.emission_witness.version);
                item["rf_pose_revision"]=static_cast<int64_t>(p.emission_witness.revision);
                item["rf_energy_head_m"]=p.energy_head_m;
            }
            if(p.emission_witness.adaptive&&p.relay_hops==0){
                item["r9f_pose_version"]=static_cast<int64_t>(p.emission_witness.version);
                item["r9f_source_outside"]=simulation.r9f_source_outside(p);
                item["r9f_terminal_crossed"]=simulation.r9f_terminal_crossed(p);
                item["r9f_confirmed_departure"]=simulation.r9f_confirmed_departure(p.id);
            }
            auto it=simulation.motion().states().find(p.id);
            auto phase=sandbox::rpl::MotionPhase::Active;
            if(it!=simulation.motion().states().end())
                phase=it->second.phase;
            const char* phase_name="ACTIVE";
            switch(phase){
                case sandbox::rpl::MotionPhase::Active:break;
                case sandbox::rpl::MotionPhase::SuspendedUnknown:
                    phase_name="UNKNOWN";break;
                case sandbox::rpl::MotionPhase::TerrainConflict:
                    phase_name="TERRAIN_CONFLICT";break;
                case sandbox::rpl::MotionPhase::SettlingCandidate:
                    phase_name="SETTLING_UNCERTIFIED";break;
                case sandbox::rpl::MotionPhase::WorkDeferred:
                    phase_name="WORK_BUDGET";break;
            }
            item["phase"]=phase_name;
            item["blocked_contact_ticks"]=static_cast<int64_t>(
                it==simulation.motion().states().end()?0:
                it->second.blocked_contact_ticks);
            if(it!=simulation.motion().states().end()){
                const auto& h=it->second.retention;
                item["g20_minimum_known"]=h.valid;
                item["g20_minimum_m"]=h.minimum.y;
                item["g20_minimum_witness"]=Vector3(h.minimum.x,h.minimum.y,h.minimum.z);
                item["g20_current_lower"]=Vector3(h.current.x,h.current.y,h.current.z);
                item["g20_current_known"]=h.current_known;
                item["g20_floor_contact"]=h.current_floor;
                item["g20_retention_s"]=h.age_s;
                item["g20_resets"]=static_cast<int64_t>(h.resets);
                item["g20_revision"]=static_cast<int64_t>(h.revision);
                item["g20_reason"]=String::utf8(h.reason);
                item["g20_last_reset_reason"]=String::utf8(h.last_reset_reason);
                item["g20_candidate"]=simulation.motion().retention_candidate(p);
            }
            parcels.push_back(item);
        }
        for(const auto& [id,b]:simulation.basins()) {
            const auto& reservoir=core.reservoir(id);
            Dictionary item;
            item["id"]=String::utf8(id.c_str());
            item["material"]=String::utf8(reservoir.material.c_str());
            item["litres"]=static_cast<int64_t>(reservoir.litres);
            item["capacity_litres"]=static_cast<int64_t>(
                reservoir.capacity.maximum());
            item["head_m"]=reservoir.head();
            if(scout_substitute_enabled()){
                // Graph-owned water: above the certified top the graph level is the authority.
                const auto& twin=twins_a()[this];
                if(const auto ov=sandbox::scout::visual_override(twin,id,reservoir.head())){
                    item["head_m"]=ov->head_m;
                    item["graph_visual"]=true;
                }
            }
            item["spill_m"]=b.spill_m;
            // R14 geometry witnesses are revisioned and do NOT mint water.
            item["r14_certification_state"]=String::utf8(
                simulation.basin_dirty(id)?"PENDING_EDIT_REMAP":
                b.r14_status.c_str());
            item["r14_real_bed_m"]=b.r14_bed_m;
            item["r14_real_bed_reason"]=String::utf8(
                b.r14_bed_reason.c_str());
            item["r14_rectangle_radius_cells"]=static_cast<int64_t>(
                b.r14_rectangle_radius);
            item["r14_rectangle_spacing_m"]=b.spacing_m;
            item["r14_pending_fronts"]=static_cast<int64_t>(
                b.r14_pending_fronts);
            item["r14_sdf_queries"]=static_cast<int64_t>(
                b.r14_sdf_queries);
            item["r14_cache_hits"]=static_cast<int64_t>(
                b.r14_cache_hits);
            item["g20_cut"]=g20_cut_dictionary(b.g20);
            if(const auto work=simulation.g21_independent_investigation(id)){
                if(detailed)item["g21_independent_investigation"]=g20_cut_dictionary(*work);
                else{
                    Dictionary investigation;
                    investigation["state"]=String::utf8(work->state.c_str());
                    investigation["capacity_investigated_litres"]=static_cast<int64_t>(work->investigated_capacity_litres);
                    investigation["target_cm"]=work->target_cm;
                    investigation["attempts"]=static_cast<int64_t>(work->attempts);
                    investigation["visited_nodes"]=static_cast<int64_t>(work->nodes);
                    item["g21_independent_investigation"]=investigation;
                }
            }
            if(b.publication_block){
                Array blockers;
                for(const auto& [owner,stamp]:b.publication_block->blockers){
                    Dictionary block;block["owner"]=String::utf8(owner.c_str());
                    block["generation"]=static_cast<int64_t>(stamp.first);block["above_retention"]=stamp.second;
                    blockers.push_back(block);
                }
                item["g20_publication_blockers"]=blockers;
            }
            item["g20_adaptive"]=b.g20.initialized;
            item["g20_partition_count"]=static_cast<int64_t>(simulation.g20_patch_count(id));
            item["g20_capacity_knots"]=static_cast<int64_t>(b.geometry.capacity.size());
            item["surface_generation"]=static_cast<int64_t>(b.surface_generation);
            item["geometry_dirty"]=simulation.basin_dirty(id);
            item["g20_formation_sim_s"]=b.g20_formed_sim_s;
            item["g20_formation_latency_s"]=b.g20.started_sim_s>=0?
                b.g20_formed_sim_s-b.g20.started_sim_s:0.0;
            item["g20_capacity_saturated"]=reservoir.litres>=reservoir.capacity.maximum();
            const auto operational_capacity=sandbox::rpl::g21_storage_limit(b,reservoir);
            item["g21_full_storage_reserved"]=b.g21_full_storage_reserved;
            item["g21_above_crest_litres"]=static_cast<int64_t>(std::max<sandbox::rpl::Litres>(0,reservoir.litres-sandbox::rpl::g21_retention_limit(b,reservoir)));
            item["g20_capacity_certified_litres"]=static_cast<int64_t>(reservoir.capacity.maximum());
            item["g20_capacity_investigated_litres"]=static_cast<int64_t>(b.g20.investigated_capacity_litres);
            item["g20_capacity_operational_litres"]=static_cast<int64_t>(operational_capacity);
            item["g20_capacity_operational_reached"]=reservoir.litres>=operational_capacity;
            item["g20_capacity_limit_state"]=String::utf8(sandbox::rpl::g21_capacity_state_name(
                b,reservoir,simulation.basin_dirty(id)));
            if(std::isfinite(b.conditional_external_sill_m))
                item["g21_conditional_external_sill_m"]=b.conditional_external_sill_m;
            if(sandbox::rpl::g21_has_retention_sill(b))
                item["g21_effective_external_sill_m"]=sandbox::rpl::g21_effective_sill_m(b);
            item["g21_conditional_mouth_count"]=static_cast<int64_t>(b.conditional_mouths.size());
            item["g20_physical_sill_capacity_litres"]=b.geometry.physical_sill?
                static_cast<int64_t>(reservoir.capacity.volume_at(b.geometry.spill_head_m)):static_cast<int64_t>(-1);
            // No terminal closed-containment certificate is currently published.
            item["g20_containment_closed_proven"]=false;
            Dictionary intake_attempts;
            for(std::size_t i=0;i<b.g20_intake_attempts.size();++i)
                intake_attempts[sandbox::rpl::g20_contact_names[i]]=static_cast<int64_t>(b.g20_intake_attempts[i]);
            item["g20_intake_attempts"]=intake_attempts;
            item["g20_intake_sdf_queries"]=static_cast<int64_t>(b.g20_intake_queries);
            item["relay_retention_litres"]=static_cast<int64_t>(operational_capacity);
            item["relay_litres"]=static_cast<int64_t>(b.relay_litres);
            item["relay_retained_litres"]=static_cast<int64_t>(b.relay_retained_litres);
            item["relay_count"]=static_cast<int64_t>(b.relay_count);
            item["relay_partial_count"]=static_cast<int64_t>(b.relay_partial_count);
            item["relay_attempts"]=static_cast<int64_t>(b.relay_attempts);
            item["relay_sdf_queries"]=static_cast<int64_t>(b.relay_sdf_queries);
            item["relay_occupancy_cache_hits"]=static_cast<int64_t>(b.relay_occupancy_cache_hits);
            item["relay_geometry_cache_hits"]=static_cast<int64_t>(b.relay_geometry_cache_hits);
            item["relay_external_cache_hits"]=static_cast<int64_t>(b.relay_external_cache_hits);
            Array r14_mouths;
            for(const auto& proof:b.r14_outlets){
                Dictionary detail;
                detail["candidate"]=static_cast<int64_t>(proof.candidate);
                detail["state"]=String::utf8(proof.reason.c_str());
                detail["accepted"]=proof.accepted;
                detail["pending"]=proof.pending;
                detail["sill_m"]=proof.sill_m;
                detail["external_drop_m"]=proof.drop_m;
                if(!proof.receiving_owner.empty()){
                    detail["receiving_owner"]=String::utf8(proof.receiving_owner.c_str());
                    detail["receiving_generation"]=static_cast<int64_t>(proof.receiving_generation);
                    detail["receiving_revision"]=static_cast<int64_t>(proof.receiving_revision);
                    detail["receiving_head_m"]=proof.receiving_head_m;
                }
                detail["flow_y_m"]=proof.flow_y;
                detail["flow_width_m"]=proof.flow_width_m;
                detail["flow_area_m2"]=proof.flow_area_m2;
                detail["minimum_birth_certified"]=proof.minimum_birth_certified;
                detail["birth_redirected"]=proof.birth_redirected;
                detail["external_profile_length_m"]=proof.profile_length_m;
                if(detailed&&proof.candidate<b.geometry.spill_paths.size()){
                    const auto& path=b.geometry.spill_paths[proof.candidate];
                    const auto count=std::min(path.size(),proof.bed_m.size());
                    if(count){
                        const auto k=static_cast<std::size_t>(std::max_element(proof.bed_m.begin(),
                            proof.bed_m.begin()+static_cast<std::ptrdiff_t>(count))-proof.bed_m.begin());
                        detail["crest_position"]=Vector3(path[k][0],proof.sill_m,path[k][2]);
                    }
                }
                detail["exit"]=Vector3(proof.exit_x,proof.sill_m,
                                        proof.exit_z);
                Array bed,clearance;
                for(double v:proof.bed_m)bed.push_back(v);
                for(double v:proof.clearance_m)clearance.push_back(v);
                detail["external_bed_profile_m"]=bed;
                detail["external_clearance_profile_m"]=clearance;
                r14_mouths.push_back(detail);
            }
            item["r14_sill_candidates"]=r14_mouths;
            item["r14_volume_above_sill_litres"]=static_cast<int64_t>(
                std::max<sandbox::rpl::Litres>(0,reservoir.litres-
                    reservoir.capacity.volume_at(b.spill_m)));
            item["litres_at_spill"]=static_cast<int64_t>(
                reservoir.capacity.volume_at(b.spill_m));
            item["litres_to_spill"]=static_cast<int64_t>(
                std::max<sandbox::rpl::Litres>(0,
                    reservoir.capacity.volume_at(b.spill_m)-reservoir.litres));
            item["maximum_head_m"]=reservoir.capacity.head(
                reservoir.capacity.maximum());
            item["revision"]=static_cast<int64_t>(b.revision);
            item["center"]=Vector3(b.anchor.x,reservoir.head(),b.anchor.z);
            double radius=0.30;
            if(!b.geometry.slices.empty()){
                std::size_t points=0;
                for(const auto& slice:b.geometry.slices) {
                    if(slice.head>reservoir.head()+0.75)break;
                    points=std::max(points,slice.centers_xz.size());
                }
                radius=std::clamp(
                    std::sqrt(static_cast<double>(points)*
                              b.spacing_m*b.spacing_m/
                              sandbox::rpl::pi),0.30,20.0);
            }
            item["radius"]=radius;
            item["outlet_count"]=static_cast<int64_t>(b.outlets.size());
            const auto received=simulation.received_litres().find(id);
            item["received_litres"]=static_cast<int64_t>(
                received==simulation.received_litres().end()?0:received->second);
            Dictionary from;
            const auto provenance=simulation.received_from_outlet().find(id);
            if(provenance!=simulation.received_from_outlet().end())
                for(const auto& [outlet,litres]:provenance->second)
                    from[String::utf8(outlet.c_str())]=static_cast<int64_t>(litres);
            item["received_from_outlet_litres"]=from;
            basins.push_back(item);
        }
        if(scout_substitute_enabled()){
            // Scout-discovered pits (graph-only basins) are drawn like any other basin.
            const auto& twin=twins_a()[this];
            for(const auto& [sid,pt]:twin.scout_points){
                const auto ov=sandbox::scout::visual_override(twin,sid,0.0);
                if(!ov)continue;
                Dictionary item;
                item["id"]=String::utf8(sid.c_str());
                item["material"]=String::utf8("hydro:water");
                item["head_m"]=ov->head_m;
                item["revision"]=static_cast<int64_t>(0);
                item["g20_capacity_knots"]=static_cast<int64_t>(0);
                item["surface_generation"]=static_cast<int64_t>(0);
                item["geometry_dirty"]=false;
                item["g20_adaptive"]=false;
                item["graph_visual"]=true;
                basins.push_back(item);
            }
        }
        for(const auto& [oid,o]:core.openings()){
            Dictionary entry;
            entry["id"]=String::utf8(oid.c_str());
            entry["source"]=String::utf8(o.geometry.source.c_str());
            const char* stop="READY";
            switch(o.state){
                case sandbox::rpl::OutletState::Ready:break;
                case sandbox::rpl::OutletState::Sealed:
                    stop="SDF_SOLID_OR_SEALED";break;
                case sandbox::rpl::OutletState::Unknown:
                    stop="SDF_UNKNOWN_OR_REVISION";break;
                case sandbox::rpl::OutletState::NoHead:
                    stop="HEAD_BELOW_LIP";break;
                case sandbox::rpl::OutletState::OutOfWater:
                    stop="WATER_BELOW_SILL";break;
                case sandbox::rpl::OutletState::Budget:
                    stop="PARCEL_BUDGET_OR_SPATIAL_BACKPRESSURE";break;
            }
            const auto& source=core.reservoir(o.geometry.source);
            const double source_head=source.head();
            if(o.state==sandbox::rpl::OutletState::NoHead &&
               o.geometry.throat.y>source_head+1e-6)
                stop="PHYSICAL_MOUTH_ABOVE_WATER";
            entry["reason"]=stop;
            if(!o.seal_reason.empty())entry["seal_reason"]=String::utf8(o.seal_reason.c_str());
            entry["revision"]=static_cast<int64_t>(o.geometry.terrain_revision);
            entry["exit"]=Vector3(o.geometry.exit.x,o.geometry.exit.y,
                                   o.geometry.exit.z);
            entry["throat"]=Vector3(
                o.geometry.throat.x,o.geometry.throat.y,o.geometry.throat.z);
            entry["physical_mouth_y"]=o.geometry.throat.y;
            if(detailed)if(const auto path=simulation.spill_paths().find(oid);path!=simulation.spill_paths().end()){
                Array route;for(const auto& p:path->second)route.push_back(Vector3(p[0],p[1],p[2]));
                entry["certified_path"]=route;
            }
            // Read-only identity of the live hydraulic receiver. Never
            // infer destination from the nominal geometric exit alone.
            entry["downstream_owner"]=String::utf8(o.geometry.downstream_owner.c_str());
            entry["downstream_drowned"]=core.downstream_drowns(o.geometry);
            entry["hydraulic_class"]=String::utf8(simulation.g21_mouth_class(oid));
            entry["head_equalization_tolerance_m"]=sandbox::rpl::g20_head_equalization_m;
            entry["downstream_level_blocked"]=core.downstream_level_blocks(o.geometry,source_head);
            entry["downstream_particle_blocked"]=core.downstream_particle_blocks(o.geometry,source_head);
            entry["wet_connection_certified"]=o.geometry.wet_connection_certified;
            const double downstream_head=core.live_downstream_head(o.geometry);
            if(std::isfinite(downstream_head)&&std::abs(downstream_head)<1e10)
                entry["downstream_live_head_m"]=downstream_head;
            entry["source_head_m"]=source_head;
            const double debit_floor=core.particle_debit_floor(o.geometry);
            const char* live_block="NONE";
            if(!o.geometry.particle_route_certified)live_block="PARTICLE_ROUTE_NOT_CERTIFIED";
            else if(core.downstream_drowns(o.geometry))live_block="DOWNSTREAM_DROWNS_SILL";
            else if(core.downstream_level_blocks(o.geometry,source_head))live_block="DOWNSTREAM_LEVEL_DEADBAND";
            else if(o.geometry.throat.y>source_head+1e-9)live_block="PHYSICAL_MOUTH_ABOVE_WATER";
            else if(source_head<=o.geometry.sill_m+1e-9)live_block="HEAD_BELOW_PHYSICAL_SILL";
            else if(source_head<=debit_floor+1e-9)live_block="HEAD_BELOW_DEBIT_FLOOR";
            entry["live_particle_block_reason"]=live_block;
            entry["particle_debit_floor_m"]=debit_floor;
            entry["active_emission_exit_y"]=o.geometry.exit.y;
            entry["certified_area_m2"]=o.geometry.area_m2;
            entry["sill_m"]=o.geometry.sill_m;
            const double necessary=std::max(
                o.geometry.sill_m,o.geometry.throat.y);
            if(source.kind==sandbox::rpl::ReservoirKind::Finite){
                entry["litres_to_physical_mouth"]=static_cast<int64_t>(
                    std::max<sandbox::rpl::Litres>(0,
                        source.capacity.volume_at(necessary)-source.litres));
            }else entry["litres_to_physical_mouth"]=static_cast<int64_t>(0);
            entry["fraction_litres"]=o.fraction_litres;
            entry["r9f_adaptive_pose"]=o.geometry.emission_witness.adaptive;
            entry["r9f_pose_version"]=static_cast<int64_t>(o.geometry.emission_witness.version);
            entry["r9f_outward"]=Vector3(o.geometry.outward.x,o.geometry.outward.y,o.geometry.outward.z);
            entry["emitted_litres"]=static_cast<int64_t>(o.emitted_litres);
            entry["emitted_parcels"]=static_cast<int64_t>(o.emitted_parcels);
            entry["relay_litres"]=static_cast<int64_t>(o.relay_litres);
            entry["relayed_parcels"]=static_cast<int64_t>(o.relayed_parcels);
            entry["topology_remap_litres"]=static_cast<int64_t>(o.topology_remap_litres);
            entry["topology_remap_parcels"]=static_cast<int64_t>(o.topology_remap_parcels);
            entry["transported_litres"]=static_cast<int64_t>(sandbox::rpl::add_exact(o.emitted_litres,o.relay_litres));
            const auto internal=simulation.r14_internal_mouth_litres().find(oid);
            entry["r14_uncrossed_internal_litres"]=static_cast<int64_t>(
                internal==simulation.r14_internal_mouth_litres().end()?0:
                internal->second);
            entry["r14_invalid_internal_mouth"]=simulation.r14_mouth_invalid(oid);
            openings.push_back(entry);
        }
        Dictionary heads;
        heads[String::utf8(simulation.primary_id().c_str())]=
            core.reservoir(simulation.primary_id()).head();
        d["lake_heads"]=heads;
        d["parcels"]=parcels;
        d["basins"]=basins;
        d["openings"]=openings;
        if(detailed){
        Array births;
        for(const auto& b:simulation.relay_births()){
            Dictionary q;auto vec=[](sandbox::rpl::Vec3 p){return Vector3(p.x,p.y,p.z);};
            q["owner"]=String::utf8(b.owner.c_str());q["mouth"]=String::utf8(b.mouth.c_str());
            q["revision"]=static_cast<int64_t>(b.revision);q["parcel"]=static_cast<int64_t>(b.parcel);
            q["litres"]=static_cast<int64_t>(b.litres);q["sill_m"]=b.sill;q["head_m"]=b.head;
            q["throat"]=vec(b.throat);q["exit"]=vec(b.exit);q["birth"]=vec(b.birth);q["axes"]=vec(b.axes);
            q["velocity"]=vec(b.velocity);q["exterior_witness"]=vec(b.exterior);
            q["longitudinal_m"]=b.longitudinal;q["lateral_m"]=b.lateral;
            q["vertical_m"]=b.birth.y-b.exit.y;q["birth_distance_m"]=(b.birth-b.exit).norm();
            const double extent=std::sqrt(std::pow(b.axes.x,2)+std::pow(b.axes.z,2));
            q["placement_reason"]=b.lateral>.01?"LOCAL_LATERAL":b.birth.y<b.exit.y-.01?"LOCAL_LOWER":
                b.longitudinal>extent+.16?"LOCAL_FORWARD_OFFSET":"NEAR_MOUTH";
            q["exterior_departure_confirmed"]=b.departed;births.push_back(q);
        }
        d["relay_births"]=births;
        }
        d["primary_owner"]=String::utf8(simulation.primary_id().c_str());
        d["primary_head"]=core.reservoir(simulation.primary_id()).head();
        d["primary_litres"]=static_cast<int64_t>(
            core.reservoir(simulation.primary_id()).litres);
        d["initial_litres"]=static_cast<int64_t>(water.initial);
        d["injected_litres"]=static_cast<int64_t>(water.injected);
        d["reservoir_litres"]=static_cast<int64_t>(water.finite);
        d["parcel_litres"]=static_cast<int64_t>(water.parcels);
        d["ledger_exact"]=water.exact()&&lava.exact();
        d["revision"]=static_cast<int64_t>(simulation.revision());
        d["g20_retention_seconds"]=simulation.motion().retention_config().seconds;
        d["g20_tolerance_m"]=simulation.motion().retention_config().tolerance_m;
        d["g20_simulated_seconds"]=simulation.simulated_seconds();
        const auto& temporal=simulation.last_temporal_candidate();
        Dictionary candidate;
        candidate["id"]=static_cast<int64_t>(simulation.last_temporal_parcel());
        candidate["revision"]=static_cast<int64_t>(temporal.revision);
        candidate["age_s"]=temporal.age_s;
        candidate["minimum"]=Vector3(temporal.minimum.x,temporal.minimum.y,temporal.minimum.z);
        candidate["floor"]=Vector3(temporal.current.x,temporal.current.y,temporal.current.z);
        const auto tv=simulation.last_temporal_velocity();
        candidate["velocity"]=Vector3(tv.x,tv.y,tv.z);
        candidate["last_reset_reason"]=String::utf8(temporal.last_reset_reason);
        candidate["bed_known"]=simulation.last_temporal_bed().known;
        candidate["bed_downward_open"]=simulation.last_temporal_bed().downward_open;
        candidate["bed_reason"]=String::utf8(simulation.last_temporal_bed().reason.c_str());
        candidate["bed_bottom_m"]=simulation.last_temporal_bed().bottom_m;
        d["g20_last_candidate"]=candidate;
        d["g20_last_cut"]=g20_cut_dictionary(simulation.g20_last_cut());
        Array conflicts;
        for(const auto& [key,conflict]:simulation.g21_formation_conflicts()){
            (void)key;
            Dictionary item;
            item["owner"]=String::utf8(conflict.owner.c_str());
            item["parcel"]=static_cast<int64_t>(conflict.parcel);
            item["revision"]=static_cast<int64_t>(conflict.revision);
            item["generation"]=static_cast<int64_t>(conflict.generation);
            item["parcel_litres"]=static_cast<int64_t>(conflict.parcel_litres);
            item["candidate_capacity"]=static_cast<int64_t>(conflict.candidate_capacity);
            item["owner_litres"]=static_cast<int64_t>(conflict.owner_litres);
            item["floor"]=Vector3(conflict.floor.x,conflict.floor.y,conflict.floor.z);
            item["anchor"]=Vector3(conflict.anchor.x,conflict.anchor.y,conflict.anchor.z);
            item["bottom"]=conflict.bottom;item["top"]=conflict.top;
            item["owner_head"]=conflict.owner_head;item["owner_sill"]=conflict.owner_sill;
            item["operative_range"]=conflict.operative_range;
            item["overlap_low"]=conflict.overlap.low;item["overlap_high"]=conflict.overlap.high;
            item["candidate_cell"]=Vector3(conflict.overlap.candidate.x,conflict.overlap.candidate.y,conflict.overlap.candidate.z);
            item["owner_cell"]=Vector3(conflict.overlap.owner.x,conflict.overlap.owner.y,conflict.overlap.owner.z);
            conflicts.push_back(item);
        }
        d["g21_formation_conflicts"]=conflicts;
        Array virtual_links;
        for(const auto& [key,link]:simulation.g20_interfaces()){
            Dictionary item;
            item["type"]="VIRTUAL_PARTITION";
            item["owner_a"]=String::utf8(key.first.c_str());
            item["owner_b"]=String::utf8(key.second.c_str());
            item["state"]=String::utf8(link.state.c_str());
            item["revision"]=static_cast<int64_t>(link.revision);
            item["head_a_m"]=link.head_a;item["head_b_m"]=link.head_b;
            item["wet_area_m2"]=link.area_m2;
            item["section_count"]=static_cast<int64_t>(link.sections.size());
            item["a_to_b_litres"]=static_cast<int64_t>(link.a_to_b);
            item["relay_a_to_b_litres"]=static_cast<int64_t>(link.relay_a_to_b);
            item["relay_b_to_a_litres"]=static_cast<int64_t>(link.relay_b_to_a);
            item["b_to_a_litres"]=static_cast<int64_t>(link.b_to_a);
            item["sdf_queries"]=static_cast<int64_t>(link.queries);
            if(!link.sections.empty()){
                const auto& section=link.sections.front();
                item["section_from"]=Vector3(section.a.x,section.low_m,section.a.z);
                item["section_to"]=Vector3(section.b.x,section.high_m,section.b.z);
            }
            virtual_links.push_back(item);
        }
        d["g20_virtual_interfaces"]=virtual_links;
        Array physical_links;
        for(const auto& [key,link]:simulation.g21_physical_links()){
            Dictionary item;
            item["type"]="PHYSICAL_SUBMERGED_SECTION";
            item["negotiated_boundary"]=link.negotiated_boundary;
            item["owner_a"]=String::utf8(key.first.c_str());
            item["owner_b"]=String::utf8(key.second.c_str());
            item["state"]=String::utf8(link.state.c_str());
            item["revision"]=static_cast<int64_t>(link.revision);
            item["generation_a"]=static_cast<int64_t>(link.generation_a);
            item["generation_b"]=static_cast<int64_t>(link.generation_b);
            item["head_a_m"]=link.head_a;item["head_b_m"]=link.head_b;
            item["wet_area_m2"]=link.area;
            item["litres_a_to_b"]=static_cast<int64_t>(link.a_to_b);
            item["litres_b_to_a"]=static_cast<int64_t>(link.b_to_a);
            item["sdf_probes"]=static_cast<int64_t>(link.probes);
            item["awake"]=link.awake;
            item["wet_section_count"]=static_cast<int64_t>(
                link.prism_sections.empty()?(link.section?1:0):link.prism_sections.size());
            Array prism_sections;
            for(const auto& strip:link.prism_sections){
                Dictionary section_item;
                section_item["from"]=Vector3(strip.a.x,strip.low_m,strip.a.z);
                section_item["to"]=Vector3(strip.b.x,strip.high_m,strip.b.z);
                section_item["low_m"]=strip.low_m;section_item["high_m"]=strip.high_m;
                section_item["width_m"]=strip.width_m;
                section_item["credited_area_m2"]=.5*strip.width_m*(strip.high_m-strip.low_m)*.6;
                prism_sections.push_back(section_item);
            }
            item["prism_sections"]=prism_sections;
            if(link.section){
                const auto& section=*link.section;
                item["section_from"]=Vector3(section.a.x,section.low_m,section.a.z);
                item["section_to"]=Vector3(section.b.x,section.high_m,section.b.z);
                item["section_low_m"]=section.low_m;
                item["section_high_m"]=section.high_m;
                item["section_width_m"]=section.width_m;
            }
            physical_links.push_back(item);
        }
        d["g21_physical_interfaces"]=physical_links;
        d["g21_physical_direct_transfer_litres"]=static_cast<int64_t>(simulation.g21_physical_direct_litres());
        d["g20_direct_transfer_litres"]=static_cast<int64_t>(simulation.g20_direct_litres());
        d["g21_interface_relay_litres"]=static_cast<int64_t>(simulation.g21_interface_relay_litres());
        d["g20_automatic_merges"]=static_cast<int64_t>(simulation.g20_auto_merges());
        Dictionary last_merge;
        if(const auto& m=simulation.g20_last_merge();m){
            last_merge["owner_a"]=String::utf8(m->owner_a.c_str());
            last_merge["owner_b"]=String::utf8(m->owner_b.c_str());
            last_merge["material"]=String::utf8(m->material.c_str());
            last_merge["revision"]=static_cast<int64_t>(m->revision);
            last_merge["geometry_revision_a"]=static_cast<int64_t>(m->geometry_revision_a);
            last_merge["geometry_revision_b"]=static_cast<int64_t>(m->geometry_revision_b);
            last_merge["head_a_m"]=m->head_a;last_merge["head_b_m"]=m->head_b;
            last_merge["wet_area_m2"]=m->wet_area_m2;
            last_merge["section_count"]=static_cast<int64_t>(m->sections);
            last_merge["wet_sections"]=static_cast<int64_t>(m->wet_sections);
            last_merge["sdf_queries"]=static_cast<int64_t>(m->probes);
            last_merge["litres_a"]=static_cast<int64_t>(m->litres_a);
            last_merge["litres_b"]=static_cast<int64_t>(m->litres_b);
            last_merge["merged_litres"]=static_cast<int64_t>(m->merged_litres);
            last_merge["displaced_litres"]=static_cast<int64_t>(m->displaced_litres);
            last_merge["merged_capacity"]=static_cast<int64_t>(m->merged_capacity);
            last_merge["merged_head_m"]=m->merged_head;
            last_merge["direct_before_litres"]=static_cast<int64_t>(m->direct_before);
            last_merge["owners_before"]=static_cast<int64_t>(m->owners_before);
            last_merge["owners_after"]=static_cast<int64_t>(m->owners_after);
        }
        d["g20_last_merge"]=last_merge;
        d["g20_virtual_splits"]=static_cast<int64_t>(simulation.g20_virtual_splits());
        d["g20_dormant_owners"]=static_cast<int64_t>(simulation.g20_dormant_owners());
        d["r14_active_incremental_components"]=static_cast<int64_t>(
            simulation.r14_active_components());
        d["r14_pending_frontier_queue_cells"]=static_cast<int64_t>(
            simulation.r14_pending_queue_cells());
        d["r14_retained_visited_cells"]=static_cast<int64_t>(
            simulation.r14_visited_cells());
        d["r14_resumed_geometric_nodes"]=static_cast<int64_t>(
            simulation.r14_resumed_steps());
        d["r14_revision_cache_samples"]=static_cast<int64_t>(
            simulation.r14_sdf_cache_size());
        d["r14_revision_cache_evictions"]=static_cast<int64_t>(
            simulation.r14_sdf_cache_evictions());
        d["last_step_suspended"]=static_cast<int64_t>(
            state_->rpl_report.motion.suspended);
        d["last_step_resumed"]=static_cast<int64_t>(
            state_->rpl_report.motion.resumed);
        d["last_step_offcentre_supports"]=static_cast<int64_t>(
            state_->rpl_report.motion.offcentre_supports);
        d["last_step_collisions"]=static_cast<int64_t>(
            state_->rpl_report.motion.collisions);
        d["last_step_sdf_queries"]=static_cast<int64_t>(
            state_->rpl_report.motion.sdf_queries);
        d["last_step_energy_limited"]=static_cast<int64_t>(
            state_->rpl_report.motion.energy_limited);
        d["last_step_blocked_contacts"]=static_cast<int64_t>(
            state_->rpl_report.motion.blocked_contacts);
        d["last_step_sdf_narrowing_morphs"]=static_cast<int64_t>(
            state_->rpl_report.motion.narrowing_morphs);
        d["last_step_work_deferred"]=static_cast<int64_t>(
            state_->rpl_report.motion.work_deferred);
        d["last_step_birth_blocked"]=static_cast<int64_t>(
            state_->rpl_report.motion.birth_blocked);
        d["last_step_formed"]=static_cast<int64_t>(
            state_->rpl_report.formed);
        d["last_step_absorbed"]=static_cast<int64_t>(
            state_->rpl_report.absorbed);
        d["shore_openings_seen"]=static_cast<int64_t>(
            state_->rpl_openings_seen);
        Dictionary survey_histogram;
        for(const auto& [reason,count]:simulation.survey_reasons())
            survey_histogram[String::utf8(reason.c_str())]=
                static_cast<int64_t>(count);
        d["survey_reasons"]=survey_histogram;
        Array r9f_retention;
        for(const auto& [key,receipt]:simulation.r9f_retention_receipts()){
            const auto& [source,mouth,destination,pose,revision]=key;
            Dictionary row;
            row["source"]=String::utf8(source.c_str());
            row["mouth"]=String::utf8(mouth.c_str());
            row["destination"]=String::utf8(destination.c_str());
            row["pose_version"]=static_cast<int64_t>(pose);
            row["revision"]=static_cast<int64_t>(revision);
            row["retained_litres"]=static_cast<int64_t>(receipt.retained);
            row["outside_litres"]=static_cast<int64_t>(receipt.outside);
            row["confirmed_litres"]=static_cast<int64_t>(receipt.confirmed);
            row["terminal_crossed_litres"]=static_cast<int64_t>(receipt.terminal_crossed);
            row["first_s"]=receipt.first_s;row["last_s"]=receipt.last_s;
            if(detailed)row["current_domains_disjoint"]=simulation.r9f_disjoint_now(source,destination,simulation.revision());
            row["first_position"]=Vector3(receipt.first_position.x,receipt.first_position.y,receipt.first_position.z);
            row["last_position"]=Vector3(receipt.last_position.x,receipt.last_position.y,receipt.last_position.z);
            r9f_retention.push_back(row);
        }
        d["r9f_direct_retention"]=r9f_retention;
        d["r9f_receipts_truncated"]=simulation.r9f_receipts_truncated();
        Dictionary merge_rejection_histogram;
        for(const auto& [reason,count]:simulation.motion().merge_rejects())
            merge_rejection_histogram[String::utf8(reason.c_str())]=
                static_cast<int64_t>(count);
        d["r14_merge_rejections"]=merge_rejection_histogram;
        d["last_survey_reason"]=String::utf8(
            simulation.last_survey_reason().c_str());
        const auto pos=simulation.last_survey_position();
        d["last_survey_position"]=Vector3(pos.x,pos.y,pos.z);
        d["last_survey_probes"]=static_cast<int64_t>(
            simulation.last_survey_probes());
        d["last_survey_sill_m"]=simulation.last_survey_sill_m();
        d["last_step_surveys"]=static_cast<int64_t>(
            state_->rpl_report.surveyed);
        d["last_step_coalesced"]=static_cast<int64_t>(
            state_->rpl_report.coalesced);
        d["last_step_subdivided"]=static_cast<int64_t>(
            state_->rpl_report.subdivided);
        d["last_step_coalesce_attempts"]=static_cast<int64_t>(
            state_->rpl_report.coalesce_attempts);
        d["last_step_total_ms"]=state_->rpl_report.total_ms;
        d["last_step_motion_ms"]=state_->rpl_report.motion_ms;
        d["last_step_absorber_survey_ms"]=state_->rpl_report.absorber_ms;
        d["last_step_absorber_prepare_ms"]=state_->rpl_report.absorber_prepare_ms;
        d["last_step_absorber_parcels_ms"]=state_->rpl_report.absorber_parcels_ms;
        d["last_step_interface_ms"]=state_->rpl_report.interface_ms;
        d["last_step_owner_turn_ms"]=state_->rpl_report.owner_turn_ms;
        d["last_step_remap_ms"]=state_->rpl_report.remap_ms;
        d["last_step_intake_contact_ms"]=state_->rpl_report.intake_contact_ms;
        d["last_step_relay_ms"]=state_->rpl_report.relay_ms;
        d["last_step_relay_external_ms"]=state_->rpl_report.relay_external_ms;
        d["last_step_relay_geometry_lookup_ms"]=state_->rpl_report.relay_geometry_lookup_ms;
        d["last_step_relay_geometry_proof_ms"]=state_->rpl_report.relay_geometry_proof_ms;
        d["last_step_consolidate_ms"]=state_->rpl_report.consolidate_ms;
        d["cold_basin_revisions_pending"]=static_cast<int64_t>(
            simulation.pending_basins());
        d["cold_basin_remaps"]=static_cast<int64_t>(
            simulation.remapped_basins());
        sandbox::rpl::Litres gross=0,relay=0,self_return=0,cross_owner=0;
        for(const auto& [oid,out]:core.openings()){
            (void)oid;
            if(simulation.basins().contains(out.geometry.source)){
                gross=sandbox::rpl::add_exact(gross,out.emitted_litres);
                relay=sandbox::rpl::add_exact(relay,out.relay_litres);
            }
        }
        for(const auto& [receiver,from]:simulation.received_from_outlet()){
            for(const auto& [oid,litres]:from){
                const auto opening=core.openings().find(oid);
                if(opening==core.openings().end() ||
                   !simulation.basins().contains(
                       opening->second.geometry.source))continue;
                if(opening->second.geometry.source==receiver)
                    self_return=sandbox::rpl::add_exact(self_return,litres);
                else cross_owner=sandbox::rpl::add_exact(cross_owner,litres);
            }
        }
        d["secondary_gross_emitted_litres"]=static_cast<int64_t>(gross);
        d["secondary_relay_litres"]=static_cast<int64_t>(relay);
        d["secondary_gross_transport_litres"]=static_cast<int64_t>(sandbox::rpl::add_exact(gross,relay));
        sandbox::rpl::Litres internal=0;
        for(const auto& [id,litres]:simulation.r14_internal_mouth_litres()){
            (void)id;
            internal=sandbox::rpl::add_exact(internal,litres);
        }
        d["r14_internal_mouth_reabsorbed_litres"]=static_cast<int64_t>(internal);
        d["r14_legitimate_external_return_litres"]=static_cast<int64_t>(self_return);
        d["secondary_self_return_litres"]=static_cast<int64_t>(self_return);
        d["secondary_distinct_owner_received_litres"]=
            static_cast<int64_t>(cross_owner);
        const auto transported=sandbox::rpl::add_exact(gross,relay);
        d["secondary_self_return_ratio"]=transported>0?
            static_cast<double>(self_return)/static_cast<double>(transported):0.0;
    }catch(const std::exception& e){
        d["ledger_exact"]=false;
        d["error"]=String::utf8(e.what());
    }
    return d;
}
bool V3WorldSession::enable_dfl3(WorldBootstrap *world) {
    try {
        ct::require(state_ && !state_->fluid.is_null() && state_->bound_world &&
                    world && state_->bound_world==world->get_instance_id() &&
                    !state_->hydro_enabled && !state_->rpl_enabled,
                    "DFL3 and RPL2 transport are mutually exclusive");
        const auto& f=state_->fluid;
        sandbox::fluids::StaticRecipe r;
        r.seed=state_->store.header().seed;
        r.period=f.at("period_m").get<double>();
        r.center_x=f.at("lake_center_x_m").get<double>();
        r.center_z=f.at("lake_center_z_m").get<double>();
        r.radius=f.at("lake_radius_m").get<double>();
        r.island_radius=f.at("island_radius_m").get<double>();
        r.depth=f.at("lake_depth_m").get<double>();
        r.head=f.at("lake_head_m").get<double>();
        r.rim=f.at("rim_width_m").get<double>();
        r.coast_z=f.at("coast_z_m").get<double>();
        r.ocean_head=f.at("ocean_head_m").get<double>();
        r.ocean_depth=f.at("ocean_depth_m").get<double>();
        auto next=std::make_unique<sandbox::fluids::FlowRuntime>(r);
        ct::require(r.capacity_litres(r.head)==f.at("initial_volume_litres").get<int64_t>(),
                    "DFL3 capacity/recipe pin mismatch");
        next->add_material(ct::compile_fluid_material(*state_->snapshot,"hydro:water"));
        next->add_material(ct::compile_fluid_material(*state_->snapshot,"hydro:lava"));
        state_->hydro=std::move(next);
        state_->hydro_enabled=true;
        last_error_=String();
        return true;
    }catch(const std::exception& e){last_error_=String::utf8(e.what());return false;}
}
bool V3WorldSession::dfl4_enable_domains(bool enabled) {
    if(!state_ || !state_->hydro_enabled || !state_->hydro) {
        last_error_="DFL4 domain runtime not initialized";
        return false;
    }
    if(state_->hydro->has_dynamic_water()) {
        last_error_="DFL4 domain mode must be set before first terrain edit";
        return false;
    }
    state_->hydro->set_domain_survey_mode(enabled);
    last_error_=String();
    return true;
}
bool V3WorldSession::dfl3_set_gate(const String &owner,bool open) {
    if(!state_ || !state_->hydro_enabled || !state_->hydro)return false;
    return state_->hydro->set_gate(narrow(owner),open);
}
bool V3WorldSession::dfl3_has_flow() const {
    return state_ && state_->hydro_enabled && state_->hydro &&
           state_->hydro->has_dynamic_water();
}
Dictionary V3WorldSession::dfl3_step(WorldBootstrap *world,int64_t elapsed_ns) {
    Dictionary d;
    try {
        ct::require(state_ && state_->hydro_enabled && state_->hydro &&
                    state_->bound_world && world && 
                    state_->bound_world==world->get_instance_id() &&
                    elapsed_ns>=0 && elapsed_ns<=2000000000LL,
                    "invalid DFL3 scheduler/world");
        RevisionedVoxelProbe probe(world,state_->core->revision());
        state_->hydro_frame=state_->hydro->step(
            static_cast<std::uint64_t>(elapsed_ns),2,probe,state_->core->revision());
        const auto &frame=state_->hydro_frame;
        if(frame.activation_count>0) {
            state_->hydro_accepted_us=state_->hydro_last_shore_edit_us;
            state_->hydro_first_admitted_us=0;
            state_->hydro_first_revision=state_->core->revision();
            UtilityFunctions::print("DFL31_CUMULATIVE_OPENING_PASS revision=",
                static_cast<int64_t>(state_->core->revision()),
                " post_edit_probes=",static_cast<int64_t>(frame.aperture_probes));
        }
        if(frame.admitted>0 && state_->hydro_first_admitted_us==0) {
            state_->hydro_first_admitted_us=Time::get_singleton()->get_ticks_usec();
            UtilityFunctions::print("DFL3_FIRST_TRANSFER_PASS edit_to_debit_ms=",
                static_cast<double>(state_->hydro_first_admitted_us-state_->hydro_accepted_us)/1000.0,
                " litres=",frame.admitted);
        }
        d["ticks"]=static_cast<int64_t>(frame.completed_ticks);
        d["backlog_ticks"]=static_cast<int64_t>(frame.backlog_ticks);
        d["probes"]=static_cast<int64_t>(frame.probes);
        d["aperture_probes"]=static_cast<int64_t>(frame.aperture_probes);
        d["activations"]=static_cast<int64_t>(frame.activation_count);
        d["acquisition_ms"]=probe.acquisition_ms();
        d["discovery_cpu_ms"]=std::max(0.0,
            frame.discovery_total_ms-probe.acquisition_ms());
        d["discovery_total_ms"]=frame.discovery_total_ms;
        d["solver_ms"]=frame.solver_ms;
        d["sdf_probes"]=static_cast<int64_t>(probe.sample_count());
        d["admitted"]=static_cast<int64_t>(frame.admitted);
        d["delivered"]=static_cast<int64_t>(frame.delivered);
        d["in_flight"]=static_cast<int64_t>(frame.in_flight);
        d["active_links"]=static_cast<int64_t>(frame.active_links);
        d["edit_to_first_transfer_ms"]=state_->hydro_first_admitted_us>0 ?
            static_cast<double>(state_->hydro_first_admitted_us-state_->hydro_accepted_us)/1000.0:-1.0;
        d["ok"]=true;
        return d;
    }catch(const std::exception& e) {
        last_error_=String::utf8(e.what());d["ok"]=false;return d;
    }
}
Dictionary V3WorldSession::dfl4_sdf_probe(
        WorldBootstrap *world,const Vector3 &position) const {
    Dictionary result;
    result["known"]=false;
    result["sdf"]=0.0;
    if(!state_ || !state_->core ||
       (!state_->hydro_enabled && !state_->rpl_enabled) ||
       !world || !state_->bound_world ||
       state_->bound_world!=world->get_instance_id())
        return result;
    const auto revision=state_->core->revision();
    RevisionedVoxelProbe probe(world,revision);
    double value=0;
    const bool known=probe.sample(
        {position.x,position.y,position.z},revision,value);
    result["known"]=known;
    result["sdf"]=known?value:0.0;
    result["revision"]=static_cast<std::int64_t>(revision);
    return result;
}
Dictionary V3WorldSession::dfl3_snapshot() const {
    Dictionary out;
    if(!state_ || !state_->hydro_enabled || !state_->hydro)return out;
    try {
        const auto &flow=*state_->hydro;
        Array routes;Dictionary lakes;Dictionary basin_by_id;
        for(const auto &[route_key,route]:flow.routes()) {
            (void)route_key;
            const auto& owner=route.source;
            Dictionary data;
            data["id"]=String::utf8(route.id.c_str());
            data["is_spill"]=route.is_spill;
            data["owner"]=String::utf8(owner.c_str());
            data["certified"]=route.certified;
            data["unknown"]=route.unavailable;
            data["capacity_dirty"]=route.capacity_dirty;
            data["capacity_shrink_pending"]=route.capacity_shrink_pending;
            data["spill_old_capacity_provisional"]=
                route.capacity_dirty && eligible_existing_spill_owner(route);
            data["certificate_state"]=String::utf8(route.certificate_state.c_str());
            data["certificate_probe_sdf"]=route.certificate_probe_sdf;
            data["certificate_bottom_m"]=route.certificate_bottom_m;
            data["certificate_position"]=Vector3(route.certificate_position.x,
                 route.certificate_position.y,route.certificate_position.z);
            PackedVector3Array points;
            for(const auto& p:route.points)
                points.push_back(Vector3(p.x,p.y,p.z));
            data["points"]=points;
            PackedVector3Array visual_points;
            for(const auto& p:route.visual_points)
                visual_points.push_back(Vector3(p.x,p.y,p.z));
            data["visual_points"]=visual_points;
            PackedFloat32Array half_widths;
            for(const auto half:route.half_widths)
                half_widths.push_back(static_cast<float>(half));
            data["segment_half_widths"]=half_widths;
            data["receiver_radius_m"]=route.receiver_radius_m;
            data["receiver_domain_mode"]=flow.domain_survey_mode();
            data["receiver_domain_revision"]=static_cast<int64_t>(
                route.domain_revision);
            data["receiver_spill_head_m"]=route.spill_head_m;
            PackedVector3Array domain_tris;
            for(const auto& v:route.domain_surface_triangles)
                domain_tris.push_back(Vector3(v.x,v.y,v.z));
            data["receiver_surface_triangles"]=domain_tris;
            PackedVector3Array fringe;
            for(const auto& v:route.lake_fringe_triangles)
                fringe.push_back(Vector3(v.x,v.y,v.z));
            data["lake_fringe_triangles"]=fringe;
            data["lake_fringe_revision"]=static_cast<int64_t>(
                route.lake_fringe_revision);
            data["lake_fringe_head_m"]=route.lake_fringe_head;
            data["lake_fringe_unknown"]=route.lake_fringe_unknown;
            data["lake_fringe_probes"]=static_cast<int64_t>(
                route.lake_fringe_probes);
            Array wet;
            PackedVector2Array wet_spans;
            const auto& l=flow.core().link(route.id);
            for(const auto& segment:l.segments) {
                wet.push_back(segment.maximum>0 ?
                    static_cast<double>(segment.litres)/static_cast<double>(segment.maximum):0.0);
                const auto span=l.visible_span(segment);
                wet_spans.push_back(Vector2(span.first,span.second));
            }
            data["wet"]=wet;
            data["wet_spans"]=wet_spans;
            data["phase"]=static_cast<int64_t>(l.phase);
            data["sealed_by_terrain"]=l.sealed_by_terrain;
            data["portal_open"]=l.portal.open;
            data["fifo_segment_count"]=static_cast<int64_t>(
                l.segments.size());
            data["volume_litres"]=static_cast<int64_t>(l.volume_litres);
            data["portal_sill_m"]=l.portal.sill_m;
            data["portal_area_m2"]=l.portal.area_m2;
            data["portal_head_difference_m"]=l.last_head_difference_m;
            data["portal_effective_area_m2"]=l.effective_area_m2;
            data["flow_lps"]=l.last_admitted_lps;
            data["admitted_litres"]=static_cast<int64_t>(l.lifetime_admitted);
            data["delivered_litres"]=static_cast<int64_t>(l.lifetime_delivered);
            data["source_head_m"]=flow.lake_head(owner);
            data["source_volume_litres"]=static_cast<int64_t>(flow.lake_volume(owner));
            data["receiver_id"]=route.certified?
                String::utf8(l.portal.destination.c_str()):String();
            data["receiver_volume_litres"]=static_cast<int64_t>(
                route.certified?flow.core().reservoir(l.portal.destination).litres:0);
            data["receiver_head_m"]=route.certified?
                flow.core().reservoir(l.portal.destination).head():0.0;
            data["receiver_center"]=Vector3(route.receiver.x,
                                             route.receiver.y,route.receiver.z);
            data["receiver_capacity_litres"]=static_cast<int64_t>(
                route.certified ?
                    flow.core().reservoir(l.portal.destination).capacity.maximum():0);
            // R5 T4 read-only evidence. Opt-in on isolated GPU runner:
            // expose the exact revisioned pre-edit wet domain slices, not
            // merely a local SDF air grid or future geometric capacity.
            // No terrain cache, additional ownership or simulation ticks.
            if(std::getenv("DFL4R_R5_TRACE") &&route.certified &&
               !route.is_spill &&!route.reach_relay) {
                PackedVector3Array old_wet;
                const double wet_head=flow.core().reservoir(
                    l.portal.destination).head();
                const double spacing=route.domain_spacing_m;
                for(const auto& slice:route.domain_slices) {
                    if(slice.head>wet_head+spacing*0.5)break;
                    const double y=slice.head-spacing*0.5;
                    for(const auto& [x,z]:slice.centers_xz)
                        old_wet.push_back(Vector3(x,y,z));
                }
                data["r5_old_wet_centers"]=old_wet;
                data["r5_old_wet_revision"]=static_cast<int64_t>(
                    route.domain_revision);
                data["r5_old_wet_head_m"]=wet_head;
                data["r5_old_wet_spacing_m"]=spacing;
            }

            if(route.certified && !route.is_spill && !route.reach_relay) {
                const auto& receiver=flow.core().reservoir(
                    l.portal.destination);
                Dictionary basin;
                const String id=String::utf8(receiver.id.c_str());
                basin["id"]=id;
                basin["head_m"]=receiver.head();
                basin["litres"]=static_cast<int64_t>(receiver.litres);
                basin["capacity_litres"]=static_cast<int64_t>(
                    receiver.capacity.maximum());
                basin["revision"]=static_cast<int64_t>(
                    route.domain_revision);
                basin["center"]=Vector3(route.receiver.x,
                    receiver.head(),route.receiver.z);
                basin["surface_triangles"]=domain_tris;
                basin["component"]="connected_receiver";
                basin_by_id[id]=basin;
            }
            routes.push_back(data);
            lakes[String::utf8(owner.c_str())]=flow.lake_head(owner);
        }
        for(const auto& [id,fragment]:flow.detached_basins()) {
            const auto& receiver=flow.core().reservoir(id);
            Dictionary basin;
            const String name=String::utf8(id.c_str());
            basin["id"]=name;
            basin["head_m"]=receiver.head();
            basin["litres"]=static_cast<int64_t>(receiver.litres);
            basin["capacity_litres"]=static_cast<int64_t>(
                receiver.capacity.maximum());
            basin["revision"]=static_cast<int64_t>(
                fragment.surface_revision);
            basin["center"]=Vector3(fragment.domain.center_x,
                receiver.head(),fragment.domain.center_z);
            PackedVector3Array triangles;
            for(const auto& v:fragment.surface)
                triangles.push_back(Vector3(v.x,v.y,v.z));
            basin["surface_triangles"]=triangles;
            basin["component"]="detached_partition";
            basin["parent"]=String::utf8(fragment.parent.c_str());
            basin_by_id[name]=basin;
        }
        out["basins"]=basin_by_id.values();
        Array annexes;
        for(const auto& [owner,triangles]:flow.annex_surfaces()) {
            Dictionary annex;
            annex["owner"]=String::utf8(owner.c_str());
            annex["head_m"]=flow.core().reservoir(owner).head();
            annex["owner_litres"]=static_cast<int64_t>(
                flow.core().reservoir(owner).litres);
            annex["owner_capacity_litres"]=static_cast<int64_t>(
                flow.core().reservoir(owner).capacity.maximum());
            annex["revision"]=static_cast<int64_t>(flow.terrain_revision());
            PackedVector3Array mesh;
            for(const auto& p:triangles)
                mesh.push_back(Vector3(p.x,p.y,p.z));
            annex["surface_triangles"]=mesh;
            annexes.push_back(annex);
        }
        out["annexes"]=annexes;
        out["annex_count"]=static_cast<int64_t>(flow.annex_count());
        out["annex_last_state"]=String::utf8(flow.annex_last_state().c_str());
        out["annex_last_revision"]=static_cast<int64_t>(
            flow.annex_last_revision());
        out["annex_last_probes"]=static_cast<int64_t>(
            flow.annex_last_probes());
        out["dfl4_domains"]=flow.domain_survey_mode();
        out["spill_last_state"]=String::utf8(flow.spill_last_state().c_str());
        out["spill_last_probes"]=static_cast<int64_t>(flow.spill_last_probes());
        out["spill_last_revision"]=static_cast<int64_t>(flow.spill_last_revision());
        out["detached_basins"]=static_cast<int64_t>(
            flow.detached_count());
        out["merge_last_state"]=String::utf8(
            flow.merge_last_state().c_str());
        out["accepted_usec"]=state_->hydro_accepted_us;
        out["pending_openings"]=static_cast<int64_t>(flow.pending_openings());
        Array opening_debug;
        for(const auto& d:flow.opening_diagnostics()) {
            Dictionary entry;
            entry["failed_sample"]=d.failed_at;
            entry["sdf"]=d.sdf;
            entry["revision"]=static_cast<int64_t>(d.revision);
            entry["checks"]=static_cast<int64_t>(d.checks);
            entry["open_mask"]=static_cast<int64_t>(d.open_mask);
            entry["mouth"]=Vector3(d.mouth.x,d.mouth.y,d.mouth.z);
            opening_debug.push_back(entry);
        }
        out["opening_diagnostics"]=opening_debug;
        out["activation_count"]=static_cast<int64_t>(flow.activation_count());
        Dictionary outlets_per_source;
        for(const Variant& key:lakes.keys()) {
            const String id=key;
            outlets_per_source[id]=static_cast<int64_t>(
                flow.outlet_count(narrow(id)));
        }
        out["outlets_per_source"]=outlets_per_source;
        out["routes"]=routes;
        out["lake_heads"]=lakes;
        out["total_admitted"]=static_cast<int64_t>(flow.total_admitted());
        out["total_delivered"]=static_cast<int64_t>(flow.total_delivered());
        out["current_revision"]=static_cast<int64_t>(flow.terrain_revision());
        out["preflight_ms"]=state_->hydro_preflight_ms;
        out["preflight_acquisition_ms"]=state_->hydro_preflight_acquisition_ms;
        // Audit is a diagnostic call, not in the solver-timing path.
        flow.audit();
        out["ledger_exact"]=true;
    }catch(const std::exception& e) {
        out["ledger_exact"]=false;
        out["error"]=String::utf8(e.what());
    }
    return out;
}

String V3WorldSession::get_fluid_json() const {
    if(!state_ || state_->fluid.is_null()) return {};
    return String::utf8(state_->fluid.dump().c_str());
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
    try {
        if(add && state_->rpl_enabled && state_->rpl &&
           state_->rpl->edit_would_overlap_water({center.x,center.y,center.z},radius)) {
            last_error_="RPL2 edit intersects wet owner; conservative refuge not certified";
            return "deferred";
        }
        sandbox::fluids::Preflight fluid_preflight;
        if(state_->hydro_enabled) {
            RevisionedVoxelProbe probe(world,state_->core->revision());
            const auto started=Time::get_singleton()->get_ticks_usec();
            fluid_preflight=state_->hydro->preflight(
                {center.x,center.y,center.z},radius,add,state_->core->revision(),probe);
            state_->hydro_preflight_ms=static_cast<double>(
                Time::get_singleton()->get_ticks_usec()-started)/1000.0;
            state_->hydro_preflight_acquisition_ms=probe.acquisition_ms();
            if(!fluid_preflight.allowed) {
                last_error_=String::utf8(fluid_preflight.reason.c_str());
                return "deferred";
            }
        }
        state_->adapter.world=world;
        const auto r=state_->core->submit({static_cast<uint64_t>(command),{center.x,center.y,center.z},radius,add,slot});
        state_->adapter.world=nullptr;
        if(r==sc::CommandResult::accepted && state_->hydro_enabled) {
            state_->hydro->on_edit(fluid_preflight,state_->core->revision());
            if(fluid_preflight.candidate) {
                state_->hydro_last_shore_edit_us=Time::get_singleton()->get_ticks_usec();
                UtilityFunctions::print("DFL31_SHORE_EDIT_ACCEPTED revision=",
                    static_cast<int64_t>(state_->core->revision()),
                    " radius=",radius);
            }
        }
        if(r==sc::CommandResult::accepted && state_->rpl_enabled && state_->rpl) {
            const auto revision=state_->core->revision();
            RevisionedVoxelProbe probe(world,revision);
            const auto sample=[&](sandbox::rpl::Vec3 p,std::uint64_t rev)
                    ->std::optional<double> {
                double value=0;
                if(!probe.sample({p.x,p.y,p.z},rev,value))return std::nullopt;
                return value;
            };
            state_->rpl_openings_seen+=state_->rpl->on_edit(
                {center.x,center.y,center.z},radius,add,revision,sample);
            state_->rpl_last_revision=revision;
        }
        last_error_=String();
        return String(status_name(r));
    }catch(const std::exception& e) {
        state_->adapter.world=nullptr;
        last_error_=String::utf8(e.what());
        return "rejected";
    }
}
Dictionary V3WorldSession::peek_terrain_event() const {
    Dictionary d;
    if(!state_) return d;
    const auto e=state_->core->peek();
    if(!e) return d;
    const auto a=e->bounds.min,b=e->bounds.max;
    {   // feed the edit box to the twins: local re-certification of the water bodies it touches
        const sandbox::scout::Vec3 lo{a.x,a.y,a.z},hi{b.x,b.y,b.z};
        sandbox::scout::twin_note_edit(twins_a()[this],lo,hi,e->revision);
    }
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
        ct::require(!state_->rpl_enabled,
                    "RPL2 hydraulic owners are volatile; save disabled until explicitly authorized persistence");
        ct::require(!dfl3_has_flow(),
                    "DFL3 hydraulic state is volatile until DFL5: cannot checkpoint a wet edit");
        state_->store.finish(state_->core->checkpoint(),terrain_saved,rocks_saved);
        last_error_=String();
        return true;
    } catch(const std::exception &e) {last_error_=String::utf8(e.what());return false;}
}
}
