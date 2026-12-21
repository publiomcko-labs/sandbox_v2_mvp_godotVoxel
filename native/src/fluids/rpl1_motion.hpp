#pragma once
// RPL1 — local, conservative Lagrangian movement, not an SPH/PBF solver.
// Authoritative signed distance is supplied by a revisioned Voxel Tools adapter.
#include "rpl0_core.hpp"
#include "rpl3_temporal_retention.hpp"
#include "rf2_refinement.hpp"
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <unordered_map>
#include <vector>

namespace sandbox::rpl {
inline double dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 cross(Vec3 a,Vec3 b){
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline Vec3 normalized_or(Vec3 v,Vec3 fallback={0,1,0}){
    return v.finite()&&v.norm()>1e-10?v*(1.0/v.norm()):fallback;
}
inline Vec3 remove_inward(Vec3 v,Vec3 normal){
    const double normal_speed=dot(v,normal);
    return normal_speed<0?v-normal*normal_speed:v;
}
inline double equivalent_radius(Litres litres){
    require(litres>0,"parcel must own positive integer litres");
    return std::cbrt(3.0*static_cast<double>(litres)/(4000.0*pi));
}
struct SpatialCell {
    int x=0,y=0,z=0;
    bool operator<(const SpatialCell& b)const{
        return std::tie(x,y,z)<std::tie(b.x,b.y,b.z);
    }
};
constexpr double kCellMetres=0.5;
inline SpatialCell spatial_cell(Vec3 p){
    require(p.finite()&&std::abs(p.x)<1e6&&std::abs(p.y)<1e6&&
            std::abs(p.z)<1e6,"parcel outside local spatial index");
    return {static_cast<int>(std::floor(p.x/kCellMetres)),
            static_cast<int>(std::floor(p.y/kCellMetres)),
            static_cast<int>(std::floor(p.z/kCellMetres))};
}
class SpatialIndex {
public:
    struct Occupant {std::uint64_t id;Vec3 position;double radius;Id material;Vec3 axes;};
    void insert(const Parcel& p) {
        const double radius=equivalent_radius(p.litres);
        // Cap index volume; larger parcels must subdivide before RPL1 motion.
        require(radius<=2.5,"RPL1 requires a subdivided parcel");
        // Index the actual axis-aligned body. Equivalent-volume spheres
        // miss long deformations in the other body's center-bin query.
        const Vec3 bounds=p.half_axes_m;
        require(bounds.finite() && bounds.x>0 && bounds.y>0 &&
                bounds.z>0,"invalid indexed ellipsoid");
        const auto lo=spatial_cell(p.position_m-bounds);
        const auto hi=spatial_cell(p.position_m+bounds);
        for(int x=lo.x;x<=hi.x;++x)
            for(int y=lo.y;y<=hi.y;++y)
                for(int z=lo.z;z<=hi.z;++z)
                    bins_[{x,y,z}].push_back({
                        p.id,p.position_m,radius,p.material,p.half_axes_m});
    }
    void erase(const Parcel& p){
        // A negative relay pose remains valid only while its actual
        // blocker is indexed. Unrelated removals/inserts cannot free it.
        if(!relay_blocked_.empty())
            std::erase_if(relay_blocked_,[&](const auto& item){return item.second==p.id;});
        const auto lo=spatial_cell(p.position_m-p.half_axes_m);
        const auto hi=spatial_cell(p.position_m+p.half_axes_m);
        for(int x=lo.x;x<=hi.x;++x)for(int y=lo.y;y<=hi.y;++y)for(int z=lo.z;z<=hi.z;++z){
            const auto it=bins_.find({x,y,z});
            if(it==bins_.end())continue;
            auto& entries=it->second;
            entries.erase(std::remove_if(entries.begin(),entries.end(),
                [&](const Occupant& other){return other.id==p.id;}),entries.end());
            if(entries.empty())bins_.erase(it);
        }
    }
    bool clear_for(const Parcel& p,const std::set<std::uint64_t>& ignore={})const{
        const auto pos=spatial_cell(p.position_m);
        const auto it=bins_.find(pos);
        if(it==bins_.end())return true;
        const double radius=equivalent_radius(p.litres);
        for(const auto& other:it->second) {
            if(ignore.contains(other.id))continue;
            // Bounding spheres are deliberately stricter than visual ellipsoids.
            if((p.position_m-other.position).norm()<
               0.96*(radius+other.radius))return false;
        }
        return true;
    }
    // RPL3 birth backpressure must use the certified ellipsoid, not a
    // volume-equivalent sphere. Query every candidate footprint cell to
    // avoid the former center-bin false negatives. The sum-of-axes
    // ellipsoid conservatively bounds the Minkowski sum of two aligned
    // ellipsoids; an outside center displacement proves separation.
    bool clear_for_ellipsoid(const Parcel& p,
                             const std::set<std::uint64_t>& ignore={},
                             std::uint64_t* blocker=nullptr)const{
        const Vec3 axes=p.half_axes_m;
        require(axes.finite() && axes.x>0 && axes.y>0 && axes.z>0,
                "invalid ellipsoid birth axes");
        const auto lo=spatial_cell(p.position_m-axes);
        const auto hi=spatial_cell(p.position_m+axes);
        std::set<std::uint64_t> seen;
        for(int x=lo.x;x<=hi.x;++x)
            for(int y=lo.y;y<=hi.y;++y)
                for(int z=lo.z;z<=hi.z;++z){
                    const auto it=bins_.find({x,y,z});
                    if(it==bins_.end())continue;
                    for(const auto& other:it->second){
                        if(ignore.contains(other.id) ||
                           !seen.insert(other.id).second)continue;
                        const Vec3 delta=p.position_m-other.position;
                        const Vec3 sum=axes+other.axes;
                        const double q=(delta.x/sum.x)*(delta.x/sum.x)+
                                       (delta.y/sum.y)*(delta.y/sum.y)+
                                       (delta.z/sum.z)*(delta.z/sum.z);
                        if(q<=1.0){if(blocker)*blocker=other.id;return false;}
                    }
                }
        return true;
    }
    // Only relay trials use this per-index memo. An actual blocker, not
    // a mouth-wide cooldown, justifies skipping an identical body/pose.
    // Never skip the parcel itself; when the blocker is erased the
    // pose is reconsidered immediately, even in the same physics tick.
    bool relay_clear_for_ellipsoid(const Parcel& p){
        const std::array<double,6> key={p.position_m.x,p.position_m.y,p.position_m.z,
                                       p.half_axes_m.x,p.half_axes_m.y,p.half_axes_m.z};
        const auto cached=relay_blocked_.find(key);
        if(cached!=relay_blocked_.end()&&cached->second!=p.id){
            ++relay_cache_hits_;return false;
        }
        std::uint64_t blocker=0;
        if(clear_for_ellipsoid(p,{p.id},&blocker))return true;
        relay_blocked_.insert_or_assign(key,blocker);
        return false;
    }
    std::size_t relay_cache_hits()const{return relay_cache_hits_;}
    std::vector<Occupant> occupants_at(Vec3 p)const{
        const auto it=bins_.find(spatial_cell(p));
        return it==bins_.end()?std::vector<Occupant>{}:it->second;
    }
    std::size_t cells()const{return bins_.size();}
private:
    std::map<SpatialCell,std::vector<Occupant>> bins_;
    std::map<std::array<double,6>,std::uint64_t> relay_blocked_;
    std::size_t relay_cache_hits_=0;
};
enum class MotionPhase {Active,SuspendedUnknown,TerrainConflict,SettlingCandidate,WorkDeferred};
struct MotionState {
    MotionPhase phase=MotionPhase::Active;
    std::uint32_t quiet_contact_ticks=0;
    std::uint32_t blocked_contact_ticks=0;
    bool supported=false;
    // An SDF-approved narrow section must not be reset to a generic
    // spheroid by the very next kinematic update.
    bool channel_shape_locked=false;
    // Certified center travel, excluding changes of center caused solely
    // by a volume-preserving shape change.
    double realized_transport_mps=0.0;
    // Numerical ownership partition, not a physical spring or cooldown:
    // do not immediately undo a SDF-certified split while both children
    // still occupy the original physical water column.
    std::uint64_t split_lineage_id=0;
    Vec3 split_reference_position{};
    Vec3 surface_normal{0,1,0};
    RetentionHistory retention;
    std::uint64_t last_relay_tick=std::numeric_limits<std::uint64_t>::max();
};
struct MotionReport {
    StepReport emission;
    std::size_t moved=0,collisions=0,suspended=0,resumed=0,settling=0;
    std::size_t terrain_conflicts=0,work_deferred=0;
    std::size_t energy_limited=0,blocked_contacts=0;
    std::size_t spatial_cells=0,sdf_queries=0,sdf_cache_hits=0;
    std::size_t pressure_cells=0,substeps=0,birth_blocked=0;
    std::size_t narrowing_morphs=0,offcentre_supports=0;
    std::size_t stalled_velocity_reconciled=0;
    std::size_t reservoir_ticks=0;
    // G2a opt-in: a trusted proof of the complete resident swept envelope
    // may skip only intermediate body_state probes. The physical substep
    // count remains unchanged and unknown/absent proof falls back exactly.
    std::size_t fast_sweep_trials=0,fast_sweep_accepted=0,
                fast_sweep_fallbacks=0,fast_sweep_saved_body_probes=0;
    // Actual redundant per-tick cached SDF lookups avoided; raw queries unchanged.
    std::size_t rf2_refinement_saved_lookups=0;
    std::size_t rf22a_contact_sweep_trials=0,rf22a_contact_sweep_accepted=0;
    std::size_t rf22b_floor_attempts=0,rf22b_floor_accepted=0,rf22b_floor_samples=0;
    std::array<std::size_t,9> rf22b_floor_rejection_reasons{};
    std::size_t rf22b_floor_deferred=0,rf22b_floor_unknown=0,rf22b_floor_body_unproved=0;
    std::size_t rf22b_floor_no_witness=0;
    std::size_t rf22b_grants=0,rf22b_waiting=0,rf22b_extensions=0,rf22b_rotations=0;
    std::uint64_t rf22b_max_wait_ticks=0;
};
enum class RelayState {Accepted,Invalid,Unknown,Solid,Occupied,Internal};
struct RelayReceipt {Litres litres=0;std::uint64_t departure_id=0;Vec3 birth{},axes{},velocity{};};
class G21RelayGeometryCache {
public:
    struct ExternalProof {bool clear=false,unknown=false;};
    void reset_if_revision(std::uint64_t revision){
        if(revision_==revision)return;
        entrances_.clear();entrance_fifo_.clear();trials_.clear();trial_fifo_.clear();
        externals_.clear();external_fifo_.clear();
        revision_=revision;hits_=evictions_=0;
    }
    template<class Proof>
    GeometryState entrance(Vec3 from,Vec3 to,std::uint64_t revision,Proof&& proof){
        reset_if_revision(revision);
        const EntranceKey key{bits(from.x),bits(from.y),bits(from.z),
            bits(to.x),bits(to.y),bits(to.z)};
        const auto lookup_started=Clock::now();
        const auto found=entrances_.find(key);
        lookup_ms_+=elapsed_ms(lookup_started);
        if(found!=entrances_.end()){
            ++hits_;return found->second;
        }
        const auto proof_started=Clock::now();
        const auto state=proof();
        proof_ms_+=elapsed_ms(proof_started);
        if(state!=GeometryState::Unknown){
            constexpr std::size_t max_entries=120000;
            if(entrances_.size()>=max_entries&&!entrance_fifo_.empty()){
                entrances_.erase(entrance_fifo_.front());entrance_fifo_.pop_front();++evictions_;
            }
            entrances_.emplace(key,state);entrance_fifo_.push_back(key);
        }
        return state;
    }
    template<class Proof>
    GeometryState trial(const Parcel& parcel,Vec3 from,Vec3 to,std::uint64_t revision,
            Proof&& proof){
        reset_if_revision(revision);
        const Key key{bits(from.x),bits(from.y),bits(from.z),
            bits(to.x),bits(to.y),bits(to.z),
            bits(parcel.position_m.x),bits(parcel.position_m.y),bits(parcel.position_m.z),
            bits(parcel.half_axes_m.x),bits(parcel.half_axes_m.y),bits(parcel.half_axes_m.z),
            bits(parcel.forward.x),bits(parcel.forward.y),bits(parcel.forward.z)};
        const auto lookup_started=Clock::now();
        const auto found=trials_.find(key);
        lookup_ms_+=elapsed_ms(lookup_started);
        if(found!=trials_.end()){
            ++hits_;return found->second;
        }
        const auto proof_started=Clock::now();
        const auto state=proof();
        proof_ms_+=elapsed_ms(proof_started);
        if(state!=GeometryState::Unknown){
            constexpr std::size_t max_entries=120000;
            if(trials_.size()>=max_entries&&!trial_fifo_.empty()){
                trials_.erase(trial_fifo_.front());trial_fifo_.pop_front();++evictions_;
            }
            trials_.emplace(key,state);trial_fifo_.push_back(key);
        }
        return state;
    }
    template<class Proof>
    ExternalProof external(const std::string& owner,std::uint64_t generation,
            Vec3 from,Vec3 to,const Parcel& parcel,double head,
            std::uint64_t revision,Proof&& proof){
        reset_if_revision(revision);
        const ExternalKey key{owner,{generation,revision,bits(head),
            bits(from.x),bits(from.y),bits(from.z),bits(to.x),bits(to.y),bits(to.z),
            bits(parcel.position_m.x),bits(parcel.position_m.y),bits(parcel.position_m.z),
            bits(parcel.half_axes_m.x),bits(parcel.half_axes_m.y),bits(parcel.half_axes_m.z)}};
        const auto lookup_started=Clock::now();
        const auto found=externals_.find(key);
        external_lookup_ms_+=elapsed_ms(lookup_started);
        if(found!=externals_.end()){
            ++external_hits_;return {found->second,false};
        }
        const auto proof_started=Clock::now();
        const auto result=proof();
        external_proof_ms_+=elapsed_ms(proof_started);
        if(!result.unknown){
            constexpr std::size_t max_entries=120000;
            if(externals_.size()>=max_entries&&!external_fifo_.empty()){
                externals_.erase(external_fifo_.front());external_fifo_.pop_front();++evictions_;
            }
            externals_.emplace(key,result.clear);external_fifo_.push_back(key);
        }
        return result;
    }
    std::size_t hits()const{return hits_;}
    std::size_t evictions()const{return evictions_;}
    std::size_t external_hits()const{return external_hits_;}
    void reset_step_metrics(){
        lookup_ms_=proof_ms_=external_ms_=external_lookup_ms_=external_proof_ms_=0;
        external_hits_=0;
    }
    void record_external(double ms){external_ms_+=ms;}
    double lookup_ms()const{return lookup_ms_;}
    double proof_ms()const{return proof_ms_;}
    double external_ms()const{return external_ms_;}
    double external_lookup_ms()const{return external_lookup_ms_;}
    double external_proof_ms()const{return external_proof_ms_;}
private:
    using Clock=std::chrono::steady_clock;
    static double elapsed_ms(Clock::time_point started){
        return std::chrono::duration<double,std::milli>(Clock::now()-started).count();
    }
    using Key=std::array<std::uint64_t,15>;
    using EntranceKey=std::array<std::uint64_t,6>;
    struct ExternalKey {
        std::string owner;
        std::array<std::uint64_t,15> geometry{};
        bool operator==(const ExternalKey&)const=default;
    };
    template<std::size_t N> struct ArrayHash {
        std::size_t operator()(const std::array<std::uint64_t,N>& key)const noexcept{
            std::size_t seed=0xcbf29ce484222325ULL;
            for(const auto value:key){
                seed^=std::hash<std::uint64_t>{}(value);
                seed*=0x100000001b3ULL;
            }
            return seed;
        }
    };
    struct ExternalHash {
        std::size_t operator()(const ExternalKey& key)const noexcept{
            std::size_t seed=std::hash<std::string>{}(key.owner);
            for(const auto value:key.geometry){
                seed^=std::hash<std::uint64_t>{}(value)+0x9e3779b97f4a7c15ULL+
                    (seed<<6)+(seed>>2);
            }
            return seed;
        }
    };
    static std::uint64_t bits(double value){return std::bit_cast<std::uint64_t>(value);}
    std::uint64_t revision_=std::numeric_limits<std::uint64_t>::max();
    std::unordered_map<EntranceKey,GeometryState,ArrayHash<6>> entrances_;
    std::deque<EntranceKey> entrance_fifo_;
    std::unordered_map<Key,GeometryState,ArrayHash<15>> trials_;
    std::deque<Key> trial_fifo_;
    std::unordered_map<ExternalKey,bool,ExternalHash> externals_;
    std::deque<ExternalKey> external_fifo_;
    std::size_t hits_=0,evictions_=0,external_hits_=0;
    double lookup_ms_=0,proof_ms_=0,external_ms_=0;
    double external_lookup_ms_=0,external_proof_ms_=0;
};
struct TopologyRelease {Id debit;Opening mouth;Parcel parcel;};
class MotionCore {
public:
    // Free means a conservative proof covering the COMPLETE moving ellipsoid
    // at every position between endpoints, not merely a center SDF sample:
    // current terrain revision, full chunk/tile residency, interpolation
    // error/seams and margin must all be certified. Unknown is fallback.
    // No live Voxel Tools adapter currently supplies this proof. Its default
    // absence means the original sweep is always used in production.
    using FreeSweepCertificate=std::function<GeometryState(
        const Parcel&,Vec3,Vec3,double,std::uint64_t)>;
    // RF22A: independent full-volume authority, NOT the sampled sweep or
    // G2a flag. Free requires the entire fixed-axis swept AABB to be
    // revision-known and strictly clear with the 2mm stationary body
    // reserve. No extra half-segment margin is needed for a volume proof.
    using ContactSweepCertificate=std::function<GeometryState(
        const Parcel&,Vec3,Vec3,std::uint64_t)>;
    // RF22B synchronous authority: fresh resident trilinear local bed and
    // full stationary envelope. No authority for displacement or debit.
    using LocalFloorCertificate=std::function<LocalFloorResult(const Parcel&,std::uint64_t)>;
    explicit MotionCore(Core& owner):core_(owner){}
    // Only the integrated RPL3 world enables physical same-outlet jet
    // consolidation. Standalone RPL1 retains strict non-overlap births.
    void enable_stream_growth(bool enabled=true){
        stream_growth_enabled_=enabled;
    }
    // R9-G2c-1: opt-in, call-local rejection ordering. No cached SDF
    // verdict survives a call; runtime integration is a separate gate.
    void enable_g2c_lazy_merge_bridge(bool enabled=true){
        g2c_lazy_merge_bridge_=enabled;
    }
    struct G2cMergeProfile {
        std::uint64_t attempts=0,accepted=0,bridge_attempts=0,bridge_reads=0;
        std::uint64_t sdf_reads=0,skips=0,skipped_bridge_reads_upper=0;
    };
    void enable_g2c_merge_profile(bool enabled){
        g2c_merge_profile_enabled_=enabled;
    }
    const G2cMergeProfile& g2c_merge_profile()const{return g2c_merge_profile_;}
    void configure_retention(RetentionConfig config){
        require(std::isfinite(config.seconds)&&config.seconds>0&&
                std::isfinite(config.tolerance_m)&&config.tolerance_m>0,
                "invalid G20 retention config");
        retention_config_=config;
    }
    const RetentionConfig& retention_config()const{return retention_config_;}
    bool retention_candidate(std::uint64_t id)const{
        const auto it=states_.find(id);
        if(it==states_.end())return false;
        const auto& s=it->second;
        return (s.phase==MotionPhase::Active||
                s.phase==MotionPhase::SettlingCandidate)&&
               s.retention.candidate(retention_config_);
    }
    bool retention_candidate(const Parcel& p)const{
        if(!retention_candidate(p.id))return false;
        const auto& h=states_.at(p.id).retention;
        return !h.alternate_floor||h.same_alternate_body(p,p.terrain_revision);
    }
    // Only an actual selected pending G20 survey may request this local
    // extension. It cannot select a region, create a receiver or renew tenure.
    void rf22b_pending_survey(std::uint64_t id){
        auto it=rf22b_grants_.find(id);
        if(it==rf22b_grants_.end()||it->second.extended||!retention_candidate(id))return;
        const auto n=std::count_if(rf22b_grants_.begin(),rf22b_grants_.end(),
            [](const auto& entry){return entry.second.extended;});
        if(n<16)it->second.extended=true;
    }
    void invalidate_retention(std::uint64_t revision){
        for(auto& [id,state]:states_){
            (void)id;
            if(state.retention.revision!=revision)
                state.retention.pause("terrain_revision_pending");
        }
    }
    MotionCore(const MotionCore&)=delete;
    MotionCore& operator=(const MotionCore&)=delete;

    bool relayed_this_tick(std::uint64_t id)const{
        const auto it=states_.find(id);
        return it!=states_.end()&&it->second.last_relay_tick==motion_tick_;
    }
    const MotionState& state(std::uint64_t id)const{
        return states_.at(id);
    }
    const std::map<std::uint64_t,MotionState>& states()const{
        return states_;
    }
    const std::map<std::string,std::uint64_t>& merge_rejects()const{
        return merge_rejects_;
    }

    // One fixed physical step, including RPL0 emission behind a spatial guard.
    // Caller must provide current revision + positive-inside-air signed distance.
    template<class Sampler>
    MotionReport step(double dt,std::uint64_t revision,Sampler&& sdf,
            const std::function<bool(const Parcel&)>& owner_birth_guard={},
            const FreeSweepCertificate& certified_free_sweep={},
            const ContactSweepCertificate& certified_contact_sweep={},
            const LocalFloorCertificate& local_floor={}){
        return step_impl<true>(dt,revision,std::forward<Sampler>(sdf),
                              owner_birth_guard,certified_free_sweep,
                              certified_contact_sweep,local_floor);
    }

private:
    // The legacy-order instantiation is reachable only by the focal fixture.
    // There is no runtime switch, G2 flag, or new temporal credit policy.
    friend struct RF1Fixture;
    friend struct RF2Fixture;
    template<bool PreferMicroGrowth,bool ReuseMicroRefinement=true,class Sampler>
    MotionReport step_impl(double dt,std::uint64_t revision,Sampler&& sdf,
            const std::function<bool(const Parcel&)>& owner_birth_guard={},
            const FreeSweepCertificate& certified_free_sweep={},
            const ContactSweepCertificate& certified_contact_sweep={},
            const LocalFloorCertificate& local_floor={}){
        require(std::isfinite(dt)&&dt>0&&dt<=0.05,"RPL1 fixed step must be <=50ms");
        rf::Scope rf_motion_total(rf::MotionOther);
        MotionReport report;
        // RPL0 tick is emission-event-only: after the source closes it
        // does not advance. Motion retries must instead rotate on a real
        // physics clock or some parcel IDs never get another chance.
        ++motion_tick_;
        auto query=make_cached_sampler(sdf,report,core_.parcels_.size());
        SpatialIndex occupied;
        for(const auto& p:core_.parcels_){
            occupied.insert(p);
            states_.try_emplace(p.id);
        }
        report.spatial_cells=occupied.cells();
        std::vector<LocalDemand> local_demands;
        // Pressure integration is geometric, not an integer-litre owner.
        // The old center-only deposit charged every 640 L flattened sheet
        // to one 0.25 m2 column: 2.56 m artificial head per parcel, causing
        // hundreds of energy clamps and stationary rock contacts on real GPU.
        // Project each 3D ellipsoid over its SDF-approved XZ footprint;
        // distribute its *entire* physical volume across overlapping cells
        // with normalized ellipsoid thickness weights. This is ephemeral
        // acceleration sampling; Core continues to own exact integer litres.
        rf::Scope rf_pressure(rf::Pressure);
        std::map<std::pair<SpatialCell,Id>,double> column;
        std::map<std::uint64_t,std::map<SpatialCell,double>> footprints;
        for(const auto& p:core_.parcels_){
            const auto center=spatial_cell(p.position_m);
            const double rx=p.half_axes_m.x,rz=p.half_axes_m.z;
            const int lo_x=spatial_cell(p.position_m-Vec3{rx,0,0}).x;
            const int hi_x=spatial_cell(p.position_m+Vec3{rx,0,0}).x;
            const int lo_z=spatial_cell(p.position_m-Vec3{0,0,rz}).z;
            const int hi_z=spatial_cell(p.position_m+Vec3{0,0,rz}).z;
            std::vector<std::pair<SpatialCell,double>> weighted;
            double sum=0.0;
            for(int x=lo_x;x<=hi_x;++x)
                for(int z=lo_z;z<=hi_z;++z){
                    const double left=std::max(p.position_m.x-rx,
                                              x*kCellMetres);
                    const double right=std::min(p.position_m.x+rx,
                                              (x+1)*kCellMetres);
                    const double near_z=std::max(p.position_m.z-rz,
                                              z*kCellMetres);
                    const double far_z=std::min(p.position_m.z+rz,
                                              (z+1)*kCellMetres);
                    if(right<=left || far_z<=near_z)continue;
                    const double dx=((left+right)*0.5-p.position_m.x)/rx;
                    const double dz=((near_z+far_z)*0.5-p.position_m.z)/rz;
                    const double thickness=std::sqrt(std::max(
                        0.0,1.0-dx*dx-dz*dz));
                    const double weight=(right-left)*(far_z-near_z)*thickness;
                    if(weight<=0.0)continue;
                    weighted.push_back({{x,center.y,z},weight});
                    sum+=weight;
                }
            auto& footprint=footprints[p.id];
            if(sum<=0.0){
                footprint[center]=static_cast<double>(p.litres);
                column[{center,p.material}]+=static_cast<double>(p.litres);
            }else{
                for(const auto& [cell,weight]:weighted){
                    const double portion=static_cast<double>(p.litres)*
                        weight/sum;
                    footprint[cell]+=portion;
                    column[{cell,p.material}]+=portion;
                }
            }
        }
        report.pressure_cells=column.size();
        rf_pressure.finish();

        for(auto& p:core_.parcels_){
            rf::MotionSample rf_motion(p,report);
            rf::MotionSample rf_support(p,report,rf::Support);
            auto& state=states_.at(p.id);
            const Vec3 start=p.position_m,old_velocity=p.velocity_mps;
            const Vec3 old_axes=p.half_axes_m;
            if(!start.finite()||!old_velocity.finite())
                throw std::invalid_argument("invalid RPL1 parcel kinematics");
            // Retain the nearest lower/flank point from the same complete
            // body certificate. An inclined bank can support an ellipsoid
            // away from its central underside (real G20 F9: 17cm central
            // gap, 4.8mm flank clearance, zero transport for 376 ticks).
            Vec3 flank_point=start;
            double flank_clearance=std::numeric_limits<double>::infinity();
            const auto start_ok=body_state(p,start,revision,query,0.002,
                nullptr,&flank_point,&flank_clearance);
            if(start_ok==GeometryState::Unknown){
                suspend(state,report);continue;
            }
            if(start_ok==GeometryState::Solid){
                // Terrain edit conflict is NOT UNKNOWN. RPL2 terrain preflight
                // must provide a certified refuge; do not teleport this owner.
                state.phase=MotionPhase::TerrainConflict;
                state.retention.pause("terrain_conflict");
                ++report.terrain_conflicts;continue;
            }
            if(state.phase==MotionPhase::SuspendedUnknown){
                ++report.resumed;state.phase=MotionPhase::Active;
            }
            const Vec3 underside=start-Vec3{0,p.half_axes_m.y+0.022,0};
            const auto support_sdf=query(underside,revision);
            if(!support_sdf){
                suspend(state,report);continue;
            }
            bool supported=*support_sdf<=0.11 && *support_sdf>=-0.06 &&
                           old_velocity.y<=0.6;
            Vec3 normal={0,1,0};
            if(supported){
                auto estimated=normal_at(underside,revision,query);
                if(!estimated){
                    suspend(state,report);continue;
                }
                normal=*estimated;
                supported=normal.y>0.15;
            }
            // A vertical fall into an already contacted inclined flank
            // repeatedly collides, discards the tangential velocity and
            // stalls. Recover the physical supporting normal BEFORE
            // integrating gravity. No new SDF reach, position or energy:
            // the point belongs to the current body certificate, all
            // swept/deformation checks still decide actual movement.
            if(!supported && stream_growth_enabled_ &&
               old_velocity.y<=0.6 && flank_clearance<=0.025){
                const auto estimated=normal_at(flank_point,revision,query);
                if(!estimated){
                    suspend(state,report);continue;
                }
                if(estimated->y>0.15){
                    normal=*estimated;
                    supported=true;
                    ++report.offcentre_supports;
                }
            }
            rf_support.finish();
            rf::MotionSample rf_force(p,report,rf::Force);
            const auto& material=core_.materials_.at(p.material);
            Vec3 acceleration{0,-gravity_mps2,0};
            double connected_depth_m=0.0;
            if(supported){
                acceleration=acceleration-normal*dot(acceleration,normal);
                // Pressure/concentration head gradient in neighboring
                // material-specific local columns, only through known air.
                const auto own=footprints.find(p.id);
                auto own_litres=[&](SpatialCell cell)->double{
                    if(own==footprints.end())return 0.0;
                    const auto at=own->second.find(cell);
                    return at==own->second.end()?0.0:at->second;
                };
                const bool confined=stream_growth_enabled_ &&
                    (state.blocked_contact_ticks>0 ||
                     state.channel_shape_locked);
                auto head=[&](SpatialCell cell)->double{
                    const auto it=column.find({cell,p.material});
                    const double total=it==column.end()?0.0:it->second;
                    // A solitary unconstrained parcel cannot accelerate
                    // sideways from its own centroid distribution.
                    const double effective=confined?total:
                        std::max(0.0,total-own_litres(cell));
                    return effective/(1000.0*kCellMetres*kCellMetres);
                };
                const auto cell=spatial_cell(p.position_m);
                auto open_face=[&](int dx,int dz)->bool{
                    // Pressure must not couple two columns across a thin
                    // rock wall or an UNKNOWN gap between their centres.
                    const Vec3 path{static_cast<double>(dx)*kCellMetres,0,
                                    static_cast<double>(dz)*kCellMetres};
                    for(int i=1;i<=10;++i){
                        const auto free=known_clear(
                            p.position_m+path*(static_cast<double>(i)/10),
                            0.03,revision,query);
                        if(free!=GeometryState::Free)return false;
                    }
                    return true;
                };
                const double local_head=head(cell);
                auto transmitted=[&](int dx,int dz)->double{
                    const auto candidate=head({cell.x+dx,cell.y,cell.z+dz});
                    // Identical heads have precisely zero pressure jump
                    // regardless of unknown/solid obstacles. Skip expensive
                    // SDF checks ONLY for that physically force-free case.
                    if(candidate==local_head)return local_head;
                    return open_face(dx,dz)?candidate:local_head;
                };
                const double right=transmitted(1,0);
                const double left=transmitted(-1,0);
                const double front=transmitted(0,1);
                const double back=transmitted(0,-1);
                // A parcel pressed against the lip by an SDF-connected
                // upstream column has real hydrostatic backing even if
                // its exact half-metre bin contains little water.
                connected_depth_m=std::max({local_head,right,left,
                                            front,back});
                // Reconstruct pressure inside the occupied half-metre
                // cell, not solely from its two OUTSIDE neighbors. The
                // old centered difference was exactly zero when all
                // overlapping parcels occupied one cell and both adjacent
                // cells were empty; 1.6 m3 could then sit at the throat
                // indefinitely despite measurable hydraulic head. A
                // bounded quadratic finite-volume reconstruction gives
                // the leading edge a downstream force and the trailing
                // edge an upstream force, without specifying any route.
                // Each neighbor head is already blocked if its actual
                // SDF face is not proven free.
                const Vec3 offset{
                    p.position_m.x-kCellMetres*(cell.x+0.5),0,
                    p.position_m.z-kCellMetres*(cell.z+0.5)};
                const double squared=kCellMetres*kCellMetres;
                // The local curved pressure reconstruction is a
                // COLLECTIVE term: it requires independently owned water
                // in this same hydraulic column. A solitary parcel is
                // otherwise spuriously repelled uphill by its own centroid.
                // When at least two parcels overlap, the total physical
                // column head (not a synthetic impulse) provides the
                // hydrostatic stress that pushes the leading fluid edge.
                const double own_head=own_litres(cell)/(1000.0*squared);
                // Contact at a measured narrow wall also creates
                // asymmetric stress within a single deformed liquid
                // body. A free solitary parcel has no self-pressure
                // acceleration, but a SDF-supported physically confined
                // body may convert its measured column head to tangential
                // motion without penetrating the wall.
                const double neighboring_ownership_head=
                    (local_head>own_head+1e-9 || confined)?
                        local_head:0.0;
                const Vec3 gradient{
                    (right-left)/(2*kCellMetres)+
                      (right-2*neighboring_ownership_head+left)*
                      offset.x/squared,
                    0,
                    (front-back)/(2*kCellMetres)+
                      (front-2*neighboring_ownership_head+back)*
                      offset.z/squared};
                Vec3 pressure=gradient*(-gravity_mps2*0.75);
                pressure=pressure-normal*dot(pressure,normal);
                const double limit=12.0;
                if(pressure.norm()>limit)pressure=pressure*(limit/pressure.norm());
                acceleration=acceleration+pressure;
                // A blocked, overfilled liquid column must be able to
                // rise in physically SDF-free space and cross a true local
                // obstruction. Otherwise dense 10x flows pin hundreds of
                // flattened parcels against a few rock faces forever. The
                // uplift comes ONLY from measured local owned volume above
                // the parcel's supported thickness, never from a timer,
                // destination, stress flag or an invented water surface.
                if(state.blocked_contact_ticks>=6){
                    const double owned_depth=head(cell);
                    const double excess=std::clamp(
                        owned_depth-2.0*p.half_axes_m.y,0.0,2.0);
                    if(excess>0.0)
                        acceleration.y+=gravity_mps2*std::min(1.0,excess);
                }
            }
            Vec3 velocity=old_velocity+acceleration*dt;
            double dissipated_head_m=0.0;
            if(supported){
                // Constraint reaction cancelling normal gravity performs
                // zero work on an immobile support. Only viscous loss of
                // the *projected* tangential velocity consumes head.
                velocity=remove_inward(velocity,normal);
                const double tangential_before=dot(velocity,velocity);
                velocity=velocity*std::exp(-std::min(15.0,
                    0.10*material.viscosity_ratio)*dt);
                dissipated_head_m+=std::max(0.0,tangential_before-
                    dot(velocity,velocity))/(2.0*gravity_mps2);
            }
            // RPL1 has bounded pressure, but an ellipsoid repeatedly hitting
            // a concave rock contact can otherwise accumulate vertical kinetic
            // energy while not descending. Enforce gravitational + local
            // hydrostatic available head, NOT an arbitrary speed threshold:
            // a 6m physical fall cannot manufacture a 70m/s parcel.
            const auto outlet=core_.outlets_.find(p.source_opening);
            if(outlet!=core_.outlets_.end()){
                const auto& source=core_.reservoirs_.at(
                    outlet->second.geometry.source);
                // The maximum *capacity* head is not the energy owned by water.
                // For legacy hand-injected parcels, initialize once from
                // the actual source head, then carry it with the parcel.
                const double source_top=source.head();
                const double launch_energy=std::max(source_top,
                    start.y+old_velocity.norm()*old_velocity.norm()/
                        (2.0*gravity_mps2));
                if(!std::isfinite(p.energy_head_m))
                    p.energy_head_m=launch_energy;
                const auto local=column.find({
                    spatial_cell(p.position_m),p.material});
                const double local_head=local==column.end()?0.0:
                    static_cast<double>(local->second)/
                    (1000.0*kCellMetres*kCellMetres);
                const double water_head=std::min(2.0,std::max(
                    local_head,connected_depth_m));
                // Positive head is measured, not a floor of 0.75 m plus a
                // 0.5 m fictitious allowance. Existing launch energy
                // survives source depletion; local owned-column pressure
                // can contribute only where physically measured.
                const double potential_m=std::max(0.0,
                    p.energy_head_m-start.y+water_head);
                const double max_speed=std::sqrt(
                    2.0*gravity_mps2*potential_m);
                const double speed=velocity.norm();
                if(speed>max_speed && speed>0){
                    velocity=velocity*(max_speed/speed);
                    ++report.energy_limited;
                }
            }
            rf_force.finish();
            rf::MotionSample rf_sweep(p,report,rf::Sweep);
            const Vec3 movement=velocity*dt;
            const double dist=movement.norm();
            // Moving support points; <=15mm certified swept bound. The
            // half-segment SDF margin must remain below the resting gap;
            // otherwise tangential flow falsely collides with flat ground.
            // RPL3's moving stream uses a 20mm Lipschitz-bounded sweep
            // rather than 15mm. The existing half-segment SDF margin
            // still certifies the entire swept path, including narrow cuts.
            const double sweep=stream_growth_enabled_?0.020:0.015;
            const int pieces=std::max(1,static_cast<int>(std::ceil(dist/sweep)));
            if(pieces>256){
                state.phase=MotionPhase::WorkDeferred;
                state.retention.pause("work_deferred");
                ++report.work_deferred;
                continue; // bounded work is exposed; owner is retained
            }
            Vec3 safe=start;
            Vec3 impact=start;
            double vertical_reseat=0.0;
            bool hit=false,unknown=false;
            bool tried_packed_reshape=false;
            bool contact_sweep_attempted=false,contact_sweep_accepted=false;
            std::size_t accepted_narrowings=0;
            // G2a: no new timestep, no speculative SDF Lipschitz bound.
            // A caller-provided authoritative envelope proof must include
            // residency/epoch, full axes, swept path and the SAME clearance
            // margin as the original per-substep tests. A missing, negative
            // or unknown proof takes the exact original fallback.
            bool fast_free=false;
            if(certified_free_sweep && !supported &&
               !state.channel_shape_locked && dist>0.025 && pieces>1){
                ++report.fast_sweep_trials;
                const double margin=0.004+dist/(2.0*pieces);
                if(certified_free_sweep(p,start,start+movement,margin,
                                        revision)==GeometryState::Free){
                    fast_free=true;
                    safe=start+movement;
                    report.substeps+=static_cast<std::size_t>(pieces);
                    ++report.fast_sweep_accepted;
                    report.fast_sweep_saved_body_probes+=
                        static_cast<std::size_t>(pieces);
                }else ++report.fast_sweep_fallbacks;
            }
            for(int i=1;i<=pieces && !fast_free;++i){
                ++report.substeps;
                const Vec3 at=start+movement*(static_cast<double>(i)/pieces)+
                              Vec3{0,vertical_reseat,0};
                const double margin=0.004+dist/(2.0*pieces);
                Vec3 blocked_at=at;
                auto verdict=body_state(p,at,revision,query,margin,&blocked_at);
                if(verdict==GeometryState::Solid && margin>0.006){
                    // Bounded adaptive Lipschitz sweep: a 20mm outer step
                    // can be too conservative for a physically open 5-10mm
                    // side clearance. Sample every refined segment instead
                    // of waiving any SDF collision. All 17 body probes and
                    // each subsegment's 1-Lipschitz half-length margin
                    // must be known free. UNKNOWN never becomes rock.
                    // Dyadic locations repeat between refinement levels.
                    // Only a previously blocked micro-owner can use the
                    // call-local observation cache. It is destroyed before
                    // any accepted move, reshape or another swept piece.
                    [[maybe_unused]] std::optional<std::array<
                        RF2RefinementObservation<GeometryState>,9>> observations;
                    if constexpr(ReuseMicroRefinement){
                        if(stream_growth_enabled_&&p.litres<=5&&
                           state.blocked_contact_ticks>0)observations.emplace();
                    }
                    for(const int subdivisions:{2,4,8}){
                        const double refined=0.0025+
                            dist/(2.0*pieces*subdivisions);
                        bool all_free=true,has_unknown=false;
                        for(int sub=0;sub<=subdivisions;++sub){
                            const Vec3 loc=safe+(at-safe)*
                                (static_cast<double>(sub)/subdivisions);
                            auto check=GeometryState::Unknown;
                            if constexpr(ReuseMicroRefinement){
                                if(observations){
                                    // 2,4,8 are exact binary fractions. At
                                    // each repeated index the center, axes
                                    // and revision are identical; the
                                    // existing tick cache already fixes
                                    // every individual sampled value.
                                    auto& observation=(*observations)[
                                        static_cast<std::size_t>(sub*(8/subdivisions))];
                                    check=observation.evaluate(refined,[&](auto& proof){
                                        auto capture=[&](Vec3 point,std::uint64_t sample_revision){
                                            auto value=query(point,sample_revision);
                                            proof.record(value);
                                            return value;
                                        };
                                        return body_state(p,loc,revision,capture,refined);
                                    },report.rf2_refinement_saved_lookups);
                                }else check=body_state(p,loc,revision,query,refined);
                            }else check=body_state(p,loc,revision,query,refined);
                            if(check==GeometryState::Unknown){
                                has_unknown=true;all_free=false;break;
                            }
                            if(check!=GeometryState::Free){
                                all_free=false;break;
                            }
                        }
                        if(all_free){
                            verdict=GeometryState::Free;break;
                        }
                        if(has_unknown){
                            verdict=GeometryState::Unknown;break;
                        }
                    }
                }
                // RF22A: a sample may reject the clearance bound while the
                // actual full swept volume is clear. Only the independent
                // authority can waive that *sampling* bound. The normal
                // and positive probe merely screen near-tangential cases;
                // they cannot certify movement. Once per owner/tick; no
                // shape/reseat already committed, same physical endpoint.
                if(verdict==GeometryState::Solid && certified_contact_sweep &&
                   stream_growth_enabled_ && p.litres<=5 &&
                   !contact_sweep_attempted && !tried_packed_reshape &&
                   vertical_reseat==0.0 && dist>0.0){
                    contact_sweep_attempted=true;
                    // Diagnostic screening must not populate the original
                    // millimetre-key cache: a refused proof must leave the
                    // baseline sampled fallback's observations unchanged.
                    auto screen=[&](Vec3 point,std::uint64_t rev){
                        ++report.sdf_queries;
                        auto value=sdf(point,rev);
                        if(value&&!std::isfinite(*value))value=std::nullopt;
                        return value;
                    };
                    const auto clearance=screen(blocked_at,revision);
                    if(clearance && *clearance>0.002){
                        const auto n=normal_at(blocked_at,revision,screen);
                        if(n && std::abs(dot(*n,movement*(1.0/dist)))<=0.1){
                            ++report.rf22a_contact_sweep_trials;
                            // Certify from ORIGINAL start, not only the
                            // remainder after the sampled substeps.
                            const auto endpoint=start+movement;
                            rf::ProofScope proof_scope;
                            rf::witness("RF22A_BEGIN",p,rf::proof_attempt,motion_tick_,revision);
                            const auto contact_verdict=certified_contact_sweep(p,start,endpoint,revision);
                            rf::witness("RF22A_TRIAL",p,rf::proof_attempt,motion_tick_,revision,
                                static_cast<int>(contact_verdict),*clearance,
                                n->x,n->y,n->z,start.x,start.y,start.z,
                                endpoint.x,endpoint.y,endpoint.z,
                                blocked_at.x,blocked_at.y,blocked_at.z);
                            if(contact_verdict==GeometryState::Free){
                                safe=endpoint;
                                contact_sweep_accepted=true;
                                ++report.rf22a_contact_sweep_accepted;
                                report.substeps+=static_cast<std::size_t>(pieces-i);
                                break;
                            }
                        }
                    }
                }
                if(verdict==GeometryState::Solid && supported){
                    // A shallow rising/uneven channel is not a static wall.
                    // Follow *certified free space* by lifting against the
                    // measured contact normal, never by bypassing a rock face.
                    auto contact_normal=normal_at(blocked_at,revision,query);
                    const auto contact_value=query(blocked_at,revision);
                    if(contact_normal&&contact_value&&contact_normal->y>0.45){
                        const double lift=std::clamp(
                            margin+0.018-*contact_value,0.0,0.14);
                        const Vec3 raised=at+Vec3{0,lift,0};
                        const Vec3 midway=(safe+raised)*0.5;
                        if(lift>0.0 &&
                           body_state(p,midway,revision,query,0.002)==
                               GeometryState::Free &&
                           body_state(p,raised,revision,query,margin)==
                               GeometryState::Free){
                            vertical_reseat+=lift;
                            safe=raised;
                            continue;
                        }
                    }
                }
                if(verdict==GeometryState::Solid && supported &&
                   stream_growth_enabled_ && !tried_packed_reshape &&
                   state.blocked_contact_ticks>=3 &&
                   (motion_tick_+p.id)%4==0){
                    tried_packed_reshape=true;
                    // Dense physical water column, not a timer or a target
                    // receiver, supplies the hydrostatic head to narrow a
                    // supported sheet. A solitary parcel cannot climb rock.
                    const auto local=column.find({
                        spatial_cell(start),p.material});
                    const double depth=std::max(connected_depth_m,
                        local==column.end()?0.0:
                        static_cast<double>(local->second)/
                        (1000.0*kCellMetres*kCellMetres));
                    const double previous=p.half_axes_m.y;
                    if(depth>0.0){
                        // Lateral extrusion at the SAME height requires
                        // no invented uplift/head: a liquid ellipsoid can
                        // trade width for length against a known rock bank
                        // while conserving 4*pi*a*b*c/3 exactly. Hydrostatic
                        // surplus is required only for a TALLER shape.
                        const bool can_rise=depth>2.0*previous+0.08;
                        const double r=equivalent_radius(p.litres);
                        const double cubic=r*r*r;
                        const double ratio=p.half_axes_m.x/
                            std::max(0.01,p.half_axes_m.z);
                        bool adapted=false;
                        for(const double factor:{1.0,1.35,1.80,2.50,3.0}){
                            if(factor>1.0 && !can_rise)continue;
                            const double h=factor==1.0?previous:
                                std::min({0.65,previous*factor,depth*0.52});
                            if(factor>1.0 && h<=previous+0.018)continue;
                            // An SDF-certified channel can be narrow
                            // perpendicular to travel while remaining long
                            // along its axis. A fixed near-circular supported
                            // sheet strands physical water at the bank.
                            // Probe both elongated axes; SDF and swept
                            // deformation still decide every acceptance.
                            for(const double aspect_factor:{
                                    1.0,0.75,1.25,0.45,2.2,0.35,2.6}){
                                const double aspect=std::clamp(
                                    ratio*aspect_factor,0.35,2.6);
                                const double horizontal=cubic/h;
                                const Vec3 axes={
                                    std::sqrt(horizontal*aspect),h,
                                    std::sqrt(horizontal/aspect)};
                                if(axes.x>0.90 || axes.z>0.90)continue;
                                Parcel narrower=p;
                                narrower.half_axes_m=axes;
                                const double rise=h-previous;
                                const Vec3 mid=safe+Vec3{0,rise*0.5,0};
                                const Vec3 new_safe=safe+Vec3{0,rise,0};
                                const Vec3 new_at=at+Vec3{0,rise,0};
                                Parcel halfway=p;
                                halfway.half_axes_m=
                                    (p.half_axes_m+axes)*0.5;
                                if(body_state(halfway,mid,revision,query,
                                              0.002)!=GeometryState::Free ||
                                   body_state(narrower,new_safe,revision,
                                              query,0.002)!=GeometryState::Free ||
                                   body_state(narrower,
                                              (new_safe+new_at)*0.5,revision,
                                              query,0.002)!=GeometryState::Free ||
                                   body_state(narrower,new_at,revision,
                                              query,margin)!=GeometryState::Free)
                                    continue;
                                // Each accepted deformation preserves
                                // ellipsoid volume exactly. The rising
                                // centre keeps the rock-contact bottom at
                                // its original SDF-certified elevation.
                                p.half_axes_m=axes;
                                state.channel_shape_locked=true;
                                vertical_reseat+=rise;
                                safe=new_at;
                                ++accepted_narrowings;
                                adapted=true;
                                break;
                            }
                            if(adapted)break;
                        }
                        if(adapted)continue;
                    }
                }
                if(verdict==GeometryState::Unknown){unknown=true;break;}
                if(verdict==GeometryState::Solid){
                    hit=true;impact=blocked_at;break;
                }
                safe=at;
            }
            rf_sweep.finish();
            rf::MotionSample rf_post(p,report,rf::PostMotion);
            if(unknown){
                p.position_m=start;p.velocity_mps=old_velocity;
                p.half_axes_m=old_axes; // UNKNOWN cannot commit deformation
                suspend(state,report);continue;
            }
            p.position_m=safe;
            if(hit){
                const auto estimated=normal_at(impact,revision,query);
                if(!estimated){
                    p.position_m=start;p.velocity_mps=old_velocity;
                    p.half_axes_m=old_axes;
                    suspend(state,report);continue;
                }
                normal=*estimated;
                // Charge only pre-existing inward momentum actually
                // dissipated by a travelled impact. An acceleration into
                // an immobile constraint is a zero-work reaction.
                const double inward=std::min(0.0,dot(old_velocity,normal));
                velocity=remove_inward(velocity,normal);
                if((safe-start).norm()>0.002)
                    dissipated_head_m+=(inward*inward)/
                        (2.0*gravity_mps2);
                supported=normal.y>0.15;
                ++report.collisions;
                const double realized=(safe-start).norm();
                // Rock collision already projected away the *inward normal*
                // velocity above. Multiplying the remaining tangent by 0.45
                // on each blocked 20mm sweep erroneously killed real downhill
                // channel flow after 300+ contacts (G5 76kL jammed). Keep the
                // SDF-certified tangent; ordinary viscosity has already
                // dissipated energy this tick. No velocity through rock,
                // artificial lateral impulse or uphill discharge is added.
                if(dist>0.01 && realized<dist*0.12){
                    if(state.blocked_contact_ticks<10000)
                        ++state.blocked_contact_ticks;
                    ++report.blocked_contacts;
                }else state.blocked_contact_ticks=0;
            }else state.blocked_contact_ticks=0;
            // Rock can reject nearly the entire *proposed* trajectory.
            // The old solver retained the rejected high tangential velocity
            // (8-10 m/s on 489 stalled F9 parcels for 100+ ticks). It then
            // re-swept that impossible 40-50cm displacement on every tick,
            // repeatedly clipped against terrain, blocked all 88 candidate
            // coalescence probes by nominal speed, and monopolized SDF CPU.
            // After repeated confirmed low-progress contacts, reconcile
            // nominal kinematics with actual SDF-approved translation.
            // Exclude vertical re-seating that arises from conservative
            // deformation: a shape change is not center-of-mass transport.
            const Vec3 physical_delta=safe-start-
                Vec3{0,vertical_reseat,0};
            const Vec3 realized_velocity=physical_delta*(1.0/dt);
            state.realized_transport_mps=realized_velocity.norm();
            if(hit && state.blocked_contact_ticks>=12 &&
               state.realized_transport_mps<velocity.norm()){
                const double before=dot(velocity,velocity);
                velocity=realized_velocity;
                dissipated_head_m+=std::max(0.0,before-
                    dot(velocity,velocity))/(2.0*gravity_mps2);
                ++report.stalled_velocity_reconciled;
            }
            report.narrowing_morphs+=accepted_narrowings;
            p.velocity_mps=velocity;
            // Friction and inelastic normal impacts consume the parcel's
            // available mechanical head. Descending converts potential
            // energy into motion; a later source drawdown cannot retroactively
            // remove energy from an already released parcel.
            if(std::isfinite(p.energy_head_m))
                p.energy_head_m=std::max(p.position_m.y,
                    p.energy_head_m-dissipated_head_m);
            p.terrain_revision=revision;
            state.supported=supported;
            state.surface_normal=normal;
            state.phase=MotionPhase::Active;
            // Update kinematic ellipsoid only if the revisioned SDF confirms it.
            // A certified narrow body cannot snap back to the generic
            // flattened collision shape while it remains on this bed.
            // Once unsupported, any return to a free-flowing shape still
            // requires a complete revisioned SDF certificate.
            const auto new_axes=state.channel_shape_locked && supported?
                p.half_axes_m:shape_for(p,supported,velocity);
            Parcel trial=p;
            trial.half_axes_m=new_axes;
            // The new path certifies its fixed axes. Any subsequent
            // deformation on that path must fit a complete enclosing
            // max-axes box too, otherwise keep the certified original.
            const auto shape_proved=[&](){
                if(!contact_sweep_accepted)return true;
                if(new_axes.x==p.half_axes_m.x&&new_axes.y==p.half_axes_m.y&&
                   new_axes.z==p.half_axes_m.z)return true;
                Parcel envelope=p;
                envelope.half_axes_m={
                    std::max(p.half_axes_m.x,new_axes.x),
                    std::max(p.half_axes_m.y,new_axes.y),
                    std::max(p.half_axes_m.z,new_axes.z)};
                return certified_contact_sweep(envelope,p.position_m,
                           p.position_m,revision)==GeometryState::Free;
            };
            if(body_state(trial,p.position_m,revision,query,0.002)==
               GeometryState::Free && shape_proved()){
                p.half_axes_m=new_axes;
                if(!supported)state.channel_shape_locked=false;
                // Flattening reduces vertical half-axis. Without re-seating,
                // pressure-free parcels can hover above the supporting rock.
                if(supported&&normal.y>0.25){
                    const auto contact_gap=query(
                        p.position_m-Vec3{0,new_axes.y,0},revision);
                    if(contact_gap&&*contact_gap>0.018){
                        const double drop=std::min(0.05,*contact_gap-0.018);
                        trial=p;
                        trial.position_m.y-=drop;
                        if(body_state(trial,trial.position_m,revision,query,
                                      0.003)==GeometryState::Free &&
                           (!contact_sweep_accepted ||
                            certified_contact_sweep(p,p.position_m,
                                trial.position_m,revision)==GeometryState::Free))
                            p.position_m=trial.position_m;
                    }
                }
            }
            if(supported&&velocity.norm()<0.09){
                if(state.quiet_contact_ticks<10000)++state.quiet_contact_ticks;
                if(state.quiet_contact_ticks>=20){
                    state.phase=MotionPhase::SettlingCandidate;
                    ++report.settling;
                }
            }else state.quiet_contact_ticks=0;
            rf_post.finish();
            rf::MotionSample rf_retention(p,report,rf::Retention);
            if(stream_growth_enabled_)
                update_retention(state,p,revision,dt,query,local_floor,report,&local_demands);
            ++report.moved;
        }
        // Retention has no kinetic authority. Allocate only after all actual
        // final-body demands are known, without reordering the motion loop.
        rf22b_service(local_demands,revision,dt,local_floor,report);
        // Clean metadata after RPL0 accounting-only absorption.
        std::set<std::uint64_t> ids;
        for(const auto& p:core_.parcels_)ids.insert(p.id);
        for(auto it=states_.begin();it!=states_.end();){
            if(!ids.contains(it->first))it=states_.erase(it);
            else ++it;
        }
        // Motion can free a previously backpressured opening. The birth guard
        // uses the new positions and reserves every accepted slot this step.
        SpatialIndex births;
        std::map<std::uint64_t,std::size_t> locations;
        for(std::size_t i=0;i<core_.parcels_.size();++i){
            births.insert(core_.parcels_[i]);
            locations.emplace(core_.parcels_[i].id,i);
        }
        bool owner_allowed=false,birth_clear=false;
        auto guard=[&](const Parcel& candidate)->bool{
            owner_allowed=!owner_birth_guard||owner_birth_guard(candidate);
            birth_clear=owner_allowed&&births.clear_for_ellipsoid(candidate);
            if(!birth_clear)++report.birth_blocked;
            return birth_clear;
        };
        auto reserve=[&](const Parcel& candidate){
            // Core invokes this ONLY on the actual EMIT_NEW branch.
            // No speculative insertion or consumption of the next ID.
            Parcel reserved=candidate;
            reserved.id=core_.next_parcel_id_;
            require(locations.emplace(reserved.id,core_.parcels_.size()).second,
                    "duplicate birth reservation");
            births.insert(reserved);
        };
        std::set<std::uint64_t> grown_owners;
        auto grow=[&](const Parcel& proposed)
            ->std::optional<std::pair<std::size_t,Parcel>>{
            if(!stream_growth_enabled_||!owner_allowed)
                return std::nullopt;
            const bool preferred=PreferMicroGrowth&&birth_clear&&proposed.litres<=5;
            auto same_vec=[](Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
            for(const auto& occupant:births.occupants_at(proposed.position_m)){
                const auto target=locations.find(occupant.id);
                if(target==locations.end() ||
                   target->second>=core_.parcels_.size() ||
                   grown_owners.contains(occupant.id))continue;
                const Parcel& old=core_.parcels_[target->second];
                if(old.id!=occupant.id ||
                   old.source_opening!=proposed.source_opening ||
                   old.emission_witness.version!=proposed.emission_witness.version ||
                   old.relay_origin_opening!=proposed.relay_origin_opening ||
                   old.relay_origin_owner!=proposed.relay_origin_owner ||
                   old.material!=proposed.material ||
                   old.terrain_revision!=revision ||
                   (old.velocity_mps-proposed.velocity_mps).norm()>2.0 ||
                   (old.position_m-proposed.position_m).norm()>
                       0.96*(equivalent_radius(old.litres)+
                             equivalent_radius(proposed.litres)))
                    continue;
                if(preferred){
                    // A new choice must not join an unresolved, relayed or
                    // differently witnessed body just because it is nearby.
                    // Preserve the historical fallback's eligibility.
                    const auto state=states_.find(old.id);
                    const auto& a=old.emission_witness;
                    const auto& b=proposed.emission_witness;
                    if(state==states_.end()||
                       (state->second.phase!=MotionPhase::Active&&
                        state->second.phase!=MotionPhase::SettlingCandidate)||
                       old.relay_hops!=proposed.relay_hops||
                       a.revision!=b.revision||a.adaptive!=b.adaptive||
                       !same_vec(a.throat,b.throat)||!same_vec(a.outward,b.outward)||
                       !same_vec(a.end,b.end)||!same_vec(a.direction,b.direction)||
                       !same_vec(a.tangent,b.tangent)||
                       !std::isfinite(old.energy_head_m)||
                       !std::isfinite(proposed.energy_head_m))continue;
                }
                const Litres total=add_exact(old.litres,proposed.litres);
                if(total>500 || equivalent_radius(total)>0.75)continue;
                const double old_share=static_cast<double>(old.litres)/
                                       static_cast<double>(total);
                const double new_share=1.0-old_share;
                Parcel merged=old;
                merged.litres=total;
                merged.position_m=old.position_m*old_share+
                                  proposed.position_m*new_share;
                merged.velocity_mps=old.velocity_mps*old_share+
                                    proposed.velocity_mps*new_share;
                if(std::isfinite(old.energy_head_m) &&
                   std::isfinite(proposed.energy_head_m))
                    merged.energy_head_m=old.energy_head_m*old_share+
                                         proposed.energy_head_m*new_share;
                merged.half_axes_m=old.half_axes_m*
                    std::cbrt(static_cast<double>(total)/
                              static_cast<double>(old.litres));
                merged.terrain_revision=revision;
                if constexpr(PreferMicroGrowth){
                    if(preferred&&merged.position_m.y+
                       dot(merged.velocity_mps,merged.velocity_mps)/(2.0*gravity_mps2)>
                           merged.energy_head_m+1e-9)continue;
                }
                if(body_state(merged,merged.position_m,revision,query,0.005)!=
                   GeometryState::Free)continue;
                if((owner_birth_guard&&!owner_birth_guard(merged))||
                   !births.clear_for_ellipsoid(merged,{old.id}))continue;
                grown_owners.insert(old.id);
                // Insert revised extent: the superseded smaller extent is
                // deliberately still present for conservative collision
                // checks until the next movement tick.
                births.insert(merged);
                return std::make_pair(target->second,std::move(merged));
            }
            return std::nullopt;
        };
        report.emission=core_.step(dt,revision,query,
            std::function<bool(const Parcel&)>(guard),
            std::function<std::optional<std::pair<std::size_t,Parcel>>(
                const Parcel&)>(grow),
            std::function<void(const Parcel&)>(reserve),
            PreferMicroGrowth&&stream_growth_enabled_);
        for(const auto& p:core_.parcels_){
            auto& state=states_.try_emplace(p.id).first->second;
            // Same physical jet grew; validate its new bottom without
            // double-counting the simulated interval or resetting its age.
            if(stream_growth_enabled_&&grown_owners.contains(p.id)&&
               (state.phase==MotionPhase::Active||
                state.phase==MotionPhase::SettlingCandidate))
                update_retention(state,p,revision,0.0,query,local_floor,report);
        }
        report.spatial_cells=std::max(report.spatial_cells,births.cells());
        // Reservoir state is event-only; no per-reservoir integration.
        report.reservoir_ticks=0;
        return report;
    }

public:
    // G21.1-R: move an already owned parcel to a proved exterior crossing.
    // The caller certifies wet contact, physical sill and the exterior route.
    // There is no volume debit, Q limit, new ID or stress multiplier.
    template<class Sampler,class Exterior>
    RelayState relay_at(std::size_t index,const Id& outlet_id,
            Vec3 from,Vec3 to,std::uint64_t revision,SpatialIndex& occupied,
            Sampler&& sdf,Exterior&& exterior,
            const Id& static_from={},Litres static_litres=0,RelayReceipt* receipt=nullptr,
            G21RelayGeometryCache* geometry_cache=nullptr){
        if(receipt)*receipt={};
        const bool static_input=!static_from.empty();
        if(static_input){
            if(index!=core_.parcels_.size()||index>=core_.max_parcels_||static_litres<=0)
                return RelayState::Invalid;
        }else if(index>=core_.parcels_.size())return RelayState::Invalid;
        auto found=core_.outlets_.find(outlet_id);
        if(found==core_.outlets_.end())return RelayState::Invalid;
        if(core_.scout_managed_.count(outlet_id))return RelayState::Invalid; // scout link owns this mouth
        auto& runtime=found->second;
        const auto& o=runtime.geometry;
        const auto& r=core_.reservoirs_.at(o.source);
        Parcel original;
        Reservoir* debit=nullptr;
        const bool topology_remap=static_input&&static_from==o.source;
        if(static_input){
            auto src=core_.reservoirs_.find(static_from);
            if(src==core_.reservoirs_.end()||src->second.kind!=ReservoirKind::Finite||
               src->second.material!=r.material||src->second.terrain_revision>revision||
               src->second.litres<static_litres)return RelayState::Invalid;
            if(topology_remap&&src->second.litres-static_litres<r.capacity.volume_at(o.sill_m))
                return RelayState::Invalid;
            if(!topology_remap&&src->second.head()<=r.head())return RelayState::Invalid;
            debit=&src->second;
            original=Core::make_parcel(o,r.material,static_litres,0.0,r.head(),revision);
            original.id=core_.next_parcel_id_;
            original.source_opening.clear();
            original.relay_origin_owner=static_from;
            const double radius=std::cbrt(3.0*static_cast<double>(static_litres)/(4000.0*pi));
            original.half_axes_m={radius,radius,radius};
        }else original=core_.parcels_[index];
        if(runtime.state==OutletState::Unknown||o.terrain_revision!=revision||
           original.terrain_revision!=revision||r.terrain_revision>revision)
            return RelayState::Unknown;
        // Volumetric relay at a physical sill cannot manufacture a
        // pressure gradient into a receiving pool above that sill.
        if(core_.downstream_particle_blocks(o,r.head()))
            return RelayState::Invalid;
        if(runtime.state==OutletState::Sealed||!o.wet_connection_certified||
           r.kind!=ReservoirKind::Finite||r.material!=original.material||
           r.litres<r.capacity.volume_at(o.sill_m)||
           o.sill_m>r.capacity.head(r.capacity.maximum())||
           !from.finite()||!to.finite()||(to-from).norm()>5.0)
            return RelayState::Invalid;
        const auto prior=states_.find(original.id);
        if(prior!=states_.end() &&
           (prior->second.last_relay_tick==motion_tick_||
            prior->second.phase==MotionPhase::SuspendedUnknown||
            prior->second.phase==MotionPhase::TerrainConflict))
            return RelayState::Invalid;
        Parcel candidate;
        bool solid=false;
        auto verdict=prepare_relay(original,o,from,to,r.head(),revision,
                                    occupied,sdf,exterior,candidate,&solid,geometry_cache);
        // Prefer the complete existing owner. Partition only when no
        // whole-body local pose is geometrically admissible, never merely
        // because a free physical pose is temporarily occupied.
        bool partitioned=false;
        if(verdict!=RelayState::Accepted&&!static_input&&receipt&&
           original.litres>1&&core_.parcels_.size()<core_.max_parcels_){
            auto needs_smaller=[&](const Parcel& piece,RelayState state,bool rock){
                if(state==RelayState::Solid)return true;
                if(state!=RelayState::Occupied||!rock)return false;
                SpatialIndex without_occupants;
                Parcel geometry_only;
                return prepare_relay(piece,o,from,to,r.head(),revision,
                    without_occupants,sdf,exterior,geometry_only,nullptr,geometry_cache)==RelayState::Solid;
            };
            if(needs_smaller(original,verdict,solid)){
                for(Litres amount=original.litres/2;amount>0;amount/=2){
                    Parcel part=original;
                    part.id=core_.next_parcel_id_;
                    part.litres=amount;
                    part.half_axes_m=original.half_axes_m*std::cbrt(
                        static_cast<double>(amount)/static_cast<double>(original.litres));
                    solid=false;
                    verdict=prepare_relay(part,o,from,to,r.head(),revision,
                        occupied,sdf,exterior,candidate,&solid,geometry_cache);
                    if(verdict==RelayState::Accepted){partitioned=true;break;}
                    if(!needs_smaller(part,verdict,solid))break;
                }
            }
        }
        if(verdict!=RelayState::Accepted)return verdict;
        Parcel remainder=original;
        if(partitioned){
            remainder.litres-=candidate.litres;
            remainder.half_axes_m=original.half_axes_m*std::cbrt(
                static_cast<double>(remainder.litres)/static_cast<double>(original.litres));
            const auto ref=body_state(remainder,remainder.position_m,revision,sdf,0.003);
            if(ref!=GeometryState::Free)
                return ref==GeometryState::Unknown?RelayState::Unknown:RelayState::Solid;
        }
        const auto total=add_exact(topology_remap?runtime.topology_remap_litres:runtime.relay_litres,candidate.litres);
        rf::Tx rf_tx(topology_remap?"RELAY_REMAP":static_input?"RELAY_STATIC":partitioned?"RELAY_PARTITION":"RELAY_WHOLE");
        if(static_input){rf_tx.r('B',*debit);}else rf_tx.p('B',original);
        if(static_input){
            const Litres owned=add_exact(core_.owned_parcels_.at(candidate.material),candidate.litres);
            // No moving input exists for a static interface or topology edit.
            // Create one owner only after the SAME exterior/body/occupancy proof.
            // A failed trial never debits a finite owner or consumes an ID.
            core_.parcels_.push_back(candidate);
            debit->litres-=candidate.litres;
            core_.owned_parcels_.at(candidate.material)=owned;
            ++core_.next_parcel_id_;
            core_.wake_source(static_from);
        }else{
            occupied.erase(original);
            if(partitioned){
                // Same integer mobile total. The unretransmitted owner
                // retains its ID and pose; only its volume shrinks.
                core_.parcels_[index]=remainder;
                core_.parcels_.push_back(candidate);
                ++core_.next_parcel_id_;
                occupied.insert(remainder);
                auto& state=states_[original.id];
                state.retention.revalidate("relay_geometry_partition");
                state.last_relay_tick=motion_tick_;
            }else core_.parcels_[index]=candidate;
        }
        if(static_input)rf_tx.r('A',*debit);
        if(partitioned)rf_tx.p('A',remainder);
        rf_tx.p('A',candidate);rf_tx.commit();
        occupied.insert(candidate);
        MotionState reset;reset.last_relay_tick=motion_tick_;
        states_.insert_or_assign(candidate.id,std::move(reset));
        if(receipt)*receipt={candidate.litres,candidate.id,candidate.position_m,candidate.half_axes_m,candidate.velocity_mps};
        if(topology_remap){runtime.topology_remap_litres=total;++runtime.topology_remap_parcels;}
        else{runtime.relay_litres=total;++runtime.relayed_parcels;}
        return RelayState::Accepted;
    }

    // Shared geometry-only relay proof. Staging an actual topology change
    // can use the new certificate without mutating the old owners.
    template<class Sampler,class Exterior>
    static RelayState prepare_relay(const Parcel& original,const Opening& o,
            Vec3 from,Vec3 to,double head,std::uint64_t revision,
            SpatialIndex& occupied,Sampler&& sdf,Exterior&& exterior,Parcel& placed,
            bool* geometric_obstruction=nullptr,G21RelayGeometryCache* geometry_cache=nullptr){
        if(geometric_obstruction)*geometric_obstruction=false;
        if(!from.finite()||!to.finite()||(to-from).norm()>5.0||
           !std::isfinite(head)) // caller proves integer C(sill), not rounded floating head
            return RelayState::Invalid;
        Opening crossing=o;
        crossing.throat=from;crossing.exit=to;
        crossing.outward=normalized_or(to-from,normalized_or(o.outward));
        const Vec3 dir=crossing.outward;
        std::optional<GeometryState> entrance;
        // The same certified exterior section has more than one legal
        // local receiving pose. Never repeat expensive SDF sweeps for
        // an occupied destination; occupancy changes after each relay.
        // The extension is bounded by the physical exterior profile
        // (1.5m), not by incoming flow or a hydraulic Q limit.
        bool any_occupied=false,any_solid=false,any_internal=false,any_unknown=false;
        const Vec3 side=normalized_or(Vec3{-dir.z,0,dir.x},Vec3{0,0,1});
        auto trial=[&](Vec3 axes,double extra,double lower,double lateral=0.0)->RelayState{
            Parcel candidate=original;
            candidate.half_axes_m=axes;
            candidate.forward=dir;
            const double extent=std::sqrt(
                std::pow(dir.x*axes.x,2)+std::pow(dir.y*axes.y,2)+
                std::pow(dir.z*axes.z,2));
            candidate.position_m=to+dir*(extent+0.15+extra)+side*lateral;
            candidate.position_m.y-=lower;
            // Reject occupied poses before any additional local source
            // contact/SDF proof. This keeps the occupancy fast path cheap.
            if(!occupied.relay_clear_for_ellipsoid(candidate))
                return RelayState::Occupied;
            const auto exterior_started=std::chrono::steady_clock::now();
            const bool exterior_proved=exterior(candidate);
            if(geometry_cache)geometry_cache->record_external(
                std::chrono::duration<double,std::milli>(
                    std::chrono::steady_clock::now()-exterior_started).count());
            if(!exterior_proved)return RelayState::Internal;
            if(!entrance){
                auto proof=[&](){return Core::check_entrance(crossing,revision,sdf);};
                entrance=geometry_cache?
                    geometry_cache->entrance(from,to,revision,proof):proof();
            }
            if(*entrance==GeometryState::Unknown)return RelayState::Unknown;
            if(*entrance!=GeometryState::Free)return RelayState::Solid;
            auto geometry_proof=[&](){
                // Reject a physically impossible endpoint before sweeping.
                auto state=body_state(candidate,candidate.position_m,revision,sdf,0.003);
                if(state!=GeometryState::Free)return state;
                const double travel=(candidate.position_m-to).norm();
                const int intervals=std::max(1,static_cast<int>(std::ceil(travel/0.08)));
                for(int j=0;j<intervals;++j){
                    const Vec3 at=to+(candidate.position_m-to)*(static_cast<double>(j)/intervals);
                    state=body_state(candidate,at,revision,sdf,0.003);
                    if(state!=GeometryState::Free)return state;
                }
                return GeometryState::Free;
            };
            const auto state=geometry_cache?
                geometry_cache->trial(candidate,from,to,revision,geometry_proof):geometry_proof();
            if(state==GeometryState::Unknown)return RelayState::Unknown;
            if(state!=GeometryState::Free)return RelayState::Solid;
            const double drop=std::max(0.0,head-candidate.position_m.y);
            candidate.velocity_mps=dir*(o.coefficient*std::sqrt(2*gravity_mps2*drop));
            candidate.energy_head_m=std::max(head,candidate.position_m.y);
            candidate.terrain_revision=revision;
            if(candidate.relay_origin_opening.empty())
                candidate.relay_origin_opening=original.source_opening;
            candidate.source_opening=o.id;
            candidate.emission_witness=o.emission_witness;
            ++candidate.relay_hops;
            placed=std::move(candidate);
            return RelayState::Accepted;
        };
        auto record=[&](RelayState v){
            any_occupied|=v==RelayState::Occupied;
            any_solid|=v==RelayState::Solid;
            if(geometric_obstruction)*geometric_obstruction=any_solid;
            any_internal|=v==RelayState::Internal;
            any_unknown|=v==RelayState::Unknown;
            return v==RelayState::Accepted;
        };
        auto positions=[&](Vec3 axes){
            if(record(trial(axes,0.0,0.0)))return true;
            // Extend only on a known, SDF-proved local outlet trajectory.
            // A lower pose can use real drop, never an invented pressure.
            if(entrance&&*entrance!=GeometryState::Free)return false;
            for(double extra:{0.5,1.0,1.5}){
                if(record(trial(axes,extra,0.0)))return true;
                if(to.y>head&&record(trial(axes,extra,
                    std::min(0.3,to.y-head+0.05))))return true;
            }
            // A congested centerline is not proof that the exterior
            // receiving section is full. Try its local lateral extent,
            // using the SAME full-body sweep and exterior witness.
            // No increased forward reach, no upward displacement,
            // no artificial pressure or changed global motion.
            if(any_occupied||any_solid){
                for(double extra:{0.5,1.0,1.5}){
                    for(double lateral:{-0.45,0.45,-0.75,0.75}){
                        if(record(trial(axes,extra,0.0,lateral)))return true;
                        if(to.y>head&&record(trial(axes,extra,
                           std::min(0.3,to.y-head+0.05),lateral)))return true;
                    }
                }
            }
            return false;
        };
        // Keep the original body first. Deform only after at least one
        // real geometric failure, never to escape an occupancy refusal.
        if(positions(original.half_axes_m))return RelayState::Accepted;
        if(entrance&&*entrance==GeometryState::Unknown)return RelayState::Unknown;
        if(entrance&&*entrance==GeometryState::Solid)return RelayState::Solid;
        if(any_solid){
            // Large parcels coalesced by ordinary motion need not fit a
            // narrow circular target birth. A same-volume shallow sheet
            // is legal if its complete body and local sweep are certified.
            // Preserve the horizontal aspect ratio; no fragmentation.
            for(double height:{0.32,0.24,0.16}){
                if(height>=original.half_axes_m.y)continue;
                const double scale=std::sqrt(original.half_axes_m.y/height);
                const Vec3 axes{original.half_axes_m.x*scale,height,
                                original.half_axes_m.z*scale};
                if(std::max({axes.x,axes.y,axes.z})<=2.0&&positions(axes))
                    return RelayState::Accepted;
            }
            const auto shaped=Core::make_parcel(crossing,original.material,original.litres,
                                               0.0,head,revision).half_axes_m;
            Vec3 axes=shaped;
            if(std::abs(dir.z)>std::abs(dir.x)&&std::abs(dir.z)>=std::abs(dir.y))
                axes={shaped.y,shaped.z,shaped.x};
            else if(std::abs(dir.y)>std::abs(dir.x)&&std::abs(dir.y)>std::abs(dir.z))
                axes={shaped.y,shaped.x,shaped.z};
            if(std::max({axes.x,axes.y,axes.z})<=2.0&&positions(axes))
                return RelayState::Accepted;
        }
        if(any_unknown)return RelayState::Unknown;
        if(any_occupied)return RelayState::Occupied;
        if(any_solid)return RelayState::Solid;
        if(any_internal)return RelayState::Internal;
        return RelayState::Invalid;
    }


    template<class Sampler,class Exterior>
    RelayState stage_topology_release(const Id& debit,Opening mouth,
            Vec3 from,Vec3 to,double head,Litres litres,std::uint64_t rev,
            SpatialIndex& occupied,Sampler&& sdf,Exterior&& exterior,
            std::vector<TopologyRelease>& plan){
        if(litres<=0||plan.size()>=core_.max_parcels_-core_.parcels_.size()||
           !mouth.wet_connection_certified||mouth.terrain_revision!=rev)
            return RelayState::Invalid;
        const auto donor=core_.reservoirs_.find(debit);
        const auto receiver=core_.reservoirs_.find(mouth.source);
        if(donor==core_.reservoirs_.end()||receiver==core_.reservoirs_.end()||
           donor->second.kind!=ReservoirKind::Finite||
           receiver->second.kind!=ReservoirKind::Finite||
           donor->second.material!=receiver->second.material||
           donor->second.terrain_revision>rev)return RelayState::Invalid;
        if(core_.downstream_particle_blocks(mouth,head))
            return RelayState::Invalid;
        Litres already=0;
        for(const auto& p:plan)if(p.debit==debit)already=add_exact(already,p.parcel.litres);
        if(litres>donor->second.litres-already)return RelayState::Invalid;
        const double radius=equivalent_radius(litres);
        if(radius>2.0)return RelayState::Solid;
        Parcel original=Core::make_parcel(mouth,donor->second.material,litres,0,head,rev);
        original.id=core_.next_parcel_id_+plan.size();
        mouth.id=mouth.source+":remap:"+std::to_string(original.id);
        original.source_opening.clear();original.relay_origin_owner=debit;
        original.half_axes_m={radius,radius,radius};
        Parcel placed;
        const auto verdict=prepare_relay(original,mouth,from,to,head,rev,occupied,sdf,exterior,placed);
        if(verdict!=RelayState::Accepted)return verdict;
        occupied.insert(placed);
        plan.push_back({debit,std::move(mouth),std::move(placed)});
        return RelayState::Accepted;
    }
    // The caller must have proved ALL excess placements for the new
    // component shares. No capacity or ledger mutation precedes that proof.
    void commit_topology_releases(const std::vector<TopologyRelease>& plan){
        require(plan.size()<=core_.max_parcels_-core_.parcels_.size(),"topology release slots");
        std::map<Id,Litres> debit;
        for(std::size_t i=0;i<plan.size();++i){
            const auto& p=plan[i];
            require(p.parcel.id==core_.next_parcel_id_+i&&
                p.parcel.source_opening==p.mouth.id&&
                !core_.outlets_.contains(p.mouth.id)&&
                core_.reservoirs_.contains(p.mouth.source)&&
                p.parcel.litres>0,"stale topology release");
            core_.validate_opening(p.mouth);
            const auto& donor=core_.reservoirs_.at(p.debit);
            require(donor.kind==ReservoirKind::Finite&&donor.material==p.parcel.material,
                "invalid topology release debit");
            debit[p.debit]=add_exact(debit[p.debit],p.parcel.litres);
        }
        for(const auto& [id,volume]:debit)
            require(core_.reservoirs_.at(id).litres>=volume,"topology release mass");
        rf::Tx rf_tx("TOPOLOGY_RELEASE");
        for(const auto& [id,volume]:debit){(void)volume;rf_tx.r('B',core_.reservoirs_.at(id));}
        for(const auto& p:plan){
            core_.add_opening(p.mouth);
            // Historical physical leg: active outlets are installed from
            // the new component certificate by the topology transaction.
            core_.close_opening(p.mouth.id);
            auto& runtime=core_.outlets_.at(p.mouth.id);
            runtime.topology_remap_litres=p.parcel.litres;
            runtime.topology_remap_parcels=1;
            core_.parcels_.push_back(p.parcel);
            rf_tx.p('A',p.parcel);
            core_.owned_parcels_.at(p.parcel.material)=add_exact(
                core_.owned_parcels_.at(p.parcel.material),p.parcel.litres);
            MotionState state;state.last_relay_tick=motion_tick_;
            states_.insert_or_assign(p.parcel.id,std::move(state));
            ++core_.next_parcel_id_;
        }
        for(const auto& [id,volume]:debit){
            core_.reservoirs_.at(id).litres-=volume;
            rf_tx.r('A',core_.reservoirs_.at(id));
            core_.wake_source(id);
        }
    }

    // Conservative split: two safe non-overlapping children, equal velocity
    // and exact integer shares. Explicit caller requests only; no fake sources.
    template<class Sampler>
    bool split(std::uint64_t id,std::uint64_t revision,Sampler&& sdf){
        auto& all=core_.parcels_;
        auto it=std::find_if(all.begin(),all.end(),
            [&](const Parcel& p){return p.id==id;});
        if(it==all.end()||it->litres<2||all.size()>=core_.max_parcels_)
            return false;
        rf::Scope rf_split(rf::Split,*it);
        const Litres a=it->litres/2,b=it->litres-a;
        // Decomposing a flattened sheet into full spheres wrongly embeds
        // both children in the supporting rock. Scale the actual ellipsoid:
        // its geometric volume remains proportional to each integer share.
        Parcel left=*it,right=*it;
        left.litres=a;right.litres=b;
        left.id=id;right.id=core_.next_parcel_id_;
        left.half_axes_m=it->half_axes_m*std::cbrt(
            static_cast<double>(a)/static_cast<double>(it->litres));
        right.half_axes_m=it->half_axes_m*std::cbrt(
            static_cast<double>(b)/static_cast<double>(it->litres));
        SpatialIndex occupied;
        std::set<std::uint64_t> original_overlaps;
        const Vec3 parent_origin=it->position_m;
        const double parent_radius=equivalent_radius(it->litres);
        for(const auto& p:all){
            if(p.id==id)continue;
            occupied.insert(p);
            // RPL3 stream growth can already pack multiple physical water
            // parcels into one occupied liquid section. Those *preexisting*
            // overlaps must not block a smaller, mass-conserving split: it
            // does not introduce new collision with any previously separate
            // parcel. New overlaps are still rejected by the index below.
            if((p.position_m-parent_origin).norm()<
               0.96*(parent_radius+equivalent_radius(p.litres)))
                original_overlaps.insert(p.id);
        }
        // RPL3: conservative in-place volume bisection. A wide, blocked
        // 2200L sheet should not have to create two full spheres outside
        // the existing water footprint. Cut the existing SDF-certified
        // shape along its rock-contact normal (XZ first, Y fallback).
        // Two tangent children occupy the SAME axis-aligned bounding box,
        // preserve exact integer litres and mass-weighted centre/head.
        // Every intermediate deformation is SDF-certified at this revision.
        // No water is transported or created by this partition itself.
        if(stream_growth_enabled_){
            const auto previous=states_.find(id);
            const Vec3 normal=previous==states_.end()?
                Vec3{0,1,0}:previous->second.surface_normal;
            const int primary_axis=std::abs(normal.z)>std::abs(normal.x)?
                2:0;
            const std::array<int,3> cuts={
                primary_axis,primary_axis==0?2:0,1};
            const double lower_share=
                static_cast<double>(a)/static_cast<double>(it->litres);
            const double upper_share=1.0-lower_share;
            const auto q=[&](Vec3 v,std::uint64_t rev){
                return sdf(v,rev);
            };
            const auto piece_certified=[&](const Parcel& child){
                if(!occupied.clear_for_ellipsoid(child,original_overlaps))
                    return false;
                const Vec3 travel=child.position_m-parent_origin;
                const int steps=std::max(2,static_cast<int>(
                    std::ceil(travel.norm()/0.04)));
                for(int step=0;step<=steps;++step){
                    const double t=static_cast<double>(step)/steps;
                    Parcel trial=*it;
                    trial.position_m=parent_origin+travel*t;
                    trial.half_axes_m=it->half_axes_m*(1.0-t)+
                                      child.half_axes_m*t;
                    if(body_state(trial,trial.position_m,revision,q,
                                  0.005)!=GeometryState::Free)
                        return false;
                }
                return true;
            };
            for(const int axis:cuts){
                Parcel lower=*it,upper=*it;
                lower.litres=a;upper.litres=b;
                lower.id=id;upper.id=core_.next_parcel_id_;
                const double full_axis=axis==0?it->half_axes_m.x:
                    axis==1?it->half_axes_m.y:it->half_axes_m.z;
                const double lo_axis=full_axis*lower_share;
                const double hi_axis=full_axis*upper_share;
                const double lo_shift=-full_axis+lo_axis;
                const double hi_shift=full_axis-hi_axis;
                if(axis==0){
                    lower.half_axes_m.x=lo_axis;
                    upper.half_axes_m.x=hi_axis;
                    lower.position_m.x+=lo_shift;
                    upper.position_m.x+=hi_shift;
                }else if(axis==1){
                    lower.half_axes_m.y=lo_axis;
                    upper.half_axes_m.y=hi_axis;
                    lower.position_m.y+=lo_shift;
                    upper.position_m.y+=hi_shift;
                }else{
                    lower.half_axes_m.z=lo_axis;
                    upper.half_axes_m.z=hi_axis;
                    lower.position_m.z+=lo_shift;
                    upper.position_m.z+=hi_shift;
                }
                // A vertical lamination must transfer equal and opposite
                // gravitational potential head; horizontal cuts cost no
                // potential work. Their mass-weighted heads remain exact.
                if(std::isfinite(it->energy_head_m)){
                    lower.energy_head_m=it->energy_head_m+
                        (lower.position_m.y-parent_origin.y);
                    upper.energy_head_m=it->energy_head_m+
                        (upper.position_m.y-parent_origin.y);
                }
                if(!piece_certified(lower)||!piece_certified(upper))
                    continue;
                MotionState state=previous==states_.end()?
                    MotionState{}:previous->second;
                state.channel_shape_locked=true;
                state.split_lineage_id=state.split_lineage_id?
                    state.split_lineage_id:id;
                MotionState lower_state=state,upper_state=state;
                lower_state.retention.revalidate("split_revalidate");
                upper_state.retention.revalidate("split_revalidate");
                lower_state.split_reference_position=lower.position_m;
                upper_state.split_reference_position=upper.position_m;
                rf::Tx rf_tx("SPLIT");rf_tx.p('B',*it);
                *it=lower;
                all.push_back(upper);
                rf_tx.p('A',lower);rf_tx.p('A',upper);rf_tx.commit();
                states_[id]=lower_state;
                states_[upper.id]=upper_state;
                ++core_.next_parcel_id_;
                return true;
            }
        }
        const Vec3 travel=normalized_or(
            {it->velocity_mps.x,0,it->velocity_mps.z},{1,0,0});
        const std::array<Vec3,4> candidate_axes={
            travel,Vec3{-travel.z,0,travel.x},Vec3{1,0,0},Vec3{0,0,1}};
        const Vec3 origin=it->position_m;
        auto check=[&](const Parcel& p){
            if(!occupied.clear_for(p,original_overlaps))return false;
            const auto q=[&](Vec3 v,std::uint64_t rev){return sdf(v,rev);};
            if(body_state(p,p.position_m,revision,q,0.005)!=
               GeometryState::Free)return false;
            const double distance=(p.position_m-origin).norm();
            const int n=std::max(1,static_cast<int>(std::ceil(distance/0.04)));
            for(int i=1;i<=n;++i){
                const Vec3 at=origin+(p.position_m-origin)*
                    (static_cast<double>(i)/n);
                if(body_state(p,at,revision,q,0.005)!=
                   GeometryState::Free)return false;
            }
            return true;
        };
        bool certified=false;
        for(const auto& axis:candidate_axes){
            const double extent=std::abs(axis.x)*
                    (left.half_axes_m.x+right.half_axes_m.x)+
                std::abs(axis.z)*
                    (left.half_axes_m.z+right.half_axes_m.z);
            const double separation=extent*1.05;
            left.position_m=origin-axis*(separation*0.5);
            right.position_m=origin+axis*(separation*0.5);
            if(check(left)&&check(right)){
                certified=true;break;
            }
        }
        if(!certified)return false;
        const auto old=states_.find(id);
        const MotionState state=old==states_.end()?MotionState{}:old->second;
        rf::Tx rf_tx("SPLIT");rf_tx.p('B',*it);
        *it=left;all.push_back(right);
        rf_tx.p('A',left);rf_tx.p('A',right);rf_tx.commit();
        if(stream_growth_enabled_){
            const auto lineage=state.split_lineage_id?
                state.split_lineage_id:id;
            MotionState left_state=state,right_state=state;
            left_state.retention.revalidate("split_revalidate");
            right_state.retention.revalidate("split_revalidate");
            left_state.split_lineage_id=lineage;
            right_state.split_lineage_id=lineage;
            left_state.split_reference_position=left.position_m;
            right_state.split_reference_position=right.position_m;
            states_[id]=left_state;
            states_[right.id]=right_state;
        }else{
            states_[id]=state;
            states_[right.id]=state;
        }
        ++core_.next_parcel_id_;
        return true;
    }

    // Coalesce only nearby, same-material compatible velocities through
    // certified air. Mass and linear momentum are exact/weighted respectively.
    template<class Sampler>
    bool coalesce(std::uint64_t first,std::uint64_t second,
                  std::uint64_t revision,Sampler&& sdf){
        if(first==second)return false;
        auto& all=core_.parcels_;
        auto ia=std::find_if(all.begin(),all.end(),
            [&](const Parcel& p){return p.id==first;});
        auto ib=std::find_if(all.begin(),all.end(),
            [&](const Parcel& p){return p.id==second;});
        if(ia==all.end()||ib==all.end()||ia->material!=ib->material||
           ia->emission_witness.version!=ib->emission_witness.version||
           (ia->velocity_mps-ib->velocity_mps).norm()>1.0)return false;
        const auto distance=(ia->position_m-ib->position_m).norm();
        if(distance>1.3*(equivalent_radius(ia->litres)+
                          equivalent_radius(ib->litres)))return false;
        const Litres total=add_exact(ia->litres,ib->litres);
        const double a=static_cast<double>(ia->litres)/static_cast<double>(total);
        const double b=1.0-a;
        Parcel merged=*ia;
        merged.litres=total;
        merged.position_m=ia->position_m*a+ib->position_m*b;
        merged.velocity_mps=ia->velocity_mps*a+ib->velocity_mps*b;
        const auto mechanical_head=[](const Parcel& p){
            return std::isfinite(p.energy_head_m)?p.energy_head_m:
                p.position_m.y+dot(p.velocity_mps,p.velocity_mps)/
                (2.0*gravity_mps2);
        };
        merged.energy_head_m=mechanical_head(*ia)*a+
                             mechanical_head(*ib)*b;
        merged.half_axes_m={equivalent_radius(total),equivalent_radius(total),
                            equivalent_radius(total)};
        merged.terrain_revision=revision;
        auto query=[&](Vec3 p,std::uint64_t rev){return sdf(p,rev);};
        const int probes=std::max(2,static_cast<int>(std::ceil(distance/0.04)));
        for(int i=0;i<=probes;++i) {
            const Vec3 p=ia->position_m+(ib->position_m-ia->position_m)*
                (static_cast<double>(i)/probes);
            if(known_clear(p,0.005+distance/(2*probes),revision,query)!=
               GeometryState::Free)return false;
        }
        if(body_state(merged,merged.position_m,revision,query,0.005)!=
           GeometryState::Free)return false;
        SpatialIndex occupied;
        for(const auto& p:all)
            if(p.id!=first&&p.id!=second)occupied.insert(p);
        if(!occupied.clear_for(merged))return false;
        const std::uint64_t removed=second;
        rf::Tx rf_tx("MERGE");rf_tx.p('B',*ia);rf_tx.p('B',*ib);
        *ia=merged;rf_tx.p('A',merged);rf_tx.commit();
        all.erase(std::find_if(all.begin(),all.end(),
            [&](const Parcel& p){return p.id==removed;}));
        states_.erase(removed);
        states_[first]=MotionState{};
        // A conservative merge releases a real parcel slot. The RPL0
        // source is often parked in Budget state at the 512-owner cap;
        // wake only budgeted physical outlets, never fabricate discharge.
        core_.wake_budget();
        return true;
    }
    // Same physical bound used by the integrated scheduler's opt-in G2b
    // broadphase and by the authoritative supported-merge contract.
    static bool supported_merge_volume_representable(Litres total){
        constexpr double geometric_limit_m3=4.0*pi*0.90*0.65*0.90/3.0;
        return static_cast<double>(total)/1000.0<=geometric_limit_m3;
    }
    // RPL3 ONLY: fold two physically adjacent parcels into a conservative
    // supported sheet, not into a larger sphere embedded in its rock floor.
    // Existing RPL1 coalesce() remains unchanged for isolated contracts.
    template<class Sampler>
    bool coalesce_supported(std::uint64_t first,std::uint64_t second,
                            std::uint64_t revision,Sampler&& sdf){
        if(g2c_merge_profile_enabled_)++g2c_merge_profile_.attempts;
        // Stable cumulative counters are exposed by F9; they never change
        // geometry or permit a failed merge. Count the earliest gate, then
        // rank all attempted trial causes when no candidate fits.
        const auto reject=[&](const char* why){
            ++merge_rejects_[why];rf::pair(first,second,why);return false;
        };
        if(first==second)return reject("same_owner");
        auto& all=core_.parcels_;
        const auto ia=std::find_if(all.begin(),all.end(),
            [&](const Parcel& v){return v.id==first;});
        const auto ib=std::find_if(all.begin(),all.end(),
            [&](const Parcel& v){return v.id==second;});
        if(ia==all.end()||ib==all.end() ||
           ia->material!=ib->material ||
           ia->source_opening!=ib->source_opening ||
           ia->emission_witness.version!=ib->emission_witness.version ||
           ia->relay_origin_opening!=ib->relay_origin_opening ||
           ia->relay_origin_owner!=ib->relay_origin_owner ||
           ia->terrain_revision!=revision ||
           ib->terrain_revision!=revision ||
           (ia->velocity_mps-ib->velocity_mps).norm()>2.2)
            return reject("incompatible");
        const auto split_a=states_.find(first);
        const auto split_b=states_.find(second);
        if(split_a!=states_.end()&&split_b!=states_.end() &&
           split_a->second.split_lineage_id!=0 &&
           split_a->second.split_lineage_id==
               split_b->second.split_lineage_id &&
           (ia->position_m-
            split_a->second.split_reference_position).norm()<0.12 &&
           (ib->position_m-
            split_b->second.split_reference_position).norm()<0.12)
            return reject("split_not_transported");
        const auto distance=(ia->position_m-ib->position_m).norm();
        if(distance>1.18*(equivalent_radius(ia->litres)+
                          equivalent_radius(ib->litres)))
            return reject("out_of_contact");
        const Litres total=add_exact(ia->litres,ib->litres);
        // Bounds follow the maximum SDF-certifiable ellipsoid in the
        // search below: a<=0.90m, b<=0.65m, c<=0.90m. The old hard
        // 650L cap excluded 299 of the 339 blocked>=100 GPU parcels
        // before ANY geometry probe, even in wide SDF-known air.
        // Keep this a physical representability bound, not a budget bump.
        if(!supported_merge_volume_representable(total))
            return reject("volume_unrepresentable");
        const double w=static_cast<double>(ia->litres)/total;
        const double v=1.0-w;
        Parcel combined=*ia;
        combined.litres=total;
        combined.position_m=ia->position_m*w+ib->position_m*v;
        combined.velocity_mps=ia->velocity_mps*w+ib->velocity_mps*v;
        // Conserve the weighted mechanical head from both water masses
        // and dissipate the kinetic energy lost in inelastic mixing.
        // A vertical shape change may spend this head but cannot invent it.
        const auto head=[](const Parcel& p){
            return std::isfinite(p.energy_head_m)?p.energy_head_m:
                p.position_m.y+dot(p.velocity_mps,p.velocity_mps)/
                (2.0*gravity_mps2);
        };
        const double mixed_kinetic=dot(combined.velocity_mps,
                                      combined.velocity_mps)/
                                     (2.0*gravity_mps2);
        const double incoming_kinetic=
            (dot(ia->velocity_mps,ia->velocity_mps)*w+
             dot(ib->velocity_mps,ib->velocity_mps)*v)/
            (2.0*gravity_mps2);
        const double available_head=head(*ia)*w+head(*ib)*v-
            std::max(0.0,incoming_kinetic-mixed_kinetic);
        if(!std::isfinite(available_head))return reject("invalid_energy");
        // Two physically contacted bodies carry a measured occupied water
        // column. A blocked same-mouth patch can transmit that hydrostatic
        // head from its still-connected, revision-certified upstream lake.
        // The nominal kinetic head may have been dissipated at the rock,
        // without consuming the pressure transmitted by adjacent water.
        // Never grant this to an isolated, in-flight or disconnected owner.
        double coupled_head=available_head;
        const auto sa=states_.find(first),sb=states_.find(second);
        const auto opening=core_.outlets_.find(ia->source_opening);
        if(sa!=states_.end() && sb!=states_.end() &&
           sa->second.blocked_contact_ticks>=6 &&
           sb->second.blocked_contact_ticks>=6 &&
           opening!=core_.outlets_.end() &&
           opening->second.geometry.wet_connection_certified &&
           opening->second.geometry.terrain_revision==revision){
            const auto upstream=core_.reservoirs_.find(
                opening->second.geometry.source);
            if(upstream!=core_.reservoirs_.end() &&
               upstream->second.material==ia->material){
                // Project only the two independently ledger-owned parcels,
                // not a fictitious 3D pressure source or all distant owners.
                const double footprint=pi*std::max(
                    ia->half_axes_m.x,ib->half_axes_m.x)*
                    std::max(ia->half_axes_m.z,ib->half_axes_m.z);
                const double measured_depth=
                    static_cast<double>(total)/(1000.0*footprint);
                // The source's *current actual head*, not its capacity
                // maximum, limits any renewed hydraulic work.
                const double source_head=upstream->second.head();
                const double pressure_head=std::min(
                    measured_depth,std::max(0.0,source_head-available_head));
                coupled_head=available_head+pressure_head;
            }
        }
        combined.energy_head_m=coupled_head;
        combined.terrain_revision=revision;
        // Two flattened 100L sheets cannot fit as a single *equally
        // flattened* 200L sheet in the same real channel: increasing only
        // horizontal radius embedded R14 streams into rock, leaving 512/512
        // parcels jammed. Conservatively stack the proven shared volume
        // upward instead, keeping the previously supported rock contact.
        // SDF must certify the COMPLETE resulting ellipsoid and both
        // parent-to-merged deformation paths. An overhead ceiling or narrow
        // cave remains an actual blocker and no litre is destroyed.
        const double base_height=std::clamp(
            ia->half_axes_m.y*w+ib->half_axes_m.y*v,0.055,0.65);
        const double aspect=std::clamp(
            (ia->half_axes_m.x*w+ib->half_axes_m.x*v)/
            std::max(0.01,ia->half_axes_m.z*w+ib->half_axes_m.z*v),
            0.4,2.5);
        auto query=[&](Vec3 p,std::uint64_t rev){
            if(g2c_merge_profile_enabled_)++g2c_merge_profile_.sdf_reads;
            return sdf(p,rev);
        };
        const int checks=std::max(2,static_cast<int>(
            std::ceil(distance/0.08)));
        bool bridge_checked=false;
        const auto bridge_free=[&](){
            bridge_checked=true;
            if(g2c_merge_profile_enabled_)++g2c_merge_profile_.bridge_attempts;
            for(int k=0;k<=checks;++k){
                if(g2c_merge_profile_enabled_)++g2c_merge_profile_.bridge_reads;
                const Vec3 from=ia->position_m+
                    (ib->position_m-ia->position_m)*(double(k)/checks);
                if(known_clear(from,0.005+distance/(2.0*checks),
                               revision,query)!=GeometryState::Free)
                    return false;
            }
            return true;
        };
        // The legacy path is retained exactly when disabled. In the
        // experimental path, only a width/energy-eligible shape needs
        // the parent bridge; all successful merges still require it.
        if(!g2c_lazy_merge_bridge_&&!bridge_free())
            return reject("parent_bridge_sdf");
        const Vec3 centroid=combined.position_m;
        const std::array<double,7> heights={
            base_height,
            std::max(base_height,base_height*1.35),
            std::max(base_height,base_height*1.80),
            std::max(base_height,base_height*2.50),
            std::max(base_height,base_height*3.25),
            0.65,
            base_height // final fallback if every physically safe rise fails
        };
        const double volume=static_cast<double>(total)/1000.0;
        const double merged_radius=equivalent_radius(total);
        bool geometrically_clear=false;
        std::size_t rejected_width=0,rejected_energy=0;
        std::size_t rejected_body=0,rejected_bystander=0;
        std::size_t rejected_sweep=0;
        // Channel-aligned footprints can be much narrower than the
        // isotropic shape inherited from a round source parcel. Trial
        // alternative aspect ratios without changing volume or turning
        // off any SDF checks. A narrow 200L sheet need not be a rock-
        // embedded 620mm circle if the real channel permits a long ellipse.
        const std::array<double,5> aspects={
            aspect,std::clamp(aspect*1.5,0.4,2.5),
            std::clamp(aspect*2.25,0.4,2.5),
            std::clamp(aspect/1.5,0.4,2.5),
            std::clamp(aspect/2.25,0.4,2.5)};
        std::set<std::pair<double,double>> tried_shapes;
        for(std::size_t height_index=0;height_index<heights.size();++height_index){
            if(geometrically_clear)break;
            const double height=std::clamp(heights[height_index],base_height,0.65);
            const double horizontal=(3.0*volume)/(4.0*pi*height);
            for(const double trial_aspect:aspects){
                // Keep the inherited shape if it fits at the original
                // depth. Otherwise try physically certified headroom
                // before longitudinal stretching; the old shallow
                // anisotropic solution remains a fallback, never an
                // exemption from energy, body or sweep checks.
                if(height_index==0 && trial_aspect!=aspect)continue;
                // Clamping produces identical height/aspect trials. Keep
                // the first in the original physical order, never reprobe it.
                if(!tried_shapes.emplace(height,trial_aspect).second)continue;
                const Vec3 axes={
                    std::sqrt(horizontal*trial_aspect),height,
                    std::sqrt(horizontal/trial_aspect)};
                if(axes.x>0.90||axes.z>0.90){
                    ++rejected_width;continue;
                }
                Parcel trial=combined;
                trial.half_axes_m=axes;
                // The upward shift is the extra half thickness. It must
                // be paid by the parent heads plus measured, source-bounded
                // hydrostatic pressure, never by the merger itself.
                trial.position_m=centroid+Vec3{0,height-base_height,0};
                if(trial.position_m.y+mixed_kinetic>coupled_head+1e-8){
                    ++rejected_energy;continue;
                }
                if(g2c_lazy_merge_bridge_&&!bridge_checked&&!bridge_free())
                    return reject("parent_bridge_sdf");
                if(body_state(trial,trial.position_m,revision,query,0.004)!=
                   GeometryState::Free){
                    ++rejected_body;continue;
                }
                bool bystander=false;
                for(const auto& neighbor:all){
                    if(neighbor.id==first||neighbor.id==second)continue;
                    const double radius=equivalent_radius(neighbor.litres);
                    if((neighbor.position_m-trial.position_m).norm()>=
                       0.96*(merged_radius+radius))continue;
                    const bool existing=
                        (neighbor.position_m-ia->position_m).norm()<
                            0.96*(equivalent_radius(ia->litres)+radius) ||
                        (neighbor.position_m-ib->position_m).norm()<
                            0.96*(equivalent_radius(ib->litres)+radius);
                    if(!existing){bystander=true;break;}
                }
                if(bystander){
                    ++rejected_bystander;continue;
                }
                bool swept=true;
                const std::array<Parcel,2> parents={*ia,*ib};
                for(const auto& parent:parents){
                    const double span=
                        (parent.position_m-trial.position_m).norm();
                    const int n=std::max(2,static_cast<int>(
                        std::ceil(span/0.12)));
                    for(int k=1;k<n;++k){
                        const double t=static_cast<double>(k)/n;
                        Parcel intermediate=parent;
                        intermediate.half_axes_m=
                            parent.half_axes_m*(1.0-t)+axes*t;
                        const Vec3 at=parent.position_m+
                            (trial.position_m-parent.position_m)*t;
                        if(body_state(intermediate,at,revision,query,0.004)!=
                           GeometryState::Free){
                            swept=false;break;
                        }
                    }
                    if(!swept)break;
                }
                if(!swept){
                    ++rejected_sweep;continue;
                }
                combined=trial;
                geometrically_clear=true;
                break;
            }
        }
        if(!geometrically_clear){
            // Each rejection is a physical diagnosis, not permission to
            // merge. The mix can fail energy even in SDF-open space.
            if(g2c_lazy_merge_bridge_&&!bridge_checked){
                ++merge_rejects_["g2c_bridge_skipped_no_eligible_shape"];
                if(g2c_merge_profile_enabled_){
                    ++g2c_merge_profile_.skips;
                    // Old bridge may short-circuit at the first query.
                    // Only one read per skip is a guaranteed lower bound.
                    g2c_merge_profile_.skipped_bridge_reads_upper+=
                        static_cast<std::uint64_t>(checks)+1u;
                }
            }
            ++merge_rejects_["no_certified_shape"];rf::pair(first,second,"no_certified_shape");
            merge_rejects_["trial_width"]+=rejected_width;
            merge_rejects_["trial_energy"]+=rejected_energy;
            merge_rejects_["trial_body_sdf"]+=rejected_body;
            merge_rejects_["trial_new_overlap"]+=rejected_bystander;
            merge_rejects_["trial_sweep_sdf"]+=rejected_sweep;
            return false;
        }
        // The union ellipsoid was proven SDF-free, including both swept
        // parent bodies. Erasing its geometry lock immediately lets the
        // next *supported* tick snap the owner to shape_for(), a generic
        // ~1.23m wide sheet for 2200L. Such bodies were observed piled
        // motionless at the narrow G17 source throat even though their
        // merger had accepted <=0.90m axes. Preserve the approved shape
        // until actual unsupported motion can safely reshape it.
        const auto state_a=states_.find(first);
        const auto state_b=states_.find(second);
        const MotionState prior_a=state_a==states_.end()?
            MotionState{}:state_a->second;
        const MotionState prior_b=state_b==states_.end()?
            MotionState{}:state_b->second;
        MotionState joined;
        joined.channel_shape_locked=true;
        joined.retention=RetentionHistory::joined(
            prior_a.retention,prior_b.retention,retention_config_);
        joined.supported=prior_a.supported&&prior_b.supported;
        joined.surface_normal=normalized_or(
            prior_a.surface_normal*w+prior_b.surface_normal*v);
        joined.realized_transport_mps=
            prior_a.realized_transport_mps*w+
            prior_b.realized_transport_mps*v;
        // A merge is not a physical departure or a new birth. Do not
        // reset contact age to zero just because two integer owners
        // became one: the mobile backlog diagnostic must reflect age
        // of the actual conserved water, not churn of parcel IDs.
        joined.blocked_contact_ticks=static_cast<std::uint32_t>(
            std::llround(prior_a.blocked_contact_ticks*w+
                         prior_b.blocked_contact_ticks*v));
        joined.quiet_contact_ticks=static_cast<std::uint32_t>(
            std::llround(prior_a.quiet_contact_ticks*w+
                         prior_b.quiet_contact_ticks*v));
        rf::Tx rf_tx("MERGE");rf_tx.p('B',*ia);rf_tx.p('B',*ib);
        *ia=combined;rf_tx.p('A',combined);rf_tx.commit();
        all.erase(std::find_if(all.begin(),all.end(),
            [&](const Parcel& p){return p.id==second;}));
        states_.erase(second);
        states_[first]=joined;
        core_.wake_budget();
        if(g2c_merge_profile_enabled_)++g2c_merge_profile_.accepted;
        rf::pair(first,second,"accepted");
        return true;
    }
private:
    std::map<std::string,std::uint64_t> merge_rejects_;
    bool stream_growth_enabled_=false;
    bool g2c_lazy_merge_bridge_=false;
    bool g2c_merge_profile_enabled_=false;
    G2cMergeProfile g2c_merge_profile_{};
    RetentionConfig retention_config_;
    struct LocalDemand {const Parcel* parcel;RetentionObservation central;};
    struct LocalGrant {double elapsed=0.;bool observed=false,extended=false;};
    struct LocalWait {std::uint64_t id=0,since=0;};
    std::map<std::uint64_t,LocalGrant> rf22b_grants_;
    std::deque<LocalWait> rf22b_wait_;
    // Each grant earns its own fresh first observation + physical intervals.
    // At 50ms the basic window is 41 observations. Under contention a
    // pending selected survey can retain its grant for at most another
    // 10.05 simulated seconds (the existing 200-tick retry + one tick).
    // At most 16 extended grants leave >=16 basic seats; no cross-tick
    // geometry authority is stored here. Uncontended grants are renewable.
    void rf22b_service(const std::vector<LocalDemand>& demands,
            std::uint64_t rev,double dt,const LocalFloorCertificate& local,
            MotionReport& report){
        if(demands.empty()){
            rf22b_grants_.clear();rf22b_wait_.clear();return;
        }
        std::map<std::uint64_t,const LocalDemand*> current;
        for(const auto& d:demands)current.emplace(d.parcel->id,&d);
        // Remove vanished and invalidated grants before selecting this frame.
        for(auto it=rf22b_grants_.begin();it!=rf22b_grants_.end();){
            auto found=current.find(it->first);
            if(found==current.end()){it=rf22b_grants_.erase(it);continue;}
            const auto& p=*found->second->parcel;
            const auto& h=states_.at(p.id).retention;
            if(!h.current_known||!h.current_floor||!h.same_alternate_body(p,rev)){
                it=rf22b_grants_.erase(it);continue;
            }
            ++it;
        }
        std::deque<LocalWait> waiting;
        std::set<std::uint64_t> queued;
        for(const auto& w:rf22b_wait_)
            if(current.contains(w.id)&&!rf22b_grants_.contains(w.id)&&queued.insert(w.id).second)
                waiting.push_back(w);
        auto enqueue=[&](std::uint64_t id){
            if(!rf22b_grants_.contains(id)&&queued.insert(id).second)
                waiting.push_back({id,motion_tick_});
        };
        for(const auto& d:demands)enqueue(d.parcel->id);
        // Do not rotate unnecessarily when all real demand can be served.
        if(waiting.size()+rf22b_grants_.size()>rf22b_floor_attempt_limit){
            for(auto it=rf22b_grants_.begin();it!=rf22b_grants_.end();){
                const auto id=it->first;
                const double limit=retention_config_.seconds+(it->second.extended?10.05:0.);
                if(it->second.elapsed+1e-9>=limit){
                    it=rf22b_grants_.erase(it);enqueue(id);++report.rf22b_rotations;
                }else ++it;
            }
        }
        while(!waiting.empty()&&rf22b_grants_.size()<rf22b_floor_attempt_limit){
            const auto w=waiting.front();waiting.pop_front();queued.erase(w.id);
            report.rf22b_max_wait_ticks=std::max(report.rf22b_max_wait_ticks,motion_tick_-w.since);
            rf22b_grants_.emplace(w.id,LocalGrant{});
        }
        // Service in original owner order; the grant set, not motion order,
        // determines eligibility. A failed proof cannot retry this tick.
        for(const auto& d:demands){
            const auto& p=*d.parcel;auto& hist=states_.at(p.id).retention;
            rf::MotionSample rf_retention(p,report,rf::Retention);
            if(!rf22b_grants_.contains(p.id)){
                ++report.rf22b_floor_deferred;
                rf::witness("RF22B_DEFERRED",p,motion_tick_,rev);
                hist.pause("alternate_budget_deferred");continue;
            }
            require(rf22b_take_floor_attempt(report.rf22b_floor_attempts,
                report.rf22b_floor_deferred),"RF22B grant budget");
            rf::ProofScope proof_scope;
            rf::witness("RF22B_BEGIN",p,rf::proof_attempt,motion_tick_,rev,
                hist.age_s,hist.resets,hist.current_known,hist.current_floor,
                rf22b_grants_.at(p.id).elapsed,rf22b_grants_.at(p.id).extended);
            const auto proof=local(p,rev);report.rf22b_floor_samples+=proof.samples;
            if(rf::active()&&proof.observation){
                const auto& obs=*proof.observation;
                rf::witness("RF22B_OBSERVATION",p,rf::proof_attempt,motion_tick_,rev,
                    obs.floor,obs.lower.x,obs.lower.y,obs.lower.z);
            }
            for(std::size_t reason=0;reason<report.rf22b_floor_rejection_reasons.size();++reason)
                report.rf22b_floor_rejection_reasons[reason]+=proof.rejection_reasons[reason];
            bool ok=false;
            switch(proof.status){
                case LocalFloorStatus::Certified:
                    if(proof.observation&&proof.observation->floor&&proof.observation->lower.finite()
                       &&p.terrain_revision==rev){
                        auto& grant=rf22b_grants_.at(p.id);
                        const bool same_anchor=hist.current_known&&hist.current_floor&&
                            hist.same_alternate_body(p,rev)&&
                            (proof.observation->lower-hist.alternate_anchor).norm()<=1e-9;
                        const bool invalidated=grant.observed&&!same_anchor;
                        hist.observe_alternate(*proof.observation,p,rev,dt,retention_config_);
                        ++report.rf22b_floor_accepted;ok=true;
                        if(invalidated){
                            rf22b_grants_.erase(p.id);enqueue(p.id);
                            hist.pause("alternate_anchor_requeue");
                        }else{
                            if(grant.observed)grant.elapsed+=dt;
                            grant.observed=true;
                        }
                    }else ++report.rf22b_floor_unknown;
                    break;
                case LocalFloorStatus::Unknown:++report.rf22b_floor_unknown;break;
                case LocalFloorStatus::BodyUnproved:++report.rf22b_floor_body_unproved;break;
                case LocalFloorStatus::NoLocalWitness:++report.rf22b_floor_no_witness;break;
            }
            rf::witness("RF22B_SERVICE",p,rf::proof_attempt,motion_tick_,rev,
                static_cast<int>(proof.status),ok,proof.samples,
                proof.rejection_reasons[0],proof.rejection_reasons[1],
                proof.rejection_reasons[2],proof.rejection_reasons[3],
                proof.rejection_reasons[4],proof.rejection_reasons[5],
                proof.rejection_reasons[6],proof.rejection_reasons[7],
                proof.rejection_reasons[8]);
            if(!ok){
                rf22b_grants_.erase(p.id);enqueue(p.id);
                hist.observe(d.central,rev,dt,retention_config_);
            }
            if(rf::active()){
                const auto grant=rf22b_grants_.find(p.id);
                rf::witness("RF22B_RETENTION_FINAL",p,rf::proof_attempt,motion_tick_,rev,
                    hist.age_s,hist.resets,hist.current_known,hist.current_floor,
                    hist.alternate_floor,hist.candidate(retention_config_),
                    hist.reason,hist.last_reset_reason,
                    grant!=rf22b_grants_.end(),
                    grant!=rf22b_grants_.end()?grant->second.elapsed:0.0);
            }
        }
        rf22b_wait_=std::move(waiting);
        report.rf22b_grants=rf22b_grants_.size();report.rf22b_waiting=rf22b_wait_.size();
        report.rf22b_extensions=static_cast<std::size_t>(std::count_if(rf22b_grants_.begin(),rf22b_grants_.end(),
            [](const auto& e){return e.second.extended;}));
    }
    template<class Sampler>
    void update_retention(MotionState& state,const Parcel& p,
                 std::uint64_t revision,double dt,Sampler&& query,
                 const LocalFloorCertificate& local_floor,MotionReport& report,
                 std::vector<LocalDemand>* demands=nullptr){
        auto at=retention_observe(p,revision,query);
        if(!at){rf22b_grants_.erase(p.id);state.retention.pause("bottom_unknown");return;}
        auto& h=state.retention;
        // Local proof is attempted only on the final body that Motion
        // already supports. No route discovery or kinetic side effect.
        if(!at->floor&&state.supported&&p.litres<=5&&local_floor){
            if(demands){demands->push_back({&p,*at});return;}
            // Zero-time post-growth re-observation cannot inherit a grant
            // tied to the previous body or consume another owner's seat.
            rf22b_grants_.erase(p.id);
            ++report.rf22b_floor_deferred;
            h.pause("alternate_growth_requeue");return;
        }
        rf22b_grants_.erase(p.id);
        bool component_changed=false;
        // On a higher rock contact, test whether the old low band still
        // exists at this location. Rock at the old level is evidence that
        // its historical minimum is no longer a local floor witness.
        if(!h.alternate_floor&&h.valid&&h.revision==revision&&h.ever_floor&&at->floor&&
           at->lower.y>h.minimum.y+std::max(0.25,2*retention_config_.tolerance_m)){
            const Vec3 old_band{at->lower.x,
                h.minimum.y+retention_config_.tolerance_m,at->lower.z};
            const auto v=query(old_band,revision);
            if(!v){h.pause("component_unknown");return;}
            component_changed=*v<=0.0;
        }
        h.observe(*at,revision,dt,retention_config_,component_changed);
    }
    static void suspend(MotionState& state,MotionReport& report){
        state.phase=MotionPhase::SuspendedUnknown;
        state.retention.pause("motion_unknown");
        state.supported=false;
        state.quiet_contact_ticks=0;
        state.blocked_contact_ticks=0;
        ++report.suspended;
    }
    using MotionSampleKey=std::tuple<std::int64_t,std::int64_t,std::int64_t,std::uint64_t>;
    struct MotionSampleHash {
        std::size_t operator()(const MotionSampleKey& key)const noexcept{
            std::uint64_t h=0x9e3779b97f4a7c15ULL;
            auto mix=[&](std::uint64_t x){
                x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
                x=(x^(x>>27))*0x94d049bb133111ebULL;
                h^=(x^(x>>31))+0x9e3779b97f4a7c15ULL+(h<<6)+(h>>2);
            };
            mix(static_cast<std::uint64_t>(std::get<0>(key)));
            mix(static_cast<std::uint64_t>(std::get<1>(key)));
            mix(static_cast<std::uint64_t>(std::get<2>(key)));
            mix(std::get<3>(key));
            return static_cast<std::size_t>(h);
        }
    };
    template<class Sampler>
    static auto make_cached_sampler(Sampler& sampler,MotionReport& report,std::size_t parcels){
        // Same revisioned millimetre key and first sampled value as before.
        // No iteration order is observable; replace the per-probe tree walk
        // with expected constant-time lookup. Cache still dies this tick.
        std::unordered_map<MotionSampleKey,std::optional<double>,MotionSampleHash> storage;
        if(parcels>0)storage.reserve(std::min<std::size_t>(parcels*128,65536));
        return [&sampler,&report,cache=std::move(storage)]
                (Vec3 p,std::uint64_t revision)mutable -> std::optional<double>{
            if(!p.finite())return std::nullopt;
            const auto key=std::make_tuple(
                static_cast<std::int64_t>(std::llround(p.x*1000)),
                static_cast<std::int64_t>(std::llround(p.y*1000)),
                static_cast<std::int64_t>(std::llround(p.z*1000)),revision);
            if(auto it=cache.find(key);it!=cache.end()){
                ++report.sdf_cache_hits;return it->second;
            }
            ++report.sdf_queries;
            auto value=sampler(p,revision);
            if(value && !std::isfinite(*value))value=std::nullopt;
            cache.emplace(key,value);
            return value;
        };
    }
    template<class Sampler>
    static GeometryState body_state(const Parcel& parcel,Vec3 position,
                                    std::uint64_t revision,Sampler&& query,
                                    double margin,Vec3* first_blocker=nullptr,
                                    Vec3* flank_point=nullptr,
                                    double* flank_clearance=nullptr){
        const Vec3 axes=parcel.half_axes_m;
        if(!axes.finite()||axes.x<=0||axes.y<=0||axes.z<=0||
           !position.finite())return GeometryState::Solid;
        // Sample diagonal XZ quadrants as well as cardinal extrema.
        // A channel can narrow in Z while an ellipsoid is wide in X:
        // cardinal probes on DIFFERENT Z slices do not certify their
        // simultaneous XZ diagonal (which previously embedded a parcel
        // at the transition with no terrain edit).
        const std::array<Vec3,17> offsets={
            Vec3{},Vec3{axes.x,0,0},Vec3{-axes.x,0,0},
            Vec3{0,axes.y,0},Vec3{0,-axes.y,0},
            Vec3{0,0,axes.z},Vec3{0,0,-axes.z},
            Vec3{axes.x*0.7,axes.y*0.7,0},
            Vec3{-axes.x*0.7,axes.y*0.7,0},
            Vec3{axes.x*0.7,-axes.y*0.7,0},
            Vec3{-axes.x*0.7,-axes.y*0.7,0},
            Vec3{0,-axes.y*0.7,axes.z*0.7},
            Vec3{0,-axes.y*0.7,-axes.z*0.7},
            Vec3{axes.x*0.70710678,0,axes.z*0.70710678},
            Vec3{-axes.x*0.70710678,0,axes.z*0.70710678},
            Vec3{axes.x*0.70710678,0,-axes.z*0.70710678},
            Vec3{-axes.x*0.70710678,0,-axes.z*0.70710678}};
        // Loaded SDF residency is NOT guaranteed by 1-Lipschitz distance:
        // a nearby chunk may still be UNKNOWN even when the center is air.
        // Every extremal probe must remain known before movement is approved.
        bool has_unknown=false,has_solid=false;
        double deepest=margin;
        Vec3 obstructed{};
        for(const auto& offset:offsets){
            const Vec3 at=position+offset;
            const auto val=query(at,revision);
            if(!val){has_unknown=true;continue;}
            if(flank_point && flank_clearance && offset.y<=0.0 &&
               offset.norm()>0.0 && *val<*flank_clearance){
                *flank_clearance=*val;
                *flank_point=at;
            }
            // A floor probe may be barely obstructed while a diagonal
            // bank is deeply penetrated. Reporting only the first blocker
            // yields an upward normal and retains impossible sideways
            // velocity against the true side wall for hundreds of ticks.
            if(*val<=margin && (!has_solid || *val<deepest)){
                has_solid=true;deepest=*val;obstructed=at;
            }
        }
        if(has_solid){
            if(first_blocker)*first_blocker=obstructed;
            return GeometryState::Solid;
        }
        return has_unknown?GeometryState::Unknown:GeometryState::Free;
    }
    template<class Sampler>
    static std::optional<Vec3> normal_at(Vec3 p,std::uint64_t revision,
                                          Sampler&& query){
        constexpr double e=0.04;
        const auto xp=query(p+Vec3{e,0,0},revision);
        const auto xm=query(p-Vec3{e,0,0},revision);
        const auto yp=query(p+Vec3{0,e,0},revision);
        const auto ym=query(p-Vec3{0,e,0},revision);
        const auto zp=query(p+Vec3{0,0,e},revision);
        const auto zm=query(p-Vec3{0,0,e},revision);
        if(!xp||!xm||!yp||!ym||!zp||!zm)return std::nullopt;
        return normalized_or({*xp-*xm,*yp-*ym,*zp-*zm});
    }
    static Vec3 shape_for(const Parcel& p,bool contact,Vec3 velocity){
        const double r=equivalent_radius(p.litres);
        if(contact){
            const double h=std::max(0.035,r*0.43);
            const double spread=std::sqrt(r*r*r/h);
            return {spread,h,spread};
        }
        const double stretch=std::clamp(1.0+velocity.norm()*0.14,1.0,2.0);
        const double t=r/std::sqrt(stretch);
        return {r*stretch,t,t};
    }
    Core& core_;
    std::uint64_t motion_tick_=0;
    std::map<std::uint64_t,MotionState> states_;
};
} // namespace sandbox::rpl
