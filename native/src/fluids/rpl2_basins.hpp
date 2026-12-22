#pragma once
// RPL2: geometric basin ownership and event-only physical openings.
// Reuses the ED-DFL *SDF domain survey* as a geometric certificate only;
// NEVER instantiates FlowRuntime, ED-DFL links, reaches, paths, or FIFO.
#include "rpl1_motion.hpp"
#include "rpl0_static_adapter.hpp"
#include "dfl4_domain.hpp"
#include "rpl3_adaptive_certificate.hpp"
#include "g20_reservoir_certificate.hpp"
#include "g20_virtual_flow.hpp"
#include "r9g_g2e_demand.hpp"
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace sandbox::rpl {
enum class G20ContactReason : std::size_t { Height, Footprint, Solid, Unknown, Invalid, Accepted };
inline constexpr std::array<const char*,6> g20_contact_names={
    "height","footprint","solid","unknown","invalid","accepted"};
struct G20ContactEvidence {
    G20ContactReason reason=G20ContactReason::Invalid;
    std::uint64_t probes=0,repeat_opportunities=0,reused_probes=0;
};
struct G20PublicationBlock {
    std::uint64_t revision=0,generation=0;
    std::map<Id,std::pair<std::uint64_t,bool>> blockers;
    std::map<Id,double> blocker_heads;
    bool local_wet_contact=false;
};
struct G21RelayBirth {
    Id owner,mouth;std::uint64_t revision=0,parcel=0;Litres litres=0;
    Vec3 throat{},exit{},birth{},axes{},velocity{},exterior{};
    double sill=0,head=0,longitudinal=0,lateral=0;
    bool departed=false;
};
struct G21ControlProof {
    Id receiver;
    std::uint64_t revision=0,generation=0,retry_tick=0;
    double minimum_head=std::numeric_limits<double>::infinity();
};
struct Basin {
    Id id;
    Vec3 anchor;
    double bottom_m=0,spill_m=0,spacing_m=0.75;
    std::uint64_t revision=0, surface_generation=0;
    sandbox::fluids::DomainCertificate geometry;
    std::vector<Id> outlets;
    std::set<sandbox::fluids::DomainCell> connected_index;
    std::array<int,4> connected_bounds{}; // min x, max x, min z, max z
    bool connected_bounds_valid=false;
    std::array<std::uint64_t,6> g20_intake_attempts{};
    std::uint64_t g20_intake_queries=0;
    std::string r14_status="R13_LEGACY";
    std::string r14_bed_reason;
    std::size_t r14_rectangle_radius=0,r14_pending_fronts=0;
    std::size_t r14_sdf_queries=0,r14_cache_hits=0;
    double r14_bed_m=0;
    std::vector<r14::SillProof> r14_outlets;
    r14::G20Diagnostic g20;
    double g20_formed_sim_s=0;
    Litres relay_litres=0,relay_retained_litres=0;
    std::uint64_t relay_count=0,relay_partial_count=0,relay_attempts=0,relay_sdf_queries=0;
    std::uint64_t relay_occupancy_cache_hits=0,relay_geometry_cache_hits=0;
    std::uint64_t relay_external_cache_hits=0;
    std::size_t relay_cursor=0;
    std::optional<G20PublicationBlock> publication_block;
    std::set<Id> conditional_mouths; // historical controls, not new exterior proofs
    std::map<Id,G21ControlProof> conditional_proofs;
    double conditional_external_sill_m=std::numeric_limits<double>::infinity();
    // Full connected certificate reserved against every other owner.
    bool g21_full_storage_reserved=false;
    // Revisioned physical crest found before a publishable mouth. It
    // limits NEW admissions only, not existing mass or geometric C(h).
    double g21_pending_external_sill_m=std::numeric_limits<double>::infinity();
};
// Keep the geometric curve for real remap/discharge. The arrival
// limit is the lowest physical sill, not the last certified knot.
inline double g21_effective_sill_m(const Basin& basin){
    return std::min(basin.conditional_external_sill_m,basin.geometry.physical_sill?
        basin.geometry.spill_head_m:std::numeric_limits<double>::infinity());
}
inline bool g21_has_retention_sill(const Basin& basin){
    // A higher known exterior does not stop demand for the as-yet
    // unmeasured bands below it.
    return basin.geometry.physical_sill||(std::isfinite(basin.conditional_external_sill_m)&&
        basin.conditional_external_sill_m<=basin.geometry.top_m+1e-7);
}
inline Litres g21_retention_limit(const Basin& basin,const Reservoir& owner){
    const double sill=g21_effective_sill_m(basin);
    return std::isfinite(sill)?owner.capacity.volume_at(sill):owner.capacity.maximum();
}
// Full exclusive geometry remains available for remap and existing mass.
inline Litres g21_storage_limit(const Basin& basin,const Reservoir& owner){
    return basin.g21_full_storage_reserved?owner.capacity.maximum():g21_retention_limit(basin,owner);
}
// R9-C1: an accepted anonymous downhill control is not storage merely
// because the upper clearance is reserved. Before a physical section is
// measured, admit only to its crest. Once installed, permit a bounded
// startup surcharge to the measured mouth elevation plus 2.5cm, never
// to the entire clearance curve. No retroactive mass deletion/remap.
inline double g21_external_admission_top(const Basin& basin){
    double top=basin.g21_pending_external_sill_m;
    for(const auto& p:basin.r14_outlets){
        if(!p.accepted||!p.receiving_owner.empty()||!std::isfinite(p.sill_m))continue;
        double at=p.sill_m;
        if(basin.geometry.physical_sill&&p.flow_area_m2>0&&p.flow_width_m>0&&
           std::isfinite(p.flow_y)&&p.flow_y>=p.sill_m)
            at=std::min(p.sill_m+.425,p.flow_y+.025);
        top=std::min(top,at);
    }
    return top;
}
inline Litres g21_admission_limit(const Basin& basin,const Reservoir& owner){
    const double top=g21_external_admission_top(basin);
    const Litres storage=g21_storage_limit(basin,owner);
    return std::isfinite(top)?std::min(storage,owner.capacity.volume_at(top)):storage;
}
inline double g21_pending_external_crest(const r14::SurveyResult& survey){
    double sill=std::numeric_limits<double>::infinity();
    for(const auto& p:survey.candidates)
        if(p.accepted&&p.receiving_owner.empty()&&std::isfinite(p.sill_m))
            sill=std::min(sill,p.sill_m);
    return sill;
}
inline const char* g21_capacity_state_name(const Basin& basin,const Reservoir& owner,bool dirty){
    if(dirty)return "EDIT_REMAP_PENDING";
    const Litres limit=g21_retention_limit(basin,owner);
    if(g21_has_retention_sill(basin)){
        if(owner.litres>limit)return basin.g21_full_storage_reserved?"ABOVE_PHYSICAL_SILL_FLOW":"OVER_PHYSICAL_SILL_REMAP_PENDING";
        if(owner.litres>=limit)return "AT_PHYSICAL_SILL";
        return "BELOW_PHYSICAL_SILL";
    }
    if(!basin.g20.initialized)return "GEOMETRY_PENDING";
    return owner.litres>=limit?"SATURATED_PROVISIONAL":"PROVISIONAL_CAPACITY_AVAILABLE";
}
inline std::optional<std::pair<Vec3,Vec3>> g21_terminal_path_segment(
        const std::vector<std::array<double,3>>& chain){
    if(chain.size()<2)return std::nullopt;
    const auto& a=chain[chain.size()-2];
    const auto& z=chain.back();
    const Vec3 from{a[0],a[1],a[2]},to{z[0],z[1],z[2]};
    const double length=(to-from).norm();
    if(!from.finite()||!to.finite()||!std::isfinite(length)||
       length<=1e-8||length>5.0)return std::nullopt;
    return std::make_pair(from,to);
}
// A local contiguous suffix gives a direction, not a new certified
// straight path. Keep the actual terminal edge for entrance/body proofs.
struct G21ExteriorDirection {Vec3 outward{},tangent{};};
inline std::optional<G21ExteriorDirection> g21_exterior_direction(
        const std::vector<std::array<double,3>>& path){
    if(path.size()<2)return std::nullopt;
    auto point=[&](std::size_t i){const auto& p=path[i];return Vec3{p[0],p[1],p[2]};};
    const Vec3 end=point(path.size()-1);
    const Vec3 edge=end-point(path.size()-2);
    const double span=edge.norm();
    if(!end.finite()||!edge.finite()||!std::isfinite(span)||span<=1e-8||span>5.0)
        return std::nullopt;
    const Vec3 tangent=edge*(1.0/span);
    if(span>=.10)return G21ExteriorDirection{tangent,tangent};
    constexpr double support_arc=.15,alignment=.7071067811865476;
    double arc=0;Vec3 start=end;
    for(std::size_t i=path.size()-1;i>0&&arc<support_arc-1e-9;--i){
        const Vec3 a=point(i-1),z=point(i),e=z-a;
        const double length=e.norm();
        if(!a.finite()||!z.finite()||!std::isfinite(length)||length<=1e-8||length>5.0)
            return std::nullopt;
        const Vec3 direction=e*(1.0/length);
        if(dot(direction,tangent)<alignment)return std::nullopt;
        const double used=std::min(length,support_arc-arc);
        start=z-direction*used;arc+=used;
    }
    const Vec3 chord=end-start;
    const double length=chord.norm();
    if(!std::isfinite(length)||length<.10-1e-9)return std::nullopt;
    const Vec3 outward=chord*(1.0/length);
    if(dot(outward,tangent)<alignment)return std::nullopt;
    return G21ExteriorDirection{outward,tangent};
}
template<class Sampler>
GeometryState g21_certify_path_3d(
        const std::vector<std::array<double,3>>& chain,std::uint64_t revision,
        Sampler&& sdf){
    if(chain.size()<2||chain.size()>8192)return GeometryState::Solid;
    for(std::size_t k=1;k<chain.size();++k){
        const Vec3 a{chain[k-1][0],chain[k-1][1],chain[k-1][2]};
        const Vec3 z{chain[k][0],chain[k][1],chain[k][2]};
        const double length=(z-a).norm();
        if(!a.finite()||!z.finite()||!std::isfinite(length)||length>5.0)
            return GeometryState::Solid;
        const int count=std::max(1,static_cast<int>(std::ceil(length/.0625)));
        for(int j=0;j<=count;++j){
            const auto state=known_clear(
                a+(z-a)*(static_cast<double>(j)/count),.09,revision,sdf);
            if(state!=GeometryState::Free)return state;
        }
    }
    return GeometryState::Free;
}
// One-time geometry index built from the actual SDF-certified connected
// contour, not from a radial disc or a mass-owning voxel solver. The previous
// index included ONLY wet_connected_cells at the FIRST seed parcel's head;
// a rising C reservoir therefore never absorbed parcels just 30cm higher,
// leaving 512 owner parcels orbiting on its floor at 3-4 FPS.
// Each closed layer's footprint was already proved by the bounded flood.
// Exclude the FINAL breached slice: it may include downstream exterior air
// and must never silently steal physically emitted parcels from another owner.
// A cold basin's C(h) may put the initial waterline *at* the bed.
// Probing down to head exactly will see solid even though a physical parcel
// is sitting in the SDF-certified connected air volume just above it.
// Check an actual known-free contact line to an interior point 15cm above
// head. UNKNOWN/solid along the line fails closed; no extra water is minted.
template<class Sampler>
inline bool certify_basin_intake(Vec3 parcel,double head_m,
                                std::uint64_t rev,Sampler&& sample,
                                double min_air_m=0.07){
    if(!std::isfinite(head_m) ||
       parcel.y>head_m+0.5)return false;
    Vec3 contact{parcel.x,std::min(parcel.y,head_m+0.15),parcel.z};
    const double length=(contact-parcel).norm();
    if(!std::isfinite(length)||length>0.5)return false;
    const int steps=std::max(1,static_cast<int>(std::ceil(length/0.10)));
    for(int i=0;i<=steps;++i){
        const Vec3 p=parcel+(contact-parcel)*
            (static_cast<double>(i)/steps);
        const auto sdf=sample(p,rev);
        if(!sdf || !std::isfinite(*sdf) || *sdf<=min_air_m)
            return false;
    }
    return true;
}
inline void index_certified_basin(Basin& basin){
    ++basin.surface_generation;
    basin.connected_index.clear();
    basin.connected_bounds_valid=false;
    if(!basin.g20.initialized)
        basin.connected_index.insert(basin.geometry.wet_connected_cells.begin(),
                                     basin.geometry.wet_connected_cells.end());
    const auto& cert=basin.geometry;
    for(std::size_t i=0;i<cert.slices.size();++i){
        if(cert.open_boundary && !cert.virtual_partition && cert.state!="r14_spill_bounded" &&
           i+1==cert.slices.size())break;
        const auto& slice=cert.slices[i];
        const double sy=(slice.head-basin.bottom_m)/basin.spacing_m-1.0;
        const auto y=basin.g20.initialized?static_cast<int>(i):
            static_cast<int>(std::llround(sy));
        for(const auto& [wx,wz]:slice.centers_xz){
            const auto x=static_cast<int>(std::llround(
                (wx-basin.anchor.x)/basin.spacing_m));
            const auto z=static_cast<int>(std::llround(
                (wz-basin.anchor.z)/basin.spacing_m));
            basin.connected_index.insert({x,y,z});
            if(!basin.connected_bounds_valid){
                basin.connected_bounds={x,x,z,z};basin.connected_bounds_valid=true;
            }else{
                auto& b=basin.connected_bounds;
                b[0]=std::min(b[0],x);b[1]=std::max(b[1],x);
                b[2]=std::min(b[2],z);b[3]=std::max(b[3],z);
            }
        }
    }
}
// G20.3 intake uses the actual lower surface, not a deformable parcel's
// centre. An SDF-known path to a measured column is still mandatory. No
// absorption from a detached cave, UNKNOWN, or an unsupported higher pool.
template<class Sampler>
inline bool g20_parcel_contact(const Basin& basin,const Parcel& parcel,
        double head,std::uint64_t rev,Sampler&& sdf,G20ContactEvidence* evidence=nullptr,
        bool reuse_adjacent=false,bool profile_adjacent=false){
    G20ContactEvidence result;
    auto finish=[&](G20ContactReason reason){
        result.reason=reason;
        if(evidence)*evidence=result;
        if(rf::active())rf::witness("RF22C_VERDICT",parcel,rev,
            static_cast<int>(reason),result.probes,head,basin.bottom_m);
        return reason==G20ContactReason::Accepted;
    };
    if(!std::isfinite(head)||!parcel.position_m.finite()||
       !parcel.half_axes_m.finite()||parcel.half_axes_m.y<=0||
       parcel.half_axes_m.x<=0||parcel.half_axes_m.z<=0||basin.spacing_m<=0)
        return finish(G20ContactReason::Invalid);
    const auto axes=parcel.half_axes_m;
    const double inset=std::min(0.025,axes.y*0.2);
    const Vec3 lower=parcel.position_m-Vec3{0,axes.y-inset,0};
    if(lower.y>head+0.5 || lower.y<basin.bottom_m-0.05)
        return finish(G20ContactReason::Height);
    const double s=basin.spacing_m;
    const auto& slices=basin.geometry.slices;
    bool saw_solid=false,saw_unknown=false,saw_target=false;
    // Only the immediately preceding successful sample in THIS contact.
    // No rounding, persistent cache, UNKNOWN/solid reuse, or cross-owner,
    // cross-pose, cross-head, cross-revision or cross-batch reuse.
    std::optional<Vec3> last_free;
    auto known_path=[&](Vec3 from,Vec3 to){
        const double distance=(to-from).norm();
        if(!std::isfinite(distance)||distance>2.0){saw_solid=true;return false;}
        const int n=std::max(1,static_cast<int>(std::ceil(distance/0.04)));
        for(int j=0;j<=n;++j){
            const Vec3 point=from+(to-from)*(static_cast<double>(j)/n);
            if(reuse_adjacent||profile_adjacent){
                if(last_free&&point.x==last_free->x&&point.y==last_free->y&&point.z==last_free->z){
                    ++result.repeat_opportunities;
                    if(reuse_adjacent){++result.reused_probes;continue;}
                }
                last_free.reset();
            }
            ++result.probes;
            const auto v=sdf(point,rev);
            if(!v||!std::isfinite(*v)){
                rf::witness("RF22C_PATH_UNKNOWN",parcel,rev,point.x,point.y,point.z);
                saw_unknown=true;return false;
            }
            if(*v<=r14::g20_cut_margin){
                rf::witness("RF22C_PATH_SOLID",parcel,rev,point.x,point.y,point.z,*v,r14::g20_cut_margin);
                saw_solid=true;return false;
            }
            if(reuse_adjacent||profile_adjacent)last_free=point;
        }
        return true;
    };
    // Keep the original lower-centre witness first. A broad ellipsoid may
    // physically touch a certified column with its lower flank instead.
    // These four additional witnesses lie INSIDE the occupied ellipsoid;
    // neither the 50cm contact reach nor the hydraulic height gate is widened.
    const double flank_y=parcel.position_m.y-axes.y*std::sqrt(0.75)+inset;
    const std::array<Vec3,5> witnesses={lower,
        Vec3{lower.x+axes.x*0.5,flank_y,lower.z},
        Vec3{lower.x-axes.x*0.5,flank_y,lower.z},
        Vec3{lower.x,flank_y,lower.z+axes.z*0.5},
        Vec3{lower.x,flank_y,lower.z-axes.z*0.5}};
    bool lower_proved=false;
    for(std::size_t wi=0;wi<witnesses.size();++wi){
        // An unresolved centre contact must not be bypassed using a flank.
        // Only a missing nearby certified target permits the flank fallback.
        if(wi>0 && (saw_solid||saw_unknown))break;
        const Vec3 at=witnesses[wi];
        if(at.y>head+0.5||at.y<basin.bottom_m-0.05)continue;
        const int cx=static_cast<int>(std::llround((at.x-basin.anchor.x)/s));
        const int cz=static_cast<int>(std::llround((at.z-basin.anchor.z)/s));
        const auto& bounds=basin.connected_bounds;
        if(basin.connected_bounds_valid &&
           (cx+1<bounds[0]||cx-1>bounds[1]||cz+1<bounds[2]||cz-1>bounds[3]))continue;
        const auto first=std::lower_bound(slices.begin(),slices.end(),at.y-0.5,
            [](const auto& layer,double y){return layer.head<y;});
        bool flank_proved=wi==0;
        for(auto it=first;it!=slices.end() && it->head<=at.y+0.5 &&
                it->head<=head+0.15;++it){
            const int y=static_cast<int>(it-slices.begin());
            for(int x=cx-1;x<=cx+1;++x)for(int z=cz-1;z<=cz+1;++z){
                if(!basin.connected_index.contains({x,y,z}))continue;
                const Vec3 target{basin.anchor.x+s*x,it->head-r14::g20_cut_margin,
                                  basin.anchor.z+s*z};
                if((target-at).norm()>0.5)continue;
                saw_target=true;
                if(!lower_proved){
                    if(!known_path(parcel.position_m,lower))
                        return finish(saw_unknown?G20ContactReason::Unknown:G20ContactReason::Solid);
                    lower_proved=true;
                }
                if(!flank_proved){
                    if(!known_path(lower,at))break;
                    flank_proved=true;
                }
                rf::witness("RF22C_COLUMN",parcel,rev,0,wi,x,y,z,it->head,head);
                if(known_path(at,target)){
                    rf::witness("RF22C_COLUMN_ACCEPT",parcel,rev,0,wi,x,y,z);
                    return finish(G20ContactReason::Accepted);
                }
            }
        }
        // Capacity::head() interpolates between integer-litre knots, while
        // the certified footprints above are retained only at whole-litre
        // contour increments. For a non-empty partial band, the first
        // retained footprint can therefore sit above head+15cm even though
        // its connected SDF column crosses the actual waterline. Prove that
        // exact interface in that column; never treat the dry slice itself
        // as water or widen the existing contact envelope.
        if(head>basin.bottom_m+r14::g20_cut_margin &&
           !saw_solid && !saw_unknown){
            for(auto it=first;it!=slices.end() && it->head<=at.y+0.5;++it){
                if(it->head<=head+0.15)continue;
                const int y=static_cast<int>(it-slices.begin());
                const Vec3 water_top{0,head+r14::g20_cut_margin,0};
                const Vec3 water_bottom{0,head-r14::g20_cut_margin,0};
                if(water_bottom.y<=basin.bottom_m)continue;
                for(int x=cx-1;x<=cx+1;++x)for(int z=cz-1;z<=cz+1;++z){
                    if(!basin.connected_index.contains({x,y,z}))continue;
                    const Vec3 target{basin.anchor.x+s*x,it->head-r14::g20_cut_margin,
                                      basin.anchor.z+s*z};
                    if((target-at).norm()>0.5)continue;
                    saw_target=true;
                    const Vec3 upper{target.x,water_top.y,target.z};
                    const Vec3 water_lower{target.x,water_bottom.y,target.z};
                    rf::witness("RF22C_COLUMN",parcel,rev,1,wi,x,y,z,it->head,head);
                    if(!known_path(parcel.position_m,water_lower))continue;
                    if(!known_path(water_lower,at))continue;
                    if(!known_path(at,target))continue;
                    if(!known_path(target,upper))continue;
                    if(!known_path(upper,water_lower))continue;
                    rf::witness("RF22C_COLUMN_ACCEPT",parcel,rev,1,wi,x,y,z);
                    return finish(G20ContactReason::Accepted);
                }
            }
        }
    }
    if(saw_unknown)return finish(G20ContactReason::Unknown);
    if(saw_solid||saw_target)return finish(G20ContactReason::Solid);
    return finish(G20ContactReason::Footprint);
}

// Two sampled capacity domains may not count the same physical prism.
// The test deliberately rejects an uncertain overlapping footprint rather
// than summing two independently integrated curves over common space.
struct G20OverlapWitness {
    Vec3 candidate{},owner{};
    double low=0,high=0;
};
struct G21FormationRetry {
    Vec3 floor{};
    Id blocker;
    std::uint64_t generation=0;
    bool current_attempted=false,aligned_attempted=false;
};
struct G21FormationConflict {
    Id owner;
    std::uint64_t parcel=0,revision=0,generation=0;
    Litres parcel_litres=0,candidate_capacity=0,owner_litres=0;
    Vec3 floor{},anchor{};
    double bottom=0,top=0,owner_head=0,owner_sill=0;
    bool operative_range=false;
    G20OverlapWitness overlap;
};
inline bool g20_domains_overlap(const sandbox::fluids::DomainCertificate& a,double sa,
        const sandbox::fluids::DomainCertificate& b,double sb,
        double cap_a=std::numeric_limits<double>::infinity(),
        double cap_b=std::numeric_limits<double>::infinity(),
        G20OverlapWitness* witness=nullptr){
    double low_a=a.bottom_m,low_b=b.bottom_m;
    std::size_t ia=0,ib=0;
    const double reach=(sa+sb)*0.5;
    while(ia<a.slices.size()&&ib<b.slices.size()){
        const auto& x=a.slices[ia];const auto& z=b.slices[ib];
        const double high_a=std::min(x.head,cap_a),high_b=std::min(z.head,cap_b);
        if(low_a>=cap_a-1e-7||low_b>=cap_b-1e-7)break;
        if(low_a<high_b-1e-7&&low_b<high_a-1e-7){
            std::map<std::pair<int,int>,std::vector<std::pair<double,double>>> bins;
            for(const auto& p:z.centers_xz)
                bins[{static_cast<int>(std::floor(p.first/reach)),
                      static_cast<int>(std::floor(p.second/reach))}].push_back(p);
            for(const auto& p:x.centers_xz){
                const int ix=static_cast<int>(std::floor(p.first/reach));
                const int iz=static_cast<int>(std::floor(p.second/reach));
                for(int i=ix-1;i<=ix+1;++i)for(int j=iz-1;j<=iz+1;++j){
                    const auto bin=bins.find({i,j});
                    if(bin==bins.end())continue;
                    for(const auto& q:bin->second)
                        if(std::abs(p.first-q.first)<reach-1e-7&&
                           std::abs(p.second-q.second)<reach-1e-7){
                            if(witness)*witness={{p.first,x.head,p.second},{q.first,z.head,q.second},
                                std::max(low_a,low_b),std::min(high_a,high_b)};
                            return true;
                        }
                }
            }
        }
        // Advancing only the lower ending band skips exclusively pairs
        // with zero vertical overlap. Touching prisms own no common volume.
        if(high_a<=high_b){low_a=high_a;++ia;}
        if(high_b<=high_a){low_b=high_b;++ib;}
    }
    return false;
}

// A replacement survey uses its own measured curve; old curves are never
// summed on overlapping prisms. Require every previously wet sampled column
// to have a known connection to the new lattice at each relevant band.
// This local proof is deliberately conservative: a failed/unknown path
// leaves the original owners and water intact.
template<class Sampler>
bool g21_known_wet_line(Vec3 a,Vec3 b,std::uint64_t rev,Sampler&& sdf,r14::RevisionCache& cache){
    const double length=(b-a).norm();
    if(!std::isfinite(length)||length>2.0)return false;
    double travelled=0.0;
    for(int n=0;n<512;++n){
        const auto p=length>1e-12?a+(b-a)*(travelled/length):a;
        const auto d=cache.at(p,rev,sdf);
        if(!d||!std::isfinite(*d)||*d<=r14::g20_cut_margin)return false;
        if(travelled>=length-1e-9)return true;
        // Clearance-controlled steps cannot leap a thin solid separator.
        travelled=std::min(length,travelled+std::min(.025,(*d-r14::g20_cut_margin)*.8));
    }
    return false;
}
// A live wet section uses the same exclusive storage domain as intake.
// Keep the old physical-crest restriction for nonexclusive certificates.
inline double g21_wet_owned_top(const Basin& b){
    return b.geometry.physical_sill&&!b.g21_full_storage_reserved?
        std::min(b.geometry.top_m,b.geometry.spill_head_m):b.geometry.top_m;
}

// Select a real wet sample from the installed owner lattice near the
// disputed face. The anchor can be many metres away and is not the
// interface. No projected/dry clearance layer qualifies as an endpoint.
template<class Sampler>
std::optional<Vec3> g21_owner_wet_point(const Basin& b,Vec3 focus,double ceiling,
        std::uint64_t rev,Sampler&& sdf,r14::RevisionCache& cache,std::size_t* probes=nullptr,
        bool prefer_deep=false){
    if(b.revision!=rev||!b.geometry.certified()||!b.g20.initialized||
       !std::isfinite(ceiling)||!focus.finite()||b.spacing_m<=0)return std::nullopt;
    const double top=std::min(ceiling,g21_wet_owned_top(b));
    const double spacing=b.spacing_m;
    const int cx=static_cast<int>(std::llround((focus.x-b.anchor.x)/spacing));
    const int cz=static_cast<int>(std::llround((focus.z-b.anchor.z)/spacing));
    using Candidate=std::pair<double,Vec3>;
    std::vector<Candidate> points;
    double low=b.geometry.bottom_m;
    for(std::size_t i=0;i<b.geometry.slices.size();++i){
        const double high=std::min(top,b.geometry.slices[i].head);
        // A retained slice certifies positive volume somewhere in its
        // band, not necessarily 25mm below the clipped live waterline.
        // Try several strictly submerged heights in the same owned column.
        // The focus may itself be on a lower parent-chain segment.
        if(high>low+2*r14::g20_cut_margin&&high>=std::min(top,focus.y)-.75){
            const double upper=high-std::max(1.1*r14::g20_cut_margin,
                std::min(.002,(high-low)*.25));
            const std::array<double,3> heights={upper,(high+low)*.5,
                low+(high-low)*.25};
            for(int x=cx-2;x<=cx+2;++x)for(int z=cz-2;z<=cz+2;++z){
                if(!b.connected_index.contains({x,static_cast<int>(i),z}))continue;
                for(double y:heights){
                    if(y>=ceiling-r14::g20_cut_margin||y<=low)continue;
                    const Vec3 p{b.anchor.x+x*spacing,y,b.anchor.z+z*spacing};
                    if(std::hypot(p.x-focus.x,p.z-focus.z)>.8)continue;
                    const double penalty=prefer_deep?3.0*std::max(0.0,.06-(ceiling-y)):0.0;
                    points.emplace_back((p-focus).norm()+penalty,p);
                }
            }
        }
        low=b.geometry.slices[i].head;
        if(low>=top)break;
    }
    std::stable_sort(points.begin(),points.end(),[](const Candidate& a,const Candidate& z){return a.first<z.first;});
    std::optional<Vec3> best;
    double quality=-std::numeric_limits<double>::infinity();
    std::size_t examined=0;
    for(const auto& [distance,p]:points){
        if(probes)++*probes;
        const auto v=cache.at(p,rev,sdf);
        if(!v)return best; // caller retains UNKNOWN/budget, never treats it as solid
        if(*v>r14::g20_cut_margin){
            if(!prefer_deep)return p;
            const double clearance=std::min(*v-r14::g20_cut_margin,ceiling-p.y-r14::g20_cut_margin);
            const double score=std::min(.10,clearance)*4.0-distance;
            if(score>quality){quality=score;best=p;}
        }
        if(++examined>=12&&best)break;
    }
    return best;
}

// Contact faces and previously measured physical mouths are search seeds,
// never wet receipts. A route through a known dry mouth is still rejected
// by the actual common waterline and by every adaptive SDF edge.
inline void g21_add_wet_focus(std::vector<Vec3>& foci,Vec3 p,double ceiling){
    if(!p.finite()||foci.size()>=48)return;
    p.y=std::min(p.y,ceiling);
    for(const auto& q:foci)if((p-q).norm()<.18)return;
    foci.push_back(p);
}
inline void g21_add_mouth_foci(const Basin& b,Vec3 origin,double ceiling,
        std::vector<Vec3>& foci){
    if(!b.geometry.physical_sill||!b.g20.refined)return;
    // Use only the local mouth crest/exit and their measured near-mouth
    // path. Do not sweep a remote owner or use a whole basin's anchor.
    for(const auto& proof:b.r14_outlets){
        const auto k=proof.candidate;
        if(!proof.accepted||proof.flow_area_m2<=0||proof.flow_width_m<=0||
           k>=b.geometry.spill_edges.size()||k>=b.geometry.spill_exits.size()||
           k>=b.geometry.spill_paths.size())continue;
        const auto& edge=b.geometry.spill_edges[k];
        const auto& exit=b.geometry.spill_exits[k];
        const Vec3 crest{edge[0],edge[1],edge[2]},out{exit[3],exit[4],exit[5]};
        // A mouth of either implicated owner is an existing geometric
        // witness; this is not a larger blind search radius.
        for(const auto& p:{crest,Vec3{edge[3],edge[4],edge[5]},out})
            g21_add_wet_focus(foci,p,ceiling);
        for(const auto& p:b.geometry.spill_paths[k]){
            const Vec3 q{p[0],p[1],p[2]};
            if(std::hypot(q.x-crest.x,q.z-crest.z)<=1.125||
               std::hypot(q.x-out.x,q.z-out.z)<=1.125)
                g21_add_wet_focus(foci,q,ceiling);
        }
    }
    (void)origin;
}

// Choose a short pair on overlapping certified vertical bands, using
// only the local owner index. The pair is a candidate, not a wet receipt.
// SDF is checked over the entire segment by G21WetRoute.
inline std::optional<std::pair<Vec3,Vec3>> g21_adjacent_wet_pair(
        const Basin& a,const Basin& b,Vec3 focus,double ceiling,bool deep,
        std::optional<double> fixed_height=std::nullopt){
    if(!a.geometry.certified()||!b.geometry.certified()||!a.g20.initialized||!b.g20.initialized||
       a.spacing_m<=0||b.spacing_m<=0)return std::nullopt;
    const double top=std::min({ceiling,g21_wet_owned_top(a),g21_wet_owned_top(b)});
    std::size_t i=0,j=0;
    double lo_a=a.geometry.bottom_m,lo_b=b.geometry.bottom_m;
    std::optional<std::pair<Vec3,Vec3>> best;
    double best_score=std::numeric_limits<double>::infinity();
    auto local=[&](const Basin& basin,std::size_t band,double y){
        std::vector<Vec3> out;
        const auto s=basin.spacing_m;
        const int x=static_cast<int>(std::llround((focus.x-basin.anchor.x)/s));
        const int z=static_cast<int>(std::llround((focus.z-basin.anchor.z)/s));
        for(int dx=-2;dx<=2;++dx)for(int dz=-2;dz<=2;++dz){
            if(!basin.connected_index.contains({x+dx,static_cast<int>(band),z+dz}))continue;
            const Vec3 p{basin.anchor.x+(x+dx)*s,y,basin.anchor.z+(z+dz)*s};
            if(std::hypot(p.x-focus.x,p.z-focus.z)<=.8)out.push_back(p);
        }
        return out;
    };
    while(i<a.geometry.slices.size()&&j<b.geometry.slices.size()){
        const double ha=a.geometry.slices[i].head,hb=b.geometry.slices[j].head;
        const double low=std::max(lo_a,lo_b),high=std::min({ha,hb,top});
        if(low>=top)break;
        if(high>low+2*r14::g20_cut_margin&&high>=std::min(top,focus.y)-.75){
            const double y=fixed_height?*fixed_height:(deep?(low+high)*.5:
                high-std::max(1.1*r14::g20_cut_margin,std::min(.002,(high-low)*.25)));
            if(y>low&&y<high&&y<ceiling-r14::g20_cut_margin){
                const auto left=local(a,i,y),right=local(b,j,y);
                for(const auto& p:left)for(const auto& q:right){
                    const double length=(p-q).norm();
                    if(length>1.125)continue;
                    const double score=length+.35*((p-focus).norm()+(q-focus).norm())+
                        (deep?3.0*std::max(0.0,.06-(ceiling-y)):0.0);
                    if(score<best_score){best_score=score;best=std::make_pair(p,q);}
                }
            }
        }
        if(ha<=hb){lo_a=ha;++i;}
        if(hb<=ha){lo_b=hb;++j;}
    }
    return best;
}

template<class Sampler>
r14::G21WetState g21_local_owner_wet(const Basin& self,const Basin& other,Vec3 focus,
        double ceiling,std::uint64_t rev,Sampler&& sdf,r14::RevisionCache& cache,
        r14::G21OwnerWetWork& w,const r14::G20Flood* flood=nullptr,
        const r14::G20OwnerEdge* face=nullptr,const std::vector<Vec3>* saved_path=nullptr){
    using State=r14::G21WetState;
    if(self.revision!=rev||other.revision!=rev)return State::Stale;
    const bool changed=w.revision!=rev||w.self_generation!=self.surface_generation||
        w.other_generation!=other.surface_generation||ceiling<w.ceiling-1e-9||
        (focus-w.focus).norm()>.05||
        (w.route.state==State::Frontier&&ceiling>w.ceiling+1e-6);
    std::vector<Vec3> transient_path;
    if(!saved_path&&flood&&face&&!flood->levels.empty()&&flood->contains_cell(face->edge.first)){
        transient_path=flood->path(face->edge);saved_path=&transient_path;
    }
    if(changed||!w.focus_initialized){
        w=r14::G21OwnerWetWork{};
        w.revision=rev;w.self_generation=self.surface_generation;w.other_generation=other.surface_generation;
        w.ceiling=ceiling;w.focus=focus;w.focus_initialized=true;
        // First examine existing physical mouths, then the actual
        // contact and adjacent owner-lattice columns. A focus is not a proof.
        g21_add_mouth_foci(other,focus,ceiling,w.foci);
        g21_add_mouth_foci(self,focus,ceiling,w.foci);
        g21_add_wet_focus(w.foci,focus,ceiling);
        if(saved_path)for(auto it=saved_path->rbegin();it!=saved_path->rend();++it)
            if(((*it)-focus).norm()<=1.5)g21_add_wet_focus(w.foci,*it,ceiling);
        for(std::size_t i=0;i<w.foci.size();++i){
            r14::G21WetAlternative short_pair;short_pair.focus=i;short_pair.adjacent=true;
            w.alternatives.push_back(short_pair);
            short_pair.deep=true;w.alternatives.push_back(std::move(short_pair));
            r14::G21WetAlternative a;a.focus=i;a.deep=true;w.alternatives.push_back(std::move(a));
            r14::G21WetAlternative z;z.focus=i;w.alternatives.push_back(std::move(z));
        }
    }
    if(w.route.state==State::Connected||w.route.state==State::Frontier)return w.route.state;
    if(w.alternatives.empty())return w.route.state=State::Frontier;
    // Every focus gets a short direct/parent-chain turn before any
    // grid search. Round-robin persists every segment and grid cursor.
    const auto n=w.alternatives.size();
    const bool first_pass=std::any_of(w.alternatives.begin(),w.alternatives.end(),
        [](const auto& a){return !a.attempted&&!a.done;});
    std::size_t grids=0;
    for(const auto& a:w.alternatives)if(!a.done&&!a.route.parents.empty())++grids;
    std::optional<std::size_t> chosen;
    for(std::size_t k=0;k<n;++k){
        const auto i=(w.alternative_cursor+k)%n;const auto& a=w.alternatives[i];
        if(a.done||(first_pass&&a.attempted))continue;
        if(!first_pass&&!a.adjacent&&a.route.simple_done&&a.route.parents.empty()&&grids>=4)continue;
        chosen=i;break;
    }
    if(!chosen){
        if(std::all_of(w.alternatives.begin(),w.alternatives.end(),[](const auto& a){return a.done;}))
            return w.route.state=State::Frontier;
        return w.route.state=State::Pending;
    }
    auto& a=w.alternatives[*chosen];
    w.alternative_cursor=(*chosen+1)%n;a.attempted=true;
    w.focus_cursor=a.focus;w.active_focus=w.foci[a.focus];
    const double wet_ceiling=w.ceiling; // immutable lower ceiling for this receipt
    auto snapshot=[&](State state){
        w.route.state=state;w.route.from=a.route.from;w.route.to=a.route.to;
        w.route.probes=a.route.probes;w.route.ceiling=wet_ceiling;
        w.endpoints_selected=a.route.initialized;
        w.prior_route_probes=w.fast_probes+w.fallback_probes-a.route.probes;
        return state;
    };
    if(!a.route.initialized){
        if(a.adjacent&&!a.self){
            const auto pair=g21_adjacent_wet_pair(self,other,w.active_focus,wet_ceiling,a.deep);
            if(!pair){a.done=true;return snapshot(State::Pending);}
            a.self=pair->first;a.other=pair->second;
        }
        if(!a.self){
            a.self=g21_owner_wet_point(self,w.active_focus,wet_ceiling,rev,sdf,cache,&w.endpoint_probes,a.deep);
            if(cache.pending_unknown()||cache.pending_budget())return snapshot(cache.pending_unknown()?State::Unknown:State::Pending);
        }
        if(!a.other){
            a.other=g21_owner_wet_point(other,w.active_focus,wet_ceiling,rev,sdf,cache,&w.endpoint_probes,a.deep);
            if(cache.pending_unknown()||cache.pending_budget())return snapshot(cache.pending_unknown()?State::Unknown:State::Pending);
        }
        if(!a.self||!a.other){
            if(!a.self)++w.missing_self;
            if(!a.other)++w.missing_other;
            a.done=true;return snapshot(State::Pending);
        }
        std::vector<Vec3> preferred;
        if(!a.adjacent&&saved_path)for(const auto& p:*saved_path){
            if((p-w.active_focus).norm()<=1.0&&p.y<wet_ceiling-r14::g20_cut_margin){
                preferred.push_back(p);
                if(preferred.size()>32)preferred.erase(preferred.begin());
            }else if(preferred.size()<2)preferred.clear();
            else break;
        }
        if(!a.adjacent&&preferred.size()<2&&a.deep){
            // Descend in the owned column, cross at the deeper height,
            // then rise in the other column. Every edge is SDF-proved.
            const double y=std::min(a.self->y,a.other->y);
            preferred={{a.self->x,y,a.self->z},{a.other->x,y,a.other->z}};
        }
        a.route.start(*a.self,*a.other,wet_ceiling,rev,std::move(preferred));
    }
    // Complete all simple alternatives before opening a 3D grid,
    // including partially progressed direct/parent segments.
    const bool simple_left=std::any_of(w.alternatives.begin(),w.alternatives.end(),
        [](const auto& x){return !x.done&&!x.route.simple_done;});
    const bool fallback=!a.adjacent&&!first_pass&&a.route.simple_done&&(!simple_left||w.fast_turns>=2*n);
    // At most four grids retain working memory. A pending UNKNOWN on
    // one alternative does not prevent another from receiving a turn.
    const auto before=a.route.probes;
    const auto state=a.route.advance(rev,sdf,cache,fallback?280:96,fallback);
    const auto delta=a.route.probes-before;
    if(fallback){++w.fallback_turns;w.fallback_probes+=delta;}
    else{++w.fast_turns;w.fast_probes+=delta;}
    if(state==State::Connected){
        w.proof_kind=fallback?"LOCAL_GRID":"LOCAL_SEGMENT";
        w.prior_route_probes=w.fast_probes+w.fallback_probes-a.route.probes;
        w.route=std::move(a.route);w.endpoints_selected=true;
        w.alternatives.clear();return State::Connected;
    }
    if(state==State::Frontier||(a.adjacent&&a.route.simple_done)){
        a.done=true;a.route.parents.clear();a.route.radii.clear();a.route.queue.clear();
    }
    return snapshot(state==State::Unknown?State::Unknown:State::Pending);
}

// Joint work remains private until the existing coverage and mass guards
// authorize a replacement. Reuse matching closed graph/pages; otherwise
// preserve the certified source bands and remeasure their common lattice.
inline bool g21_prepare_joint_geometry(r14::G20RuntimeCertificate& progress,
        const Basin& self,const Basin& other,double common,std::uint64_t rev){
    if(self.revision!=rev||other.revision!=rev||!self.geometry.certified()||
       !other.geometry.certified()||self.geometry.virtual_partition||other.geometry.virtual_partition||
       std::abs(self.spacing_m-r14::g20_horizontal_spacing)>1e-8||
       std::abs(other.spacing_m-self.spacing_m)>1e-8)return false;
    const auto& deep=other.bottom_m<self.bottom_m?other:self;
    auto sources=std::make_shared<r14::G21JointSeeds>();
    int radius=12;
    for(const auto* p:{&self,&other}){
        sources->beds.push_back({p->anchor.x,p->bottom_m,p->anchor.z});
        if(p->geometry.physical_sill&&std::isfinite(p->geometry.spill_head_m)){
            const int cm=static_cast<int>(std::ceil((p->geometry.spill_head_m-deep.bottom_m)*100.0));
            if(cm>0)sources->sill_reference_cm.push_back(cm);
        }
        const double top=std::min(p->geometry.top_m,p->geometry.physical_sill?p->geometry.spill_head_m:p->geometry.top_m);
        double low=p->geometry.bottom_m;
        for(const auto& slice:p->geometry.slices){
            if(low>=top)break;
            const double high=std::min(top,slice.head);
            if(high>low){
                sources->bands.push_back({low,high,slice.head-r14::g20_cut_margin,slice.centers_xz});
                for(const auto& [x,z]:slice.centers_xz)
                    radius=std::max(radius,2+static_cast<int>(std::ceil(std::max(
                        std::abs(x-deep.anchor.x),std::abs(z-deep.anchor.z))/self.spacing_m)));
            }
            low=slice.head;
        }
    }
    if(radius>64||sources->bands.empty())return false;
    std::sort(sources->beds.begin(),sources->beds.end(),[](Vec3 a,Vec3 z){return a.y<z.y;});
    auto& geom=progress.geometry;
    const bool reuse=geom.initialized&&geom.revision==rev&&!geom.closed.tiled&&
        std::abs(geom.closed.bottom-deep.bottom_m)<1e-8&&
        std::hypot(geom.closed.anchor.x-deep.anchor.x,geom.closed.anchor.z-deep.anchor.z)<1e-8&&
        geom.retained.top_m<=common&&geom.closed.node_count()>0;
    if(reuse)geom.discard_owner_bracket();
    else geom.initialize(deep.anchor,deep.bottom_m,rev,self.spacing_m);
    geom.allow_local_partition=false;
    geom.closed.joint_seeds=std::move(sources);
    geom.closed.joint_horizontal_work=true;
    geom.closed.joint_import_done=false;geom.closed.joint_level=0;
    geom.closed.joint_band=0;geom.closed.joint_cell=0;geom.closed.joint_bed=0;
    geom.closed.radius=std::max(radius,geom.closed.radius);
    geom.closed.fine_horizontal_edges=true;geom.closed.allow_partition_work=true;
    const int target=static_cast<int>(std::floor((common-deep.bottom_m)*100.0));
    geom.search.target_cm=std::max(geom.search.retained_cm()+1,target);
    progress.selected=true;progress.revision=rev;progress.finite_ceiling=false;
    progress.joint=r14::G21JointDiagnostic{};progress.joint.target=other.id;
    progress.joint_coverage.clear();progress.joint_internal_mouths.clear();
    progress.spill=r14::G20SpillWork{};
    progress.seed=deep.anchor;progress.seed_reason="joint_certified_domains";
    progress.bed.bottom_m=deep.bottom_m;progress.bed.known=true;
    progress.bed.reason="joint_certified_beds";
    return true;
}

template<class Sampler>
bool g21_wet_domain_covered(const Basin& old,double old_head,
        const sandbox::fluids::DomainCertificate& cert,Vec3 anchor,double spacing,
        std::uint64_t rev,Sampler&& sdf,r14::RevisionCache& cache){
    if(!old.geometry.certified()||!cert.certified()||old_head>cert.top_m+1e-7||
       cert.bottom_m>old.geometry.bottom_m+.002||
       std::abs(old.spacing_m-spacing)>1e-8)return false;
    using Key=std::pair<int,int>;
    std::vector<std::map<Key,std::pair<double,double>>> lattice;
    lattice.reserve(cert.slices.size());
    auto key=[&](double x,double z){return Key{static_cast<int>(std::llround((x-anchor.x)/spacing)),
                                              static_cast<int>(std::llround((z-anchor.z)/spacing))};};
    for(const auto& layer:cert.slices){
        std::map<Key,std::pair<double,double>> cells;
        for(const auto& p:layer.centers_xz)cells.emplace(key(p.first,p.second),p);
        lattice.push_back(std::move(cells));
    }
    double lo=old.geometry.bottom_m;
    std::size_t witnesses=0;
    for(const auto& layer:old.geometry.slices){
        const double hi=std::min(layer.head,old_head);
        if(hi<=lo+1e-7)break;
        double nlo=cert.bottom_m;
        for(std::size_t i=0;i<cert.slices.size();++i){
            const double nhi=cert.slices[i].head;
            const double lower=std::max(lo,nlo),upper=std::min(hi,nhi);
            nlo=nhi;
            if(upper<=lower+1e-7)continue;
            const double y=upper-std::min(.002,(upper-lower)*.25);
            for(const auto& p:layer.centers_xz){
                const auto found=lattice[i].find(key(p.first,p.second));
                if(found==lattice[i].end())return false;
                const auto& q=found->second;
                if(std::abs(p.first-q.first)>spacing*.5+1e-7||
                   std::abs(p.second-q.second)>spacing*.5+1e-7)return false;
                if(!g21_known_wet_line({p.first,y,p.second},{q.first,y,q.second},rev,sdf,cache))return false;
                ++witnesses;
            }
            if(nhi>=hi-1e-7)break;
        }
        lo=layer.head;
        if(lo>=old_head-1e-7)break;
    }
    return witnesses>0;
}

// Same coverage obligation as the original replacement guard, but retain
// its cursor across frame budgets. All source bands are independently
// covered on the new lattice; overlap cannot add a second copy of volume.
template<class Sampler>
bool g21_joint_cover(const Basin& old,double old_head,
        const sandbox::fluids::DomainCertificate& cert,Vec3 anchor,double spacing,
        std::uint64_t rev,Sampler&& sdf,r14::RevisionCache& cache,r14::G21JointCoverageCursor& w){
    if(!old.geometry.certified()||!cert.certified()||old.revision!=rev||
       old_head>cert.top_m+1e-7||cert.bottom_m>old.geometry.bottom_m+.002||
       std::abs(old.spacing_m-spacing)>1e-8){w.state="RANGE";return false;}
    auto key=[&](double x,double z){return r14::G21JointCoverageCursor::Key{
        static_cast<int>(std::llround((x-anchor.x)/spacing)),
        static_cast<int>(std::llround((z-anchor.z)/spacing))};};
    auto axis_cells=[&](double value,double origin){
        const double coordinate=(value-origin)/spacing;
        const double nearest=std::round(coordinate);
        std::vector<int> cells;
        if(std::abs(coordinate-nearest)<=1e-6){
            cells.push_back(static_cast<int>(nearest));
        }else{
            cells.push_back(static_cast<int>(std::floor(coordinate)));
            cells.push_back(static_cast<int>(std::ceil(coordinate)));
        }
        return cells;
    };
    // Only slices that can overlap the old water level participate. New
    // measured slices above old_head cannot invalidate coverage already
    // established below it.
    std::size_t coverage_layers=0;
    for(const auto& layer:cert.slices){
        ++coverage_layers;
        if(layer.head>=old_head-1e-7)break;
    }
    if(coverage_layers==0||coverage_layers>cert.slices.size()||
       cert.slices[coverage_layers-1].head<old_head-1e-7){
        w.state="MISSING_BAND";return false;
    }
    std::vector<std::vector<std::pair<double,double>>> current_centers;
    std::vector<double> current_heads;
    current_centers.reserve(coverage_layers);current_heads.reserve(coverage_layers);
    for(std::size_t i=0;i<coverage_layers;++i){
        auto centers=cert.slices[i].centers_xz;
        if(!std::is_sorted(centers.begin(),centers.end()))std::sort(centers.begin(),centers.end());
        centers.erase(std::unique(centers.begin(),centers.end()),centers.end());
        current_centers.push_back(std::move(centers));
        current_heads.push_back(cert.slices[i].head);
    }
    bool reset=!w.prepared||w.revision!=rev||w.generation!=old.surface_generation||
        std::abs(w.head-old_head)>1e-7||std::abs(w.candidate_bottom-cert.bottom_m)>1e-7||
        std::abs(w.anchor_x-anchor.x)>1e-8||std::abs(w.anchor_z-anchor.z)>1e-8||
        w.lattice.size()>coverage_layers||w.candidate_centers.size()!=w.lattice.size()||
        w.candidate_layer_heads.size()!=w.lattice.size();
    if(!reset){
        // Candidate growth is monotone for a retained G20 certificate. Keep
        // completed coverage only when every old layer/cell remains exactly
        // present; removal, reordering, a changed head or a new anchor resets
        // the proof cursor.
        for(std::size_t i=0;i<w.lattice.size()&&!reset;++i){
            if(std::abs(w.candidate_layer_heads[i]-current_heads[i])>1e-7||
               !std::includes(current_centers[i].begin(),current_centers[i].end(),
                              w.candidate_centers[i].begin(),w.candidate_centers[i].end())){
                reset=true;break;
            }
            for(const auto& p:current_centers[i]){
                const auto found=w.lattice[i].find(key(p.first,p.second));
                if(found!=w.lattice[i].end()&&
                   (std::abs(found->second.first-p.first)>1e-8||
                    std::abs(found->second.second-p.second)>1e-8)){
                    reset=true;break;
                }
            }
        }
    }
    if(reset){
        w=r14::G21JointCoverageCursor{};w.prepared=true;w.revision=rev;
        w.generation=old.surface_generation;w.head=old_head;
        w.candidate_bottom=cert.bottom_m;w.anchor_x=anchor.x;w.anchor_z=anchor.z;
        w.lattice.resize(coverage_layers);
        w.candidate_centers=current_centers;w.candidate_layer_heads=current_heads;
        for(std::size_t i=0;i<coverage_layers;++i)
            for(const auto& p:current_centers[i])
                w.lattice[i].emplace(key(p.first,p.second),p);
    }else{
        // Add only new cells/layers to the revisioned candidate lattice.
        // This lets the cursor continue as the certificate grows without
        // reopening previously measured source subareas.
        if(w.lattice.size()<coverage_layers)w.lattice.resize(coverage_layers);
        for(std::size_t i=0;i<coverage_layers;++i)
            for(const auto& p:current_centers[i])
                w.lattice[i].emplace(key(p.first,p.second),p);
        w.candidate_centers=std::move(current_centers);
        w.candidate_layer_heads=std::move(current_heads);
    }
    w.top=cert.top_m;w.candidate_slices=cert.slices.size();
    w.candidate_cells=cert.connected_cells;w.candidate_capacity_points=cert.capacity.size();
    if((w.state=="SOLID_CONNECTOR"||w.state=="MISSING_CELL")&&w.missing_cell_valid&&
       w.missing_old_layer<old.geometry.slices.size()&&
       w.missing_new_layer<coverage_layers&&w.missing_new_layer<cert.slices.size()){
        const auto& old_layer=old.geometry.slices[w.missing_old_layer];
        if(w.missing_old_cell<old_layer.centers_xz.size()){
            const double old_lo=w.missing_old_layer?
                old.geometry.slices[w.missing_old_layer-1].head:old.geometry.bottom_m;
            const double old_hi=std::min(old_layer.head,old_head);
            const double new_lo=w.missing_new_layer?
                cert.slices[w.missing_new_layer-1].head:cert.bottom_m;
            const double new_hi=cert.slices[w.missing_new_layer].head;
            const double lower=std::max(old_lo,new_lo),upper=std::min(old_hi,new_hi);
            if(upper>lower+1e-7){
                const double y=upper-std::min(.002,(upper-lower)*.25);
                const auto xs=axis_cells(w.missing_support_x,anchor.x);
                const auto zs=axis_cells(w.missing_support_z,anchor.z);
                std::vector<r14::G21JointCoverageCursor::Key> candidates,present;
                for(const int x:xs)for(const int z:zs){
                    const r14::G21JointCoverageCursor::Key candidate{x,z};
                    candidates.push_back(candidate);
                    if(w.lattice[w.missing_new_layer].contains(candidate))present.push_back(candidate);
                }
                std::sort(candidates.begin(),candidates.end());
                candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());
                std::sort(present.begin(),present.end());
                present.erase(std::unique(present.begin(),present.end()),present.end());
                if(std::abs(lower-w.missing_overlap_low)<=1e-7&&
                   std::abs(upper-w.missing_overlap_high)<=1e-7&&
                   std::abs(y-w.missing_probe_y)<=1e-7&&
                   std::abs(cert.slices[w.missing_new_layer].head-w.missing_candidate_head)<=1e-7&&
                   candidates==w.missing_candidate_keys&&present==w.missing_present_keys)
                    return false;
            }
        }
        w.state="PENDING";w.missing_cell_valid=false;
        w.missing_candidate_keys.clear();w.missing_present_keys.clear();
    }
    if(w.state=="COVERED")return true;
    std::size_t work=0;
    while(w.old_layer<old.geometry.slices.size()&&work<280){
        const auto& layer=old.geometry.slices[w.old_layer];
        const double lo=w.old_layer?old.geometry.slices[w.old_layer-1].head:old.geometry.bottom_m;
        const double hi=std::min(layer.head,old_head);
        if(hi<=lo+1e-7)break;
        if(w.new_layer>=cert.slices.size()||w.new_layer>=w.lattice.size()){
            w.state="MISSING_BAND";return false;
        }
        const double nlo=w.new_layer?cert.slices[w.new_layer-1].head:cert.bottom_m;
        const double nhi=cert.slices[w.new_layer].head;
        const double lower=std::max(lo,nlo),upper=std::min(hi,nhi);
        if(upper>lower+1e-7&&w.cell<layer.centers_xz.size()){
            const auto& p=layer.centers_xz[w.cell];
            // The old capacity curve is measured over four quadrant supports
            // per cell. Cover only positive-volume supports: a candidate cell
            // center may sit in rock even when that whole overlap never
            // contributed capacity. Positive source supports still require a
            // nearby certified candidate cell and a revisioned SDF connector.
            if(w.subarea>=4){
                ++w.cell;++w.covered;w.subarea=0;continue;
            }
            const double y=upper-std::min(.002,(upper-lower)*.25);
            const double sign_x=(w.subarea&1u)?0.25:-0.25;
            const double sign_z=(w.subarea&2u)?0.25:-0.25;
            const Vec3 support{p.first+sign_x*spacing,y,p.second+sign_z*spacing};
            const auto center=cache.at({p.first,y,p.second},rev,sdf);
            if(!center){w.state=cache.pending_unknown()?"UNKNOWN":"PENDING";return false;}
            if(!std::isfinite(*center)){w.state="UNKNOWN";return false;}
            double clearance=*center;
            // Match G20's nine-point clearance sampling, but test the
            // connector at this measured quadrant's center. The samples
            // estimate its positive contribution; they are not nine separate
            // hydraulic routes at every interpolated capacity band.
            for(const double dx:{-0.25,0.0,0.25})for(const double dz:{-0.25,0.0,0.25}){
                const Vec3 sample{support.x+dx*spacing,y,support.z+dz*spacing};
                const auto value=cache.at(sample,rev,sdf);
                if(!value){w.state=cache.pending_unknown()?"UNKNOWN":"PENDING";return false;}
                if(!std::isfinite(*value)){w.state="UNKNOWN";return false;}
                clearance=std::min(clearance,*value);
            }
            // G20VolumeCursor contributes no volume for this support when
            // its conservative sampled clearance is solid or at the margin.
            if(clearance<=r14::g20_cut_margin){++w.subarea;++work;continue;}
            const auto xs=axis_cells(support.x,anchor.x);
            const auto zs=axis_cells(support.z,anchor.z);
            bool mapped=false,saw_candidate=false,saw_blocked=false;
            int missing_x=static_cast<int>(std::llround((support.x-anchor.x)/spacing));
            int missing_z=static_cast<int>(std::llround((support.z-anchor.z)/spacing));
            for(const int x:xs)for(const int z:zs){
                const r14::G21JointCoverageCursor::Key candidate_key{x,z};
                const auto found=w.lattice[w.new_layer].find(candidate_key);
                if(found==w.lattice[w.new_layer].end()){
                    missing_x=x;missing_z=z;continue;
                }
                const auto& q=found->second;
                // An anchor offset can put a positive source support just
                // outside the square around its nearest candidate cell while
                // the next cell center remains a local neighbor. Treat that
                // as connected coverage only when the entire revisioned SDF
                // segment is free. This maps no volume and changes no C(h):
                // publication still uses only the candidate's measured
                // capacity. Keep the search bounded to the four floor/ceil
                // lattice neighbors and reject any farther cell.
                const double local_limit=spacing*std::sqrt(0.5);
                if(std::hypot(support.x-q.first,support.z-q.second)>local_limit+1e-7)continue;
                saw_candidate=true;
                const auto connected=r14::g20_owner_segment(support,{q.first,y,q.second},rev,sdf,cache);
                if(!connected){w.state=cache.pending_unknown()?"UNKNOWN":"PENDING";return false;}
                const bool candidate_covers=*connected;
                if(!candidate_covers)saw_blocked=true;
                if(candidate_covers){mapped=true;break;}
            }
            ++work;
            if(!mapped){
                w.missing_old_x=p.first;w.missing_old_y=y;w.missing_old_z=p.second;
                w.missing_support_x=support.x;w.missing_support_y=support.y;
                w.missing_support_z=support.z;w.missing_probe_y=y;
                w.missing_overlap_low=lower;w.missing_overlap_high=upper;
                w.missing_candidate_head=cert.slices[w.new_layer].head;
                w.missing_key_x=missing_x;w.missing_key_z=missing_z;
                w.missing_old_layer=w.old_layer;w.missing_old_cell=w.cell;
                w.missing_new_layer=w.new_layer;w.missing_subarea=w.subarea;
                w.missing_layer_cells=w.lattice[w.new_layer].size();
                w.missing_candidate_keys.clear();w.missing_present_keys.clear();
                for(const int x:xs)for(const int z:zs){
                    const r14::G21JointCoverageCursor::Key candidate_key{x,z};
                    w.missing_candidate_keys.push_back(candidate_key);
                    if(w.lattice[w.new_layer].contains(candidate_key))
                        w.missing_present_keys.push_back(candidate_key);
                }
                std::sort(w.missing_candidate_keys.begin(),w.missing_candidate_keys.end());
                w.missing_candidate_keys.erase(std::unique(w.missing_candidate_keys.begin(),
                    w.missing_candidate_keys.end()),w.missing_candidate_keys.end());
                std::sort(w.missing_present_keys.begin(),w.missing_present_keys.end());
                w.missing_present_keys.erase(std::unique(w.missing_present_keys.begin(),
                    w.missing_present_keys.end()),w.missing_present_keys.end());
                w.missing_cell_valid=true;
                w.state=saw_candidate&&saw_blocked?"SOLID_CONNECTOR":"MISSING_CELL";
                return false;
            }
            w.missing_cell_valid=false;
            w.missing_candidate_keys.clear();w.missing_present_keys.clear();
            ++w.subarea;
            continue;
        }
        w.cell=0;w.subarea=0;
        if(nhi>=hi-1e-7){
            ++w.old_layer;w.new_layer=0;
        }else ++w.new_layer;
    }
    if(w.old_layer==old.geometry.slices.size()||
       (w.old_layer>0&&old.geometry.slices[w.old_layer-1].head>=old_head-1e-7)){
        w.state=w.covered?"COVERED":"MISSING_CELL";return w.covered>0;
    }
    w.state="PENDING";return false;
}

// A historical outlet is internal only when its witnessed exterior end
// is now over an actual wet certified column of the joined body, with a
// positive SDF connector. Neither proximity nor prior provenance suffices.
template<class Sampler>
std::optional<bool> g21_joint_internal_mouth(const Basin& candidate,
        const std::vector<std::array<double,3>>& path,double flow_y,double head,
        std::uint64_t rev,Sampler&& sdf,r14::RevisionCache& cache){
    if(path.size()<2||!std::isfinite(flow_y))return false;
    const auto& last=path.back();
    const Vec3 at{last[0],flow_y,last[2]};
    const auto point=g21_owner_wet_point(candidate,{at.x,head,at.z},head,rev,sdf,cache);
    if(cache.pending_unknown()||cache.pending_budget())return std::nullopt;
    if(!point||std::abs(point->x-at.x)>candidate.spacing_m*.5+1e-7||
       std::abs(point->z-at.z)>candidate.spacing_m*.5+1e-7)return false;
    return r14::g20_owner_segment(at,*point,rev,sdf,cache);
}

struct G20JoinedGeometry {
    sandbox::fluids::DomainCertificate domain;
    std::vector<r14::SillProof> mouths;
};
// Build a common C(h) from disjoint measured patches. Use only the
// common certified vertical range, not extrapolated capacity. Adjacent
// canonical cells share an edge, never a litre of volume.
inline std::optional<G20JoinedGeometry> g20_join_disjoint_patches(
        const std::vector<Basin>& patches){
    if(patches.size()<2)return std::nullopt;
    double floor=std::numeric_limits<double>::infinity();
    double top=std::numeric_limits<double>::infinity();
    std::vector<Capacity> curves;
    std::set<double> levels;
    for(std::size_t i=0;i<patches.size();++i){
        const auto& p=patches[i];
        if(!p.geometry.virtual_partition||!p.geometry.certified()||
           p.spacing_m!=r14::g20_horizontal_spacing)return std::nullopt;
        for(std::size_t j=0;j<i;++j)
            if(g20_domains_overlap(p.geometry,p.spacing_m,patches[j].geometry,patches[j].spacing_m))
                return std::nullopt;
        floor=std::min(floor,p.geometry.bottom_m);
        top=std::min(top,p.geometry.top_m);
        std::vector<CapacityPoint> points;
        for(const auto& knot:p.geometry.capacity){
            points.push_back({knot.head_m,knot.litres});levels.insert(knot.head_m);
        }
        curves.emplace_back(std::move(points));
    }
    if(!(top>floor))return std::nullopt;
    G20JoinedGeometry result;
    auto& cert=result.domain;
    cert.bottom_m=floor;cert.top_m=top;cert.spill_head_m=top;
    cert.virtual_partition=true;cert.state="g20_joined_partitions";
    cert.capacity.push_back({floor,0});levels.insert(top);
    for(double h:levels){
        if(h<=floor||h>top+1e-9)continue;
        Litres litres=0;
        for(const auto& curve:curves)litres=add_exact(litres,curve.volume_at(h));
        if(litres<=cert.capacity.back().litres)continue;
        if(cert.capacity.size()>=256)return std::nullopt;
        sandbox::fluids::DomainFootprint slice;slice.head=h;slice.connected_volume=litres;
        for(const auto& p:patches){
            if(h<=p.geometry.bottom_m||h>p.geometry.top_m+1e-9)continue;
            const auto it=std::lower_bound(p.geometry.slices.begin(),p.geometry.slices.end(),h,
                [](const auto& layer,double y){return layer.head<y;});
            if(it==p.geometry.slices.end())continue;
            slice.centers_xz.insert(slice.centers_xz.end(),it->centers_xz.begin(),it->centers_xz.end());
        }
        std::sort(slice.centers_xz.begin(),slice.centers_xz.end());
        slice.centers_xz.erase(std::unique(slice.centers_xz.begin(),slice.centers_xz.end()),slice.centers_xz.end());
        cert.capacity.push_back({h,litres});cert.slices.push_back(std::move(slice));
    }
    if(cert.capacity.size()<2)return std::nullopt;
    cert.top_m=cert.capacity.back().head_m;cert.spill_head_m=cert.top_m;
    std::multimap<r14::G20FaceKey,std::pair<std::size_t,const sandbox::fluids::DomainInterfaceFace*>> faces;
    for(std::size_t i=0;i<patches.size();++i)
        for(const auto& f:patches[i].geometry.virtual_faces)
            faces.emplace(r14::g20_face_key(f.inside,f.outside),std::make_pair(i,&f));
    for(std::size_t i=0;i<patches.size();++i){
        const auto& p=patches[i];
        cert.connected_cells+=p.geometry.connected_cells;
        for(auto f:p.geometry.virtual_faces){
            f.high_m=std::min(f.high_m,cert.top_m);
            if(f.high_m<=f.low_m+0.002)continue;
            // Subtract only the reciprocal proven internal band, retaining
            // external/partly uncovered faces. No internal outlet is minted.
            std::vector<std::pair<double,double>> remains{{f.low_m,f.high_m}};
            const auto reverse=faces.equal_range(r14::g20_face_key(f.outside,f.inside));
            for(auto it=reverse.first;it!=reverse.second;++it){
                if(it->second.first==i)continue;
                const auto& other=*it->second.second;
                std::vector<std::pair<double,double>> next;
                for(const auto& [low,high]:remains){
                    if(other.high_m<=low||other.low_m>=high)next.emplace_back(low,high);
                    else{
                        if(other.low_m>low+0.002)next.emplace_back(low,other.low_m);
                        if(other.high_m<high-0.002)next.emplace_back(other.high_m,high);
                    }
                }
                remains=std::move(next);
            }
            for(const auto& [low,high]:remains){
                auto exterior=f;exterior.low_m=low;exterior.high_m=high;
                cert.virtual_faces.push_back(exterior);
            }
        }
        // Keep an independently certified physical mouth only when its
        // exterior is not now part of another merged patch.
        for(auto proof:p.r14_outlets){
            const auto k=proof.candidate;
            if(!proof.accepted||proof.flow_area_m2<=0||proof.sill_m>cert.top_m+1e-8||
               k>=p.geometry.spill_edges.size()||k>=p.geometry.spill_exits.size()||
               k>=p.geometry.spill_paths.size())continue;
            const auto& e=p.geometry.spill_exits[k];
            bool internal=false;
            for(std::size_t j=0;j<patches.size()&&!internal;++j){
                if(j==i)continue;
                const auto& other=patches[j];
                for(const auto& layer:other.geometry.slices){
                    if(layer.head+0.01<proof.flow_y)continue;
                    for(const auto& q:layer.centers_xz)
                        if(std::abs(q.first-e[3])<=other.spacing_m*0.5 &&
                           std::abs(q.second-e[5])<=other.spacing_m*0.5){internal=true;break;}
                    break;
                }
            }
            if(internal)continue;
            proof.candidate=cert.spill_edges.size();
            cert.spill_edges.push_back(p.geometry.spill_edges[k]);
            cert.spill_exits.push_back(p.geometry.spill_exits[k]);
            cert.spill_paths.push_back(p.geometry.spill_paths[k]);
            result.mouths.push_back(std::move(proof));
        }
    }
    cert.physical_sill=!result.mouths.empty();
    for(const auto& p:result.mouths)cert.spill_head_m=std::min(cert.spill_head_m,p.sill_m);
    cert.open_boundary=cert.physical_sill||!cert.virtual_faces.empty();
    return result;
}

// A cursor over stable region keys, not map.begin() or a parcel ID.
// The next owner is independent of whether a previous one returned UNKNOWN,
// exhausted CPU work or disappeared after an SDF revision.
template<class Key,class Value>
typename std::map<Key,Value>::const_iterator r14_fair_pending_turn(
        const std::map<Key,Value>& pending,std::optional<Key>& last){
    if(pending.empty())return pending.end();
    auto it=last?pending.upper_bound(*last):pending.begin();
    if(it==pending.end())it=pending.begin();
    last=it->first;
    return it;
}
// Partial capacity may grow only by extending the same proven SDF-connected
// footprint at the same resolution. A different lattice or a revised
// lower-layer capacity must not silently replace water already owned.
inline bool r14_same_retained_prefix(
        const sandbox::fluids::DomainCertificate& old_domain,
        const sandbox::fluids::DomainCertificate& extension){
    if(old_domain.capacity.size()<2 ||
       extension.capacity.size()<=old_domain.capacity.size() ||
       extension.slices.size()<old_domain.slices.size())return false;
    for(std::size_t i=0;i<old_domain.capacity.size();++i){
        if(std::abs(old_domain.capacity[i].head_m-
                    extension.capacity[i].head_m)>1e-7 ||
           old_domain.capacity[i].litres!=extension.capacity[i].litres)
            return false;
    }
    for(std::size_t i=0;i<old_domain.slices.size();++i)
        if(old_domain.slices[i].centers_xz!=
           extension.slices[i].centers_xz)return false;
    return true;
}
// Scheduling only. A provisional owner whose already-certified C(h) is
// physically filled has no room for further conservative absorption until
// higher layers are certified. Give its pending geometry the CPU slot that
// would otherwise survey yet another mobile patch. The total number of
// survey turns is unchanged over four ticks, and other patches still get
// one fair turn in four. UNKNOWN cannot authorize additional water.
inline bool r14_capacity_exhausted(Litres owned,Litres certified_max){
    return owned>0 && certified_max>0 && owned>=certified_max;
}
inline bool r14_parcel_region_turn(std::uint64_t tick,bool full_pending){
    return !full_pending || tick%4==0;
}
inline bool r14_owner_region_turn(std::uint64_t tick,bool full_pending){
    return full_pending || tick%4==0;
}
// Per-cycle index: the authoritative moving set is sampled once, lazily,
// AFTER MotionCore has finished motion/birth/split. Intake and relay update
// it in place; it is discarded before the next consolidation/motion phase.
class G21CycleOccupancy {
public:
    SpatialIndex& get(const Core& core){
        if(!index_){
            index_.emplace();
            for(const auto& parcel:core.parcels())index_->insert(parcel);
            ++builds_;
        }
        return *index_;
    }
    void intake(const Core& core,const Parcel& old,std::size_t index,Litres retained){
        if(!index_||retained<=0)return;
        index_->erase(old);
        if(retained<old.litres)index_->insert(core.parcels()[index]);
    }
    std::size_t builds()const{return builds_;}
private:
    std::optional<SpatialIndex> index_;
    std::size_t builds_=0;
};
// Only owners with actual unresolved displaced mass are scheduled.
// Round robin by identity survives removal, reinsertions and failed trials.
class G21RemapQueue {
public:
    void set(const Id& id,bool pending){
        if(pending)pending_.insert(id);else pending_.erase(id);
    }
    std::optional<Id> next(){
        if(pending_.empty())return std::nullopt;
        auto it=last_?pending_.upper_bound(*last_):pending_.begin();
        if(it==pending_.end())it=pending_.begin();
        last_=*it;
        return last_;
    }
    std::size_t size()const{return pending_.size();}
private:
    std::set<Id> pending_;
    std::optional<Id> last_;
};
struct Rpl2Report {
    MotionReport motion;
    std::size_t surveyed=0,formed=0,absorbed=0,opened=0,unknown=0;
    Litres absorbed_litres=0,relayed_litres=0,topology_remap_litres=0;
    std::size_t relayed=0,relay_attempts=0;
    std::uint64_t relay_geometry_cache_hits=0;
    std::uint64_t relay_external_cache_hits=0;
    std::size_t relay_index_builds=0,topology_index_builds=0,remap_visits=0,remap_pending=0;
    std::size_t basin_count=0,parcel_count=0;
    std::size_t coalesced=0,subdivided=0,coalesce_attempts=0;
    std::size_t g2b_volume_rejected=0,g2b_provenance_rejected=0;
    std::size_t g2b_small_pair_merges=0;
    bool g2b_priority_turn=false;
    double total_ms=0,motion_ms=0,absorber_ms=0,consolidate_ms=0;
    double absorber_prepare_ms=0,absorber_parcels_ms=0,interface_ms=0;
    double owner_turn_ms=0,remap_ms=0,intake_contact_ms=0,relay_ms=0;
    double relay_external_ms=0,relay_geometry_lookup_ms=0,relay_geometry_proof_ms=0;
    double relay_external_lookup_ms=0,relay_external_proof_ms=0;
    bool ledger_exact=false;
};
class ReservoirSystem {
    friend struct G21RuntimeFixture; // scheduler tests with synthetic certified inputs
public:
    ReservoirSystem(sandbox::fluids::StaticRecipe recipe,
                    Material water,Material lava,
                    std::size_t parcel_budget=512,int stress_scale=1):
        recipe_(recipe),core_(parcel_budget,48),motion_(core_),
        stress_scale_(stress_scale) {
        require(stress_scale==1||stress_scale==10,
                "RPL3 stress scale must be 1 or 10");
        core_.add_material(std::move(water));
        core_.add_material(std::move(lava));
        // RPL3-only: a real emitter can continue discharging into its
        // own SDF-certified moving jet when independent births overlap.
        // The historic standalone RPL1 strict birth guard stays unchanged.
        motion_.enable_stream_growth();
        primary_id_=recipe_.reservoir_id(recipe_.center_x,recipe_.center_z);
        core_.add_reservoir(pristine_lake(recipe_,recipe_.center_x,
                                           recipe_.center_z,"hydro:water",0));
    }
    Core& core(){return core_;}
    const Core& core()const{return core_;}
    // SCOUT substitute (R1): forwarders; inert unless an opening is marked managed.
    void scout_set_managed(const Id& opening,bool on){core_.set_scout_managed(opening,on);}
    Litres scout_debit(const Id& reservoir,Litres want,double floor_head_m){return core_.scout_debit(reservoir,want,floor_head_m);}
    Litres scout_credit(const Id& reservoir,Litres n){return core_.scout_credit(reservoir,n);}
    std::map<Id,Litres> scout_take_inbox(){return core_.scout_take_inbox();}
    Litres scout_debit_fixed(const Id& reservoir,Litres n){return core_.scout_debit_fixed(reservoir,n);}
    const MotionCore& motion()const{return motion_;}
    struct G2cConsolidateProfile {
        std::uint64_t ticks=0,scheduled=0,attempts=0,accepted=0,splits=0;
        double elapsed_ms=0;
    };
    struct G2bProfile {
        std::uint64_t ticks=0,scheduled=0,priority_turns=0,normal_turns=0;
        std::uint64_t parcel_ticks=0,small_ticks=0,medium_ticks=0,large_ticks=0;
        std::uint64_t small_litre_ticks=0,medium_litre_ticks=0,large_litre_ticks=0;
        std::uint64_t relay_parcel_ticks=0,relay_small_ticks=0,eligible_small_ticks=0;
        std::uint64_t direct_births=0,emitted_litres=0,grown_litres=0;
        std::uint64_t relay_events=0,relay_litres=0,remap_litres=0,absorbed_litres=0;
        std::uint64_t attempts=0,merges=0,splits=0,small_pair_merges=0;
        std::uint64_t volume_rejected=0,provenance_rejected=0;
        double motion_ms=0,consolidate_ms=0,step_ms=0;
        void observe(const Rpl2Report& report,const std::vector<Parcel>& parcels,
                     const MotionCore& motion,const std::set<std::uint64_t>& departed,
                     std::uint64_t rev,bool scheduled_now){
            ++ticks;
            if(scheduled_now){
                ++scheduled;
                if(report.g2b_priority_turn)++priority_turns;else ++normal_turns;
            }
            parcel_ticks+=parcels.size();
            for(const auto& p:parcels){
                const auto v=static_cast<std::uint64_t>(p.litres);
                if(p.litres<=5){
                    ++small_ticks;small_litre_ticks+=v;
                    if(p.relay_hops>0)++relay_small_ticks;
                    const auto st=motion.states().find(p.id);
                    if(p.terrain_revision==rev&&departed.contains(p.id)&&
                       st!=motion.states().end()&&st->second.supported&&
                       (st->second.phase==MotionPhase::Active||
                        st->second.phase==MotionPhase::SettlingCandidate))
                        ++eligible_small_ticks;
                }else if(p.litres<=20){++medium_ticks;medium_litre_ticks+=v;}
                else{++large_ticks;large_litre_ticks+=v;}
                if(p.relay_hops>0)++relay_parcel_ticks;
            }
            direct_births+=report.motion.emission.parcels_spawned;
            emitted_litres+=static_cast<std::uint64_t>(report.motion.emission.emitted_litres);
            grown_litres+=static_cast<std::uint64_t>(report.motion.emission.stream_grown_litres);
            relay_events+=report.relayed;
            relay_litres+=static_cast<std::uint64_t>(report.relayed_litres);
            remap_litres+=static_cast<std::uint64_t>(report.topology_remap_litres);
            absorbed_litres+=static_cast<std::uint64_t>(report.absorbed_litres);
            attempts+=report.coalesce_attempts;merges+=report.coalesced;
            splits+=report.subdivided;small_pair_merges+=report.g2b_small_pair_merges;
            volume_rejected+=report.g2b_volume_rejected;
            provenance_rejected+=report.g2b_provenance_rejected;
            motion_ms+=report.motion_ms;consolidate_ms+=report.consolidate_ms;
        }
    };
    // Observation only, keyed by owner and terrain revision.
    // Wait is consecutive demanded ticks without ordinary service.
    struct G2eOwnerProfile {
        std::uint64_t ready_ticks=0,arrival_ticks=0,loan_possible_ticks=0;
        std::uint64_t demand_ticks=0,ordinary_turns=0,loan_turns=0;
        std::uint64_t wait_ticks=0,max_wait_ticks=0;
        std::uint64_t pressure_events=0,residual_litres=0,publications=0;
    };
    struct G2eProfile {
        std::uint64_t ticks=0;
        std::uint64_t parcel_ticks=0;
        std::uint64_t mobile_litre_ticks=0;
        std::uint64_t emitted_litres=0;
        std::uint64_t absorbed_litres=0;
        std::uint64_t relay_litres=0;
        std::uint64_t contact_limited_events=0;
        std::uint64_t contact_residual_litres=0;
        std::uint64_t target_limited_events=0;
        std::uint64_t target_residual_litres=0;
        std::uint64_t ready_owner_ticks=0;
        std::uint64_t fair_matched_owner_revisions=0,loan_possible_ticks=0;
        std::uint64_t loan_turns=0,ordinary_demand_turns=0,loan_credit_violations=0;
        std::uint64_t idle_owner_ticks=0;
        std::uint64_t idle_arrival_owner_ticks=0;
        std::uint64_t matched_owner_revisions=0;
        std::uint64_t predictive_turns=0;
        std::uint64_t private_bands=0;
        std::uint64_t early_eligible=0;
        std::uint64_t early_deferred=0;
        std::uint64_t early_publications=0;
        std::uint64_t added_capacity_litres=0;
        std::uint64_t prior_headroom_litres=0;
        std::uint64_t owner_sdf_calls=0;
        std::uint64_t native_sdf_calls=0;
        double motion_ms=0;
        double step_ms=0;
        double owner_turn_ms=0;
        double intake_ms=0;
    };
    void configure_g2e(bool enabled,bool early_publication=false,bool profile=false,
                       bool fair_loan=false){
        g2e_enabled_=enabled;
        g2e_early_publication_=enabled&&early_publication;
        g2e_profile_enabled_=profile;
        g2e_fair_loan_=enabled&&fair_loan;
        if(!g2e_fair_loan_&&!profile)g2e_turn_credit_.reset();
        if(!enabled&&!profile){g2e_windows_.clear();g2e_last_owner_.reset();}
    }
    const G2eProfile& g2e_profile()const{return g2e_profile_;}
    const std::map<std::pair<Id,std::uint64_t>,G2eOwnerProfile>& g2e_owner_profiles()const{
        return g2e_owner_profiles_;
    }
    void g2e_record_native_sdf(std::uint64_t calls){
        if(g2e_profile_enabled_)g2e_profile_.native_sdf_calls+=calls;
    }
    struct G2fIntakeProfile {
        std::array<std::uint64_t,6> reasons{};
        std::uint64_t candidates=0,dirty_or_material=0,internal_excluded=0;
        std::uint64_t legacy_rejected=0,legacy_accepted=0,limit_evaluations=0;
        std::uint64_t limit_avoidable=0,probes=0,repeat_opportunities=0,reused_probes=0;
        std::uint64_t contact_limited=0,residual_litres=0,zero_headroom=0;
        std::uint64_t accepted_events=0,accepted_litres=0;
        double contact_ms=0,absorb_ms=0;
    };
    struct G2fProfile {
        G2fIntakeProfile intake;
        std::uint64_t ticks=0,suspended=0,parcel_ticks=0,mobile_litre_ticks=0;
        std::uint64_t emitted_litres=0,absorbed_litres=0,relay_litres=0;
        double step_ms=0,absorber_ms=0,contact_ms=0;
        std::map<Id,G2fIntakeProfile> owners;
    };
    void configure_g2f(bool enabled,bool profile){
        g2f_enabled_=enabled;g2f_profile_enabled_=profile;
    }
    const G2fProfile& g2f_profile()const{return g2f_profile_;}
    void configure_g2b(bool enabled,bool profile=false){
        g2b_enabled_=enabled;g2b_profile_enabled_=profile;
    }
    const G2bProfile& g2b_profile()const{return g2b_profile_;}
    void configure_g2c(bool optimize,bool profile){
        motion_.enable_g2c_lazy_merge_bridge(optimize);
        motion_.enable_g2c_merge_profile(profile);
        g2c_profile_enabled_=profile;
    }
    const G2cConsolidateProfile& g2c_consolidate_profile()const{
        return g2c_consolidate_profile_;
    }
    void configure_retention(RetentionConfig config){motion_.configure_retention(config);}
    const std::map<Id,Basin>& basins()const{return basins_;}
    const std::deque<G21RelayBirth>& relay_births()const{return relay_births_;}
    const std::map<Id,std::vector<std::array<double,3>>>& spill_paths()const{return spill_outlet_paths_;}
    const Id& primary_id()const{return primary_id_;}
    const std::map<std::pair<Id,Id>,r14::G20InterfaceReceipt>& g20_interfaces()const{return g20_interfaces_;}
    Litres g20_direct_litres()const{return g20_direct_litres_;}
    Litres g21_physical_direct_litres()const{return g21_physical_direct_litres_;}
    const auto& g21_physical_links()const{return g21_physical_links_;}
    Litres g21_interface_relay_litres()const{return g21_interface_relay_litres_;}
    std::uint64_t g20_auto_merges()const{return g20_auto_merges_;}
    const std::optional<r14::G20MergeReceipt>& g20_last_merge()const{return g20_last_merge_;}
    std::uint64_t g20_virtual_splits()const{return g20_virtual_splits_;}
    std::size_t g20_patch_count(const Id& id)const{auto p=g20_merged_patches_.find(id);return p==g20_merged_patches_.end()?1:p->second.size();}
    std::uint64_t revision()const{return revision_;}
    int stress_scale()const{return stress_scale_;}
    double simulated_seconds()const{return simulated_seconds_;}
    const RetentionHistory& last_temporal_candidate()const{return last_temporal_candidate_;}
    std::uint64_t last_temporal_parcel()const{return last_temporal_parcel_;}
    Vec3 last_temporal_velocity()const{return last_temporal_velocity_;}
    const r14::BedProof& last_temporal_bed()const{return last_temporal_bed_;}
    bool basin_dirty(const Id& owner)const{return dirty_basins_.contains(owner);}
    std::size_t pending_basins()const{return dirty_basins_.size();}
    std::size_t g21_pending_remaps()const{return g21_remap_queue_.size();}
    std::uint64_t remapped_basins()const{return remapped_basins_;}
    const std::map<std::string,std::uint64_t>& survey_reasons()const{return survey_reasons_;}
    const std::string& last_survey_reason()const{return last_survey_reason_;}
    Vec3 last_survey_position()const{return last_survey_position_;}
    std::size_t last_survey_probes()const{return last_survey_probes_;}
    const r14::G20Diagnostic& g20_last_cut()const{return g20_last_cut_;}
    const auto& g21_formation_conflicts()const{return g21_formation_conflicts_;}
    std::size_t g20_dormant_owners()const{
        std::size_t n=0;
        for(const auto& [id,p]:g20_owner_progress_){
            (void)p;
            if(basins_.contains(id) && !dirty_basins_.contains(id)){
                const auto& owner=core_.reservoir(id);
                if(owner.litres<owner.capacity.maximum())++n;
            }
        }
        return n;
    }
    std::size_t r14_active_components()const{return r14_incremental_.size()+g20_owner_progress_.size();}
    std::size_t r14_pending_queue_cells()const{
        std::size_t n=0;
        for(const auto& [key,p]:r14_incremental_){
            (void)key;n+=(p.geometry.trial.queued_count());
        }
        for(const auto& [id,p]:g20_owner_progress_){
            (void)id;n+=(p.geometry.trial.queued_count());
        }
        return n;
    }
    std::size_t r14_visited_cells()const{
        std::size_t n=0;
        for(const auto& [key,p]:r14_incremental_){
            (void)key;n+=(p.geometry.closed.node_count()+p.geometry.trial.node_count());
        }
        for(const auto& [id,p]:g20_owner_progress_){
            (void)id;n+=(p.geometry.closed.node_count()+p.geometry.trial.node_count());
        }
        return n;
    }
    std::size_t r14_resumed_steps()const{
        std::size_t n=0;
        for(const auto& [key,p]:r14_incremental_){
            (void)key;n+=(p.geometry.active_cm?p.geometry.trial.steps:p.geometry.closed.steps);
        }
        for(const auto& [id,p]:g20_owner_progress_){
            (void)id;n+=(p.geometry.active_cm?p.geometry.trial.steps:p.geometry.closed.steps);
        }
        return n;
    }
    std::size_t r14_sdf_cache_size()const{
        return r14_shared_cache_.cached_samples();
    }
    std::size_t r14_sdf_cache_evictions()const{
        return r14_shared_cache_.evictions();
    }
    double last_survey_sill_m()const{return last_survey_sill_m_;}
    const std::map<Id,Litres>& received_litres()const{return received_litres_;}
    // R9-F observation only: bounded receipts of actual retained direct
    // adaptive emissions. Not used by scheduling, ownership or flow.
    struct R9FRetentionReceipt {
        Litres retained=0,outside=0,confirmed=0,terminal_crossed=0;
        double first_s=0,last_s=0;
        Vec3 first_position{},last_position{};
        std::uint64_t revision=0;
    };
    const auto& r9f_retention_receipts()const{return r9f_retention_receipts_;}
    bool r9f_receipts_truncated()const{return r9f_receipts_truncated_;}
    // Conservative current-domain check; only requested on detailed snapshots.
    bool r9f_disjoint_now(const Id& source,const Id& destination,std::uint64_t rev)const{
        const auto a=basins_.find(source),z=basins_.find(destination);
        if(a==basins_.end()||z==basins_.end()||a==z||
           a->second.revision!=rev||z->second.revision!=rev||
           dirty_basins_.contains(source)||dirty_basins_.contains(destination)||
           !a->second.geometry.certified()||!z->second.geometry.certified())return false;
        const auto x=g21_prism_box(a->second),y=g21_prism_box(z->second);
        return x&&y&&!g21_prism_overlap(*x,*y);
    }
    bool r9f_confirmed_departure(std::uint64_t id)const{return confirmed_departure_.contains(id);}
    bool r9f_terminal_crossed(const Parcel& p)const{
        return p.emission_witness.version!=0&&p.emission_witness.revision==p.terrain_revision&&
            g21_crossed_pose(p.emission_witness,p.position_m,p.half_axes_m);
    }
    bool r9f_source_outside(const Parcel& p)const{
        const auto o=core_.openings().find(p.source_opening);
        if(o==core_.openings().end())return false;
        const auto b=basins_.find(o->second.geometry.source);
        return b!=basins_.end()&&b->second.revision==p.terrain_revision&&
            !dirty_basins_.contains(b->first)&&!inside_connected(b->second,p.position_m,1.0);
    }
    const std::map<Id,std::map<Id,Litres>>& received_from_outlet()const{return received_from_outlet_;}
    const std::map<Id,Litres>& r14_internal_mouth_litres()const{
        return r14_uncrossed_litres_;
    }
    bool r14_mouth_invalid(const Id& id)const{
        return r14_uncrossed_invalid_.contains(id);
    }
    // An exterior SDF certificate proves a continuous path to the last
    // physically sampled OUTSIDE crossing, not just the first rock saddle.
    // A parcel merely 0.5m beyond an upstream basin lip can still be inside
    // the same owned water component. Only record a genuine external
    // departure after its centre crosses this witnessed exterior section,
    // along its sampled outgoing direction and near that actual corridor.
    // This is a receipt classifier, not a force, teleport or outlet.
    static bool crossed_exterior_witness(
        const std::vector<std::array<double,3>>& path,
        Vec3 center,Vec3 half_axes){
        const auto direction=g21_exterior_direction(path);
        if(!direction||!center.finite()||!half_axes.finite())return false;
        const auto& last=path.back();
        const Vec3 delta{center.x-last[0],center.y-last[1],center.z-last[2]};
        const double minimum=std::max(0.12,0.15*std::min(half_axes.x,half_axes.z));
        const double maximum=std::max(0.75,2.0*std::max(half_axes.x,half_axes.z));
        // Both the local direction and real terminal tangent must agree
        // with the pose. The last certified sample remains the reference.
        for(const Vec3 outward:{direction->outward,direction->tangent}){
            const double forward=dot(delta,outward);
            if(!std::isfinite(forward)||forward<minimum)return false;
            const double lateral=(delta-outward*forward).norm();
            if(!std::isfinite(lateral)||lateral>maximum)return false;
        }
        return true;
    }
    // Diagnostic classification of the installed physical mouth. An
    // unnamed drop is NOT proof of discharge outside a hydraulic pair.
    std::optional<r14::G20Diagnostic> g21_independent_investigation(const Id& id)const{
        return g21_investigation_impl(id);
    }
    const char* g21_mouth_class(const Id& id)const{
        const auto& out=core_.opening(id);const auto& o=out.geometry;
        if(o.kind!=OpeningKind::Overflow||!basins_.contains(o.source))return "PRIMARY_ORIFICE";
        if(r14_uncrossed_invalid_.contains(id))return "INTERNAL_RETURN_INVALID";
        if(g21_downstream_pending_.contains(id)||out.state==OutletState::Unknown)
            return "DESTINATION_PROOF_PENDING";
        if(!o.downstream_owner.empty()){
            const auto target=basins_.find(o.downstream_owner);
            if(target==basins_.end()||dirty_basins_.contains(target->first)||
               target->second.revision!=o.terrain_revision)return "DESTINATION_PROOF_PENDING";
            return out.state==OutletState::Sealed?"RESERVOIR_LINK_SEALED":"RESERVOIR_LINK";
        }
        return out.state==OutletState::Sealed?"SEALED_DROP_PENDING":"DROP_WITHOUT_NAMED_RECEIVER";
    }
    void set_revision(std::uint64_t revision){
        revision_=revision;relay_geometry_cache_.reset_if_revision(revision);
    }
    bool edit_would_overlap_water(Vec3 p,double radius)const{
        for(const auto& parcel:core_.parcels())
            if((parcel.position_m-p).norm()<radius+
               equivalent_radius(parcel.litres)+0.12)return true;
        // A source reservoir occupies a real region even when no parcels exist.
        const double horizontal=std::hypot(p.x-recipe_.center_x,
                                           p.z-recipe_.center_z);
        return horizontal<recipe_.radius-0.25 &&
               p.y<core_.reservoir(primary_id_).head()+radius &&
               p.y>recipe_.head-recipe_.depth-radius;
    }
    // Caller is the normal accepted Voxel Tool edit path. Merely touching an
    // edit does not authorize an opening; certify all intervening SDF samples.
    template<class Sampler>
    std::size_t on_edit(Vec3 center,double radius,bool add,
                        std::uint64_t revision,Sampler&& sample){
        revision_=revision;
        relay_geometry_cache_.reset_if_revision(revision);
        relay_geometry_cache_.reset_step_metrics();
        motion_.invalidate_retention(revision);
        last_edit_tick_=tick_;
        last_survey_tick_.clear();
        r14_shared_cache_.reset_if_revision(revision);
        r14_witness_origins_.clear();r14_pending_keys_.clear();
        g21_formation_conflicts_.clear();
        g21_formation_retries_.clear();
        auto old_owner_regions=std::move(r14_pending_owner_);
        r14_pending_owner_.clear();
        r14_incremental_.clear();r14_incremental_last_tick_.clear();
        r14_basin_caches_.clear();r14_basin_incremental_.clear();
        g20_remap_ready_.clear();
        g20_merged_exhausted_.clear();
        g20_active_interfaces_.clear();
        // A remote edit may retain candidate foci, never a wet section
        // receipt. Reprove the latter under the new revision below.
        g21_last_physical_link_.reset();
        for(auto& [key,link]:g20_interfaces_){(void)key;link.geometry_dirty=true;link.state="INVALIDATED_EDIT";link.residual_litres=0;}
        // Only real edits intersecting a certified basin invalidate its
        // geometric capacity. Ownership/litres are retained throughout.
        for(auto& [id,basin]:basins_){
            // Include the complete surveyed XZ window and any in-flight
            // outward profile, not just the historical 18m anchor ball.
            double reach=18.0;
            auto include_geometry=[&](const r14::G20Geometry& geom){
                auto include=[&](const r14::G20Flood& f){
                    if(f.levels.empty()&&!f.joint_horizon())return;
                    reach=std::max(reach,std::hypot(f.anchor.x-basin.anchor.x,f.anchor.z-basin.anchor.z)+f.horizontal_reach_m());
                };
                include(geom.closed);include(geom.trial);include(geom.open_trial);
                if(geom.parked_frontier)include(*geom.parked_frontier);
            };
            if(auto p=g20_owner_progress_.find(id);p!=g20_owner_progress_.end())
                include_geometry(p->second.geometry);
            if(auto p=g21_spill_resume_.find(id);p!=g21_spill_resume_.end())
                include_geometry(p->second.progress.geometry);
            // A path may reach beyond the footprint's bounding rectangle.
            for(const auto& mouth:basin.outlets){
                const auto path=spill_outlet_paths_.find(mouth);
                if(path!=spill_outlet_paths_.end())for(const auto& q:path->second)
                    reach=std::max(reach,std::hypot(q[0]-basin.anchor.x,q[2]-basin.anchor.z)+2.0);
            }
            reach=std::max(reach,static_cast<double>(basin.r14_rectangle_radius)*
                basin.spacing_m*1.42+3.0);
            if(basin.connected_bounds_valid){
                const auto& bounds=basin.connected_bounds;
                reach=std::max(reach,std::hypot(
                    std::max(std::abs(bounds[0]),std::abs(bounds[1]))*basin.spacing_m,
                    std::max(std::abs(bounds[2]),std::abs(bounds[3]))*basin.spacing_m)+3.0);
            }
            bool affected=dirty_basins_.contains(id)||
                std::hypot(center.x-basin.anchor.x,center.z-basin.anchor.z)<=reach+radius;
            if(auto parts=g20_merged_patches_.find(id);parts!=g20_merged_patches_.end())
                for(const auto& patch:parts->second)
                    if(std::hypot(center.x-patch.anchor.x,center.z-patch.anchor.z)<=18.0+radius)affected=true;
            if(affected){
                dirty_basins_.insert(id);
                g21_remap_queue_.set(id,false); // recertification wakes it
                g20_owner_progress_.erase(id);
                g21_spill_resume_.erase(id);
                g20_merged_progress_.erase(id);
                failed_remap_revision_.erase(id);
                unknown_remap_retry_.erase(id);
                for(const auto& outlet:basin.outlets){
                    core_.close_opening(outlet);
                    r14_uncrossed_invalid_.erase(outlet);
                    r14_uncrossed_litres_.erase(outlet);
                    g21_pose_internal_litres_.erase(outlet);
                    g21_adaptive_retry_.erase(outlet);
                    g21_wet_birth_retry_tick_.erase(outlet);
                }
            }else{
                // The full local geometry and its physical routes are
                // disjoint from the edit. Preserve measured capacity and
                // generation, but advance its authoritative revision.
                basin.revision=revision;
                core_.revise_capacity(id,core_.reservoir(id).capacity,revision);
                basin.conditional_proofs.clear();
                if(auto p=g20_owner_progress_.find(id);p!=g20_owner_progress_.end()){
                    p->second.rebind_revision(revision);
                    for(const auto& [key,owner]:old_owner_regions)
                        if(owner==id){
                            auto fresh=key;std::get<3>(fresh)=revision;
                            r14_pending_owner_.emplace(fresh,id);
                        }
                }
                if(auto p=g21_spill_resume_.find(id);p!=g21_spill_resume_.end()){
                    auto& resume=p->second;resume.progress.rebind_revision(revision);
                    resume.progress.geometry.discard_owner_bracket();
                    resume.progress.spill=r14::G20SpillWork{};
                    resume.progress.finite_ceiling=false;
                    resume.verified.clear();resume.blocked=false;resume.retry_tick=0;
                }
                if(auto merged=g20_merged_progress_.find(id);merged!=g20_merged_progress_.end())
                    for(auto& [patch,proof]:merged->second){(void)patch;proof.rebind_revision(revision);}
            }
        }
        for(auto it=g21_physical_links_.begin();it!=g21_physical_links_.end();){
            auto& link=it->second;const auto& key=it->first;
            const bool touched=dirty_basins_.contains(key.first)||dirty_basins_.contains(key.second)||
                std::any_of(link.foci.begin(),link.foci.end(),[&](Vec3 p){
                    return std::hypot(center.x-p.x,center.z-p.z)<=radius+2.0;
                });
            if(touched){it=g21_physical_links_.erase(it);continue;}
            link.revision=revision;link.awake=true;link.observed=false;
            link.state="PENDING_SECTION";link.section.reset();link.section_hint.reset();
            link.prism_sections.clear();
            link.full_pressure_proved=false;link.area=0;link.residual=0;
            ++it;
        }
        for(const auto& [key,link]:g20_interfaces_){
            (void)link;
            if(!dirty_basins_.contains(key.first)&&!dirty_basins_.contains(key.second))
                g20_active_interfaces_.insert(key);
        }
        if(add)return 0; // never emit from a solid addition
        std::size_t opened=0;
        // Each accepted physical shoreline opening can have an independent
        // outlet. Angular quantization bounds duplicate emitters at same cut.
        const double dx=center.x-recipe_.center_x;
        const double dz=center.z-recipe_.center_z;
        const double length=std::hypot(dx,dz);
        if(length>1.0 && std::abs(length-recipe_.radius)<
                recipe_.rim+radius+2.5){
            const Vec3 outward{dx/length,0,dz/length};
            const Vec3 lake_edge{
                recipe_.center_x+outward.x*(recipe_.radius-1.25),
                0,recipe_.center_z+outward.z*(recipe_.radius-1.25)};
            const Vec3 outside{
                recipe_.center_x+outward.x*(recipe_.radius+recipe_.rim+0.75),
                0,recipe_.center_z+outward.z*(recipe_.radius+recipe_.rim+0.75)};
            const int sector=static_cast<int>(
                std::llround(std::atan2(dz,dx)*180.0/pi/8.0));
            const Id id="rpl:lake-opening:"+std::to_string(sector);
            // The ordinary 1.5m-radius brush centred around lake head
            // -1.5m can expose SDF-open channels BELOW the former 1.75m
            // arbitrary search limit. If omitted, the static source uses
            // a shallow throttle and B reaches its REAL exterior lip too
            // late despite adequate rock excavation. Search from deep to
            // shallow in BOTH 1x and 10x; nothing is opened by the numeric
            // stress flag. Every depth including the SHORT external mouth
            // must be revisioned SDF known free.
            for(double depth:{2.75,2.25,1.75,1.25,0.75,0.35}){
                const double y=recipe_.head-depth;
                const Vec3 a{lake_edge.x,y,lake_edge.z};
                const Vec3 b{outside.x,y,outside.z};
                if(!open_line(a,b+outward*0.12,revision,sample))
                    continue;
                // The entire lake->outside route is certified directly,
                // but the RPL0 emitter contains only a SHORT physical lip.
                Opening opening;
                opening.id=id;opening.source=primary_id_;
                opening.terrain_revision=revision;
                opening.sill_m=y-0.10;
                opening.throat=b-outward*0.35;
                opening.exit=b+outward*0.12;
                opening.outward=outward;
                // 10x is a physical throughput stress, not merely a
                // larger requested parcel with unchanged orifice discharge.
                // A wider discharge section is allowed ONLY when actual
                // revisioned SDF proves the entire cross-section of the
                // excavated channel. Otherwise retain the 1x flow area.
                opening.area_m2=stress_scale_>1?
                    certified_source_aperture(a,b,outward,revision,sample):
                    0.27;
                opening.coefficient=0.68;
                opening.max_lps=2200.0*stress_scale_;
                // Parcel *volume* follows the same physical excavation in
                // 1x and 10x. Throughput stress changes certified outlet Q,
                // NOT the collision size: a 200L 10x sheet repeatedly hit
                // the real narrow channel and stranded 129kL upstream.
                // Use 20L initial quanta, with conservative later grouping.
                // Under budget pressure mass remains with the source.
                opening.target_parcel_litres=20;
                opening.wet_connection_certified=true;
                if(known_outlets_.insert(id).second)core_.add_opening(opening);
                else core_.recertify_opening(opening);
                ++opened;break;
            }
        }
        return opened;
    }
    template<class Sampler>
    Rpl2Report step(double dt,std::uint64_t revision,Sampler&& sample,
            const MotionCore::FreeSweepCertificate& free_sweep={},
            const MotionCore::ContactSweepCertificate& contact_sweep={},
            const MotionCore::LocalFloorCertificate& local_floor={}){
        using Clock=std::chrono::steady_clock;
        const auto started=Clock::now();
        if(auto* t=rf::trace();t&&t->live()){
            if(tick_==0)core_.rf_census(true);
            t->tick=tick_+1;
        }
        rf::Scope rf_step(rf::Step);
        revision_=revision;
        relay_geometry_cache_.reset_if_revision(revision);
        relay_geometry_cache_.reset_step_metrics();
        Rpl2Report result;
        if((g2e_fair_loan_||g2e_profile_enabled_)&&g2e_credit_revision_!=revision){
            g2e_credit_revision_=revision;
            g2e_turn_credit_.reset();
        }
        if(g2e_profile_enabled_&&g2e_profile_revision_!=revision){
            g2e_profile_revision_=revision;
            g2e_profile_owner_bits_.clear();
        }
        refresh_openings(revision,sample);
        remap_one_dirty_basin(revision,sample,result);
        g21_refresh_downstream(revision,sample);
        g21_refresh_conditional_sills(revision,sample);
        // Transfer before birth. Both endpoints of any associated directional
        // mouth must remain above its sill throughout this transaction.
        const auto physical_interface_started=Clock::now();
        g21_process_physical_links(dt,revision,sample);
        const double physical_interface_ms=std::chrono::duration<double,std::milli>(
            Clock::now()-physical_interface_started).count();
        g21_refresh_adaptive_emission(revision,sample);
        // RF-FIX-0: the same pre-debit authority is used for a new body
        // and the proposed combined jet. Core/Motion retain their existing
        // SDF, occupancy, energy and accounting guards and their order.
        // Route residence is checked once per mouth in this emission turn,
        // never persisted across ticks/revisions or owner generations.
        std::map<Id,GeometryState> rf0_routes;
        std::map<Id,RF0BirthVerdict> rf0_deferred;
        result.motion=motion_.step(dt,revision,sample,[&](const Parcel& p){
            const auto verdict=rf0_birth_verdict(p,revision,sample,rf0_routes);
            if(verdict==RF0BirthVerdict::Allowed)return true;
            // A failed enlargement must not close a mouth whose smaller
            // exterior birth remains valid. Only a bad minimum proposed
            // body justifies recertifying the pose; do not change quantum.
            if(p.id==0){
                const auto& o=core_.opening(p.source_opening).geometry;
                if(verdict==RF0BirthVerdict::Internal){
                    const auto found=basins_.find(o.source);
                    if(found!=basins_.end()){
                        const double head=core_.reservoir(o.source).head();
                        const auto minimum=Core::preview_birth(o,1,head,revision);
                        if(rf0_body_verdict(found->second,minimum,head,revision,sample)==
                           RF0BirthVerdict::Internal)
                            rf0_deferred[o.id]=verdict;
                    }
                }else if(verdict==RF0BirthVerdict::Pending||verdict==RF0BirthVerdict::RouteSolid)
                    rf0_deferred[o.id]=verdict;
            }
            return false;
        },free_sweep,contact_sweep,local_floor);
        // Core uses Budget for a denied birth/grow. Publish the specific
        // physical refusal only AFTER its transaction loop has finished.
        // No fictitious debit, return receipt, or discarded owned water.
        for(const auto& [id,verdict]:rf0_deferred){
            if(verdict==RF0BirthVerdict::Internal){
                r14_uncrossed_invalid_.insert(id);
                core_.close_opening(id,"RF_FIX0_INTERNAL_BIRTH");
                ++survey_reasons_["rf_fix0_internal_birth_prevented:"+id];
            }else if(verdict==RF0BirthVerdict::Pending){
                core_.suspend_opening_unknown(id);
                ++survey_reasons_["rf_fix0_birth_proof_pending:"+id];
            }else{
                core_.close_opening(id,"RF_FIX0_ROUTE_SOLID");
                ++survey_reasons_["rf_fix0_birth_route_solid:"+id];
            }
        }
        // A different outlet may have lowered a receiving head this tick.
        g21_refresh_conditional_sills(revision,sample);
        const auto motion_done=Clock::now();
        auto absorber_phase_started=motion_done;
        auto mark_absorber_phase=[&](double& total){
            total+=std::chrono::duration<double,std::milli>(
                Clock::now()-absorber_phase_started).count();
            absorber_phase_started=Clock::now();
        };
        // Select ONE geometrically eligible component, not the first
        // qualifying parcel in vector order. The old head-of-line policy
        // retried the same OPEN channel 1253 times while downstream 512
        // parcels starved their own independent certification attempts.
        using WorkKey=std::tuple<std::int32_t,std::int32_t,
                                 std::int32_t,std::uint64_t>;
        const auto patch_key=[&](const Parcel& p)->WorkKey{
            const auto floor=motion_.state(p.id).retention.current;
            return {static_cast<std::int32_t>(std::floor(floor.x/4.0)),
                    static_cast<std::int32_t>(std::floor(floor.y/3.0)),
                    static_cast<std::int32_t>(std::floor(floor.z/4.0)),
                    revision};
        };
        std::map<WorkKey,Litres> eligible_regions;
        for(const auto& p:core_.parcels()){
            if(!motion_.retention_candidate(p))continue;
            const auto key=patch_key(p);
            eligible_regions[key]=add_exact(eligible_regions[key],p.litres);
        }
        std::optional<WorkKey> selected_region;
        if(!eligible_regions.empty()){
            std::vector<std::pair<std::uint64_t,WorkKey>> due_regions;
            for(const auto& [key,litres]:eligible_regions){
                (void)litres;
                const auto last=last_survey_tick_.find(key);
                const bool continuation=last!=last_survey_tick_.end()&&
                    r14_pending_keys_.contains(key)&&
                    r14_incremental_.contains(key);
                const std::uint64_t interval=continuation?1u:200u;
                // First surveys are due on arrival. Existing work is due at
                // its next legal retry. Compare both classes by due tick so
                // an always-busy continuation queue cannot starve an older
                // ordinary region (the RF22B low-head case needs its next
                // fresh physical survey at the 200-tick retention interval).
                const std::uint64_t due=last==last_survey_tick_.end()?tick_:
                    (last->second>std::numeric_limits<std::uint64_t>::max()-interval?
                        std::numeric_limits<std::uint64_t>::max():last->second+interval);
                if(tick_>=due)due_regions.emplace_back(due,key);
                if(rf::active()){
                    rf::Tx event("RF22D_ELIGIBLE");
                    event.args(tick_,std::get<0>(key),std::get<1>(key),std::get<2>(key),
                        revision,litres,due,continuation,tick_>=due);
                }
            }
            if(!due_regions.empty()){
                std::stable_sort(due_regions.begin(),due_regions.end(),
                    [](const auto& a,const auto& b){return a<b;});
                selected_region=due_regions.front().second;
                if(rf::active()){
                    rf::Tx event("RF22D_SELECTED");
                    event.args(tick_,std::get<0>(*selected_region),std::get<1>(*selected_region),
                        std::get<2>(*selected_region),revision,due_regions.front().first,due_regions.size());
                }
            }
        }
        // SDF-proved retention has reached its exact capacity maximum.
        // Without new proof, a real parcel cannot be absorbed: the water
        // piles up outside B while the active-region scheduler repeatedly
        // revisits open source channels. Transfer existing *certification*
        // work slots to this pending owner, without increasing the per-tick
        // CPU budget or authorizing extra capacity or spill. The fourth
        // tick still surveys a mobile region so new valleys cannot starve.
        // Rejoin ordinary demand once the last conditional control is
        // positively released, not merely because its flow is suspended.
        for(auto it=g21_spill_resume_.begin();it!=g21_spill_resume_.end();){
            const auto found=basins_.find(it->first);
            if(found==basins_.end()||dirty_basins_.contains(it->first)||
               g21_has_retention_sill(found->second)){++it;continue;}
            auto next=std::move(it->second.progress);
            next.geometry.discard_owner_bracket();
            next.geometry.continuation_peers.clear();
            next.geometry.continuation_search=false;
            next.spill=r14::G20SpillWork{};next.finite_ceiling=false;
            g20_owner_progress_.insert_or_assign(it->first,std::move(next));
            it=g21_spill_resume_.erase(it);
            ++survey_reasons_["g21_independent_resume_uncontrolled"];
        }
        std::map<Id,int> demanded_owners;
        for(const auto& [bid,progress]:g20_owner_progress_){
            if(progress.revision!=revision || !basins_.contains(bid) ||
               dirty_basins_.contains(bid))continue;
            const auto& owner=core_.reservoir(bid);
            const auto& basin=basins_.at(bid);
            if(g21_has_retention_sill(basin)&&
               (g21_spill_resume_.contains(bid)||!g21_recent_capacity_pressure(bid)))continue;
            if(basin.publication_block){
                const auto& block=*basin.publication_block;
                bool unchanged=block.revision==revision&&block.generation==basin.surface_generation;
                for(const auto& [other,stamp]:block.blockers){
                    const auto found=basins_.find(other);
                    if(found==basins_.end()){unchanged=false;break;}
                    const auto& stored=core_.reservoir(other);
                    const bool above=stored.litres>g21_retention_limit(found->second,stored);
                    if(found->second.surface_generation!=stamp.first||above!=stamp.second||dirty_basins_.contains(other)||
                       (block.blocker_heads.contains(other)&&std::abs(stored.head()-block.blocker_heads.at(other))>(block.local_wet_contact?1e-6:.01))){
                        unchanged=false;break;
                    }
                }
                if(unchanged)continue;
            }
            if(r14_capacity_exhausted(owner.litres,g21_admission_limit(basins_.at(bid),owner)))
                demanded_owners.emplace(bid,0);
        }
        for(const auto& [bid,parts]:g20_merged_patches_){
            (void)parts;
            if(dirty_basins_.contains(bid)||g20_merged_exhausted_.contains(bid)||
               !g20_merged_progress_.contains(bid)||g20_merged_progress_.at(bid).empty())continue;
            const auto& owner=core_.reservoir(bid);
            if(basins_.at(bid).geometry.physical_sill&&!g21_recent_capacity_pressure(bid))continue;
            if(r14_capacity_exhausted(owner.litres,g21_admission_limit(basins_.at(bid),owner)))demanded_owners.emplace(bid,0);
        }
        for(const auto& [bid,resume]:g21_spill_resume_)
            if(g21_spill_resume_ready(bid,resume,revision))demanded_owners.emplace(bid,0);
        const bool pending_capacity_full=!demanded_owners.empty();
        if(pending_capacity_full){
            ++survey_reasons_["r14_retained_capacity_saturated_ticks"];
            if(!r14_parcel_region_turn(tick_,pending_capacity_full)){
                if(rf::active()&&selected_region){
                    rf::Tx event("RF22D_REALLOCATED");
                    event.args(tick_,revision,std::get<0>(*selected_region),
                        std::get<1>(*selected_region),std::get<2>(*selected_region));
                }
                selected_region.reset();
                ++survey_reasons_["r14_region_turns_reallocated_to_owner"];
            }
        }
        // A single physical-sill installer is shared by newly certified
        // owners and provisional owners upgraded after exterior proof.
        // No partial domain receives an opening.
        auto install_lips=[&](const Id& bid,Basin& discovered,
            const sandbox::fluids::DomainCertificate& cert,
            bool spill,bool closed){
            // Survey may report multiple physically SDF-open mouths for
            // the SAME rock crest. The first three in BFS order can all be
            // high, leaving an already wet basin unable to spill despite a
            // *lower* valid mouth later in the certified set. Prove ALL
            // bounded candidates, then choose the three lowest distinct
            // external mouths; never order by floodfill insertion order.
            struct PhysicalLip {
                std::size_t index=0;
                Vec3 from,to,direction;
                double y=0;
            };
            if(discovered.g20.initialized){
                if(spill)result.opened+=install_g20_lips(discovered,revision);
                return;
            }
            std::vector<PhysicalLip> proved;
            for(std::size_t edge_i=0;
                spill&&edge_i<cert.spill_edges.size();++edge_i){
                if(edge_i>=cert.spill_exits.size() ||
                   edge_i>=cert.spill_paths.size())continue;
                const auto approved=std::find_if(
                    discovered.r14_outlets.begin(),discovered.r14_outlets.end(),
                    [&](const r14::SillProof& p){return p.candidate==edge_i &&
                        p.accepted;});
                if(approved==discovered.r14_outlets.end())continue;
                // Physical gate is the SDF-controlled rock throat,
                // not the arbitrary edge where the search rectangle ends.
                const auto& edge=cert.spill_edges[edge_i];
                const Vec3 from{edge[0],edge[1],edge[2]};
                const Vec3 to{edge[3],edge[4],edge[5]};
                const Vec3 direction=normalized_or(to-from);
                const double high=std::max(
                    approved->sill_m+0.10,std::min(from.y,to.y));
                // Each candidate has its own controlling saddle, not the
                // lowest UNVERIFIED path in the rectangular search horizon.
                for(double y=approved->sill_m+0.10;
                    y<=high+0.001;y+=0.10){
                    if(certify_spill_path(cert.spill_paths[edge_i],
                                           y,revision,sample)!=
                       GeometryState::Free)continue;
                    proved.push_back({edge_i,from,to,direction,y});
                    break;
                }
            }
            std::sort(proved.begin(),proved.end(),
                [](const PhysicalLip& a,const PhysicalLip& b){
                    if(std::abs(a.y-b.y)>0.00001)return a.y<b.y;
                    return a.index<b.index;
                });
            std::vector<Vec3> accepted_mouths;
            for(const auto& lip:proved){
                if(discovered.outlets.size()>=3)break;
                Vec3 throat{lip.from.x,lip.y,lip.from.z};
                Vec3 exit{lip.to.x,lip.y,lip.to.z};
                bool redundant=false;
                for(const auto& previous:accepted_mouths)
                    if((previous-exit).norm()<1.25){
                        redundant=true;break;
                    }
                if(redundant)continue;
                Opening o;
                o.id=g21_new_mouth_id(bid,discovered.outlets.size());
                o.source=bid;o.kind=OpeningKind::Overflow;
                o.terrain_revision=revision;
                o.throat=throat;o.exit=exit;
                o.outward=lip.direction;
                // The real lip includes the exterior mouth height; the
                // inner rock sill alone is not the waterline requirement.
                o.sill_m=lip.y-0.10;
                o.area_m2=0.20;o.weir_width_m=0.75;
                o.coefficient=0.62;o.max_lps=1400*stress_scale_;
                o.target_parcel_litres=20;
                o.wet_connection_certified=true;
                g21_set_published_particle_direction(o,cert.spill_paths[lip.index]);
                core_.add_opening(o);
                accepted_mouths.push_back(exit);
                discovered.outlets.push_back(o.id);
                spill_outlet_paths_[o.id]=cert.spill_paths[lip.index];
                ++result.opened;
            }
            survey_reasons_["physical_lip_candidates"]+=proved.size();
            if(spill && proved.empty())
                ++survey_reasons_["rock_sill_no_waterline_mouth"];
            if(closed)++survey_reasons_["closed_basin_formed"];
        };
        // Lazy occupancy index, updated on every following intake/relay.
        G21CycleOccupancy relay_occupied;
        auto update_relay_index=[&](const Parcel& old,std::size_t index,Litres retained){
            relay_occupied.intake(core_,old,index,retained);
        };
        mark_absorber_phase(result.absorber_prepare_ms);
        // Index traversal does not search an ID across all parcels for
        // every absorption. Erasing moves the next candidate into this slot.
        for(std::size_t parcel_index=0;
            parcel_index<core_.parcels().size();){
            const Parcel parcel=core_.parcels()[parcel_index];
            rf::Scope rf_intake(rf::IntakeParcel,parcel);
            // A newly partitioned departure is appended during this loop.
            // Its next physical contact must follow a motion tick.
            if(motion_.relayed_this_tick(parcel.id)){rf::gate(parcel,"",rf::RelayedThisTick);++parcel_index;continue;}
            bool erased=false;
            // Only a parcel that has physically departed its own connected
            // wet component can later count as a genuine self-return.
            // A fixed distance from the mouth is NOT such a proof (10x F9
            // showed 83.4% immediate self-cycling after that grace distance).
            Id origin_basin;
            const auto outlet=core_.openings().find(parcel.source_opening);
            if(outlet!=core_.openings().end()){
                const auto& source=outlet->second.geometry.source;
                if(basins_.contains(source))origin_basin=source;
                else for(const auto& [survivor,history]:retired_basins_){
                    if(!basins_.contains(survivor))continue;
                    if(std::any_of(history.begin(),history.end(),
                        [&](const Basin& prior){return prior.id==source;})){
                        origin_basin=survivor;break;
                    }
                }
            }
            bool strict_inside_parent=false;
            if(!origin_basin.empty()){
                const Basin& parent=basins_.at(origin_basin);
                strict_inside_parent=inside_connected(
                    parent,parcel.position_m,0.8);
                // R13 incorrectly considered 'outside a 0.8 cell-radius'
                // evidence of leaving the hydraulic component. Require an
                // ORIENTED crossing of the actual R14 saddle and an SDF
                // known-free trajectory to the exterior. A parcel merely
                // drifting sideways inside C never earns departure status.
                if(!confirmed_departure_.contains(parcel.id)){
                    const auto& mouth=outlet->second.geometry;
                    const auto& witness=parcel.emission_witness;
                    const bool immutable=witness.version!=0;
                    const Vec3 outward=immutable?witness.outward:normalized_or(mouth.outward);
                    const Vec3 throat=immutable?witness.throat:mouth.throat;
                    const double past=dot(parcel.position_m-throat,outward);
                    const double threshold=std::max(
                        parent.spacing_m,2.0*parcel.half_axes_m.x);
                    const auto path=spill_outlet_paths_.find(
                        parcel.source_opening);
                    // The measured rock crest may be 12m INSIDE the same
                    // basin's connected wet extent (G15 GPU B2 at x91,
                    // certified exterior at x103). An oriented crossing
                    // of that crest is NOT departure from basin ownership.
                    // Use the separately proved exterior SDF witness,
                    // never a numerical offset from the nominal lip.
                    const bool exterior=immutable?
                        (witness.revision==revision&&g21_crossed_pose(witness,parcel.position_m,parcel.half_axes_m)):
                        (path!=spill_outlet_paths_.end()&&crossed_exterior_witness(path->second,
                            parcel.position_m,parcel.half_axes_m));
                    if(exterior&&rf::active())rf::gate(parcel,origin_basin,rf::TerminalGeometry);
                    if(past>threshold && exterior &&
                       !inside_connected(parent,parcel.position_m,1.0)){
                        const Vec3 witnessed=immutable?
                            Vec3{witness.end.x,parcel.position_m.y,witness.end.z}:
                            Vec3{path->second.back()[0],parcel.position_m.y,path->second.back()[2]};
                        if(certify_line(witnessed,parcel.position_m,
                                        revision,sample)==
                           GeometryState::Free){
                            confirmed_departure_.insert(parcel.id);
                            if(rf::active())rf::witness("CONFIRMED_DEPARTURE",parcel,rf::token(origin_basin),past,threshold);
                        }
                    }
                }
            }
            const bool physical_return=origin_basin.empty() ||
                (confirmed_departure_.contains(parcel.id) &&
                 strict_inside_parent);
            // Arrival is physical: same material, location inside the current
            // wet domain, and positive SDF along the short contact segment.
            bool accepted=false;
            const auto intake_state=motion_.states().find(parcel.id);
            if(intake_state!=motion_.states().end() &&
               (intake_state->second.phase==MotionPhase::SuspendedUnknown ||
                intake_state->second.phase==MotionPhase::TerrainConflict)){
                if(g2f_profile_enabled_)++g2f_profile_.suspended;
                rf::gate(parcel,"",rf::Suspended);
                ++parcel_index;continue;
            }
            for(auto& [bid,basin]:basins_){
                G2fIntakeProfile* gp=g2f_profile_enabled_?&g2f_profile_.owners[bid]:nullptr;
                auto count=[&](std::uint64_t G2fIntakeProfile::*field,std::uint64_t n=1){
                    if(gp){gp->*field+=n;g2f_profile_.intake.*field+=n;}
                };
                count(&G2fIntakeProfile::candidates);
                if(dirty_basins_.contains(bid) ||
                   core_.reservoir(bid).material!=parcel.material){
                    count(&G2fIntakeProfile::dirty_or_material);rf::gate(parcel,bid,rf::DirtyMaterial);continue;
                }
                // Physically un-departed liquid may fall back into its
                // own real wet component. Retain mass and mark the mouth
                // invalid, not as a legitimate external return receipt.
                const bool topology_internal=bid==origin_basin&&
                    g21_joined_internal_mouths_.contains(parcel.source_opening)&&
                    outlet->second.state==OutletState::Sealed;
                const bool internal=(bid==origin_basin && !physical_return&&!topology_internal);
                if(internal && !strict_inside_parent){
                    count(&G2fIntakeProfile::internal_excluded);rf::gate(parcel,bid,rf::InternalExcluded);continue;
                }
                const auto& receiver=core_.reservoir(bid);
                // Pure limit computation: no intervening owner mutation in
                // contact. Preserve pressure, relay and actual debit order.
                Litres limit=0;
                if(!g2f_enabled_){
                    limit=g21_admission_limit(basin,receiver);
                    count(&G2fIntakeProfile::limit_evaluations);
                }
                if(!basin.g20.initialized &&
                   (parcel.position_m.y>receiver.head()+0.5 ||
                    parcel.position_m.y<basin.bottom_m-0.6 ||
                    !inside_connected(basin,parcel.position_m))){
                    count(&G2fIntakeProfile::legacy_rejected);
                    if(rf::active())rf::gate(parcel,bid,rf::LegacyRejected,0,0,receiver.head(),basin.bottom_m);
                    count(&G2fIntakeProfile::limit_avoidable);continue;
                }
                // SDF-certified connected footprint AND known-free
                // contact above the physical bottom. An empty 20L cold
                // basin must not stay forever unable to absorb its own
                // wet arrivals due to probing the solid at its C(0) level.
                if(basin.g20.initialized){
                    G20ContactEvidence evidence;
                    const auto contact_started=Clock::now();
                    const bool contact=g20_parcel_contact(basin,parcel,receiver.head(),revision,sample,&evidence,
                        g2f_enabled_,g2f_profile_enabled_);
                    const double contact_ms=std::chrono::duration<double,std::milli>(
                        Clock::now()-contact_started).count();
                    result.intake_contact_ms+=contact_ms;
                    if(rf::active()){
                        unsigned why=rf::OtherContact;
                        switch(evidence.reason){
                            case G20ContactReason::Height:{
                                const double lower=parcel.position_m.y-parcel.half_axes_m.y+std::min(0.025,parcel.half_axes_m.y*0.2);
                                why=lower>receiver.head()+0.5?rf::HeightHigh:lower<basin.bottom_m-0.05?rf::HeightLow:rf::Height;break;
                            }
                            case G20ContactReason::Footprint:why=rf::Footprint;break;
                            case G20ContactReason::Solid:why=rf::Solid;break;
                            case G20ContactReason::Unknown:why=rf::Unknown;break;
                            case G20ContactReason::Accepted:why=rf::ContactAccepted;break;
                            case G20ContactReason::Invalid:break;
                        }
                        rf::gate(parcel,bid,why,0,0,receiver.head(),basin.bottom_m,static_cast<std::uint64_t>(contact_ms*1000000.0));
                        rf::witness("RF22C_CONTACT",parcel,rf::token(bid),revision,
                            static_cast<unsigned>(evidence.reason),contact,evidence.probes,
                            receiver.head(),basin.bottom_m,receiver.litres,receiver.capacity.maximum());
                    }
                    if(gp){
                        ++gp->reasons[static_cast<std::size_t>(evidence.reason)];
                        ++g2f_profile_.intake.reasons[static_cast<std::size_t>(evidence.reason)];
                        gp->contact_ms+=contact_ms;g2f_profile_.intake.contact_ms+=contact_ms;
                    }
                    count(&G2fIntakeProfile::probes,evidence.probes);
                    count(&G2fIntakeProfile::repeat_opportunities,evidence.repeat_opportunities);
                    count(&G2fIntakeProfile::reused_probes,evidence.reused_probes);
                    ++basin.g20_intake_attempts[static_cast<std::size_t>(evidence.reason)];
                    basin.g20_intake_queries+=evidence.probes;
                    if(!contact){
                        ++survey_reasons_["g20_intake_contact_rejected"];
                        count(&G2fIntakeProfile::limit_avoidable);continue;
                    }
                }else if(!certify_basin_intake(parcel.position_m,
                                         receiver.head(),revision,sample,
                                         basin.r14_status=="PENDING_FINE_RETENTION"?
                                             0.015:0.07)){
                    count(&G2fIntakeProfile::legacy_rejected);
                    if(rf::active())rf::gate(parcel,bid,rf::LegacyRejected,0,0,receiver.head(),basin.bottom_m);
                    count(&G2fIntakeProfile::limit_avoidable);continue;
                }else count(&G2fIntakeProfile::legacy_accepted);
                if(g2f_enabled_){
                    limit=g21_admission_limit(basin,receiver);
                    count(&G2fIntakeProfile::limit_evaluations);
                }
                const Litres available=std::max<Litres>(0,limit-receiver.litres);
                if(available==0)count(&G2fIntakeProfile::zero_headroom);
                if(parcel.litres>available){
                    count(&G2fIntakeProfile::contact_limited);
                    count(&G2fIntakeProfile::residual_litres,static_cast<std::uint64_t>(parcel.litres-available));
                }
                // This point is AFTER actual 3D contact proof. Count a
                // capacity-limited owner/parcel attempt, not a unique ID,
                // final rejected volume or litres lost. Relay or another
                // receiver may accept the remainder later in this tick.
                if(g2e_profile_enabled_&&!internal&&!topology_internal&&parcel.litres>available){
                    ++g2e_profile_.contact_limited_events;
                    const auto residual=static_cast<std::uint64_t>(parcel.litres-available);
                    g2e_profile_.contact_residual_litres+=residual;
                    if(g2e_owner_eligible(bid,revision)){
                        ++g2e_profile_.target_limited_events;
                        g2e_profile_.target_residual_litres+=residual;
                        g2e_profile_mark(bid,1);
                        auto& op=g2e_owner_profiles_[{bid,revision}];
                        ++op.pressure_events;op.residual_litres+=residual;
                    }
                }
                const auto absorb_started=gp?Clock::now():Clock::time_point{};
                const auto rf22c_before=receiver.litres;
                const auto rf22c_head_before=rf::active()?receiver.head():0.0;
                Litres intake=core_.absorb_at(parcel_index,bid,available);
                if(intake<parcel.litres&&!internal&&!topology_internal&&core_.scout_source_managed(bid)){
                    // SCOUT substitute: what a full managed basin cannot store goes to the scout
                    // graph (which holds it above the sill) instead of lingering as a parcel.
                    intake=add_exact(intake,core_.scout_absorb_rest(parcel_index,bid));
                }
                if(rf::active())rf::witness("RF22C_ADMISSION",parcel,rf::token(bid),revision,
                    limit,available,intake,parcel.litres-intake,rf22c_before,receiver.litres,
                    rf22c_head_before,receiver.head(),receiver.capacity.maximum());
                if(rf::active())rf::gate(parcel,bid,rf::Admission,available,intake,receiver.head(),basin.bottom_m);
                if(intake>0&&rf::active())rf::witness("INTAKE_CONTEXT",parcel,rf::token(bid),intake,available,internal,topology_internal,physical_return,confirmed_departure_.contains(parcel.id),basin.surface_generation,receiver.head(),basin.bottom_m);
                update_relay_index(parcel,parcel_index,intake);
                if(gp){
                    const double ms=std::chrono::duration<double,std::milli>(Clock::now()-absorb_started).count();
                    gp->absorb_ms+=ms;g2f_profile_.intake.absorb_ms+=ms;
                }
                if(intake>0){
                    count(&G2fIntakeProfile::accepted_events);
                    count(&G2fIntakeProfile::accepted_litres,static_cast<std::uint64_t>(intake));
                }
                if(intake>0){
                    ++result.absorbed;
                    result.absorbed_litres=add_exact(
                        result.absorbed_litres,intake);
                    Parcel receipt=parcel;
                    receipt.litres=intake;
                    if(internal){
                        r14_uncrossed_litres_[parcel.source_opening]=add_exact(
                            r14_uncrossed_litres_[parcel.source_opening],
                            intake);
                        const auto& mouth=core_.opening(parcel.source_opening);
                        auto& current_returns=g21_pose_internal_litres_[parcel.source_opening];
                        const bool current_pose=parcel.emission_witness.version==
                            mouth.geometry.emission_witness.version;
                        if(current_pose)current_returns=add_exact(current_returns,intake);
                        if(current_pose&&current_returns>=
                           std::max<Litres>(60,
                               4*mouth.geometry.target_parcel_litres) &&
                           !r14_uncrossed_invalid_.contains(
                               parcel.source_opening)){
                            r14_uncrossed_invalid_.insert(
                                parcel.source_opening);
                            core_.close_opening(parcel.source_opening,"INTERNAL_REABSORPTION");
                            ++survey_reasons_["r14_internal_mouth_sealed"];
                        }
                    }else if(topology_internal){
                        ++survey_reasons_["g21_retired_internal_arrival"];
                    }else{
                        record_arrival(bid,receipt);
                        r9f_record_retention(bid,receipt);
                        if(bid==origin_basin&&physical_return){
                            g21_return_pending_.insert(parcel.source_opening);
                            ++survey_reasons_["g21_external_return_investigation"];
                        }
                        basin.relay_retained_litres=add_exact(basin.relay_retained_litres,intake);
                    }
                    erased=intake==parcel.litres;
                    if(erased)confirmed_departure_.erase(parcel.id);
                    accepted=true;
                }
                if(!internal&&core_.reservoir(bid).litres>=limit)g21_capacity_pressure_[bid]=tick_;
                if(!erased&&g21_has_retention_sill(basin)&&
                   core_.reservoir(bid).litres>=limit){
                    if(!internal){
                        rf::Scope rf_relay(rf::Relay,parcel);
                        const auto relay_started=Clock::now();
                        const Litres relayed=g21_relay_route_ready(basin,revision)?
                            g21_relay_contact(basin,parcel_index,revision,sample,relay_occupied.get(core_),result):0;
                        result.relay_ms+=std::chrono::duration<double,std::milli>(
                            Clock::now()-relay_started).count();
                        rf_relay.finish();
                        rf::gate(parcel,bid,rf::RelayVerdict,0,relayed);
                        if(relayed>0){
                            Parcel receipt=parcel;receipt.litres=relayed;
                            if(!topology_internal)record_arrival(bid,receipt);
                            else ++survey_reasons_["g21_retired_internal_relay"];
                            if(intake>0||relayed<parcel.litres-intake)++basin.relay_partial_count;
                        }
                    }else if(parcel.relay_hops>0 &&
                            parcel.emission_witness.version==outlet->second.geometry.emission_witness.version&&
                            outlet->second.geometry.source==bid &&
                            std::find(basin.outlets.begin(),basin.outlets.end(),parcel.source_opening)!=basin.outlets.end()){
                        r14_uncrossed_invalid_.insert(parcel.source_opening);
                        core_.close_opening(parcel.source_opening,"INTERNAL_RELAY_RETURN");
                        ++survey_reasons_["g21_internal_relay_mouth_sealed"];
                    }
                    // A refused relay remains a physical moving owner.
                    accepted=true;
                }
                if(accepted)break;
            }
            if(accepted){
                if(!erased)++parcel_index;
                continue;
            }
            const auto state=motion_.states().find(parcel.id);
            if(state==motion_.states().end() ||
               state->second.phase==MotionPhase::SuspendedUnknown ||
               state->second.phase==MotionPhase::TerrainConflict ||
               state->second.phase==MotionPhase::WorkDeferred){
                ++parcel_index;continue;
            }
            // G20.1: elapsed simulated time without a significant lower
            // SDF-known observation, regardless of lateral speed. This is
            // only a survey trigger; existing capacity proof remains mandatory.
            if(!motion_.retention_candidate(parcel)){
                rf::gate(parcel,"",rf::NoRetentionCandidate);
                ++parcel_index;continue;
            }
            // A partly excavated channel is not a stable SDF catchment.
            // Wait for 20 actual RPL physics ticks since the last accepted
            // edit before minting a permanent owner; motion/emission continue.
            if(tick_-last_edit_tick_<20){rf::gate(parcel,"",rf::RecentEdit);++parcel_index;continue;}
            if(result.surveyed>=1){rf::gate(parcel,"",rf::SurveyBudget);++parcel_index;continue;}
            // Only the fair regional turn may spend this tick's bounded
            // geometric work; other parcels keep moving/absorbing normally.
            if(!selected_region || patch_key(parcel)!=*selected_region){
                rf::gate(parcel,"",rf::DeferredRegion);
                ++parcel_index;continue;
            }
            rf::Scope rf_survey(rf::Survey,parcel);
            ++survey_reasons_["r14_component_turns"];
            rf::witness("RF22D_SURVEY_ENTER",parcel,tick_,revision,
                std::get<0>(*selected_region),std::get<1>(*selected_region),
                std::get<2>(*selected_region));
            // Group by spatial floor patch rather than parcel ID: 512 owners
            // crowded into the same depression must cause ONE survey, not
            // 512 copies of a costly flood at the same terrain revision.
            const auto key=patch_key(parcel);
            const auto attempt=last_survey_tick_.find(key);
            if(attempt!=last_survey_tick_.end() &&
               (attempt->second==std::numeric_limits<std::uint64_t>::max() ||
                tick_-attempt->second<
                    (r14_pending_keys_.contains(key)?1u:200u))){
                ++parcel_index;continue;
            }
            // A provisional owner already exists for this patch; only the
            // owner-upgrade path may advance its immutable certificate.
            if(auto pending=r14_pending_owner_.find(key);pending!=r14_pending_owner_.end()){
                const auto owner=basins_.find(pending->second);
                if(owner!=basins_.end() &&
                   g20_parcel_contact(owner->second,parcel,owner->second.geometry.top_m,revision,sample)){
                    ++parcel_index;continue;
                }
            }
            last_survey_tick_[key]=tick_;
            ++result.surveyed;
            ++survey_reasons_["g20_temporal_candidate_selected"];
            last_temporal_candidate_=state->second.retention;
            last_temporal_parcel_=parcel.id;
            last_temporal_velocity_=parcel.velocity_mps;
            // The witness must remain the same physical SDF point across
            // incremental retries. Tiny kinematic drift previously forced
            // fresh surveys on every attempt, while hundreds of parcels
            // created duplicate maps and stalled the regional flood.
            const Vec3 fixed_witness=r14_witness_origins_
                .try_emplace(key,parcel.position_m).first->second;
            // Only a bounded number of component floods can be active.
            // A forgotten *certificate* never deletes or moves a parcel.
            // Fair oldest-first work rotation prevents one indefinitely
            // open horizon from monopolizing every future patch.
            if(!r14_incremental_.contains(key) &&
               r14_incremental_.size()>=32){
                const auto oldest=std::min_element(
                    r14_incremental_last_tick_.begin(),
                    r14_incremental_last_tick_.end(),
                    [&](const auto& a,const auto& b){
                        const bool protected_a=r14_pending_owner_.contains(a.first);
                        const bool protected_b=r14_pending_owner_.contains(b.first);
                        if(protected_a!=protected_b)return !protected_a;
                        return a.second<b.second;
                    });
                if(oldest!=r14_incremental_last_tick_.end() &&
                   !r14_pending_owner_.contains(oldest->first)){
                    g21_formation_retries_.erase(oldest->first);
                    r14_incremental_.erase(oldest->first);
                    r14_witness_origins_.erase(oldest->first);
                    r14_pending_keys_.erase(oldest->first);
                    r14_incremental_last_tick_.erase(oldest);
                }
            }
            r14_incremental_last_tick_[key]=tick_;
            auto& witness=r14_shared_cache_;
            witness.next_frame(1800);
            auto& progress=r14_incremental_[key];
            progress.begin(simulated_seconds_);
            r14::SurveyResult survey;
            if(progress.geometry.retained.capacity.size()>=2 &&
               progress.geometry.retained.state=="r14_retained_pending" &&
               (progress.geometry.last==r14::CutVerdict::Closed ||
                progress.geometry.last==r14::CutVerdict::LocalPartition)){
                // The first closed capacity is already sufficient to form
                // a receiver; never expand merely because contact is pending.
                survey.domain=progress.geometry.retained;survey.bed=progress.bed;
                survey.spacing_m=r14::g20_horizontal_spacing;survey.revision=revision;
                survey.status="PENDING_G20_DEMAND";
                survey.rectangle_radius=static_cast<std::size_t>(progress.geometry.closed.radius);
                survey.queries=witness.queries();survey.cache_hits=witness.cache_hits();
            }else survey=progress.tracked(fixed_witness,&state->second.retention,
                                         revision,sample,witness);
            g20_last_cut_=progress.diagnostic(witness);
            last_temporal_bed_=survey.bed;
            if(survey.bed.known)
                ++survey_reasons_["g20_connected_bed_confirmed"];
            else
                ++survey_reasons_["g20_bed_unconfirmed_"+survey.bed.reason];
            last_survey_reason_=survey.status;
            last_survey_position_=parcel.position_m;
            last_survey_probes_=survey.queries;
            last_survey_sill_m_=survey.domain.spill_head_m;
            ++survey_reasons_[survey.status];
            if(rf::active())rf::gate(parcel,survey.status,rf::SurveyBudget);
            if(!survey.certified() && !survey.retained_certified()){
                // A real selected retry may hold a finite local proof grant.
                // No new G20 turn, no renewal, no extension for UNKNOWN/open descent.
                if(survey.status.starts_with("PENDING_") && survey.status!="PENDING_UNKNOWN" &&
                   survey.status!="PENDING_CONNECTED_DESCENT")
                    motion_.rf22b_pending_survey(parcel.id);
                // Explicit work-debt is retried promptly to complete its
                // incremental SDF proof. A physically OPEN channel is not
                // unresolved work debt: allow real parcels to move and
                // resurvey much less often, otherwise hundreds of parcels
                // pound the same 48m flood 4 times every second forever.
                if(survey.status=="PENDING_BUDGET" ||
                   survey.status=="PENDING_CPU_BUDGET" ||
                   survey.status=="PENDING_SDF" ||
                   survey.status=="PENDING_SILL_SDF" ||
                   survey.status=="PENDING_EXPANDED_FRONT" ||
                   survey.status=="PENDING_DOMAIN_BUDGET" ||
                   survey.status=="PENDING_EXTERNAL" ||
                   survey.status=="PENDING_FINE_VERIFICATION" ||
                   survey.status=="PENDING_UNKNOWN" ||
                   survey.status=="PENDING_G20_BRACKET" ||
                   survey.status=="PENDING_OPEN_FRONTIER" ||
                   survey.status=="PENDING_CONNECTED_BED")
                    r14_pending_keys_.insert(key);
                else r14_pending_keys_.erase(key);
                if(survey.status=="PENDING_UNKNOWN")++result.unknown;
                ++parcel_index;continue;
            }
            const bool retained=survey.retained_certified();
            const auto bottom=survey.domain.bottom_m;
            auto cert=std::move(survey.domain);
            // The survey horizon is NEVER a fictitious rim. Prove an
            // actual rock-supported spill before minting a basin owner.
            const bool spill=survey.certified() &&
                cert.physical_sill&&!cert.spill_edges.empty();
            const bool closed=survey.certified() &&
                cert.certified()&&!cert.open_boundary;
            if(!cert.certified()||(!spill&&!closed&&!retained)||
               cert.capacity.size()<2){++parcel_index;continue;}
            const auto& endpoint=cert.capacity.back();
            if(endpoint.litres<=0){
                ++survey_reasons_["physical_capacity_too_small"];
                ++parcel_index;continue;
            }
            // Never give the same retained prism to two owners. A G21
            // spill certificate also contains the dry passage clearance
            // above C(sill). Only an operative, current, installed exterior
            // mouth authorizes treating that clearance as non-owned here.
            bool duplicate=false;
            std::optional<Id> prism_blocker;
            const auto formation_box=g21_prism_box(cert,survey.spacing_m);
            for(const auto& [bid,basin]:basins_){
                G20OverlapWitness full;
                // Keep actual cell conflicts on the existing SDF/lattice
                // recovery path. AABB-only conflicts are logical debt,
                // not a fabricated overlapping-cell witness.
                if(!g20_domains_overlap(cert,survey.spacing_m,basin.geometry,basin.spacing_m,
                    std::numeric_limits<double>::infinity(),std::numeric_limits<double>::infinity(),&full)){
                    if(!prism_blocker&&formation_box&&g21_formation_prism_conflict(*formation_box,basin,revision))
                        prism_blocker=bid;
                    continue;
                }
                const auto& owned=core_.reservoir(bid);
                const double retained_top=g21_formation_reservation_top(basin,revision);
                G20OverlapWitness conflict=full;
                const bool operative=std::isfinite(retained_top);
                if(operative&&!g20_domains_overlap(cert,survey.spacing_m,basin.geometry,basin.spacing_m,
                    std::numeric_limits<double>::infinity(),retained_top,&conflict)){
                    ++survey_reasons_["g21_formation_dry_clearance_overlap_only"];
                    if(!prism_blocker&&formation_box&&g21_formation_prism_conflict(*formation_box,basin,revision))
                        prism_blocker=bid;
                    continue;
                }
                duplicate=true;
                ++survey_reasons_[operative?"g21_formation_retained_overlap":"g21_formation_full_overlap"];
                // Bounded observational receipt, not a geometry/flow decision.
                // Keep one per live spatial survey; no new SDF sampling.
                if(!g21_formation_conflicts_.contains(key)&&g21_formation_conflicts_.size()>=32)
                    g21_formation_conflicts_.erase(g21_formation_conflicts_.begin());
                g21_formation_conflicts_[key]={bid,parcel.id,revision,basin.surface_generation,
                    parcel.litres,endpoint.litres,owned.litres,state->second.retention.current,
                    progress.geometry.closed.anchor,cert.bottom_m,cert.top_m,owned.head(),
                    basin.geometry.spill_head_m,operative,conflict};
                break;
            }
            if(duplicate){
                if(rf::active())rf::gate(parcel,g21_formation_conflicts_.at(key).owner,rf::OtherContact);
                ++survey_reasons_["already_owned"];
                // On broad flat beds the historical minimum can remain in
                // an already-owned tile for minutes while the actual water
                // has moved across its virtual face. Repeating the same
                // retained C(h) cannot form the intervening component.
                const auto& history=state->second.retention;
                // A 4m scheduling key is not a connected hydraulic body.
                // A completed receipt can belong to a different parcel
                // several metres away, or its shifted 0.375m prism can
                // intersect a neighbor despite separate air components.
                // Permit at most one fresh floor retry and one lattice
                // alignment per stable floor/blocker generation. The old
                // receipt is never republished with translated coordinates.
                if(!cert.virtual_partition && history.current_known &&
                   history.current_floor && history.revision==revision){
                    const auto& conflict=g21_formation_conflicts_.at(key);
                    const auto& blocking=basins_.at(conflict.owner);
                    auto [retry_it,fresh]=g21_formation_retries_.try_emplace(key);
                    auto& retry=retry_it->second;
                    const auto prev=basins_.find(retry.blocker);
                    if(fresh||std::hypot(retry.floor.x-history.current.x,
                        retry.floor.z-history.current.z)>.5||
                       std::abs(retry.floor.y-history.current.y)>.05||
                       prev==basins_.end()||
                       prev->second.surface_generation!=retry.generation){
                        retry={history.current,conflict.owner,blocking.surface_generation,false,false};
                    }
                    const bool stale=std::hypot(fixed_witness.x-history.current.x,
                                      fixed_witness.z-history.current.z)>.75;
                    const bool same_lattice=std::abs(blocking.spacing_m-r14::g20_horizontal_spacing)<1e-8;
                    const bool clean=blocking.revision==revision&&!dirty_basins_.contains(blocking.id)&&
                        core_.reservoir(blocking.id).material==parcel.material;
                    const double spacing=r14::g20_horizontal_spacing;
                    const Vec3 lattice=conflict.overlap.owner;
                    const auto aligned=[&](double d){return std::abs(d/spacing-std::round(d/spacing))<1e-6;};
                    const auto& anchor=progress.geometry.closed.anchor;
                    const bool need_align=!aligned(anchor.x-lattice.x)||!aligned(anchor.z-lattice.z);
                    const bool current=stale&&!retry.current_attempted;
                    const bool align=!current&&clean&&same_lattice&&need_align&&!retry.aligned_attempted;
                    if(current||align){
                        const auto seed=r14::g20_formation_seed(history,
                            align?std::optional<Vec3>(lattice):std::nullopt,
                            revision,sample,witness,motion_.retention_config().tolerance_m);
                        if(seed||(!witness.pending_budget()&&!witness.pending_unknown())){
                            if(current)retry.current_attempted=true;
                            else retry.aligned_attempted=true;
                        }
                        if(seed){
                            progress=r14::G20RuntimeCertificate{};
                            progress.forced_formation_seed=*seed;
                            r14_witness_origins_[key]=*seed;
                            r14_pending_keys_.insert(key);
                            ++survey_reasons_[current?"g21_formation_current_reanchor":"g21_formation_lattice_reanchor"];
                            ++parcel_index;continue;
                        }
                        ++survey_reasons_["g21_formation_reanchor_unproved"];
                    }
                }
                const auto target=r14::g20_tile_of(history.current);
                if(cert.virtual_partition && !progress.forced_tile_anchor &&
                   history.current_known && history.current_floor &&
                   target!=r14::g20_tile_of(progress.geometry.closed.anchor)){
                    bool adjacent=false;
                    for(const auto& [owner,owned]:basins_){
                        if(dirty_basins_.contains(owner)||!owned.geometry.virtual_partition||
                           core_.reservoir(owner).material!=parcel.material)continue;
                        for(const auto& face:owned.geometry.virtual_faces){
                            const Vec3 outside{face.outside[0],face.outside[1],face.outside[2]};
                            const Vec3 inside{face.inside[0],face.inside[1],face.inside[2]};
                            if(r14::g20_tile_of(outside)==target && r14::g20_tile_of(inside)!=target){
                                adjacent=true;break;
                            }
                        }
                        if(adjacent)break;
                    }
                    if(adjacent){
                        if(auto seed=r14::g20_adjacent_tile_seed(history,revision,sample,witness)){
                            progress=r14::G20RuntimeCertificate{};
                            progress.forced_tile_anchor=*seed;
                            r14_witness_origins_[key]=*seed;
                            r14_pending_keys_.insert(key);
                            ++survey_reasons_["g20_duplicate_adjacent_tile_reanchor"];
                        }else ++survey_reasons_["g20_adjacent_tile_seed_pending"];
                    }
                }
                ++parcel_index;continue;
            }
            if(prism_blocker){
                rf::gate(parcel,*prism_blocker,rf::OtherContact);
                // The owner-free certificate can be physically valid but
                // cannot be installed as an interlocked rectangular owner.
                // Keep the parcel mobile; never trim its curve, invent a
                // spill, annex it or allocate an empty reservoir.
                ++survey_reasons_["g21_formation_prism_conflict"];
                g21_formation_conflicts_.erase(key);
                const auto& peer=basins_.at(*prism_blocker);
                const auto& history=state->second.retention;
                auto [retry_it,fresh]=g21_formation_retries_.try_emplace(key);
                auto& retry=retry_it->second;
                if(fresh||retry.blocker!=*prism_blocker||retry.generation!=peer.surface_generation||
                   (retry.floor-history.current).norm()>.5)
                    retry={history.current,*prism_blocker,peer.surface_generation,false,false};
                // A spatial scheduling key may refer to an obsolete bed.
                // One real current-floor retry per blocker/floor stamp;
                // a persistent nonseparable domain remains pending for
                // conservative remeasurement, not arbitrary box clipping.
                if(!retry.current_attempted&&history.current_known&&history.current_floor&&
                   history.revision==revision&&
                   std::hypot(fixed_witness.x-history.current.x,fixed_witness.z-history.current.z)>.75){
                    const auto seed=r14::g20_formation_seed(history,std::nullopt,revision,sample,witness,
                        motion_.retention_config().tolerance_m);
                    if(seed||(!witness.pending_budget()&&!witness.pending_unknown()))retry.current_attempted=true;
                    if(seed){
                        progress=r14::G20RuntimeCertificate{};
                        progress.forced_formation_seed=*seed;
                        r14_witness_origins_[key]=*seed;
                        r14_pending_keys_.insert(key);
                        ++survey_reasons_["g21_formation_prism_current_reanchor"];
                        ++parcel_index;continue;
                    }
                    if(witness.pending_budget()||witness.pending_unknown()){
                        r14_pending_keys_.insert(key);++parcel_index;continue;
                    }
                }
                r14_pending_keys_.erase(key);
                ++parcel_index;continue;
            }
            g21_formation_conflicts_.erase(key);
            g21_formation_retries_.erase(key);
            const Id bid="rpl:basin:"+std::to_string(next_basin_++);
            std::vector<CapacityPoint> knots;
            knots.reserve(cert.capacity.size());
            for(const auto& point:cert.capacity)
                knots.push_back({point.head_m,point.litres});
            Reservoir reservoir;
            reservoir.id=bid;reservoir.material=parcel.material;
            reservoir.capacity=Capacity(std::move(knots));
            reservoir.litres=0;reservoir.terrain_revision=revision;
            Basin basin;
            basin.id=bid;basin.anchor=progress.geometry.closed.anchor;
            basin.bottom_m=bottom;basin.spill_m=cert.spill_head_m;
            basin.revision=revision;basin.geometry=cert;
            basin.spacing_m=survey.spacing_m;
            basin.r14_status=survey.status;
            basin.r14_bed_reason=survey.bed.reason;
            basin.r14_bed_m=survey.bed.bottom_m;
            basin.r14_rectangle_radius=survey.rectangle_radius;
            basin.r14_pending_fronts=survey.pending_fronts;
            basin.r14_sdf_queries=survey.queries;
            basin.r14_cache_hits=survey.cache_hits;
            basin.r14_outlets=std::move(survey.candidates);
            basin.g20=progress.diagnostic(witness);
            basin.g20_formed_sim_s=simulated_seconds_;
            index_certified_basin(basin);
            basin.g21_full_storage_reserved=g21_full_storage_disjoint(basin);
            // A partial C(h) can accept only SDF-connected water within
            // its proved retained slices, never the unresolved spill layer.
            if(!g20_parcel_contact(basin,parcel,cert.top_m,revision,sample)){
                ++survey_reasons_["r14_retained_contact_pending"];
                motion_.rf22b_pending_survey(parcel.id);
                // The lower slices are valid but THIS parcel has not met
                // them. Keep completing the upper survey without imposing
                // the open-channel 200-tick backoff.
                r14_pending_keys_.insert(key);
                ++parcel_index;continue;
            }
            if(g21_admission_limit(basin,reservoir)<=0){
                ++survey_reasons_["g21_zero_retention_pending"];
                ++parcel_index;continue;
            }
            core_.add_reservoir(std::move(reservoir));
            auto [placed,ok]=basins_.emplace(bid,std::move(basin));
            require(ok,"duplicate discovered basin");
            const Litres first=core_.absorb_at(parcel_index,bid,
                g21_admission_limit(placed->second,core_.reservoir(bid)));
            update_relay_index(parcel,parcel_index,first);
            placed->second.relay_retained_litres=first;
            require(first>0,"certified receiver must absorb physical litres");
            if(rf::active())rf::witness("FORMATION_INTAKE",parcel,rf::token(bid),first,placed->second.surface_generation,core_.reservoir(bid).head(),placed->second.bottom_m);
            Parcel receipt=parcel;
            receipt.litres=first;
            record_arrival(bid,receipt);
            r9f_record_retention(bid,receipt);
            erased=first==parcel.litres;
            ++survey_reasons_["certified_formed"];
            ++result.formed;++result.absorbed;
            result.absorbed_litres=add_exact(result.absorbed_litres,
                                            first);
            auto& discovered=placed->second;
            if(retained){
                // Formation remains conservative. Once the exclusive prefix
                // is installed, owner demand uses independent local cuts.
                progress.geometry.enable_independent_owner_growth();
                r14_pending_owner_.insert_or_assign(key,bid);
                g20_owner_progress_.emplace(bid,std::move(progress));
                ++survey_reasons_["r14_retained_owner_formed"];
            }else if(spill)g21_save_spill_resume(bid,std::move(progress));
            r14_pending_keys_.erase(key);
            r14_witness_origins_.erase(key);
            r14_incremental_.erase(key);
            r14_incremental_last_tick_.erase(key);
            last_survey_tick_[key]=tick_;
            install_lips(bid,discovered,cert,spill,closed);
            g20_queue_interfaces(bid);
            if(!erased)++parcel_index;
        }
        mark_absorber_phase(result.absorber_parcels_ms);
        const auto interface_started=Clock::now();
        process_g20_interfaces(dt,revision,sample,result,relay_occupied);
        g21_refresh_conditional_sills(revision,sample);
        result.interface_ms=physical_interface_ms+std::chrono::duration<double,std::milli>(
            Clock::now()-interface_started).count();
        absorber_phase_started=Clock::now();
        for(auto it=demanded_owners.begin();it!=demanded_owners.end();){
            // A natural merge above can retire a demanded donor this tick.
            // Check identity before dereferencing the erased Core owner.
            if(!basins_.contains(it->first)){it=demanded_owners.erase(it);continue;}
            const auto& owner=core_.reservoir(it->first);
            const bool resumed=g21_spill_resume_.contains(it->first)&&
                g21_spill_resume_ready(it->first,g21_spill_resume_.at(it->first),revision);
            if(!resumed&&owner.litres<g21_admission_limit(basins_.at(it->first),owner))it=demanded_owners.erase(it);else ++it;
        }
        // Preserve the original mobile-region scheduling decision above.
        // G2e4 may replace ONE already scheduled ordinary owner turn,
        // never add another survey or touch the protected fourth tick.
        const bool idle_slot=!pending_capacity_full&&demanded_owners.empty()&&
            !selected_region&&tick_%4==0;
        const bool ordinary_demand=pending_capacity_full&&!demanded_owners.empty();
        const bool mobile_turn=tick_%4==0||selected_region.has_value();
        bool protected_work=false;
        if(g2e_fair_loan_||g2e_profile_enabled_){
            if(!ordinary_demand)g2e_turn_credit_.reset();
            for(const auto& [id,weight]:demanded_owners){
                (void)weight;
                const auto p=g20_owner_progress_.find(id);
                const auto& owner=basins_.at(id);
                // A physical control or recovery must never wait for a
                // forecast. Protect even a single exceptional demand.
                if(g21_spill_resume_.contains(id)||g20_merged_patches_.contains(id)||
                   p==g20_owner_progress_.end()||owner.publication_block||
                   g21_has_retention_sill(owner)||!owner.outlets.empty()||
                   std::isfinite(g21_external_admission_top(owner))||
                   p->second.owner_recovery||p->second.owner_union_target||
                   p->second.geometry.unresolved_owner||
                   p->second.geometry.independent_contact_seen){
                    protected_work=true;break;
                }
            }
        }
        // OFF profiling shadows selection without changing the scheduler.
        // Match real capacity pressure and idle/current-arrival opportunity
        // by owner ID and terrain revision, not unrelated global totals.
        std::map<Id,int> ready,loan_ready;
        if(g2e_profile_enabled_||g2e_fair_loan_){
            g2e_select_predictive(ready,revision);
            for(const auto& [id,weight]:ready)
                if(core_.reservoir(id).litres>g2e_windows_.at(id).last_litres)
                    loan_ready.emplace(id,weight);
        }
        const bool loan_possible=g2e_turn_credit_.can_loan(ordinary_demand,
            mobile_turn,protected_work,!loan_ready.empty());
        if(g2e_profile_enabled_){
            // Independent veto exposures overlap; they are not an additive
            // partition. Current-arrival subset has a separate denominator.
            survey_reasons_["g2e4_ready_current_arrival_ticks"]+=loan_ready.size();
            if(tick_%4!=0)survey_reasons_["g2e4_veto_idle_cadence"]+=ready.size();
            if(pending_capacity_full)survey_reasons_["g2e4_veto_idle_full"]+=ready.size();
            if(!demanded_owners.empty())survey_reasons_["g2e4_veto_idle_demand"]+=ready.size();
            if(selected_region)survey_reasons_["g2e4_veto_idle_region"]+=ready.size();
            if(mobile_turn)survey_reasons_["g2e4_veto_loan_mobile"]+=loan_ready.size();
            if(protected_work)survey_reasons_["g2e4_veto_loan_protected"]+=loan_ready.size();
            if(g2e_turn_credit_.credit<G2eOwnerTurnCredit::required)
                survey_reasons_["g2e4_veto_loan_credit"]+=loan_ready.size();
            if(loan_possible){
                ++survey_reasons_["g2e4_loan_possible_ticks"];
                ++g2e_profile_.loan_possible_ticks;
            }
            for(auto& [key,op]:g2e_owner_profiles_)
                if(op.wait_ticks&&(key.second!=revision||!demanded_owners.contains(key.first)))
                    op.wait_ticks=0;
            for(const auto& [id,weight]:demanded_owners){
                (void)weight;
                auto& op=g2e_owner_profiles_[{id,revision}];
                ++op.demand_ticks;++op.wait_ticks;
            }
            for(const auto& [id,weight]:ready){
                (void)weight;
                auto& op=g2e_owner_profiles_[{id,revision}];
                ++op.ready_ticks;
                if(loan_ready.contains(id)){
                    ++op.arrival_ticks;
                    if(loan_possible){
                        ++op.loan_possible_ticks;
                        g2e_profile_mark(id,4);
                    }
                }
            }
            g2e_profile_.ready_owner_ticks+=ready.size();
            if(idle_slot){
                g2e_profile_.idle_owner_ticks+=ready.size();
                for(const auto& [id,weight]:ready){
                    (void)weight;
                    if(core_.reservoir(id).litres>g2e_windows_.at(id).last_litres){
                        ++g2e_profile_.idle_arrival_owner_ticks;
                        g2e_profile_mark(id,2);
                    }
                }
            }
        }
        const bool loan_turn=g2e_fair_loan_&&loan_possible;
        if(loan_turn){
            // Keep the demand cursor untouched during a borrowed turn.
            // The next ordinary turn resumes exactly its round robin.
            demanded_owners.swap(loan_ready);
            if(g2e_profile_enabled_){
                if(g2e_turn_credit_.credit!=G2eOwnerTurnCredit::required||mobile_turn||
                   protected_work||!ordinary_demand)++g2e_profile_.loan_credit_violations;
                ++g2e_profile_.loan_turns;
            }
            g2e_turn_credit_.loan();
            ++survey_reasons_["g2e4_loan_turns"];
        }
        const bool predictive_turn=loan_turn||(g2e_enabled_&&idle_slot&&
            g2e_select_predictive(demanded_owners,revision));
        // G20.2 remains the publication authority: an unsaturated cold
        // owner retains its proof with ZERO periodic SDF work.
        if(!demanded_owners.empty() && r14_owner_region_turn(tick_,pending_capacity_full)){
            if(tick_%4!=0)++survey_reasons_["r14_capacity_pressure_owner_turns"];
            auto& fair_cursor=predictive_turn?g2e_last_owner_:r14_last_pending_owner_;
            const auto turn=r14_fair_pending_turn(demanded_owners,fair_cursor);
            const Id bid=turn->first;
            if(rf::active()){
                rf::Tx event("RF22D_OWNER_TURN");
                event.args(tick_,revision,rf::token(bid),demanded_owners.size(),
                    pending_capacity_full,predictive_turn,loan_turn);
                event.r('B',core_.reservoir(bid));
            }
            if((g2e_fair_loan_||g2e_profile_enabled_)&&!predictive_turn&&ordinary_demand){
                g2e_turn_credit_.ordinary();
                ++survey_reasons_["g2e4_ordinary_demand_turns"];
                if(g2e_profile_enabled_){
                    ++g2e_profile_.ordinary_demand_turns;
                    auto& op=g2e_owner_profiles_[{bid,revision}];
                    ++op.ordinary_turns;op.wait_ticks=0;
                }
            }
            if(g2e_profile_enabled_&&loan_turn)
                ++g2e_owner_profiles_[{bid,revision}].loan_turns;
            ++survey_reasons_["r14_pending_owner_fair_turns"];
            if(g21_spill_resume_.contains(bid)){
                g21_advance_spill_resume(bid,revision,sample);
            }else if(g20_merged_patches_.contains(bid)){
                g20_advance_joined(bid,revision,sample);
            }else{
            auto& progress=g20_owner_progress_.at(bid);
            auto& basin=basins_.at(bid);
            const auto& receiver=core_.reservoir(bid);
            r14_shared_cache_.next_frame(1800);
            // Owner certificates may change independently of the SDF.
            // A stored neighbour witness is invalid when its generation
            // changes or its waterline crosses the controlling passage.
            auto stamped=[&](const r14::G20OwnerBoundary& hit){
                const auto found=basins_.find(hit.owner);
                return found!=basins_.end()&&found->second.revision==revision&&
                    hit.revision==revision&&found->second.surface_generation==hit.generation;
            };
            auto current=[&](const r14::G20OwnerBoundary& hit,double sill){
                return stamped(hit)&&!dirty_basins_.contains(hit.owner)&&
                    (!std::isfinite(sill)||core_.reservoir(hit.owner).head()<=sill-.01);
            };
            auto& geom=progress.geometry;
            bool stale=false;
            if(geom.unresolved_owner&&!stamped(geom.unresolved_owner->receipt))stale=true;
            const auto check_front=[&](const r14::G20Flood& flood){
                for(const auto& face:flood.owner_frontier)
                    if(face.receipt.usable&&!current(face.receipt,
                        std::numeric_limits<double>::infinity())){stale=true;break;}
            };
            check_front(geom.trial);check_front(geom.open_trial);
            if(geom.parked_frontier)check_front(*geom.parked_frontier);
            if(!progress.spill.done){
                bool clearance_stale=false;
                for(const auto& [peer,faces]:progress.spill.ownership_faces){
                    (void)peer;
                    for(const auto& hit:faces)if(!stamped(hit)){clearance_stale=true;break;}
                }
                if(clearance_stale)progress.spill.reset_exclusive_clearance();
            }
            for(const auto& path:geom.open_paths)
                if(path.receiving_owner&&!current(*path.receiving_owner,path.proof.sill_m))stale=true;
            if(stale){
                geom.discard_owner_bracket();
                progress.wet_routes.clear();progress.wet_contact_cursor=0;
                progress.spill=r14::G20SpillWork{};
                basin.publication_block.reset();
                ++survey_reasons_["g21_owner_front_revision_resume"];
            }
            if(progress.owner_union_target&&!current(*progress.owner_union_target,
                    std::numeric_limits<double>::infinity())){
                progress=r14::G20RuntimeCertificate{};
                progress.forced_formation_seed=basin.anchor+Vec3{0,.008,0};
                progress.owner_recovery=true;
                ++survey_reasons_["g21_owner_union_revision_resume"];
            }
            // At a 1cm unresolved bracket, a known mutually wet connection
            // can request a LOCAL joint remeasurement. Otherwise retry the
            // discrepant lattice with the finer edge proof. The installed
            // curves remain authoritative until the transaction below.
            const bool owner_contact_ready=geom.search.owner_refined();
            bool wet_work_pending=false;
            if(!geom.independent_owner_growth&&owner_contact_ready&&geom.unresolved_owner&&(!progress.owner_recovery||!progress.owner_union_target)){
                if(progress.wet_contact_cut!=geom.owner_contact_cuts){
                    progress.wet_contact_cut=geom.owner_contact_cuts;progress.wet_contact_cursor=0;
                }
                if(basin.publication_block&&basin.publication_block->local_wet_contact){
                    // The demand filter admitted this owner only after a
                    // changed revision, owner generation or actual head.
                    progress.wet_contact_cursor=0;progress.wet_routes.clear();
                    basin.publication_block.reset();
                }
                const auto* witness=progress.wet_contact_cursor<geom.unresolved_witnesses.size()?
                    &geom.unresolved_witnesses[progress.wet_contact_cursor]:nullptr;
                const auto face=witness?witness->face:*geom.unresolved_owner;
                const bool recovered=progress.owner_recovery;
                bool wet=false;
                const auto it=basins_.find(face.receipt.owner);
                if(it!=basins_.end()&&current(face.receipt,std::numeric_limits<double>::infinity())&&
                   face.receipt.usable&&!basin.geometry.virtual_partition&&
                   !g20_merged_patches_.contains(bid)&&!g20_merged_patches_.contains(it->first)){
                    const auto& other=it->second;
                    const auto& target=core_.reservoir(other.id);
                    const double common=std::min(receiver.head(),target.head());
                    const double floor=std::max(basin.bottom_m,other.bottom_m);
                    if(face.known_connection&&common>floor+.004){
                        const double y=common-std::min(.01,(common-floor)*.5);
                        wet=g21_known_wet_line({basin.anchor.x,y,basin.anchor.z},
                            {other.anchor.x,y,other.anchor.z},revision,sample,r14_shared_cache_);
                    }
                    // Near heads are eligible for local wet investigation;
                    // they do not raise the SDF ceiling or force a merge.
                    if(!wet&&common>floor+.004&&
                       (r14::g21_near_equal_heads(receiver.head(),target.head())||recovered||face.known_connection)&&
                       !r14_shared_cache_.pending_budget()&&!r14_shared_cache_.pending_unknown()){
                        auto& work=progress.wet_routes[other.id];
                        const auto state=g21_local_owner_wet(basin,other,face.receipt.target,common,
                            revision,sample,r14_shared_cache_,work,&geom.trial,&face,witness?&witness->local_path:nullptr);
                        wet=state==r14::G21WetState::Connected;
                        wet_work_pending=state==r14::G21WetState::Pending||state==r14::G21WetState::Unknown;
                        ++survey_reasons_[std::string("g21_local_wet_")+r14::g21_wet_state_name(state)];
                    }
                    if(wet&&!wet_work_pending&&!r14_shared_cache_.pending_budget()&&!r14_shared_cache_.pending_unknown()){
                        if(g21_prepare_joint_geometry(progress,basin,other,common,revision)){
                            progress.owner_recovery=true;progress.owner_union_target=face.receipt;
                            basin.publication_block.reset();
                            ++survey_reasons_["g21_owner_partial_union_started"];
                            ++survey_reasons_["g21_joint_multiseed_started"];
                        }else ++survey_reasons_["g21_joint_seed_domain_rejected"];
                    }else if(!wet_work_pending&&!progress.owner_recovery&&
                       !r14_shared_cache_.pending_budget()&&!r14_shared_cache_.pending_unknown()){
                        const auto& bed=basin;
                        const auto found_floor=r14::g20_column_floor(bed.anchor+Vec3{0,.025,0},
                            revision,sample,r14_shared_cache_);
                        if(found_floor&&std::abs(*found_floor-bed.bottom_m)<=.05){
                            RetentionHistory history;history.valid=true;history.current_known=true;
                            history.current_floor=true;history.revision=revision;
                            history.current={bed.anchor.x,*found_floor,bed.anchor.z};
                            auto seed=r14::g20_formation_seed(history,
                                wet?std::nullopt:std::optional<Vec3>(face.receipt.target),
                                revision,sample,r14_shared_cache_,.05);
                            if(!seed&&!r14_shared_cache_.pending_budget()&&!r14_shared_cache_.pending_unknown())
                                seed=r14::g20_formation_seed(history,std::nullopt,revision,sample,r14_shared_cache_,.05);
                            if(seed){
                                auto wet_routes=std::move(progress.wet_routes);
                                progress=r14::G20RuntimeCertificate{};
                                progress.wet_routes=std::move(wet_routes);
                                progress.forced_formation_seed=*seed;progress.owner_recovery=true;
                                basin.publication_block.reset();
                                ++survey_reasons_["g21_owner_partial_lattice_started"];
                            }
                        }
                    }
                }
                // An exhausted local search is not a solid barrier. Give
                // other distinct faces a turn before suspending this receipt.
                if(recovered&&!wet&&!wet_work_pending&&!r14_shared_cache_.pending_budget()&&
                   !r14_shared_cache_.pending_unknown()&&
                   progress.wet_contact_cursor+1<geom.unresolved_witnesses.size()){
                    ++progress.wet_contact_cursor;wet_work_pending=true;
                    ++survey_reasons_["g21_local_wet_next_face"];
                }
            }
            const r14::G20OwnerQuery owners=[&](Vec3 at,double low,double high,double spacing){
                return g21_owner_hits(bid,at,low,high,spacing,revision,
                    progress.owner_union_target?progress.owner_union_target->owner:Id{},
                    geom.independent_owner_growth);
            };
            const auto queries_before=r14_shared_cache_.queries();
            auto survey=progress.tracked(basin.anchor+Vec3{0,.008,0},nullptr,revision,sample,r14_shared_cache_,
                std::numeric_limits<double>::quiet_NaN(),&owners);
            if(g2e_profile_enabled_)
                g2e_profile_.owner_sdf_calls+=r14_shared_cache_.queries()-queries_before;
            // The accepted crest limits incoming water while its mouth
            // is still being proved. The geometry cursor remains live.
            // A terminal but not yet published proof must also hold the
            // limit until installation succeeds.
            basin.g21_pending_external_sill_m=g21_pending_external_crest(survey);
            if(std::isfinite(basin.g21_pending_external_sill_m))
                ++survey_reasons_["g21_r9_pending_external_control:"+bid];
            g20_last_cut_=progress.diagnostic(r14_shared_cache_);
            // The latest search receipt is not the installed owner.
            basin.r14_pending_fronts=survey.pending_fronts;
            basin.r14_rectangle_radius=survey.rectangle_radius;
            basin.r14_sdf_queries=survey.queries;
            basin.r14_cache_hits=survey.cache_hits;
            ++survey_reasons_["r14_retained_owner_resumes"];
            bool early_publication=false;
            if(predictive_turn){
                // G2e2 may use the ordinary publication transaction only
                // for a strictly extended, isolated, closed lower prefix.
                // All other results stay private as in G2e1.
                if(g2e_early_publication_){
                    early_publication=g2e_can_publish(bid,survey,revision,stale,
                        r14_shared_cache_.pending_unknown(),r14_shared_cache_.pending_budget());
                    if(early_publication)++survey_reasons_["g2e_early_publication_eligible"];
                }
                // Keep only the private incremental cursor unless the
                // independent early publication gate also passes. The sole
                // operative update permitted here is a newly witnessed
                // external crest, which limits admission, never raises it.
                // Stop at the first newly measured band or any ambiguity;
                // the original demand path must revalidate before publishing.
                const bool band=survey.domain.capacity.size()>basin.geometry.capacity.size();
                const bool stop=band||survey.certified()||r14_shared_cache_.pending_unknown()||
                    geom.unresolved_owner.has_value()||
                    std::isfinite(basin.g21_pending_external_sill_m)||
                    survey.status=="PENDING_G20_STRUCTURAL_LIMIT"||
                    survey.status=="PENDING_G21_RETENTION_AMBIGUOUS"||
                    survey.status=="PENDING_G20_PARTITION_MIGRATION";
                g2e_windows_.at(bid).spent(stop);
                ++survey_reasons_["g2e_predictive_turn"];
                if(band)++survey_reasons_["g2e_private_band_ready"];
                if(stop)++survey_reasons_["g2e_predictive_stop"];
                if(r14_shared_cache_.pending_unknown())
                    ++survey_reasons_["g2e_predictive_unknown"];
                if(g2e_early_publication_&&band&&!early_publication)
                    ++survey_reasons_["g2e_early_publication_deferred"];
            }
            if(!predictive_turn||early_publication){
            const auto& cert=survey.domain;
            const bool strict_extension=r14_same_retained_prefix(basin.geometry,cert);
            bool same_prefix=cert.capacity.size()==basin.geometry.capacity.size() &&
                cert.slices.size()==basin.geometry.slices.size();
            if(same_prefix){
                for(std::size_t i=0;i<cert.capacity.size();++i)
                    if(cert.capacity[i].head_m!=basin.geometry.capacity[i].head_m ||
                       cert.capacity[i].litres!=basin.geometry.capacity[i].litres)
                        same_prefix=false;
                for(std::size_t i=0;i<cert.slices.size();++i)
                    if(cert.slices[i].centers_xz!=basin.geometry.slices[i].centers_xz)
                        same_prefix=false;
            }
            const bool spill_ready=survey.certified()&&cert.physical_sill&&g20_last_cut_.refined&&
                std::any_of(survey.candidates.begin(),survey.candidates.end(),[&](const r14::SillProof& p){
                    return p.accepted&&p.flow_area_m2>0&&p.flow_width_m>0&&
                        p.candidate<cert.spill_edges.size()&&p.candidate<cert.spill_exits.size()&&
                        p.candidate<cert.spill_paths.size()&&cert.spill_paths[p.candidate].size()>=2&&
                        std::abs(p.sill_m-cert.spill_head_m)<1e-7;
                });
            double retention_top=std::numeric_limits<double>::infinity();
            if(!basin.g21_full_storage_reserved&&spill_ready&&cert.certified()&&cert.capacity.size()>=2){
                std::vector<CapacityPoint> knots;
                for(const auto& point:cert.capacity)knots.push_back({point.head_m,point.litres});
                if(receiver.litres<=Capacity(std::move(knots)).volume_at(cert.spill_head_m))
                    retention_top=cert.spill_head_m;
            }
            bool overlaps_owner=false;
            G20PublicationBlock rejected;rejected.revision=revision;rejected.generation=basin.surface_generation;
            const bool real_receipt=(survey.certified()||(progress.owner_recovery&&survey.retained_certified()))&&cert.certified()&&
                progress.geometry.closed.node_count()>0&&!cert.virtual_partition;
            std::optional<G20OverlapWitness> overlap_witness;
            std::map<Id,G20OverlapWitness> overlap_witnesses;
            if(strict_extension || (survey.certified()&&same_prefix)||real_receipt)for(const auto& [other,owned]:basins_){
                G20OverlapWitness overlap;
                if(other==bid||!g20_domains_overlap(cert,survey.spacing_m,owned.geometry,owned.spacing_m,
                        std::numeric_limits<double>::infinity(),std::numeric_limits<double>::infinity(),&overlap))continue;
                const auto& stored=core_.reservoir(other);
                const bool above=stored.litres>g21_retention_limit(owned,stored);
                // Spill proof includes dry clearance above the operative sill.
                // Those prisms are not retained water ownership. Keep the full
                // overlap veto for dirty/overfull owners; otherwise compare
                // conservative retained ranges. Never shrink either curve.
                double other_top=std::numeric_limits<double>::infinity();
                if(owned.geometry.physical_sill&&
                   !dirty_basins_.contains(other)&&!above)other_top=g21_formation_reservation_top(owned,revision);
                if(!dirty_basins_.contains(other)&&!above&&(std::isfinite(retention_top)||std::isfinite(other_top))&&
                   !g20_domains_overlap(cert,basin.spacing_m,owned.geometry,owned.spacing_m,
                                        retention_top,other_top)){
                    ++survey_reasons_["g21_dry_clearance_overlap_only"];
                    continue;
                }
                overlaps_owner=true;
                if(!overlap_witness)overlap_witness=overlap;
                overlap_witnesses.emplace(other,overlap);
                rejected.blockers.emplace(other,std::make_pair(owned.surface_generation,above));
            }
            if(geom.independent_owner_growth&&(strict_extension||real_receipt)&&!progress.owner_union_target){
                for(const auto& [peer,generation]:g21_prism_growth_blockers(bid,cert,survey.spacing_m,revision)){
                    overlaps_owner=true;
                    rejected.blockers.insert_or_assign(peer,std::make_pair(generation,false));
                }
            }
            if(overlaps_owner)++survey_reasons_["g20_capacity_overlap_pending"];
            bool compatible=(strict_extension || (survey.certified()&&same_prefix));
            // A completed real survey may replace two overlapping receipts
            // only after proving all previously wet columns, an actual
            // submerged connection, and sufficient capacity for both masses.
            // Retain the lower proven exterior sill, never sum old curves.
            std::vector<Id> joined;
            std::set<Id> joint_external_mouths;
            std::vector<TopologyRelease> joint_releases;
            const bool joint=progress.owner_union_target&&static_cast<bool>(progress.geometry.closed.joint_seeds);
            bool replacement=false,proof_pending=wet_work_pending;
            if(joint){
                auto& receipt=progress.joint;
                const Id other=progress.owner_union_target->owner;
                receipt.target=other;receipt.state="INVESTIGATING";receipt.displaced=0;
                if(basins_.contains(other)){
                    const auto& old=basins_.at(other);
                    const auto& mass=core_.reservoir(other);
                    receipt.mass=add_exact(receiver.litres,mass.litres);
                    receipt.capacity=cert.capacity.empty()?0:cert.capacity.back().litres;
                    receipt.retention=0;
                    // Explicit target is part of the transaction even if
                    // the replacement grid only touches its old boundary.
                    rejected.blockers.emplace(other,std::make_pair(old.surface_generation,
                        mass.litres>g21_retention_limit(old,mass)));
                    // Coverage and a positive wet route authorize a provisional
                    // union independently of discovering the next terminal sill.
                    // Existing outlets are classified and preserved below.
                    const bool provisional=survey.retained_certified();
                    if((survey.certified()||provisional)&&real_receipt&&(!cert.physical_sill||spill_ready)){
                        std::vector<CapacityPoint> points;
                        for(const auto& point:cert.capacity)points.push_back({point.head_m,point.litres});
                        const Capacity measured(std::move(points));
                        const Litres limit=cert.physical_sill?measured.volume_at(cert.spill_head_m):measured.maximum();
                        receipt.retention=limit;
                        const double final_head=measured.head(std::min(receipt.mass,limit));
                        receipt.common_head=final_head;
                        const double wet_head=std::min({receiver.head(),mass.head(),final_head});
                        const bool real_lower=cert.physical_sill&&cert.spill_head_m<std::max(receiver.head(),mass.head())-1e-7;
                        bool eligible=true;
                        auto veto=[&](const std::string& reason,bool pending=false){
                            eligible=false;receipt.state=reason;proof_pending=proof_pending||pending;
                        };
                        if(rejected.blockers.size()!=1||dirty_basins_.contains(other)||
                           !current(*progress.owner_union_target,std::numeric_limits<double>::infinity())||
                           basin.revision!=revision||mass.material!=receiver.material||
                           old.geometry.virtual_partition||g20_merged_patches_.contains(other))
                            veto("PARTICIPANT_OR_THIRD_OWNER");
                        if(receipt.mass>limit&&!real_lower)veto("INSUFFICIENT_MEASURED_CAPACITY");
                        const auto anchor=progress.geometry.closed.anchor;
                        for(const auto* p:std::array<const Basin*,2>{&basin,&old}){
                            if(!eligible)break;
                            const auto& r=core_.reservoir(p->id);
                            const double covered_head=real_lower?std::min(r.head(),cert.top_m):r.head();
                            auto& work=progress.joint_coverage[p->id];
                            const bool covered=g21_joint_cover(*p,covered_head,cert,anchor,survey.spacing_m,
                                revision,sample,r14_shared_cache_,work);
                            if(p->id==bid)receipt.coverage_self=work.covered;else receipt.coverage_other=work.covered;
                            if(!covered)veto(std::string(p->id==bid?"SELF_COVERAGE_":"OTHER_COVERAGE_")+work.state,
                                work.state=="PENDING"||work.state=="UNKNOWN");
                        }
                        if(eligible){
                            auto& work=progress.wet_routes[other];
                            const auto focus=work.focus_initialized?work.focus:progress.owner_union_target->target;
                            const auto state=g21_local_owner_wet(basin,old,focus,wet_head,revision,sample,r14_shared_cache_,work);
                            if(state!=r14::G21WetState::Connected)veto(std::string("FINAL_WET_")+r14::g21_wet_state_name(state),
                                state==r14::G21WetState::Pending||state==r14::G21WetState::Unknown);
                        }
                        Basin candidate;
                        if(eligible){
                            candidate=basin;candidate.anchor=anchor;candidate.bottom_m=cert.bottom_m;
                            candidate.spacing_m=survey.spacing_m;candidate.geometry=cert;
                            candidate.r14_outlets=survey.candidates;candidate.g20=g20_last_cut_;
                            candidate.revision=revision;candidate.spill_m=cert.spill_head_m;
                            index_certified_basin(candidate);
                            // The new measured mouths cannot point into a
                            // participant or end inside its own wet body.
                            for(const auto& mouth:survey.candidates){
                                if(!mouth.accepted||mouth.flow_area_m2<=0||mouth.candidate>=cert.spill_paths.size())continue;
                                if(mouth.receiving_owner==bid||mouth.receiving_owner==other){
                                    veto("NEW_INTERNAL_OWNER_MOUTH");break;
                                }
                                const auto internal=g21_joint_internal_mouth(candidate,cert.spill_paths[mouth.candidate],
                                    mouth.flow_y,final_head,revision,sample,r14_shared_cache_);
                                if(!internal){veto("NEW_MOUTH_PROOF_PENDING",true);break;}
                                if(*internal){veto("NEW_INTERNAL_GEOMETRIC_MOUTH");break;}
                            }
                            if(eligible&&cert.physical_sill){
                                for(const auto& path:progress.geometry.open_paths)
                                    if(path.proof.sill_m<cert.spill_head_m-1e-7){
                                        veto("LOWER_EXTERNAL_PATH_UNRESOLVED");break;
                                    }
                            }
                        }
                        progress.joint_internal_mouths.clear();
                        joint_external_mouths.clear();
                        if(eligible){
                            // Retire only mouths positively proven internal.
                            // A still-valid external opening remains attached to
                            // the union and continues to bound later expansion,
                            // even when this survey has no terminal certificate.
                            for(const auto* p:std::array<const Basin*,2>{&basin,&old}){
                                if(!eligible)break;
                                for(const auto& [mouth_id,o]:core_.openings()){
                                    if(o.geometry.source!=p->id)continue;
                                    ++survey_reasons_["g21_joint_old_mouth_scan"];
                                    if(o.geometry.terrain_revision!=revision)continue;
                                    if(!o.geometry.wet_connection_certified||
                                       (p->geometry.physical_sill&&
                                        std::abs(o.geometry.sill_m-p->geometry.spill_head_m)>1e-7)){
                                        veto("OLD_MOUTH_NOT_AUTHORITATIVE");break;
                                    }
                                    const auto path=spill_outlet_paths_.find(mouth_id);
                                    if(path==spill_outlet_paths_.end()){
                                        veto("OLD_MOUTH_PATH_MISSING");break;
                                    }
                                    const auto exterior=certify_spill_path(path->second,
                                        o.geometry.throat.y,revision,sample);
                                    if(exterior!=GeometryState::Free){
                                        veto(exterior==GeometryState::Unknown?
                                            "OLD_MOUTH_PATH_UNKNOWN":"OLD_MOUTH_PATH_BLOCKED",
                                            exterior==GeometryState::Unknown);break;
                                    }
                                    const auto entrance=certify_line(o.geometry.throat,
                                        o.geometry.exit,revision,sample);
                                    if(entrance!=GeometryState::Free){
                                        veto(entrance==GeometryState::Unknown?
                                            "OLD_MOUTH_ENTRANCE_UNKNOWN":"OLD_MOUTH_ENTRANCE_BLOCKED",
                                            entrance==GeometryState::Unknown);break;
                                    }
                                    const auto internal=g21_joint_internal_mouth(candidate,path->second,
                                        o.geometry.throat.y,final_head,revision,sample,r14_shared_cache_);
                                    if(!internal){veto("OLD_MOUTH_PROOF_PENDING",true);break;}
                                    if(*internal){
                                        progress.joint_internal_mouths.insert(mouth_id);
                                        ++survey_reasons_["g21_joint_internal_mouths_proven"];
                                    }
                                    else if(o.geometry.downstream_owner==bid||
                                            o.geometry.downstream_owner==other){
                                        veto("OLD_MOUTH_INTERNAL_DIRECTIONAL_TARGET");break;
                                    }else{
                                        joint_external_mouths.insert(mouth_id);
                                        ++survey_reasons_["g21_joint_external_mouth_proof_attempts"];
                                    }
                                }
                            }
                            receipt.internal_mouths=progress.joint_internal_mouths.size();
                        }
                        if(eligible&&receipt.mass>measured.maximum()){
                            const Litres excess=receipt.mass-measured.maximum();
                            const Litres debit=std::min(excess,receiver.litres);
                            if(!g21_stage_excess(candidate,measured,receipt.mass,bid,debit,revision,sample,relay_occupied,joint_releases)||
                               !g21_stage_excess(candidate,measured,receipt.mass,other,excess-debit,revision,sample,relay_occupied,joint_releases)){
                                g21_cancel_releases(relay_occupied,joint_releases);
                                veto("EXCESS_PLACEMENT_PENDING",true);
                            }else receipt.displaced=excess;
                        }
                        if(eligible){
                            joined.push_back(other);overlaps_owner=false;compatible=true;replacement=true;
                            receipt.provisional=!cert.physical_sill;
                            receipt.state="CERTIFIED";++survey_reasons_[receipt.provisional?
                                "g21_joint_provisional_transaction":"g21_joint_transaction_certified"];
                        }else ++survey_reasons_["g21_joint_"+receipt.state];
                    }else if(survey.certified())receipt.state="TERMINAL_CERTIFICATE_INSUFFICIENT";
                }else receipt.state="TARGET_MISSING";
                // Do not let a partial combined curve publish or consume
                // either participant. No immutable refusal while real work
                // (coverage, SDF or placement) remains resumable.
                if(!replacement){compatible=false;overlaps_owner=true;}
            }else if(!geom.independent_owner_growth&&real_receipt&&(overlaps_owner||progress.owner_recovery)&&
               (!cert.physical_sill||spill_ready)&&!basin.geometry.virtual_partition&&
               !g20_merged_patches_.contains(bid)&&basin.revision==revision){
                std::vector<CapacityPoint> points;
                for(const auto& point:cert.capacity)points.push_back({point.head_m,point.litres});
                const Capacity measured(std::move(points));
                const Litres limit=cert.physical_sill?measured.volume_at(cert.spill_head_m):measured.maximum();
                Litres total=receiver.litres;
                bool eligible=true;
                for(const auto& [other,stamp]:rejected.blockers){
                    const auto& old=basins_.at(other);
                    const auto& mass=core_.reservoir(other);
                    if(stamp.second||dirty_basins_.contains(other)||old.revision!=revision||
                       old.geometry.virtual_partition||g20_merged_patches_.contains(other)||
                       mass.material!=receiver.material||
                       (old.geometry.physical_sill&&(!cert.physical_sill||
                        cert.spill_head_m>old.geometry.spill_head_m+1e-7||
                        !std::isfinite(g21_formation_retention_top(old,revision))))){
                        eligible=false;break;
                    }
                    total=add_exact(total,mass.litres);
                    joined.push_back(other);
                }
                const Vec3 anchor=progress.geometry.closed.anchor;
                if(progress.owner_union_target&&std::find(joined.begin(),joined.end(),progress.owner_union_target->owner)==joined.end())eligible=false;
                if(eligible&&total<=limit){
                    eligible=g21_wet_domain_covered(basin,receiver.head(),cert,anchor,survey.spacing_m,
                        revision,sample,r14_shared_cache_);
                    const double new_head=measured.head(total);
                    for(const auto& other:joined){
                        if(!eligible)break;
                        const auto& old=basins_.at(other);
                        const auto& mass=core_.reservoir(other);
                        const double head=std::min({receiver.head(),mass.head(),new_head});
                        const double floor=std::max(basin.bottom_m,old.bottom_m);
                        if(head<=floor+.004){eligible=false;break;}
                        const double y=head-std::min(.01,(head-floor)*.5);
                        eligible=g21_wet_domain_covered(old,mass.head(),cert,anchor,survey.spacing_m,
                            revision,sample,r14_shared_cache_);
                        if(!eligible)break;
                        eligible=g21_known_wet_line({basin.anchor.x,y,basin.anchor.z},
                            {old.anchor.x,y,old.anchor.z},revision,sample,r14_shared_cache_);
                        if(!eligible&&!r14_shared_cache_.pending_budget()&&!r14_shared_cache_.pending_unknown()){
                            auto& work=progress.wet_routes[other];
                            const auto focus=work.focus_initialized?work.focus:overlap_witnesses.at(other).owner;
                            const auto state=g21_local_owner_wet(basin,old,focus,head,revision,sample,
                                r14_shared_cache_,work);
                            eligible=state==r14::G21WetState::Connected;
                            proof_pending=proof_pending||state==r14::G21WetState::Pending||state==r14::G21WetState::Unknown;
                            ++survey_reasons_[std::string("g21_final_wet_")+r14::g21_wet_state_name(state)];
                        }
                    }
                    if(eligible){
                        overlaps_owner=false;compatible=true;replacement=true;
                        ++survey_reasons_[joined.empty()?"g21_owner_recertified_disjoint":"g21_owner_wet_union_proved"];
                    }
                }else eligible=false;
                if(!eligible){
                    joined.clear();
                    proof_pending=proof_pending||r14_shared_cache_.pending_budget()||r14_shared_cache_.pending_unknown();
                }
            }
            // An immutable terminal overlap may be a shifted-lattice false
            // intersection. Restart once from the actual old bed aligned
            // with the blocking lattice (or its own bed with finer edges).
            // The old operative geometry and mass remain authoritative.
            bool restarted=false;
            if(!geom.independent_owner_growth&&real_receipt&&overlaps_owner&&!proof_pending&&!progress.owner_recovery&&
               overlap_witness&&progress.geometry.closed.node_count()<=512&&
               !basin.geometry.virtual_partition&&basin.revision==revision){
                const auto& other=basins_.at(rejected.blockers.begin()->first);
                if(other.revision==revision&&!dirty_basins_.contains(other.id)&&
                   core_.reservoir(other.id).material==receiver.material&&
                   std::abs(other.spacing_m-r14::g20_horizontal_spacing)<1e-8){
                    const auto floor=r14::g20_column_floor(basin.anchor+Vec3{0,.025,0},
                        revision,sample,r14_shared_cache_);
                    if(floor&&std::abs(*floor-basin.bottom_m)<=.05){
                        RetentionHistory history;history.valid=true;history.current_known=true;
                        history.current_floor=true;history.revision=revision;
                        history.current={basin.anchor.x,*floor,basin.anchor.z};
                        auto seed=r14::g20_formation_seed(history,std::optional<Vec3>(overlap_witness->owner),
                            revision,sample,r14_shared_cache_,.05);
                        if(!seed&&!r14_shared_cache_.pending_budget()&&!r14_shared_cache_.pending_unknown())
                            seed=r14::g20_formation_seed(history,std::nullopt,revision,sample,r14_shared_cache_,.05);
                        if(seed){
                            progress=r14::G20RuntimeCertificate{};progress.revision=revision;
                            progress.forced_formation_seed=*seed;progress.owner_recovery=true;
                            basin.publication_block.reset();restarted=true;
                            ++survey_reasons_["g21_owner_lattice_recertification_started"];
                        }
                    }
                    proof_pending=r14_shared_cache_.pending_budget()||r14_shared_cache_.pending_unknown();
                }
            }
            progress.wet_diagnostic(g20_last_cut_);
            progress.joint_diagnostic(g20_last_cut_);
            std::map<Id,std::uint64_t> partition_blockers;
            if(geom.independent_owner_growth&&!joint&&overlaps_owner)
                for(const auto& [peer,stamp]:rejected.blockers)partition_blockers.emplace(peer,stamp.first);
            const bool partition_retry=!restarted&&!partition_blockers.empty()&&
                g21_retry_exclusive_publication(bid,progress,partition_blockers,survey.certified());
            if(partition_retry){
                basin.publication_block.reset();
                basin.r14_status="PENDING_G21_PARTITION_REMEASURE";
                basin.g20=progress.diagnostic(r14_shared_cache_);
                basin.g20.state=basin.r14_status;
                basin.g20.physical_sill=basin.geometry.physical_sill;
                basin.g20.physical_sill_m=basin.geometry.physical_sill?basin.geometry.spill_head_m:0;
                basin.g20.certified_top_m=basin.geometry.top_m;
                basin.g20.capacity_litres=receiver.capacity.maximum();
            }else if(restarted){
                basin.r14_status="PENDING_G20_OWNER_RECERTIFICATION";
                basin.g20.state=basin.r14_status;
            }else if(!overlaps_owner && (survey.retained_certified()||survey.certified()) && cert.certified() &&
               compatible && (!progress.owner_recovery||replacement) && (!cert.physical_sill||spill_ready) &&
               (cert.capacity.back().litres>=receiver.litres||(joint&&replacement&&!joint_releases.empty()))){
                std::vector<CapacityPoint> knots;
                for(const auto& point:cert.capacity)knots.push_back({point.head_m,point.litres});
                const Capacity capacity(std::move(knots));
                if(joint){
                    g21_commit_releases(joint_releases,result);
                    std::vector<Id> retained_outlets;
                    for(const auto& [mouth,outlet]:core_.openings()){
                        if(outlet.geometry.source!=bid)continue;
                        if(joint_external_mouths.contains(mouth)){
                            retained_outlets.push_back(mouth);continue;
                        }
                        core_.close_opening(mouth);spill_outlet_paths_.erase(mouth);
                    }
                    basin.outlets=std::move(retained_outlets);
                    g21_joined_internal_mouths_.insert(progress.joint_internal_mouths.begin(),progress.joint_internal_mouths.end());
                    progress.joint.state="COMMITTED";progress.joint_diagnostic(g20_last_cut_);
                    progress.joint=*g20_last_cut_.joint;
                    // All original wet domains are now covered by the installed
                    // prefix. Continue that graph without importing retired seeds.
                    progress.geometry.closed.joint_seeds.reset();
                    progress.joint_coverage.clear();
                }
                // The same authoritative transaction publishes early or
                // on saturation. No speculative mass, transfer or head.
                if(early_publication){
                    require(strict_extension&&!joint&&!replacement&&joined.empty()&&
                        joint_releases.empty()&&!survey.certified()&&!cert.physical_sill&&
                        capacity.head(receiver.litres)==receiver.head(),
                        "G2e early publication must preserve prefix and wet head");
                    ++survey_reasons_["g2e_early_publication_committed"];
                    if(g2e_profile_enabled_)
                        ++g2e_owner_profiles_[{bid,revision}].publications;
                    survey_reasons_["g2e_early_headroom_litres"]+=
                        static_cast<std::uint64_t>(receiver.capacity.maximum()-receiver.litres);
                    survey_reasons_["g2e_early_capacity_added_litres"]+=
                        static_cast<std::uint64_t>(capacity.maximum()-receiver.capacity.maximum());
                }
                {
                    rf::Tx event("RF22D_CAPACITY");
                    event.args(tick_,revision);
                    event.r('B',core_.reservoir(bid));
                    core_.revise_capacity(bid,capacity,revision);
                    event.r('A',core_.reservoir(bid));
                }
                for(const auto& donor:joined){
                    const auto& old=basins_.at(donor);
                    std::vector<Id> donor_openings;
                    for(const auto& [mouth,outlet]:core_.openings())
                        if(outlet.geometry.source==donor)donor_openings.push_back(mouth);
                    std::set<Id> preserved_donor_mouths;
                    for(const auto& mouth:donor_openings)
                        if(joint_external_mouths.contains(mouth))preserved_donor_mouths.insert(mouth);
                    survey_reasons_["g21_joint_external_mouths_preserved"]+=preserved_donor_mouths.size();
                    core_.merge_finite_owners(bid,donor,capacity,revision,preserved_donor_mouths);
                    basin.outlets.insert(basin.outlets.end(),preserved_donor_mouths.begin(),
                        preserved_donor_mouths.end());
                    g20_accumulate_provenance(bid,donor);
                    for(std::size_t i=0;i<basin.g20_intake_attempts.size();++i)
                        basin.g20_intake_attempts[i]+=old.g20_intake_attempts[i];
                    basin.g20_intake_queries+=old.g20_intake_queries;
                    basin.relay_litres=add_exact(basin.relay_litres,old.relay_litres);
                    basin.relay_retained_litres=add_exact(basin.relay_retained_litres,old.relay_retained_litres);
                    basin.relay_count+=old.relay_count;basin.relay_partial_count+=old.relay_partial_count;
                    basin.relay_attempts+=old.relay_attempts;basin.relay_sdf_queries+=old.relay_sdf_queries;
                    basin.relay_occupancy_cache_hits+=old.relay_occupancy_cache_hits;
                    basin.relay_geometry_cache_hits+=old.relay_geometry_cache_hits;
                    basin.relay_external_cache_hits+=old.relay_external_cache_hits;
                    retired_basins_[bid].push_back(old);
                    if(auto history=retired_basins_.find(donor);history!=retired_basins_.end()){
                        auto& target=retired_basins_[bid];
                        target.insert(target.end(),history->second.begin(),history->second.end());
                        retired_basins_.erase(history);
                    }
                    for(const auto& mouth:donor_openings)
                        if(!preserved_donor_mouths.contains(mouth))spill_outlet_paths_.erase(mouth);
                    g20_remove_interfaces(donor);
                    basins_.erase(donor);g20_owner_progress_.erase(donor);
                    failed_remap_revision_.erase(donor);unknown_remap_retry_.erase(donor);
                    for(auto it=r14_pending_owner_.begin();it!=r14_pending_owner_.end();){
                        if(it->second==donor)it=r14_pending_owner_.erase(it);else ++it;
                    }
                    ++survey_reasons_["g21_owner_wet_union_committed"];
                }
                if(replacement){
                    progress.owner_recovery=false;progress.owner_union_target.reset();
                    basin.anchor=progress.geometry.closed.anchor;
                    basin.bottom_m=cert.bottom_m;basin.spacing_m=survey.spacing_m;
                    basin.r14_bed_m=survey.bed.bottom_m;basin.r14_bed_reason=survey.bed.reason;
                }
                basin.g20=g20_last_cut_;
                basin.r14_status=survey.status;
                basin.publication_block.reset();
                basin.geometry=cert;
                basin.spill_m=cert.spill_head_m;
                basin.r14_outlets=survey.candidates;
                basin.g21_pending_external_sill_m=survey.certified()?
                    std::numeric_limits<double>::infinity():g21_pending_external_crest(survey);
                basin.revision=revision;
                index_certified_basin(basin);
                if(joint){
                    // Incoming directional references remain resolvable
                    // after retiring a donor. Geometry did not change.
                    for(const auto& donor:joined){
                        std::vector<Opening> incoming;
                        for(const auto& [id,o]:core_.openings()){
                            (void)id;
                            if(o.geometry.downstream_owner==donor&&o.geometry.source!=bid&&
                               !dirty_basins_.contains(o.geometry.source)&&
                               o.state!=OutletState::Sealed&&o.state!=OutletState::Unknown&&
                               o.geometry.terrain_revision==revision)incoming.push_back(o.geometry);
                        }
                        for(auto& o:incoming){
                            o.downstream_owner=bid;core_.recertify_opening(o);
                            if(auto source=basins_.find(o.source);source!=basins_.end())
                                for(auto& proof:source->second.r14_outlets)
                                    if(proof.receiving_owner==donor){
                                        proof.receiving_owner=bid;proof.receiving_generation=basin.surface_generation;
                                        proof.receiving_revision=revision;proof.receiving_head_m=core_.reservoir(bid).head();
                                    }
                        }
                    }
                    ++survey_reasons_["g21_joint_atomic_union"];
                }
                g20_queue_interfaces(bid);
                if(geom.independent_owner_growth){
                    g21_publish_partition_contacts(bid,progress,revision);
                    geom.exclusive_checkpoint.reset();
                    progress.exclusive_cut_retry_generations.clear();
                }
                if(strict_extension){
                    ++survey_reasons_["r14_retained_owner_capacity_extended"];
                    if(geom.independent_owner_growth&&geom.independent_contact_seen){
                        ++survey_reasons_["g21_independent_owner_capacity_extended"];
                        ++survey_reasons_["g21_r9_independent_publication:"+bid];
                        if(std::any_of(survey.candidates.begin(),survey.candidates.end(),
                            [](const r14::SillProof& p){return p.accepted&&p.receiving_owner.empty();}))
                            ++survey_reasons_["g21_r9_independent_publication_external_candidate:"+bid];
                    }
                }
                if(survey.certified()){
                    const bool spill=cert.physical_sill&&!cert.spill_edges.empty();
                    install_lips(bid,basin,cert,spill,!cert.open_boundary);
                    // Any newly certified physical sill can lower the
                    // operative capacity, including a terminal certificate
                    // reached after a provisional union on an earlier turn.
                    // Reconcile stored mass at every certified publication.
                    g21_schedule_remap(bid);
                    ++survey_reasons_["r14_retained_owner_upgraded"];
                    if(spill)g21_save_spill_resume(bid,std::move(progress));
                    g20_owner_progress_.erase(bid);
                    for(auto it=r14_pending_owner_.begin();it!=r14_pending_owner_.end();){
                        if(it->second==bid)it=r14_pending_owner_.erase(it);else ++it;
                    }
                }
            }else{
                if(cert.capacity.size()>basin.geometry.capacity.size())
                    ++survey_reasons_["r14_retained_prefix_not_compatible"];
                basin.r14_status=survey.status;
                if(survey.certified()){
                    basin.r14_status=overlaps_owner?"PENDING_G20_RETAINED_OVERLAP":
                        !compatible?"PENDING_G20_PREFIX_CONFLICT":
                        cert.physical_sill&&!spill_ready?"PENDING_G20_MOUTH_INSTALLATION":
                        "PENDING_G20_PUBLICATION";
                    // An immutable rejected receipt cannot improve on a timer.
                    // Revisit on revision or implicated geometry/overfull change.
                    if(!proof_pending){
                        if(joint){
                            rejected.local_wet_contact=true;
                            for(const auto& [id,stamp]:rejected.blockers){
                                (void)stamp;rejected.blocker_heads[id]=core_.reservoir(id).head();
                            }
                        }
                        basin.publication_block=std::move(rejected);
                    }
                }else if(geom.independent_owner_growth&&overlaps_owner&&!partition_blockers.empty()){
                    // An already-owned lower prefix cannot be clipped or
                    // revoked on a speculative receipt. Leave explicit debt
                    // until an implicated owner's geometry changes.
                    basin.r14_status="PENDING_G21_PARTITION_PREFIX_CONFLICT";
                    if(!proof_pending)basin.publication_block=std::move(rejected);
                }else if(survey.status=="PENDING_G20_STRUCTURAL_LIMIT"){
                    basin.publication_block=std::move(rejected);
                }else if((owner_contact_ready||progress.owner_recovery)&&
                         progress.geometry.search.owner_refined()&&progress.geometry.unresolved_owner&&
                         !proof_pending&&!r14_shared_cache_.pending_budget()&&!r14_shared_cache_.pending_unknown()){
                    // A newly refined contact must receive one resolution
                    // turn before its immutable refusal can be suspended.
                    auto remember_blocker=[&](const r14::G20OwnerBoundary& hit){
                        if(auto blocker=basins_.find(hit.owner);blocker!=basins_.end()){
                            const auto& stored=core_.reservoir(hit.owner);
                            rejected.blockers[hit.owner]={blocker->second.surface_generation,
                                stored.litres>g21_retention_limit(blocker->second,stored)};
                            rejected.blocker_heads[hit.owner]=stored.head();
                        }
                    };
                    remember_blocker(progress.geometry.unresolved_owner->receipt);
                    for(const auto& witness:progress.geometry.unresolved_witnesses)
                        remember_blocker(witness.face.receipt);
                    rejected.local_wet_contact=true;
                    if(!rejected.blockers.empty())basin.publication_block=std::move(rejected);
                }
                if(wet_work_pending)basin.r14_status="PENDING_G21_LOCAL_WET_WORK";
                else if(progress.geometry.search.owner_refined()&&!progress.wet_routes.empty()&&
                    progress.wet_routes.begin()->second.route.state==r14::G21WetState::Frontier)
                    basin.r14_status="PENDING_G21_LOCAL_WET_FRONTIER";
                basin.g20=g20_last_cut_;
                basin.g20.state=basin.r14_status;
                basin.g20.physical_sill=basin.geometry.physical_sill;
                basin.g20.physical_sill_m=basin.geometry.physical_sill?basin.geometry.spill_head_m:0;
                basin.g20.certified_top_m=basin.geometry.top_m;
                basin.g20.capacity_litres=receiver.capacity.maximum();
            }
            }
            }
        }
        mark_absorber_phase(result.owner_turn_ms);
        const auto remap_started=Clock::now();
        g21_remap_excess(revision,sample,result,relay_occupied);
        g21_process_prism_migrations(revision,sample);
        result.remap_ms=std::chrono::duration<double,std::milli>(
            Clock::now()-remap_started).count();
        absorber_phase_started=Clock::now();
        result.relay_index_builds=relay_occupied.builds();
        result.remap_pending=g21_remap_queue_.size();
        // No reader uses the cycle index after this boundary. Consolidation
        // and the next MotionCore step may change the moving set freely.
        // Clean topology-only history for owners that were wholly absorbed
        // or coalesced. No lifetime accumulation with total emissions.
        if(confirmed_departure_.size()>core_.parcels().size()+32){
            std::set<std::uint64_t> live;
            for(const auto& p:core_.parcels())live.insert(p.id);
            for(auto it=confirmed_departure_.begin();
                it!=confirmed_departure_.end();){
                if(!live.contains(*it))it=confirmed_departure_.erase(it);
                else ++it;
            }
        }
        // A bounded local consolidation follows actual transport and
        // receiver absorption. It never creates a new mass owner or executes
        // when there are no mobile parcels.
        const auto absorbed_at=Clock::now();
        mark_absorber_phase(result.owner_turn_ms);
        const bool schedule_consolidate=core_.parcels().size()>1 &&
           (core_.parcels().size()>=160 || tick_%2==0);
        if(schedule_consolidate)
            consolidate_local(revision,sample,result);
        const auto consolidated_at=Clock::now();
        result.motion_ms=std::chrono::duration<double,std::milli>(
            motion_done-started).count()-physical_interface_ms;
        result.absorber_ms=std::chrono::duration<double,std::milli>(
            absorbed_at-motion_done).count();
        result.consolidate_ms=std::chrono::duration<double,std::milli>(
            consolidated_at-absorbed_at).count();
        if(g2c_profile_enabled_){
            ++g2c_consolidate_profile_.ticks;
            if(schedule_consolidate)++g2c_consolidate_profile_.scheduled;
            g2c_consolidate_profile_.attempts+=result.coalesce_attempts;
            g2c_consolidate_profile_.accepted+=result.coalesced;
            g2c_consolidate_profile_.splits+=result.subdivided;
            g2c_consolidate_profile_.elapsed_ms+=result.consolidate_ms;
        }
        ++tick_;
        simulated_seconds_+=dt;
        result.basin_count=basins_.size();
        result.parcel_count=core_.parcels().size();
        result.ledger_exact=core_.audit("hydro:water").exact()&&
                            core_.audit("hydro:lava").exact();
        result.relay_external_ms=relay_geometry_cache_.external_ms();
        result.relay_geometry_lookup_ms=relay_geometry_cache_.lookup_ms();
        result.relay_geometry_proof_ms=relay_geometry_cache_.proof_ms();
        result.relay_external_lookup_ms=relay_geometry_cache_.external_lookup_ms();
        result.relay_external_proof_ms=relay_geometry_cache_.external_proof_ms();
        if(g2e_enabled_||g2e_profile_enabled_)g2e_observe_capacity(revision,dt);
        if(g2e_profile_enabled_){
            auto& p=g2e_profile_;
            for(auto& [key,op]:g2e_owner_profiles_){
                (void)key;
                op.max_wait_ticks=std::max(op.max_wait_ticks,op.wait_ticks);
            }
            ++p.ticks;p.parcel_ticks+=core_.parcels().size();
            for(const auto& parcel:core_.parcels())
                p.mobile_litre_ticks+=static_cast<std::uint64_t>(parcel.litres);
            p.emitted_litres+=static_cast<std::uint64_t>(result.motion.emission.emitted_litres);
            p.absorbed_litres+=static_cast<std::uint64_t>(result.absorbed_litres);
            p.relay_litres+=static_cast<std::uint64_t>(result.relayed_litres);
            p.motion_ms+=result.motion_ms;p.owner_turn_ms+=result.owner_turn_ms;
            p.intake_ms+=result.intake_contact_ms;
            auto total=[&](const char* key){
                const auto it=survey_reasons_.find(key);
                return it==survey_reasons_.end()?std::uint64_t{0}:it->second;
            };
            p.predictive_turns=total("g2e_predictive_turn");
            p.private_bands=total("g2e_private_band_ready");
            p.early_eligible=total("g2e_early_publication_eligible");
            p.early_deferred=total("g2e_early_publication_deferred");
            p.early_publications=total("g2e_early_publication_committed");
            p.added_capacity_litres=total("g2e_early_capacity_added_litres");
            p.prior_headroom_litres=total("g2e_early_headroom_litres");
        }
        if(g2b_profile_enabled_)
            g2b_profile_.observe(result,core_.parcels(),motion_,
                                 confirmed_departure_,revision,schedule_consolidate);
        result.total_ms=std::chrono::duration<double,std::milli>(
            Clock::now()-started).count();
        if(g2b_profile_enabled_)g2b_profile_.step_ms+=result.total_ms;
        if(g2e_profile_enabled_)g2e_profile_.step_ms+=result.total_ms;
        if(g2f_profile_enabled_){
            auto& p=g2f_profile_;
            ++p.ticks;p.parcel_ticks+=core_.parcels().size();
            for(const auto& parcel:core_.parcels())p.mobile_litre_ticks+=static_cast<std::uint64_t>(parcel.litres);
            p.emitted_litres+=static_cast<std::uint64_t>(result.motion.emission.emitted_litres);
            p.absorbed_litres+=static_cast<std::uint64_t>(result.absorbed_litres);
            p.relay_litres+=static_cast<std::uint64_t>(result.relayed_litres);
            p.step_ms+=result.total_ms;p.absorber_ms+=result.absorber_parcels_ms;p.contact_ms+=result.intake_contact_ms;
        }
        if(auto* t=rf::trace();t&&t->live()){
            const auto rf_started=rf::Clock::now();
            try{
                const bool detailed=tick_%20==0;
                core_.rf_census(detailed);
                // Per-tick observations of persistent blocked contacts.
                // No new SDF queries and no feedback into retention or motion.
                for(const auto& p:core_.parcels()){
                    const auto it=motion_.states().find(p.id);
                    if(it==motion_.states().end())continue;
                    const auto& st=it->second;
                    if(st.blocked_contact_ticks<40)continue;
                    const auto& h=st.retention;
                    rf::witness("RF22_BLOCKED",p,tick_,revision,
                        st.blocked_contact_ticks,st.quiet_contact_ticks,
                        st.realized_transport_mps,static_cast<int>(st.phase),
                        st.supported,h.current_known,h.current_floor,h.age_s,
                        h.revision,rf::token(h.reason),st.split_lineage_id);
                }
                std::ostringstream row;row<<std::setprecision(17)<<simulated_seconds_<<'|'<<revision<<'|'<<result.total_ms<<'|'<<result.motion_ms<<'|'<<result.absorber_ms<<'|'<<result.consolidate_ms<<'|'<<result.interface_ms<<'|'<<result.owner_turn_ms<<'|'<<result.intake_contact_ms<<'|'<<result.relay_ms<<'|'<<result.motion.sdf_queries<<'|'<<result.motion.sdf_cache_hits<<'|'<<result.motion.collisions<<'|'<<result.motion.blocked_contacts<<'|'<<result.motion.emission.emitted_litres<<'|'<<result.absorbed_litres<<'|'<<result.relayed_litres<<'|'<<result.coalesced<<'|'<<result.subdivided<<'|'<<result.ledger_exact;
                t->emit("K",row.str());
                if(detailed){
                    for(const auto& p:core_.parcels()){
                        const auto it=motion_.states().find(p.id);
                        if(it==motion_.states().end())continue;
                        const auto& st=it->second;const auto& h=st.retention;
                        std::ostringstream a;a<<std::setprecision(17)<<p.id<<'|'<<static_cast<int>(st.phase)<<'|'<<st.supported<<'|'<<st.blocked_contact_ticks<<'|'<<st.quiet_contact_ticks<<'|'<<st.realized_transport_mps<<'|'<<h.current_known<<'|'<<h.current_floor<<'|'<<h.age_s<<'|'<<h.resets<<'|'<<h.revision<<'|'<<h.reason<<'|'<<h.last_reset_reason<<'|'<<h.minimum.x<<'|'<<h.minimum.y<<'|'<<h.minimum.z<<'|'<<h.current.x<<'|'<<h.current.y<<'|'<<h.current.z<<'|'<<st.split_lineage_id<<'|'<<confirmed_departure_.contains(p.id);
                        t->emit("S",a.str());
                    }
                    for(const auto& [id,o]:core_.openings()){
                        std::ostringstream a;a<<rf::token(id)<<'|'<<rf::token(o.geometry.source)<<'|'<<static_cast<int>(o.state)<<'|'<<o.emitted_litres<<'|'<<o.emitted_parcels<<'|'<<o.relay_litres<<'|'<<o.relayed_parcels<<'|'<<o.topology_remap_litres<<'|'<<o.geometry.target_parcel_litres<<'|'<<o.fraction_litres<<'|'<<o.geometry.emission_witness.version<<'|'<<rf::token(o.seal_reason);
                        t->emit("O",a.str());
                    }
                    for(const auto& [id,basin]:basins_){
                        const auto& own=core_.reservoir(id);
                        std::ostringstream a;a<<std::setprecision(17)<<rf::token(id)<<'|'<<basin.revision<<'|'<<basin.surface_generation<<'|'<<own.litres<<'|'<<g21_admission_limit(basin,own)<<'|'<<own.head()<<'|'<<basin.bottom_m<<'|'<<basin.anchor.x<<'|'<<basin.anchor.y<<'|'<<basin.anchor.z<<'|'<<rf::token(basin.r14_status);
                        t->emit("B",a.str());
                    }
                }
            }catch(...){t->failed=true;}
            t->overhead_ns+=rf::ns(rf_started);
            if(tick_%200==0)t->flush_window();
        }
        rf_step.finish();
        return result;
    }
private:
    void g2e_profile_mark(const Id& id,unsigned bit){
        auto& bits=g2e_profile_owner_bits_[id];
        const unsigned before=bits;
        bits|=bit;
        if((before&3u)!=3u&&(bits&3u)==3u)++g2e_profile_.matched_owner_revisions;
        if((before&5u)!=5u&&(bits&5u)==5u)++g2e_profile_.fair_matched_owner_revisions;
    }
    // Only ordinary independent retained prefixes; no joint recovery,
    // virtual partitions, known controls, pending crest or dirty owners.
    bool g2e_owner_eligible(const Id& id,std::uint64_t rev)const{
        const auto b=basins_.find(id);
        const auto p=g20_owner_progress_.find(id);
        if(b==basins_.end()||p==g20_owner_progress_.end()||
           dirty_basins_.contains(id)||g20_merged_patches_.contains(id)||
           g21_spill_resume_.contains(id))return false;
        const auto& basin=b->second;const auto& progress=p->second;
        const auto& owner=core_.reservoir(id);
        return basin.revision==rev&&progress.revision==rev&&owner.terrain_revision==rev&&
            owner.kind==ReservoirKind::Finite&&owner.litres>0&&basin.geometry.certified()&&
            !basin.geometry.virtual_partition&&!basin.publication_block&&
            basin.outlets.empty()&&!g21_has_retention_sill(basin)&&
            !std::isfinite(g21_external_admission_top(basin))&&
            !progress.owner_recovery&&!progress.owner_union_target&&!progress.finite_ceiling&&
            progress.geometry.independent_owner_growth&&!progress.geometry.unresolved_owner&&
            progress.geometry.retained.capacity.size()<=basin.geometry.capacity.size();
    }
    // A deliberately narrow first early-publication gate. No work from
    // this predicate: no SDF reads, peer negotiation, or topology mutation.
    // A measured lower band is not permission to publish a terminal sill.
    bool g2e_can_publish(const Id& id,const r14::SurveyResult& survey,
                        std::uint64_t rev,bool stale,bool unknown,bool budget)const{
        const auto b=basins_.find(id);
        const auto p=g20_owner_progress_.find(id);
        const auto w=g2e_windows_.find(id);
        if(stale||unknown||budget||b==basins_.end()||p==g20_owner_progress_.end()||
           w==g2e_windows_.end()||dirty_basins_.contains(id)||
           g20_merged_patches_.contains(id)||g21_spill_resume_.contains(id))return false;
        const auto& basin=b->second;const auto& progress=p->second;
        const auto& geom=progress.geometry;const auto& owner=core_.reservoir(id);
        const auto& cert=survey.domain;
        if(!w->second.ready(rev,basin.surface_generation,g21_admission_limit(basin,owner),owner.litres)||
           owner.litres<=w->second.last_litres||
           owner.kind!=ReservoirKind::Finite||owner.terrain_revision!=rev||
           basin.revision!=rev||progress.revision!=rev||survey.revision!=rev||
           geom.revision!=rev||!basin.geometry.certified()||
           !basin.g21_full_storage_reserved||basin.geometry.virtual_partition||
           basin.publication_block||!basin.outlets.empty()||g21_has_retention_sill(basin)||
           std::isfinite(g21_external_admission_top(basin))||
           progress.owner_recovery||progress.owner_union_target||progress.finite_ceiling||
           !geom.independent_owner_growth||geom.independent_contact_seen||
           geom.unresolved_owner||!geom.unresolved_witnesses.empty()||
           geom.retention_ambiguous||geom.closed.tiled||geom.closed.joint_seeds||
           !progress.spill.ownership_faces.empty()||
           geom.closed.node_count()==0)return false;
        if(survey.status!="PENDING_G20_DEMAND"||!survey.retained_certified()||
           !cert.certified()||cert.virtual_partition||cert.physical_sill||cert.open_boundary||
           !cert.virtual_faces.empty()||!survey.candidates.empty()||
           !cert.spill_edges.empty()||!cert.spill_paths.empty()||
           cert.bottom_m!=basin.geometry.bottom_m||
           survey.spacing_m!=basin.spacing_m||
           geom.closed.anchor.x!=basin.anchor.x||geom.closed.anchor.z!=basin.anchor.z||
           !r14_same_retained_prefix(basin.geometry,cert)||
           cert.top_m<=basin.geometry.top_m||
           cert.top_m-basin.geometry.top_m>.25+1e-9||
           cert.capacity.back().litres<=owner.capacity.maximum())return false;
        // Exact (not tolerance-based) knots and footprint metadata for all
        // formerly installed bands; new head must be exactly unchanged.
        for(std::size_t i=0;i<basin.geometry.capacity.size();++i)
            if(cert.capacity[i].head_m!=basin.geometry.capacity[i].head_m||
               cert.capacity[i].litres!=basin.geometry.capacity[i].litres)return false;
        for(std::size_t i=0;i<basin.geometry.slices.size();++i)
            if(cert.slices[i].head!=basin.geometry.slices[i].head||
               cert.slices[i].connected_volume!=basin.geometry.slices[i].connected_volume)
                return false;
        std::vector<CapacityPoint> knots;
        for(const auto& k:cert.capacity)knots.push_back({k.head_m,k.litres});
        const Capacity capacity(std::move(knots));
        if(capacity.head(owner.litres)!=owner.head())return false;
        const auto box=g21_prism_box(cert,survey.spacing_m);
        if(!box)return false;
        // Do not start negotiating a boundary solely because of forecast.
        // The normal path remains responsible for all neighbour cases.
        if(auto planes=g21_prism_planes_.find(id);
           planes!=g21_prism_planes_.end()&&!planes->second.empty())return false;
        for(const auto& peer:g21_prism_local(*box,2*survey.spacing_m))
            if(peer!=id)return false;
        for(const auto& [peer,other]:basins_){
            if(peer==id)continue;
            if(other.revision!=rev||dirty_basins_.contains(peer))return false;
            const auto foreign=g21_prism_box(other);
            if(!foreign||g21_prism_overlap(*box,*foreign)||
               g20_domains_overlap(cert,survey.spacing_m,other.geometry,other.spacing_m))
                return false;
        }
        return true;
    }
    void g2e_observe_capacity(std::uint64_t rev,double dt){
        for(auto it=g2e_windows_.begin();it!=g2e_windows_.end();){
            if(!g2e_owner_eligible(it->first,rev))it=g2e_windows_.erase(it);
            else ++it;
        }
        for(const auto& [id,progress]:g20_owner_progress_){
            (void)progress;
            if(!g2e_owner_eligible(id,rev))continue;
            const auto& basin=basins_.at(id);const auto& owner=core_.reservoir(id);
            g2e_windows_[id].observe(rev,basin.surface_generation,
                g21_admission_limit(basin,owner),owner.litres,dt);
        }
    }
    bool g2e_select_predictive(std::map<Id,int>& candidates,std::uint64_t rev)const{
        // Selection is permission to spend bounded work, never capacity.
        for(const auto& [id,window]:g2e_windows_){
            if(!g2e_owner_eligible(id,rev))continue;
            const auto& b=basins_.at(id);const auto& o=core_.reservoir(id);
            if(window.ready(rev,b.surface_generation,g21_admission_limit(b,o),o.litres))
                candidates.emplace(id,0);
        }
        return !candidates.empty();
    }
    template<class Sampler>
    static double certified_source_aperture(Vec3 inside,Vec3 outside,
                  Vec3 normal,std::uint64_t rev,Sampler&& sample){
        // A submerged excavated channel is typically a wide, shallow
        // slit, not a CIRCULAR hole. The old 0.93m-radius ring demanded
        // free air above the real waterline and rejected ordinary 3m-wide
        // trenches, leaving 10x at the same 0.27m² source throughput.
        // Certify a bounded rectangle inside the ACTUAL existing cut.
        // All SDF samples are known; the <20cm 3D grid spacing and
        // >=0.18m clearance provide a conservative interior margin.
        // UNKNOWN/solid never becomes extra flow area.
        const Vec3 tangent{-normal.z,0,normal.x};
        const Vec3 up{0,1,0};
        const double length=(outside-inside).norm();
        const int steps=std::max(1,static_cast<int>(
            std::ceil(length/0.18)));
        double proved=0.27;
        const std::array<std::pair<double,double>,4> shapes={{
            {0.65,0.16},{1.00,0.25},{1.35,0.36},{1.50,0.45}}};
        for(const auto& [half_width,half_height]:shapes){
            bool valid=true;
            const int nx=std::max(1,static_cast<int>(
                std::ceil(2*half_width/0.18)));
            const int ny=std::max(1,static_cast<int>(
                std::ceil(2*half_height/0.18)));
            for(int t=0;t<=steps&&valid;++t){
                const Vec3 mid=inside+(outside-inside)*
                    (static_cast<double>(t)/steps);
                for(int x=0;x<=nx&&valid;++x)
                    for(int y=0;y<=ny;++y){
                        const double dx=-half_width+
                            2*half_width*static_cast<double>(x)/nx;
                        const double dy=-half_height+
                            2*half_height*static_cast<double>(y)/ny;
                        const auto sdf=sample(mid+tangent*dx+up*dy,rev);
                        if(!sdf||!std::isfinite(*sdf)||*sdf<=0.18){
                            valid=false;break;
                        }
                    }
            }
            if(!valid)break;
            proved=std::min(2.7,4.0*half_width*half_height);
        }
        return proved;
    }
    // A merge is legal only when the NEW surveyed connected SDF domain
    // contains both anchors at the EQUILIBRATED waterline and the waterline
    // itself has a real known-free wet bridge. Euclidean XZ overlap alone
    // does not connect stacked dry caves, rock walls or distant basins.
    template<class Sampler>
    static bool certified_wet_union(const Basin& base,const Basin& other,
                                    const sandbox::fluids::DomainCertificate& cert,
                                    double joined_head,std::uint64_t rev,
                                    Sampler&& sample){
        const double floor=std::max(base.bottom_m,other.bottom_m);
        const double depth=joined_head-floor;
        // Shallow wet bridges are valid if SDF certifies free space. A fixed
        // 20cm condition incorrectly rejected low-head edited connectors.
        if(!std::isfinite(joined_head) || depth<=0.08 ||
           (base.anchor-other.anchor).norm()>14.0)return false;
        const double wet_y=joined_head-std::min(0.10,depth*0.40);
        const sandbox::fluids::DomainFootprint* layer=nullptr;
        for(const auto& footprint:cert.slices){
            layer=&footprint;
            if(footprint.head>=wet_y)break;
        }
        if(!layer || layer->head+0.01<wet_y)return false;
        auto present=[&](Vec3 anchor){
            for(const auto& [x,z]:layer->centers_xz)
                if(std::hypot(anchor.x-x,anchor.z-z)<=
                   1.1*base.spacing_m)return true;
            return false;
        };
        if(!present(base.anchor)||!present(other.anchor))return false;
        const Vec3 from{base.anchor.x,wet_y,base.anchor.z};
        const Vec3 to{other.anchor.x,wet_y,other.anchor.z};
        return certify_line(from,to,rev,sample)==GeometryState::Free;
    }
    // An outlet ID identifies the actual historical leg, not a reusable
    // array slot. Retired geometry must stay resolvable by in-flight IDs.
    Id g21_new_mouth_id(const Id& owner,std::size_t slot){
        const Id base=owner+":overflow:"+std::to_string(slot);
        if(!core_.openings().contains(base))return base;
        return base+":g:"+std::to_string(next_mouth_generation_++);
    }
    // A surveyed upper clearance is not retained water only while
    // the actual lowest physical exit is installed and authoritative.
    // Unknown/dirty/sealed/overfull owners keep the conservative full veto.
    double g21_formation_retention_top(const Basin& b,std::uint64_t rev)const{
        const double full=std::numeric_limits<double>::infinity();
        const auto& r=core_.reservoir(b.id);
        if(!b.conditional_mouths.empty()||!b.geometry.physical_sill||!b.g20.refined||b.revision!=rev||
           dirty_basins_.contains(b.id)||r.litres>g21_retention_limit(b,r))return full;
        for(const auto& id:b.outlets){
            if(!core_.openings().contains(id)||r14_uncrossed_invalid_.contains(id))continue;
            const auto& mouth=core_.opening(id);
            const auto path=spill_outlet_paths_.find(id);
            if(mouth.state==OutletState::Unknown||mouth.state==OutletState::Sealed||
               mouth.geometry.source!=b.id||mouth.geometry.terrain_revision!=rev||
               !mouth.geometry.wet_connection_certified||
               std::abs(mouth.geometry.sill_m-b.geometry.spill_head_m)>1e-7||
               path==spill_outlet_paths_.end()||path->second.size()<2)continue;
            return b.geometry.spill_head_m;
        }
        return full;
    }
    // Never reuse upper clearance that has become a storage reservation.
    double g21_formation_reservation_top(const Basin& b,std::uint64_t rev)const{
        return b.g21_full_storage_reserved?std::numeric_limits<double>::infinity():
            g21_formation_retention_top(b,rev);
    }
    bool g21_full_storage_disjoint(const Basin& b)const{
        if(!b.g20.initialized||!b.geometry.certified()||b.geometry.slices.empty())return false;
        for(const auto& [id,other]:basins_){
            if(id==b.id)continue;
            if(g20_domains_overlap(b.geometry,b.spacing_m,other.geometry,other.spacing_m))return false;
        }
        return true;
    }
    // This flag is a route certificate, not the hydraulic crest or an
    // authorization to skip the actual occupancy/body/ownership checks.
    // Existing direction-valid routes retain their prior birth semantics.
    void g21_set_published_particle_direction(Opening& o,
            const std::vector<std::array<double,3>>& chain){
        const auto direction=g21_exterior_direction(chain);
        o.particle_route_certified=static_cast<bool>(direction);
        if(direction){
            const auto& end=chain.back();
            o.emission_witness={next_emission_pose_++,o.terrain_revision,o.throat,
                normalized_or(o.outward),{end[0],end[1],end[2]},
                direction->outward,direction->tangent,false};
        }
        if(!o.particle_route_certified)
            ++survey_reasons_["g21_particle_route_pending_terminal_direction:"+o.id];
    }
    std::size_t install_g20_lips(Basin& basin,std::uint64_t rev){
        if(!basin.geometry.physical_sill || !basin.g20.refined)return 0;
        std::size_t installed=0;
        for(const auto& proof:basin.r14_outlets){
            if(!proof.accepted || proof.flow_area_m2<=0 || proof.flow_width_m<=0 ||
               proof.candidate>=basin.geometry.spill_edges.size() ||
               proof.candidate>=basin.geometry.spill_paths.size())continue;
            const auto& edge=basin.geometry.spill_edges[proof.candidate];
            Opening o;
            o.id=g21_new_mouth_id(basin.id,installed);
            o.source=basin.id;o.kind=OpeningKind::Overflow;
            o.terrain_revision=rev;o.sill_m=proof.sill_m;
            o.downstream_owner=proof.receiving_owner;
            o.throat={edge[0],proof.flow_y,edge[2]};
            o.exit={edge[3],proof.flow_y,edge[5]};
            o.outward=normalized_or(o.exit-o.throat);
            o.area_m2=proof.flow_area_m2;o.weir_width_m=proof.flow_width_m;
            o.max_lps=1400*stress_scale_;o.target_parcel_litres=20;
            o.wet_connection_certified=true;
            g21_set_published_particle_direction(o,basin.geometry.spill_paths[proof.candidate]);
            bool duplicate=false;
            for(const auto& id:basin.conditional_mouths){
                const auto& old=core_.opening(id);
                if(old.state!=OutletState::Sealed&&old.geometry.terrain_revision==rev&&
                   std::abs(old.geometry.sill_m-o.sill_m)<.01&&
                   (old.geometry.throat-o.throat).norm()<.375){
                    // Keep the old hydraulic control and its identity. An
                    // independently surveyed, birth-proved alternate can
                    // coexist only when the old terminal direction failed.
                    const auto previous=spill_outlet_paths_.find(id);
                    const bool alternate=o.particle_route_certified&&proof.minimum_birth_certified&&
                        std::abs(old.geometry.sill_m-o.sill_m)<1e-7&&
                        old.geometry.downstream_owner==o.downstream_owner&&
                        previous!=spill_outlet_paths_.end()&&!g21_exterior_direction(previous->second);
                    if(!alternate){duplicate=true;break;}
                }
            }
            if(duplicate)continue;
            core_.add_opening(o);
            basin.outlets.push_back(o.id);
            spill_outlet_paths_[o.id]=basin.geometry.spill_paths[proof.candidate];
            ++installed;
        }
        survey_reasons_["g20_physical_mouths_installed"]+=installed;
        return installed;
    }
    // After a real terrain revision, a basin's old mouth geometry is no
    // longer authoritative. Re-prove its actual SDF lips instead of leaving
    // old outlets silently sealed or reactivating obsolete high exits.
    template<class Sampler>
    void rebuild_basin_outlets(Basin& basin,std::uint64_t rev,
                               Sampler&& sample){
        for(const auto& old:basin.outlets){
            core_.close_opening(old);
            spill_outlet_paths_.erase(old);
        }
        basin.outlets.clear();
        basin.conditional_mouths.clear();basin.conditional_proofs.clear();
        basin.conditional_external_sill_m=std::numeric_limits<double>::infinity();
        const auto& cert=basin.geometry;
        if(!cert.physical_sill)return;
        if(basin.g20.initialized){install_g20_lips(basin,rev);return;}
        struct Lip {std::size_t index;Vec3 from,to,direction;double y;};
        std::vector<Lip> proved;
        for(std::size_t i=0;i<cert.spill_edges.size();++i){
            if(i>=cert.spill_exits.size() ||
               i>=cert.spill_paths.size())continue;
            const auto approved=std::find_if(
                basin.r14_outlets.begin(),basin.r14_outlets.end(),
                [&](const r14::SillProof& p){return p.candidate==i &&
                    p.accepted;});
            if(approved==basin.r14_outlets.end())continue;
            // A genuine mouth straddles the measured controlling SDF
            // saddle, not the open edge of a rectangle 9 m away.
            const auto& edge=cert.spill_edges[i];
            const Vec3 from{edge[0],edge[1],edge[2]};
            const Vec3 to{edge[3],edge[4],edge[5]};
            const double upper=std::max(approved->sill_m+0.10,
                                        std::min(from.y,to.y));
            for(double y=approved->sill_m+0.10;
                y<=upper+0.001;y+=0.10){
                if(certify_spill_path(cert.spill_paths[i],y,rev,sample)!=
                   GeometryState::Free)continue;
                proved.push_back({i,from,to,normalized_or(to-from),y});
                break;
            }
        }
        std::sort(proved.begin(),proved.end(),
            [](const Lip& a,const Lip& b){
                if(std::abs(a.y-b.y)>0.00001)return a.y<b.y;
                return a.index<b.index;
            });
        std::vector<Vec3> accepted;
        for(const auto& lip:proved){
            if(accepted.size()>=3)break;
            const Vec3 exit{lip.to.x,lip.y,lip.to.z};
            bool duplicate=false;
            for(const auto& prev:accepted)
                if((prev-exit).norm()<1.25){duplicate=true;break;}
            if(duplicate)continue;
            Opening o;
            o.id=g21_new_mouth_id(basin.id,accepted.size());
            o.source=basin.id;o.kind=OpeningKind::Overflow;
            o.terrain_revision=rev;
            o.throat={lip.from.x,lip.y,lip.from.z};
            o.exit=exit;o.outward=lip.direction;
            o.sill_m=lip.y-0.10;
            o.area_m2=0.20;o.weir_width_m=0.75;
            o.coefficient=0.62;o.max_lps=1400*stress_scale_;
            o.target_parcel_litres=20;
            o.wet_connection_certified=true;
            g21_set_published_particle_direction(o,cert.spill_paths[lip.index]);
            core_.add_opening(o);
            basin.outlets.push_back(o.id);
            spill_outlet_paths_[o.id]=cert.spill_paths[lip.index];
            accepted.push_back(exit);
        }
        survey_reasons_["remapped_physical_lip_candidates"]+=proved.size();
    }
    // Reopen a retired component only when two independent SDF surveys
    // prove the edited geometry has separated it from the merged owner.
    // Missing/UNKNOWN geometry never authorizes a destructive split.
    enum class SplitResult {NotSeparated,Pending,NeedCapacity,Split};
    template<class Sampler>
    SplitResult repartition_retired(Basin& base,
           const sandbox::fluids::DomainCertificate& main_cert,
           const r14::SurveyResult& main_survey,const r14::G20RuntimeCertificate& main_progress,
           std::uint64_t rev,Sampler&& sample,Rpl2Report& report,G21CycleOccupancy& occupied){
        auto history=retired_basins_.find(base.id);
        if(history==retired_basins_.end()||history->second.empty())
            return SplitResult::NotSeparated;
        auto& stored=core_.reservoir(base.id);
        std::vector<CapacityPoint> main_points;
        for(const auto& p:main_cert.capacity)
            main_points.push_back({p.head_m,p.litres});
        const Capacity main_capacity(std::move(main_points));
        for(std::size_t i=0;i<history->second.size();++i){
            const Basin prior=history->second[i];
            const double current_head=stored.head();
            if(certified_wet_union(base,prior,main_cert,
                                   current_head,rev,sample))continue;
            // A certified closed local component at the previous wet head
            // must be distinguished from an unresolved work frontier. The
            // second component is recertified with the same G20 geometry
            // rather than the legacy 0.16m clearance/9m full survey.
            if(!main_cert.physical_sill&&
               (main_cert.open_boundary || main_cert.top_m<current_head-0.01))
                return SplitResult::Pending;
            auto& progress=r14_basin_incremental_[prior.id];
            progress.allow_local_partition=prior.geometry.virtual_partition;
            progress.bed_cursor.fine_horizontal_edges=prior.g20.fine_horizontal_edges;
            auto& cache=r14_basin_caches_[prior.id];
            cache.next_frame(2000);
            progress.begin(simulated_seconds_);
            const double target=std::max(base.geometry.top_m,current_head+0.01);
            r14::SurveyResult survey;
            if(auto ready=g20_remap_ready_.find(prior.id);ready!=g20_remap_ready_.end())
                survey=ready->second;
            else{
                const Vec3 witness=prior.anchor+Vec3{0,0.025,0};
                survey=progress.tracked(witness,nullptr,rev,sample,cache,target);
            }
            if(!(survey.certified() || (survey.retained_certified() &&
               survey.domain.top_m>=target-0.01))){
                ++survey_reasons_["g20_split_"+survey.status];
                return SplitResult::Pending;
            }
            const auto& other_cert=survey.domain;
            if(other_cert.capacity.size()<2 ||
               (!other_cert.physical_sill&&(other_cert.open_boundary||
                    other_cert.top_m<current_head-0.01))){
                ++survey_reasons_["g20_split_unproved_closed_component"];
                return SplitResult::Pending;
            }
            g20_remap_ready_.insert_or_assign(prior.id,survey);
            // Independent known-closed certificates and nonoverlapping
            // 3D prisms, not absence of a point outside a survey horizon.
            if(g20_domains_overlap(main_cert,base.spacing_m,other_cert,survey.spacing_m)){
                ++survey_reasons_["g20_split_domains_connected_or_overlap"];
                return SplitResult::NotSeparated;
            }
            std::vector<CapacityPoint> other_points;
            for(const auto& p:other_cert.capacity)
                other_points.push_back({p.head_m,p.litres});
            const Capacity other_capacity(std::move(other_points));
            const Litres total=stored.litres;
            Litres share=0;
            const bool displaced_geometry=main_cert.physical_sill||other_cert.physical_sill||
                add_exact(main_capacity.maximum(),other_capacity.maximum())<total;
            if(displaced_geometry){
                // Never allocate displaced water across the newly solid
                // interface to make it fit. Use the pre-edit retired patch
                // at the old wet head, only where its measured curve covers it.
                if(prior.geometry.capacity.size()<2||prior.geometry.top_m+1e-8<current_head){
                    ++survey_reasons_["g21_split_pre_edit_share_unproved"];return SplitResult::Pending;
                }
                std::vector<CapacityPoint> old_points;
                for(const auto& p:prior.geometry.capacity)old_points.push_back({p.head_m,p.litres});
                share=std::min(total,Capacity(std::move(old_points)).volume_at(current_head));
            }else{
                // Historical closed-domain split without displaced mass:
                // solve the common pre-separation wet level.
                double lo=std::min(main_cert.bottom_m,other_cert.bottom_m);
                double hi=std::max(main_cert.top_m,other_cert.top_m);
                for(int n=0;n<50;++n){
                    const double mid=(lo+hi)*0.5;
                    if(add_exact(main_capacity.volume_at(mid),other_capacity.volume_at(mid))<total)
                        lo=mid;else hi=mid;
                }
                share=std::clamp(other_capacity.volume_at(hi),
                    std::max<Litres>(0,total-main_capacity.maximum()),
                    std::min(total,other_capacity.maximum()));
            }
            if(share<=0||share>=total)return SplitResult::NotSeparated;
            Basin resurrected=prior;
            resurrected.geometry=other_cert;
            resurrected.anchor=progress.geometry.closed.anchor;
            resurrected.bottom_m=other_cert.bottom_m;
            resurrected.spacing_m=survey.spacing_m;
            resurrected.revision=rev;
            resurrected.spill_m=other_cert.spill_head_m;
            resurrected.g20=progress.diagnostic(cache);
            resurrected.r14_status=survey.status;
            resurrected.r14_outlets=survey.candidates;
            index_certified_basin(resurrected);
            const Litres main_share=total-share;
            const Litres main_excess=std::max<Litres>(0,main_share-main_capacity.maximum());
            const Litres other_excess=std::max<Litres>(0,share-other_capacity.maximum());
            if(main_excess>0||other_excess>0){
                Basin main=base;main.geometry=main_cert;main.r14_outlets=main_survey.candidates;
                main.anchor=main_progress.geometry.closed.anchor;main.bottom_m=main_cert.bottom_m;
                main.spacing_m=main_survey.spacing_m;main.revision=rev;
                index_certified_basin(main);
                std::vector<TopologyRelease> releases;
                if(!g21_stage_excess(main,main_capacity,main_share,base.id,main_excess,rev,sample,occupied,releases)||
                   !g21_stage_excess(resurrected,other_capacity,share,base.id,other_excess,rev,sample,occupied,releases)){
                    g21_cancel_releases(occupied,releases);
                    ++survey_reasons_["g21_split_capacity_release_pending"];
                    return SplitResult::Pending;
                }
                g21_commit_releases(releases,report);
            }
            core_.repartition_finite_owners(base.id,prior.id,main_capacity,other_capacity,share-other_excess,rev);
            auto [inserted,ok]=basins_.emplace(prior.id,std::move(resurrected));
            require(ok,"retired basin was already active");
            if(survey.retained_certified()){
                g20_owner_progress_.insert_or_assign(prior.id,std::move(progress));
            }
            rebuild_basin_outlets(inserted->second,rev,sample);
            dirty_basins_.erase(prior.id);
            failed_remap_revision_.erase(prior.id);
            unknown_remap_retry_.erase(prior.id);
            r14_basin_caches_.erase(prior.id);
            r14_basin_incremental_.erase(prior.id);
            g20_remap_ready_.erase(prior.id);
            history->second.erase(history->second.begin()+static_cast<std::ptrdiff_t>(i));
            g20_queue_interfaces(prior.id);
            ++survey_reasons_["connected_basin_repartition"];
            return SplitResult::Split;
        }
        return SplitResult::NotSeparated;
    }
    template<class Sampler>
    void g20_remap_joined(const Id& id,std::uint64_t rev,Sampler&& sdf,
                          Rpl2Report& report,G21CycleOccupancy& occupied){
        // The old merged certificate remains frozen (and all mouths
        // closed) until each original tile has a new revisioned proof.
        const auto old_parts=g20_merged_patches_.at(id);
        const auto old_owner=core_.reservoir(id);
        const double previous_top=basins_.at(id).geometry.top_m;
        const double previous_head=old_owner.head();
        std::vector<Basin> updated;
        updated.reserve(old_parts.size());
        for(const auto& old:old_parts){
            auto& progress=r14_basin_incremental_[old.id];
            auto& cache=r14_basin_caches_[old.id];
            progress.allow_local_partition=true;progress.forced_tile_anchor=old.anchor;
            progress.bed_cursor.fine_horizontal_edges=old.g20.fine_horizontal_edges;
            progress.begin(simulated_seconds_);
            auto ready=g20_remap_ready_.find(old.id);
            if(ready==g20_remap_ready_.end()){
                cache.next_frame(2000);
                Vec3 seed=old.anchor+Vec3{0,0.025,0};
                const auto seed_value=cache.at(seed,rev,sdf);
                if(!seed_value||*seed_value<=r14::g20_cut_margin){
                    bool found=false;
                    // Try known columns of the OLD tile only; a displaced
                    // seed cannot move ownership to a detached component.
                    for(const auto& slice:old.geometry.slices){
                        if(slice.head>previous_top+1e-7)break;
                        for(const auto& [x,z]:slice.centers_xz){
                            const Vec3 candidate{x,slice.head-r14::g20_cut_margin,z};
                            const auto v=cache.at(candidate,rev,sdf);
                            if(v&&*v>r14::g20_cut_margin){seed=candidate;found=true;break;}
                            if(cache.pending_budget())break;
                        }
                        if(found||cache.pending_budget())break;
                    }
                    if(!found){++survey_reasons_["g20_patch_remap_seed_pending"];return;}
                }
                auto survey=progress.tracked(seed,nullptr,rev,sdf,cache,previous_top);
                g20_last_cut_=progress.diagnostic(cache);
                if(!(survey.certified() || (survey.retained_certified()&&
                        survey.domain.top_m>=previous_top-0.01))){
                    ++survey_reasons_["g20_patch_remap_"+survey.status];return;
                }
                if(!survey.domain.virtual_partition||!survey.domain.certified()){
                    ++survey_reasons_["g20_patch_remap_unproved"];return;
                }
                g20_remap_ready_.insert_or_assign(old.id,std::move(survey));
                return; // one tile proof per tick
            }
            Basin patch=old;
            patch.geometry=ready->second.domain;patch.anchor=progress.geometry.closed.anchor;
            patch.bottom_m=patch.geometry.bottom_m;patch.spill_m=patch.geometry.spill_head_m;
            patch.revision=rev;patch.r14_status=ready->second.status;
            patch.r14_outlets=ready->second.candidates;patch.g20=progress.diagnostic(cache);
            index_certified_basin(patch);
            updated.push_back(std::move(patch));
        }
        std::vector<std::size_t> group(updated.size());
        std::iota(group.begin(),group.end(),0);
        auto root=[&](std::size_t k){while(group[k]!=k)k=group[k];return k;};
        for(std::size_t i=0;i<updated.size();++i)for(std::size_t j=0;j<i;++j){
            if(g20_domains_overlap(updated[i].geometry,updated[i].spacing_m,
                                   updated[j].geometry,updated[j].spacing_m)){
                ++survey_reasons_["g20_patch_remap_overlap"];return;
            }
            const auto sections=r14::g20_match_virtual_faces(updated[i].geometry,updated[j].geometry,
                r14::g20_horizontal_spacing);
            if(sections.empty())continue;
            const auto proof=r14::g20_wet_section_area(sections,previous_head,previous_head,rev,sdf);
            if(proof.state==GeometryState::Unknown){
                ++survey_reasons_["g20_patch_remap_unknown_section"];return;
            }
            if(proof.state==GeometryState::Free)group[root(i)]=root(j);
        }
        std::map<std::size_t,std::vector<Basin>> components;
        std::map<std::size_t,Litres> pre_edit;
        for(std::size_t i=0;i<updated.size();++i){
            const auto k=root(i);
            components[k].push_back(updated[i]);
            std::vector<CapacityPoint> knots;
            for(const auto& p:old_parts[i].geometry.capacity)knots.push_back({p.head_m,p.litres});
            pre_edit[k]=add_exact(pre_edit[k],Capacity(std::move(knots)).volume_at(previous_head));
        }
        struct NewOwner {Id id;Basin basin;std::vector<Basin> patches;Litres weight=0;};
        std::vector<NewOwner> owners;
        Litres weight_total=0;
        for(auto& [k,patches]:components){
            Id recipient=patches.front().id;
            for(const auto& patch:patches)if(patch.id==id)recipient=id;
            Basin basin=patches.front();basin.id=recipient;
            if(patches.size()>1){
                auto cert=g20_join_disjoint_patches(patches);
                if(!cert){++survey_reasons_["g20_patch_remap_join_pending"];return;}
                g20_apply_joined(basin,std::move(*cert),rev);
            }
            owners.push_back({recipient,std::move(basin),std::move(patches),pre_edit[k]});
            weight_total=add_exact(weight_total,pre_edit[k]);
        }
        if(weight_total<=0)return;
        std::vector<std::pair<Id,Capacity>> capacities;
        std::vector<Litres> volumes;
        Litres assigned=0;
        std::size_t source_index=0;
        for(std::size_t i=0;i<owners.size();++i){
            auto& component=owners[i];
            std::vector<CapacityPoint> knots;
            for(const auto& p:component.basin.geometry.capacity)knots.push_back({p.head_m,p.litres});
            capacities.emplace_back(component.id,Capacity(std::move(knots)));
            if(component.id==id)source_index=i;
            const auto share=static_cast<Litres>(std::floor(
                static_cast<long double>(old_owner.litres)*component.weight/weight_total));
            volumes.push_back(share);assigned=add_exact(assigned,share);
        }
        volumes[source_index]=add_exact(volumes[source_index],old_owner.litres-assigned);
        std::vector<TopologyRelease> releases;
        for(std::size_t i=0;i<owners.size();++i){
            const auto excess=volumes[i]-capacities[i].second.maximum();
            if(excess<=0)continue;
            if(!g21_stage_excess(owners[i].basin,capacities[i].second,volumes[i],
                    id,excess,rev,sdf,occupied,releases)){
                g21_cancel_releases(occupied,releases);
                if(!owners[i].basin.geometry.physical_sill){
                    bool provisional=false;
                    for(const auto& patch:owners[i].patches)
                        if(g20_remap_ready_.at(patch.id).retained_certified()){
                            provisional=true;g20_remap_ready_.erase(patch.id);
                        }
                    if(!provisional)failed_remap_revision_[id]=rev;
                }
                ++survey_reasons_["g20_patch_remap_capacity_pending"];
                unknown_remap_retry_[id]=tick_+5;return;
            }
            volumes[i]-=excess;
        }
        g21_commit_releases(releases,report);
        core_.repartition_finite_components(id,capacities,volumes,rev);
        g20_remove_interfaces(id);
        for(const auto& outlet:basins_.at(id).outlets){core_.close_opening(outlet);spill_outlet_paths_.erase(outlet);}
        basins_.erase(id);g20_merged_patches_.erase(id);g20_merged_progress_.erase(id);
        retired_basins_.erase(id);g20_owner_progress_.erase(id);
        for(auto it=r14_pending_owner_.begin();it!=r14_pending_owner_.end();){
            if(it->second==id)it=r14_pending_owner_.erase(it);else ++it;
        }
        for(auto& component:owners){
            const Id recipient=component.id;
            auto [placed,ok]=basins_.emplace(recipient,std::move(component.basin));
            require(ok,"split resurrected live owner");
            auto& basin=placed->second;
            std::map<Id,r14::G20RuntimeCertificate> pending;
            for(const auto& patch:component.patches){
                const auto& survey=g20_remap_ready_.at(patch.id);
                if(survey.retained_certified())
                    pending.emplace(patch.id,std::move(r14_basin_incremental_.at(patch.id)));
                r14_basin_incremental_.erase(patch.id);
                r14_basin_caches_.erase(patch.id);
                g20_remap_ready_.erase(patch.id);
                if(patch.id!=recipient)retired_basins_[recipient].push_back(patch);
            }
            if(component.patches.size()>1){
                g20_merged_patches_[recipient]=std::move(component.patches);
                g20_merged_progress_[recipient]=std::move(pending);
            }else if(!pending.empty())g20_owner_progress_.insert_or_assign(recipient,std::move(pending.begin()->second));
            dirty_basins_.erase(recipient);failed_remap_revision_.erase(recipient);
            unknown_remap_retry_.erase(recipient);g20_merged_exhausted_.erase(recipient);
            rebuild_basin_outlets(basin,rev,sdf);
            g20_queue_interfaces(recipient);
        }
        ++remapped_basins_;
        if(owners.size()>1){
            ++survey_reasons_["g20_virtual_partition_split"];
            ++g20_virtual_splits_;
        }else ++survey_reasons_["g20_virtual_partition_recertified"];
    }
    template<class Sampler>
    void remap_one_dirty_basin(std::uint64_t rev,Sampler&& sample,Rpl2Report& report){
        if(dirty_basins_.empty() || tick_-last_edit_tick_<20)return;
        Id id;
        // Keep the established incremental edit survey locality. The
        // distinct G21 excess queue has fair turns; unknown edit surveys
        // still yield via their existing revision-specific retry delay.
        for(const auto& candidate:dirty_basins_){
            if(failed_remap_revision_.contains(candidate) &&
               failed_remap_revision_.at(candidate)==rev)continue;
            if(unknown_remap_retry_.contains(candidate) &&
               unknown_remap_retry_.at(candidate)>tick_)continue;
            id=candidate;break;
        }
        if(id.empty())return;
        // Editing is a pre-motion phase; any newly created parcel must
        // participate in normal motion. Its occupancy snapshot cannot be
        // reused after motion changes every position.
        G21CycleOccupancy occupied;
        if(g20_merged_patches_.contains(id)){
            g20_remap_joined(id,rev,sample,report,occupied);
            report.topology_index_builds=occupied.builds();return;
        }
        auto& b=basins_.at(id);
        auto& stored=core_.reservoir(id);
        auto& witness=r14_basin_caches_[id];
        witness.next_frame(2000);
        Vec3 center=b.anchor;
        center.y=std::max(b.anchor.y+0.025,b.geometry.top_m+0.025);
        const double top_absolute=b.geometry.top_m;
        auto& progress=r14_basin_incremental_[id];
        progress.allow_local_partition=b.geometry.virtual_partition;
        // A terrain edit may replace a certificate, not silently lower
        // the sampling resolution that was needed to distinguish its bed.
        progress.bed_cursor.fine_horizontal_edges=b.g20.fine_horizontal_edges;
        if(b.geometry.virtual_partition){
            progress.forced_tile_anchor=b.anchor;center=b.anchor+Vec3{0,0.025,0};
        }
        progress.begin(simulated_seconds_);
        r14::SurveyResult survey;
        if(auto ready=g20_remap_ready_.find(id);ready!=g20_remap_ready_.end())
            survey=ready->second;
        else survey=progress.tracked(center,nullptr,rev,sample,witness,top_absolute);
        g20_last_cut_=progress.diagnostic(witness);
        ++survey_reasons_["basin_revisions_probed"];
        const bool remap_ready=survey.certified() ||
            (survey.retained_certified() &&
             survey.domain.top_m>=top_absolute-0.01 &&
             (survey.domain.capacity.back().litres>=stored.litres ||
              retired_basins_.contains(id)));
        if(!remap_ready){
            ++survey_reasons_["basin_remap_"+survey.status];
            unknown_remap_retry_[id]=tick_+(survey.status=="PENDING_UNKNOWN"?5u:1u);
            return;
        }
        const bool retained_remap=survey.retained_certified();
        auto cert=std::move(survey.domain);
        const bool valid=cert.certified() &&
            (cert.physical_sill || !cert.open_boundary || cert.virtual_partition) &&
            cert.capacity.size()>=2;
        bool split_completed=false;
        if(valid && retired_basins_.contains(id)){
            const auto split=repartition_retired(b,cert,survey,progress,rev,sample,report,occupied);
            report.topology_index_builds=occupied.builds();
            split_completed=split==SplitResult::Split;
            if(split==SplitResult::Pending){
                survey.domain=cert;
                g20_remap_ready_.insert_or_assign(id,std::move(survey));
                unknown_remap_retry_[id]=tick_+1;
                return;
            }
            if(split==SplitResult::NeedCapacity){
                g20_remap_ready_.erase(id);
                return;
            }
        }
        if(!valid){
            ++survey_reasons_["basin_remap_deferred"];
            if(retained_remap){
                g20_remap_ready_.erase(id);unknown_remap_retry_[id]=tick_+1;
            }else failed_remap_revision_[id]=rev;
            return;
        }
        std::vector<CapacityPoint> points;
        for(const auto& p:cert.capacity)points.push_back({p.head_m,p.litres});
        const Capacity updated(std::move(points));
        // Establish the real joined domain before planning any displacement.
        // A proven union that cannot yet hold/place its full mass remains
        // pending; never commit overlapping independent static certificates.
        std::vector<Id> joined;
        Litres joint_volume=stored.litres;
        if(!split_completed)for(const auto& [other_id,other]:basins_){
            if(other_id==id)continue;
            const auto& other_owner=core_.reservoir(other_id);
            if(other_owner.material!=stored.material)continue;
            const Litres sum=add_exact(joint_volume,other_owner.litres);
            const double head=updated.head(std::min(sum,updated.maximum()));
            if(!certified_wet_union(b,other,cert,head,rev,sample))continue;
            joined.push_back(other_id);joint_volume=sum;
        }
        if(!split_completed)for(const auto& [other_id,other]:basins_){
            if(other_id==id||std::find(joined.begin(),joined.end(),other_id)!=joined.end()||
               !other.g21_full_storage_reserved)continue;
            if(g20_domains_overlap(cert,survey.spacing_m,other.geometry,other.spacing_m)){
                ++survey_reasons_["g21_remap_reserved_storage_conflict"];
                return;
            }
        }
        if(joint_volume>updated.maximum()){
            Basin candidate=b;candidate.geometry=cert;
            candidate.anchor=progress.geometry.closed.anchor;
            candidate.bottom_m=cert.bottom_m;candidate.spacing_m=survey.spacing_m;
            candidate.revision=rev;candidate.r14_outlets=survey.candidates;
            candidate.g20=progress.diagnostic(witness);index_certified_basin(candidate);
            std::vector<TopologyRelease> releases;
            Litres excess=joint_volume-updated.maximum();
            std::vector<Id> debits{id};debits.insert(debits.end(),joined.begin(),joined.end());
            bool fit=true;
            for(const auto& debit:debits){
                const Litres amount=std::min(excess,core_.reservoir(debit).litres);
                if(!g21_stage_excess(candidate,updated,joint_volume,debit,amount,
                                     rev,sample,occupied,releases)){fit=false;break;}
                excess-=amount;
                if(excess==0)break;
            }
            if(!fit||excess!=0){
                g21_cancel_releases(occupied,releases);
                report.topology_index_builds=occupied.builds();
                ++survey_reasons_["basin_remap_deferred"];
                if(cert.physical_sill){
                    survey.domain=cert;g20_remap_ready_.insert_or_assign(id,std::move(survey));
                    unknown_remap_retry_[id]=tick_+5;
                }else if(retained_remap){
                    g20_remap_ready_.erase(id);unknown_remap_retry_[id]=tick_+1;
                }else failed_remap_revision_[id]=rev;
                return;
            }
            g21_commit_releases(releases,report);
            report.topology_index_builds=occupied.builds();
        }
        {
            rf::Tx event("RF22D_CAPACITY");
            event.args(tick_,rev);
            event.r('B',core_.reservoir(id));
            core_.revise_capacity(id,updated,rev);
            event.r('A',core_.reservoir(id));
        }
        for(const auto& donor:joined){
            core_.merge_finite_owners(id,donor,updated,rev);
            // Provenance is historical and material conserved: after the
            // topology changes, the unified owner is the sole wet volume.
            const auto received=received_litres_.find(donor);
            if(received!=received_litres_.end()){
                received_litres_[id]=add_exact(
                    received_litres_[id],received->second);
                received_litres_.erase(received);
            }
            auto from=received_from_outlet_.find(donor);
            if(from!=received_from_outlet_.end()){
                for(const auto& [outlet,litres]:from->second)
                    received_from_outlet_[id][outlet]=add_exact(
                        received_from_outlet_[id][outlet],litres);
                received_from_outlet_.erase(from);
            }
            retired_basins_[id].push_back(basins_.at(donor));
            for(const auto& obsolete:basins_.at(donor).outlets)
                spill_outlet_paths_.erase(obsolete);
            g20_remove_interfaces(donor);
            basins_.erase(donor);
            g20_owner_progress_.erase(donor);
            for(auto it=r14_pending_owner_.begin();it!=r14_pending_owner_.end();){
                if(it->second==donor)it=r14_pending_owner_.erase(it);else ++it;
            }
            dirty_basins_.erase(donor);
            failed_remap_revision_.erase(donor);
            unknown_remap_retry_.erase(donor);
            ++survey_reasons_["connected_basin_merge"];
        }
        g20_merged_patches_.erase(id);g20_merged_progress_.erase(id);
        b.geometry=std::move(cert);
        b.spill_m=b.geometry.spill_head_m;
        b.bottom_m=b.geometry.bottom_m;
        b.anchor=progress.geometry.closed.anchor;
        b.spacing_m=survey.spacing_m;
        b.revision=rev;
        b.r14_status=survey.status;
        b.r14_bed_reason=survey.bed.reason;
        b.r14_bed_m=survey.bed.bottom_m;
        b.r14_rectangle_radius=survey.rectangle_radius;
        b.r14_pending_fronts=survey.pending_fronts;
        b.r14_sdf_queries=survey.queries;
        b.r14_cache_hits=survey.cache_hits;
        b.g21_pending_external_sill_m=std::numeric_limits<double>::infinity();
        b.r14_outlets=std::move(survey.candidates);
        b.g20=progress.diagnostic(witness);
        if(retained_remap){
            auto key=R14Key{static_cast<std::int32_t>(std::floor(b.anchor.x/4.0)),
                static_cast<std::int32_t>(std::floor(b.bottom_m/3.0)),
                static_cast<std::int32_t>(std::floor(b.anchor.z/4.0)),rev};
            r14_pending_owner_.emplace(key,id);
            progress.geometry.enable_independent_owner_growth();
            g20_owner_progress_.insert_or_assign(id,std::move(progress));
        }else if(b.geometry.physical_sill)g21_save_spill_resume(id,std::move(progress));
        index_certified_basin(b);
        rebuild_basin_outlets(b,rev,sample);
        dirty_basins_.erase(id);
        failed_remap_revision_.erase(id);
        unknown_remap_retry_.erase(id);
        r14_basin_caches_.erase(id);
        r14_basin_incremental_.erase(id);
        g20_remap_ready_.erase(id);
        ++remapped_basins_;
        g20_queue_interfaces(id);
        ++survey_reasons_["basin_remapped"];
    }
    // Preserve all immutable departure fields, relay leg provenance and
    // independently established departure history. A merged owner must
    // never inherit an affirmative receipt from only one parent.
    bool g2b_merge_provenance(const Parcel& p,const Parcel& q,
                              std::uint64_t rev)const{
        const auto& a=p.emission_witness;const auto& b=q.emission_witness;
        const auto equal=[](Vec3 x,Vec3 y){
            return x.x==y.x&&x.y==y.y&&x.z==y.z;
        };
        return p.material==q.material&&p.source_opening==q.source_opening&&
            p.terrain_revision==rev&&q.terrain_revision==rev&&
            p.relay_origin_opening==q.relay_origin_opening&&
            p.relay_origin_owner==q.relay_origin_owner&&p.relay_hops==q.relay_hops&&
            a.version==b.version&&a.revision==b.revision&&
            a.adaptive==b.adaptive&&equal(a.throat,b.throat)&&
            equal(a.outward,b.outward)&&equal(a.end,b.end)&&
            equal(a.direction,b.direction)&&equal(a.tangent,b.tangent)&&
            confirmed_departure_.contains(p.id)==confirmed_departure_.contains(q.id);
    }
    template<class Sampler>
    void consolidate_local(std::uint64_t rev,Sampler&& sample,
                           Rpl2Report& report){
        std::map<SpatialCell,std::vector<std::uint64_t>> neighbors;
        std::map<std::uint64_t,Parcel> candidates;
        for(const auto& p:core_.parcels()){
            const auto st=motion_.states().find(p.id);
            if(st==motion_.states().end()||
               st->second.phase==MotionPhase::SuspendedUnknown||
               st->second.phase==MotionPhase::TerrainConflict||
               st->second.phase==MotionPhase::WorkDeferred)continue;
            candidates.emplace(p.id,p);
            neighbors[spatial_cell(p.position_m)].push_back(p.id);
        }
        const bool dense=core_.parcels().size()>=160;
        const std::size_t max_merges=dense?20u:6u;
        const std::size_t max_attempts=dense?88u:24u;
        // In the 469-parcel GPU jam, 88 failed SDF merge attempts were
        // consistently spent on the SAME first few crowded parcels.
        // Rotate the candidate window across ALL physical stream patches.
        // Ordering affects bounded CPU work only; SDF remains authoritative.
        std::vector<std::pair<SpatialCell,std::uint64_t>> ordered;
        ordered.reserve(candidates.size());
        for(const auto& [cell,ids]:neighbors)
            for(const auto id:ids)ordered.emplace_back(cell,id);
        std::set<std::uint64_t> consumed;
        // Alternate entire scheduling turns, not physics ticks (sparse
        // consolidation is already scheduled only on even ticks).
        // The ordinary lane retains its own rotating cursor. Small-first
        // turns rotate independently and keep a single visit per pair.
        const bool priority=g2b_enabled_&&g2b_next_small_turn_;
        if(g2b_enabled_)g2b_next_small_turn_=!g2b_next_small_turn_;
        report.g2b_priority_turn=priority;
        auto& cursor=priority?g2b_small_round_robin_:coalesce_round_robin_;
        std::size_t start=ordered.empty()?0:
            static_cast<std::size_t>(cursor%ordered.size());
        const auto small_eligible=[&](std::uint64_t id){
            const auto& p=candidates.at(id);
            const auto it=motion_.states().find(id);
            return p.litres<=5&&p.terrain_revision==rev&&
                confirmed_departure_.contains(id)&&it!=motion_.states().end()&&
                it->second.supported;
        };
        if(priority&&!ordered.empty()){
            std::rotate(ordered.begin(),ordered.begin()+static_cast<std::ptrdiff_t>(start),ordered.end());
            std::stable_partition(ordered.begin(),ordered.end(),
                [&](const auto& entry){return small_eligible(entry.second);});
            // Favor compatible small partners within each occupied cell.
            // No new spatial search or negative cache.
            for(auto& [cell,ids]:neighbors){
                (void)cell;
                std::stable_partition(ids.begin(),ids.end(),small_eligible);
            }
            start=0;
        }
        std::size_t processed=0;
        for(;processed<ordered.size();++processed) {
            if(report.coalesced>=max_merges ||
               report.coalesce_attempts>=max_attempts)break;
            const auto& [cell,first]=ordered[(start+processed)%ordered.size()];
            if(consumed.contains(first))continue;
            {
                if(consumed.contains(first))continue;
                const auto& p=candidates.at(first);
                const auto state=motion_.states().find(first);
                if(p.velocity_mps.norm()>(dense?3.5:1.0) ||
                   (!dense && state!=motion_.states().end() &&
                    state->second.blocked_contact_ticks>=8))continue;
                bool merged=false;
                const auto budget_open=[&](){
                    return !g2b_enabled_||report.coalesce_attempts<max_attempts;
                };
                for(int x=-2;x<=2&&!merged&&budget_open();++x)
                    for(int y=-2;y<=2&&!merged&&budget_open();++y)
                        for(int z=-2;z<=2&&!merged&&budget_open();++z){
                            const auto found=neighbors.find({
                                cell.x+x,cell.y+y,cell.z+z});
                            if(found==neighbors.end())continue;
                            for(const auto second:found->second){
                                if(second<=first||consumed.contains(second))
                                    continue;
                                const auto& q=candidates.at(second);
                                const auto st=motion_.states().find(second);
                                if(!dense && st!=motion_.states().end() &&
                                   st->second.blocked_contact_ticks>=8)
                                    continue;
                                if(p.material!=q.material ||
                                   p.source_opening!=q.source_opening ||
                                   p.emission_witness.version!=q.emission_witness.version ||
                                   (p.velocity_mps-q.velocity_mps).norm()>
                                       (dense?2.2:0.6) ||
                                   (p.position_m-q.position_m).norm()>
                                       (dense?1.18:1.1)*
                                       (equivalent_radius(p.litres)+
                                        equivalent_radius(q.litres)))
                                    continue;
                                if(g2b_enabled_){
                                    if(!MotionCore::supported_merge_volume_representable(
                                           add_exact(p.litres,q.litres))){
                                        ++report.g2b_volume_rejected;continue;
                                    }
                                    if(!g2b_merge_provenance(p,q,rev)){
                                        ++report.g2b_provenance_rejected;continue;
                                    }
                                }
                                // Preserve the provenance per physical
                                // emitter. A valid coalescence must have
                                // free SDF and no collision with bystanders.
                                ++report.coalesce_attempts;
                                // The RPL3 integrated world always uses
                                // the supported, SDF-swept merge contract.
                                // Switching back to spherical RPL1 coalesce
                                // below 160 owners can undo an exact supported
                                // split, manufacture a rock-embedded ball,
                                // and create a density-dependent physical law.
                                // Density controls ONLY bounded CPU budget.
                                rf::Scope rf_merge(rf::Merge,p);
                                if(motion_.coalesce_supported(
                                       first,second,rev,sample)){
                                    consumed.insert(first);
                                    consumed.insert(second);
                                    ++report.coalesced;
                                    if((g2b_enabled_||g2b_profile_enabled_)&&
                                       p.litres<=5&&q.litres<=5)
                                        ++report.g2b_small_pair_merges;
                                    if(g2b_enabled_){
                                        // Both parents either had independently
                                        // confirmed departure or neither did.
                                        // Retain the surviving owner's status.
                                        confirmed_departure_.erase(second);
                                    }
                                    merged=true;break;
                                }
                                if(report.coalesce_attempts>=max_attempts)break;
                            }
                        }
            }
        }
        // Advance even if no candidate was geometrically mergeable.
        // This prevents a single obstructed section exhausting the same
        // 88 SDF attempts forever while another physical channel starves.
        cursor+=processed+11;
        // Subdivide only an actually blocked moving owner in known geometry;
        // failed probes do not debit water or fragment anything.
        // Deterministic fair rotation: the previous two oldest IDs could
        // fail geometric split for thousands of ticks while ALL other jammed
        // parcels were starved of their own resolution test.
        std::vector<std::uint64_t> blocked;
        for(const auto& [id,state]:motion_.states()){
            if(state.blocked_contact_ticks<8||
               state.phase==MotionPhase::SuspendedUnknown||
               state.phase==MotionPhase::TerrainConflict)continue;
            const auto it=std::find_if(core_.parcels().begin(),
                core_.parcels().end(),[&](const Parcel& p){return p.id==id;});
            if(it!=core_.parcels().end() && it->litres>=40)
                blocked.push_back(id);
        }
        if(!blocked.empty()){
            const auto offset=static_cast<std::size_t>(tick_%blocked.size());
            for(std::size_t k=0;k<std::min<std::size_t>(blocked.size(),2);++k){
                const auto id=blocked[(offset+k)%blocked.size()];
                if(motion_.split(id,rev,sample))++report.subdivided;
            }
        }
    }
    template<class Sampler>
    static GeometryState certify_spill_path(
        const std::vector<std::array<double,3>>& chain,double y,
        std::uint64_t revision,Sampler&& sample){
        if(chain.size()<2 || chain.size()>8192)return GeometryState::Solid;
        for(std::size_t k=1;k<chain.size();++k){
            const Vec3 a{chain[k-1][0],y,chain[k-1][2]};
            const Vec3 b{chain[k][0],y,chain[k][2]};
            const auto verdict=certify_line(a,b,revision,sample);
            if(verdict!=GeometryState::Free)return verdict;
        }
        return GeometryState::Free;
    }
    using G20LinkKey=std::pair<Id,Id>;
    void g21_schedule_remap(const Id& owner){
        const auto it=basins_.find(owner);
        if(it==basins_.end()||dirty_basins_.contains(owner)||!g21_has_retention_sill(it->second)){
            g21_remap_queue_.set(owner,false);return;
        }
        const auto& stored=core_.reservoir(owner);
        g21_remap_queue_.set(owner,stored.litres>g21_storage_limit(it->second,stored));
    }
    void g20_wake_interfaces(const Id& owner){
        g21_schedule_remap(owner);
        for(const auto& [key,link]:g20_interfaces_){
            (void)link;
            if(key.first==owner||key.second==owner)g20_active_interfaces_.insert(key);
        }
    }
    using G21OwnerTile=std::pair<int,int>;
    static int g21_owner_tile(double x){return static_cast<int>(std::floor(x/4.0));}

    // R8: a prism is a conservative DOMAIN reservation, not fluid volume.
    // Only measured SDF-connected columns contribute to the capacity curve.
    struct G21PrismBox {
        std::array<double,2> low{},high{};
        double bottom=0,top=0;
    };
    struct G21PrismPlane {
        int axis=0; // 0 = X, 1 = Z; vertical plane
        double coordinate=0;
        bool negative=false;
        std::uint64_t revision=0;
    };
    static std::optional<G21PrismBox> g21_prism_box(const Basin& b){
        if(!b.connected_bounds_valid||!b.g20.initialized||
           !b.geometry.certified()||b.geometry.virtual_partition||b.spacing_m<=0)return std::nullopt;
        const auto& q=b.connected_bounds;const double d=b.spacing_m;
        return G21PrismBox{{b.anchor.x+(q[0]-.5)*d,b.anchor.z+(q[2]-.5)*d},
            {b.anchor.x+(q[1]+.5)*d,b.anchor.z+(q[3]+.5)*d},
            b.geometry.bottom_m,b.geometry.top_m};
    }
    static std::optional<G21PrismBox> g21_prism_box(
            const sandbox::fluids::DomainCertificate& cert,double spacing,
            double cap=std::numeric_limits<double>::infinity()){
        if(!cert.certified()||cert.virtual_partition||spacing<=0)return std::nullopt;
        G21PrismBox box;box.bottom=cert.bottom_m;box.top=std::min(cert.top_m,cap);
        if(box.top<=box.bottom+1e-7)return std::nullopt;
        bool found=false;
        double low=cert.bottom_m;
        for(std::size_t i=0;i<cert.slices.size();++i){
            if(low>=box.top-1e-7)break;
            if(cert.open_boundary&&cert.state!="r14_spill_bounded"&&i+1==cert.slices.size())break;
            low=cert.slices[i].head;
            for(const auto& [x,z]:cert.slices[i].centers_xz){
                const std::array<double,2> lo{x-spacing*.5,z-spacing*.5},hi{x+spacing*.5,z+spacing*.5};
                if(!found){box.low=lo;box.high=hi;found=true;}
                else for(std::size_t k=0;k<2;++k){
                    box.low[k]=std::min(box.low[k],lo[k]);box.high[k]=std::max(box.high[k],hi[k]);
                }
            }
        }
        if(!found)return std::nullopt;
        return box;
    }
    static bool g21_prism_overlap(const G21PrismBox& a,const G21PrismBox& b){
        if(std::min(a.top,b.top)<=std::max(a.bottom,b.bottom)+1e-7)return false;
        for(std::size_t k=0;k<2;++k)
            if(std::min(a.high[k],b.high[k])<=std::max(a.low[k],b.low[k])+1e-7)return false;
        return true;
    }
    bool g21_formation_prism_conflict(const G21PrismBox& candidate,const Basin& peer,
                                       std::uint64_t rev)const{
        if(!peer.g20.initialized)return false;
        // The existing current physical outlet receipt may exempt dry
        // clearance only. UNKNOWN, sealed or reserved storage stays full.
        const double cap=g21_formation_reservation_top(peer,rev);
        const auto box=g21_prism_box(peer.geometry,peer.spacing_m,cap);
        return box&&g21_prism_overlap(candidate,*box);
    }
    static bool g21_prism_on_side(const G21PrismBox& box,const G21PrismPlane& plane){
        const auto k=static_cast<std::size_t>(plane.axis);
        return plane.negative?box.high[k]<=plane.coordinate+1e-7:
                              box.low[k]>=plane.coordinate-1e-7;
    }
    const G21PrismPlane* g21_active_prism(const Id& id,const Id& peer,std::uint64_t rev)const{
        const auto own=g21_prism_planes_.find(id);
        if(own==g21_prism_planes_.end())return nullptr;
        const auto entry=own->second.find(peer);
        if(entry==own->second.end()||entry->second.revision!=rev)return nullptr;
        const auto a=basins_.find(id),b=basins_.find(peer);
        if(a==basins_.end()||b==basins_.end()||a->second.revision!=rev||b->second.revision!=rev||
           dirty_basins_.contains(id)||dirty_basins_.contains(peer))return nullptr;
        const auto x=g21_prism_box(a->second),y=g21_prism_box(b->second);
        auto opposite=entry->second;opposite.negative=!opposite.negative;
        if(!x||!y||!g21_prism_on_side(*x,entry->second)||!g21_prism_on_side(*y,opposite))return nullptr;
        return &entry->second;
    }
    std::set<Id> g21_prism_local(const G21PrismBox& box,double pad)const{
        std::set<Id> peers;
        for(int x=g21_owner_tile(box.low[0]-pad);x<=g21_owner_tile(box.high[0]+pad);++x)
            for(int z=g21_owner_tile(box.low[1]-pad);z<=g21_owner_tile(box.high[1]+pad);++z){
                const auto it=g21_owner_index_.find({x,z});
                if(it!=g21_owner_index_.end())peers.insert(it->second.begin(),it->second.end());
            }
        return peers;
    }
    // Negotiate only from two intact, separable installed envelopes. A
    // prospective expansion may trigger negotiation before publication.
    // The plane is fixed for the revision; growth cannot move it around
    // the neighbour. Already interlocked or vertically stacked envelopes
    // need a separate conservative remeasurement, never mass deletion.
    void g21_negotiate_prism(const Id& id,const Id& peer,const G21PrismBox& proposed,
                             std::uint64_t rev){
        if(id==peer||!basins_.contains(id)||!basins_.contains(peer))return;
        if(g21_active_prism(id,peer,rev))return;
        const auto old=g21_prism_planes_.find(id);
        if(old!=g21_prism_planes_.end()){
            const auto entry=old->second.find(peer);
            if(entry!=old->second.end()&&entry->second.revision==rev)return;
        }
        const auto& a=basins_.at(id);const auto& b=basins_.at(peer);
        if(a.revision!=rev||b.revision!=rev||dirty_basins_.contains(id)||dirty_basins_.contains(peer)||
           core_.reservoir(id).material!=core_.reservoir(peer).material)return;
        const auto x=g21_prism_box(a),y=g21_prism_box(b);
        if(!x||!y||std::min(x->top,y->top)<=std::max(x->bottom,y->bottom)+1e-7)return;
        const double pad=2*std::max(a.spacing_m,b.spacing_m);
        for(std::size_t k=0;k<2;++k)
            if(proposed.low[k]>y->high[k]+pad||proposed.high[k]<y->low[k]-pad)return;
        std::optional<G21PrismPlane> best;
        double best_gap=std::numeric_limits<double>::infinity();
        for(std::size_t k=0;k<2;++k){
            const auto t=1-k;
            if(std::min(proposed.high[t],y->high[t])<=std::max(proposed.low[t],y->low[t])+1e-7)continue;
            const bool negative=x->high[k]<=y->low[k]+1e-7;
            const bool positive=y->high[k]<=x->low[k]+1e-7;
            if(!negative&&!positive)continue;
            const double edge=negative?x->high[k]:x->low[k];
            const double foreign=negative?y->low[k]:y->high[k];
            const double gap=std::abs(edge-foreign);
            if(gap>=best_gap)continue;
            // For a large prospective jump, keep all intervening space on
            // the growing side until the actual facing edge of the peer.
            const double coordinate=gap<=pad?(edge+foreign)*.5:foreign;
            best=G21PrismPlane{static_cast<int>(k),coordinate,negative,rev};best_gap=gap;
        }
        if(!best)return;
        g21_prism_planes_[id][peer]=*best;
        best->negative=!best->negative;g21_prism_planes_[peer][id]=*best;
        ++survey_reasons_["g21_prism_plane_negotiated"];
    }
    std::map<Id,std::uint64_t> g21_prism_growth_blockers(const Id& id,
            const sandbox::fluids::DomainCertificate& cert,double spacing,std::uint64_t rev){
        std::map<Id,std::uint64_t> blockers;
        const auto box=g21_prism_box(cert,spacing);
        if(!box)return blockers;
        const auto original=g21_prism_box(basins_.at(id));
        for(const auto& peer:g21_prism_local(*box,2*spacing)){
            if(peer==id)continue;
            g21_negotiate_prism(id,peer,*box,rev);
            const auto& other=basins_.at(peer);
            const auto foreign=g21_prism_box(other);
            // A diagonal or newly vertically intersecting pair may have
            // no negotiated plane yet. Do not permit a new interlocked
            // envelope to be installed through that gap. Existing legacy
            // interlocks require their own mass-preserving migration.
            if(original&&foreign&&!g21_prism_overlap(*original,*foreign)&&
               g21_prism_overlap(*box,*foreign))
                blockers.emplace(peer,other.surface_generation);
        }
        const auto own=g21_prism_planes_.find(id);
        if(own==g21_prism_planes_.end()){
            if(!blockers.empty())++survey_reasons_["g21_prism_publication_pending"];
            return blockers;
        }
        for(const auto& [peer,stored]:own->second){
            (void)stored;
            const auto* plane=g21_active_prism(id,peer,rev);
            if(plane&&!g21_prism_on_side(*box,*plane))
                blockers.emplace(peer,basins_.at(peer).surface_generation);
        }
        if(!blockers.empty())++survey_reasons_["g21_prism_publication_pending"];
        return blockers;
    }

    // R8-B2a: only withdraw a DRY upper reservation of a current
    // provisional certificate. A cut through wet storage is never a
    // valid migration. Preserve every measured knot/band below the cut,
    // its original rooted SDF graph, owner identity, head and litres.
    struct G21PrismMigrationCandidate {
        sandbox::fluids::DomainCertificate cert;
        std::optional<r14::G20RuntimeCertificate> progress;
    };
    static std::optional<double> g21_prism_required_top(const Basin& b,Litres mass){
        const auto& c=b.geometry.capacity;
        const auto it=std::lower_bound(c.begin(),c.end(),mass,
            [](const auto& p,Litres n){return p.litres<n;});
        if(it==c.end()||c.size()<2)return std::nullopt;
        return (it==c.begin()?std::next(it):it)->head_m;
    }
    std::optional<G21PrismMigrationCandidate> g21_prism_migration_candidate(
            const Basin& b,const G21PrismPlane& plane,std::uint64_t rev)const{
        const auto box=g21_prism_box(b);
        if(!box)return std::nullopt;
        G21PrismMigrationCandidate out;
        if(g21_prism_on_side(*box,plane)){out.cert=b.geometry;return out;}
        // Do not retire a physical sill or an existing control to fit a
        // box. Their remeasurement is a separate topology transaction.
        if(b.geometry.state!="r14_retained_pending"||b.geometry.physical_sill||
           b.geometry.open_boundary||!b.outlets.empty()||!b.conditional_mouths.empty()||
           std::isfinite(b.conditional_external_sill_m)||g21_spill_resume_.contains(b.id)||
           g20_merged_patches_.contains(b.id))return std::nullopt;
        const auto it=g20_owner_progress_.find(b.id);
        if(it==g20_owner_progress_.end())return std::nullopt;
        const auto& saved=it->second;
        const auto& g=saved.geometry;const auto& graph=g.closed;
        if(saved.revision!=rev||g.revision!=rev||!saved.selected||!g.initialized||
           graph.joint_horizon()||graph.tiled||graph.migrating||!graph.done||
           graph.node_count()>32768||graph.levels.empty()||
           graph.anchor.x!=b.anchor.x||graph.anchor.z!=b.anchor.z||
           graph.bottom!=b.geometry.bottom_m||graph.spacing!=b.spacing_m||
           g.retained.capacity.size()!=b.geometry.capacity.size()||
           g.retained.slices.size()!=b.geometry.slices.size())return std::nullopt;
        for(std::size_t i=0;i<g.retained.capacity.size();++i){
            const auto& x=g.retained.capacity[i];const auto& y=b.geometry.capacity[i];
            if(x.head_m!=y.head_m||x.litres!=y.litres)return std::nullopt;
        }
        for(std::size_t i=0;i<g.retained.slices.size();++i){
            const auto& x=g.retained.slices[i];const auto& y=b.geometry.slices[i];
            if(x.head!=y.head||x.connected_volume!=y.connected_volume||
               x.centers_xz!=y.centers_xz)return std::nullopt;
        }
        const auto& owner=core_.reservoir(b.id);
        const auto required=g21_prism_required_top(b,owner.litres);
        if(!required||b.geometry.capacity.size()!=b.geometry.slices.size()+1)return std::nullopt;
        const auto axis=static_cast<std::size_t>(plane.axis);
        const auto allowed=[&](double x,double z){
            const std::array<double,2> p{x,z};const double v=p[axis];
            return plane.negative?v+b.spacing_m*.5<=plane.coordinate+1e-7:
                                  v-b.spacing_m*.5>=plane.coordinate-1e-7;
        };
        // Maximal original capacity prefix wholly on the chosen side.
        std::size_t count=0;
        for(const auto& layer:b.geometry.slices){
            if(std::any_of(layer.centers_xz.begin(),layer.centers_xz.end(),
                [&](const auto& p){return !allowed(p.first,p.second);}))break;
            ++count;
        }
        if(!count||count==b.geometry.slices.size()||
           b.geometry.capacity[count].head_m<*required-1e-7)return std::nullopt;
        out.cert=b.geometry;out.cert.capacity.resize(count+1);out.cert.slices.resize(count);
        out.cert.top_m=out.cert.capacity.back().head_m;out.cert.spill_head_m=out.cert.top_m;
        const int cm=static_cast<int>(std::llround((out.cert.top_m-graph.bottom)*100.));
        const auto level=std::find(graph.levels.begin(),graph.levels.end(),cm);
        if(level==graph.levels.end()||std::abs(graph.bottom+cm*.01-out.cert.top_m)>1e-7)
            return std::nullopt;
        const auto n=static_cast<std::size_t>(level-graph.levels.begin()+1);
        // Retained graph must have an actual rooted path for EVERY
        // preserved cell, with no route via a discarded upper layer.
        // Never turn a disconnected dry or wet cavity into a new root.
        r14::G20RuntimeCertificate next;
        next.selected=true;next.revision=rev;next.seed=saved.seed;next.bed=saved.bed;
        next.seed_reason="prism_dry_prefix_migration";
        next.bed_cursor.fine_horizontal_edges=graph.fine_horizontal_edges;
        next.allow_local_partition=false;
        auto& ng=next.geometry;ng.initialize(graph.anchor,graph.bottom,rev,graph.spacing);
        ng.allow_local_partition=false;
        auto& closed=ng.closed;
        closed.levels.assign(graph.levels.begin(),graph.levels.begin()+static_cast<std::ptrdiff_t>(n));
        closed.radius=graph.radius;closed.horizontal_pages=graph.horizontal_pages;
        closed.fine_horizontal_edges=graph.fine_horizontal_edges;
        const auto cells=graph.all_cells();
        const sandbox::fluids::DomainCell root{0,0,0};
        if(!graph.contains_cell(root)||graph.parent_of(root))return std::nullopt;
        std::map<sandbox::fluids::DomainCell,std::vector<sandbox::fluids::DomainCell>> children;
        std::size_t retained_nodes=0;
        for(const auto& c:cells){
            if(static_cast<std::size_t>(c.y)>=n)continue;
            const auto p=graph.world(c);
            if(!allowed(p.x,p.z))return std::nullopt;
            ++retained_nodes;
            if(r14::g20_same_cell(c,root))continue;
            const auto parent=graph.parent_of(c);
            if(!parent||static_cast<std::size_t>(parent->y)>=n||!graph.contains_cell(*parent))
                return std::nullopt;
            children[*parent].push_back(c);
        }
        std::deque<sandbox::fluids::DomainCell> todo{root};
        closed.insert_cell(root);
        while(!todo.empty()){
            const auto p=todo.front();todo.pop_front();
            const auto kids=children.find(p);
            if(kids==children.end())continue;
            for(const auto& c:kids->second){
                if(!closed.insert_cell(c))return std::nullopt;
                closed.set_parent(c,p);todo.push_back(c);
            }
        }
        if(closed.node_count()!=retained_nodes)return std::nullopt;
        // Also require every measured footprint centre to have its
        // exact original graph node. No synthetic certificate repair.
        for(const auto& layer:out.cert.slices){
            const int k=static_cast<int>(std::llround((layer.head-graph.bottom)*100.));
            const auto l=std::find(closed.levels.begin(),closed.levels.end(),k);
            if(l==closed.levels.end())return std::nullopt;
            for(const auto& [x,z]:layer.centers_xz){
                const int ix=static_cast<int>(std::llround((x-b.anchor.x)/b.spacing_m));
                const int iz=static_cast<int>(std::llround((z-b.anchor.z)/b.spacing_m));
                if(!closed.contains_cell({ix,static_cast<int>(l-closed.levels.begin()),iz}))
                    return std::nullopt;
            }
        }
        std::vector<CapacityPoint> points;
        for(const auto& k:out.cert.capacity)points.push_back({k.head_m,k.litres});
        const Capacity curve(std::move(points));
        if(curve.maximum()<owner.litres||std::abs(curve.head(owner.litres)-owner.head())>1e-8||
           !g21_resume_covers_wet(b,out.cert,owner.head()))return std::nullopt;
        closed.seed_done=true;closed.done=true;closed.allow_partition_work=true;
        out.cert.connected_cells=closed.node_count();
        ng.retained=out.cert;ng.search.local_cm=cm;ng.search.target_cm=cm+10;
        ng.independent_contact_seen=true;
        if(!ng.enable_independent_owner_growth())return std::nullopt;
        ng.last=r14::CutVerdict::LocalPartition;
        next.state="PENDING_G21_INDEPENDENT_GROWTH";
        out.progress=std::move(next);
        return out;
    }
    bool g21_try_prism_migration(const G20LinkKey& key,std::uint64_t rev){
        const auto ai=basins_.find(key.first),bi=basins_.find(key.second);
        if(ai==basins_.end()||bi==basins_.end())return false;
        const auto& a=ai->second;const auto& b=bi->second;
        const auto x=g21_prism_box(a),y=g21_prism_box(b);
        if(!x||!y||!g21_prism_overlap(*x,*y)||a.revision!=rev||b.revision!=rev||
           dirty_basins_.contains(a.id)||dirty_basins_.contains(b.id)||
           core_.reservoir(a.id).material!=core_.reservoir(b.id).material)return false;
        const auto ah=g21_prism_required_top(a,core_.reservoir(a.id).litres);
        const auto bh=g21_prism_required_top(b,core_.reservoir(b.id).litres);
        if(!ah||!bh)return false;
        const auto aw=g21_prism_box(a.geometry,a.spacing_m,*ah);
        const auto bw=g21_prism_box(b.geometry,b.spacing_m,*bh);
        if(!aw||!bw)return false;
        // Prefer the narrowest separation between the actual occupied
        // envelopes, not an arbitrary midplane through water.
        std::vector<std::pair<double,G21PrismPlane>> choices;
        for(std::size_t k=0;k<2;++k){
            const bool negative=aw->high[k]<=bw->low[k]+1e-7;
            const bool positive=bw->high[k]<=aw->low[k]+1e-7;
            if(!negative&&!positive)continue;
            const double p=negative?aw->high[k]:aw->low[k];
            const double q=negative?bw->low[k]:bw->high[k];
            choices.push_back({std::abs(p-q),{static_cast<int>(k),(p+q)*.5,negative,rev}});
        }
        std::stable_sort(choices.begin(),choices.end(),[](const auto& l,const auto& r){
            return l.first<r.first;
        });
        for(const auto& [gap,plane]:choices){
            (void)gap;
            auto opposite=plane;opposite.negative=!plane.negative;
            auto left=g21_prism_migration_candidate(a,plane,rev);
            auto right=g21_prism_migration_candidate(b,opposite,rev);
            if(!left||!right||(!left->progress&&!right->progress))continue;
            const auto lx=g21_prism_box(left->cert,a.spacing_m),rx=g21_prism_box(right->cert,b.spacing_m);
            if(!lx||!rx||!g21_prism_on_side(*lx,plane)||!g21_prism_on_side(*rx,opposite)||
               g21_prism_overlap(*lx,*rx)||g20_domains_overlap(left->cert,a.spacing_m,right->cert,b.spacing_m))
                continue;
            // No third owner's reservation is changed. A subset cannot
            // introduce overlap, but check current actual wet ownership
            // and all already negotiated planes before committing.
            auto safe=[&](const Basin& old,const G21PrismMigrationCandidate& candidate,
                          const G21PrismBox& envelope,const Id& peer){
                for(const auto& other:g21_prism_local(envelope,0.0)){
                    if(other==old.id||other==peer)continue;
                    const auto& foreign=basins_.at(other);
                    if(g20_domains_overlap(candidate.cert,old.spacing_m,foreign.geometry,foreign.spacing_m))
                        return false;
                    const auto* prior=g21_active_prism(old.id,other,rev);
                    if(prior&&!g21_prism_on_side(envelope,*prior))return false;
                }
                return true;
            };
            if(!safe(a,*left,*lx,b.id)||!safe(b,*right,*rx,a.id))continue;
            // Both candidates are fully validated before the first
            // mutation. No debit, transfer, mouth or new owner is made.
            const Id aid=a.id,bid=b.id;
            auto install=[&](const Id& id,G21PrismMigrationCandidate& candidate){
                if(!candidate.progress)return;
                auto& live=basins_.at(id);
                std::vector<CapacityPoint> points;
                for(const auto& p:candidate.cert.capacity)points.push_back({p.head_m,p.litres});
                { rf::Tx event("RF22D_CAPACITY"); event.args(tick_,rev);
                event.r('B',core_.reservoir(id));
                core_.revise_capacity(id,Capacity(std::move(points)),rev);
                event.r('A',core_.reservoir(id)); }
                live.geometry=std::move(candidate.cert);live.spill_m=live.geometry.top_m;
                live.r14_status="PENDING_G21_INDEPENDENT_GROWTH";
                live.publication_block.reset();
                auto& progress=g20_owner_progress_.insert_or_assign(id,std::move(*candidate.progress)).first->second;
                live.g20=progress.diagnostic(r14_shared_cache_);
                live.r14_rectangle_radius=static_cast<std::size_t>(progress.geometry.closed.radius);
                index_certified_basin(live);
            };
            install(aid,*left);install(bid,*right);
            g21_prism_planes_[aid][bid]=plane;g21_prism_planes_[bid][aid]=opposite;
            g21_update_owner_index(aid);g21_update_owner_index(bid);
            ++survey_reasons_["g21_prism_dry_migration_committed"];
            return true;
        }
        ++survey_reasons_["g21_prism_migration_unproved"];
        return false;
    }

    // B2b first safe wet case: equal actual heads at a common measured
    // knot, same lattice and bottom, no live controls to reparent.
    // Re-label the existing water cells; never teleport water from one
    // elevation, disconnected cave, or arbitrary bounding box to another.
    enum class G21WetPrismResult {Refused,Pending,Committed};
    template<class Sampler>
    G21WetPrismResult g21_try_wet_prism_migration(const G20LinkKey& key,
            std::uint64_t rev,Sampler&& sdf){
        using Cell=sandbox::fluids::DomainCell;
        constexpr std::size_t node_limit=96;
        constexpr double eps=1e-7;
        const auto refuse=G21WetPrismResult::Refused;
        const auto pending=G21WetPrismResult::Pending;
        const auto ai=basins_.find(key.first),bi=basins_.find(key.second);
        if(ai==basins_.end()||bi==basins_.end())return refuse;
        const auto& a=ai->second;const auto& b=bi->second;
        const auto& ra=core_.reservoir(a.id);const auto& rb=core_.reservoir(b.id);
        if(a.revision!=rev||b.revision!=rev||ra.terrain_revision!=rev||rb.terrain_revision!=rev||
           dirty_basins_.contains(a.id)||dirty_basins_.contains(b.id)||ra.material!=rb.material||
           ra.litres<=0||rb.litres<=0||std::abs(ra.head()-rb.head())>eps||
           std::abs(a.spacing_m-b.spacing_m)>eps||a.spacing_m<=0||
           std::abs(a.geometry.bottom_m-b.geometry.bottom_m)>eps)return refuse;
        const auto ax=g21_prism_box(a),bx=g21_prism_box(b);
        if(!ax||!bx||!g21_prism_overlap(*ax,*bx)||
           g20_domains_overlap(a.geometry,a.spacing_m,b.geometry,b.spacing_m))return refuse;
        const double head=ra.head(),spacing=a.spacing_m,bottom=a.geometry.bottom_m;
        // Incoming physical controls also need reparenting if their
        // destination footprint changes. Leave these pairs untouched.
        for(const auto& [id,outlet]:core_.openings()){
            (void)id;
            if(outlet.state!=OutletState::Sealed&&
               (outlet.geometry.source==a.id||outlet.geometry.source==b.id||
                outlet.geometry.downstream_owner==a.id||outlet.geometry.downstream_owner==b.id))return refuse;
        }
        auto graph_for=[&](const Basin& owner,const Reservoir& stored)->const r14::G20Flood*{
            if(owner.geometry.state!="r14_retained_pending"||owner.geometry.physical_sill||
               owner.geometry.open_boundary||owner.geometry.virtual_partition||
               !owner.outlets.empty()||!owner.conditional_mouths.empty()||
               std::isfinite(owner.conditional_external_sill_m)||g21_spill_resume_.contains(owner.id)||
               g20_merged_patches_.contains(owner.id))return nullptr;
            const auto it=g20_owner_progress_.find(owner.id);
            if(it==g20_owner_progress_.end())return nullptr;
            const auto& saved=it->second;const auto& geom=saved.geometry;const auto& f=geom.closed;
            if(!saved.selected||saved.revision!=rev||geom.revision!=rev||!geom.initialized||
               !f.done||f.migrating||f.tiled||f.joint_horizon()||f.node_count()>node_limit||
               f.levels.empty()||std::abs(f.spacing-spacing)>eps||std::abs(f.bottom-bottom)>eps||
               f.anchor.x!=owner.anchor.x||f.anchor.z!=owner.anchor.z||
               geom.retained.capacity.size()!=owner.geometry.capacity.size()||
               geom.retained.slices.size()!=owner.geometry.slices.size())return nullptr;
            bool knot=false;
            for(std::size_t i=0;i<geom.retained.capacity.size();++i){
                const auto& p=geom.retained.capacity[i];const auto& q=owner.geometry.capacity[i];
                if(p.head_m!=q.head_m||p.litres!=q.litres)return nullptr;
                knot|=p.litres==stored.litres&&std::abs(p.head_m-head)<=eps;
            }
            if(!knot)return nullptr;
            for(std::size_t i=0;i<geom.retained.slices.size();++i){
                const auto& p=geom.retained.slices[i];const auto& q=owner.geometry.slices[i];
                if(p.head!=q.head||p.connected_volume!=q.connected_volume||p.centers_xz!=q.centers_xz)
                    return nullptr;
            }
            return &f;
        };
        const auto* ga=graph_for(a,ra);const auto* gb=graph_for(b,rb);
        if(!ga||!gb||ga->node_count()+gb->node_count()>node_limit)return refuse;
        const int cm=static_cast<int>(std::llround((head-bottom)*100.));
        if(cm<=0||std::abs(bottom+cm*.01-head)>eps)return refuse;
        const auto la=std::find(ga->levels.begin(),ga->levels.end(),cm);
        const auto lb=std::find(gb->levels.begin(),gb->levels.end(),cm);
        if(la==ga->levels.end()||lb==gb->levels.end())return refuse;
        const auto n=static_cast<std::size_t>(la-ga->levels.begin()+1);
        if(static_cast<std::size_t>(lb-gb->levels.begin()+1)!=n||
           !std::equal(ga->levels.begin(),std::next(la),gb->levels.begin()))return refuse;
        const std::vector<int> levels(ga->levels.begin(),std::next(la));
        const double dx=(b.anchor.x-a.anchor.x)/spacing,dz=(b.anchor.z-a.anchor.z)/spacing;
        if(std::abs(dx-std::round(dx))>eps||std::abs(dz-std::round(dz))>eps||
           std::abs(dx)>256||std::abs(dz)>256)return refuse;
        const int ox=static_cast<int>(std::llround(dx)),oz=static_cast<int>(std::llround(dz));
        if(!ox&&!oz)return refuse;
        const Cell root_a{0,0,0},root_b{ox,0,oz};
        std::set<Cell> cells,old_wet;
        auto collect=[&](const Basin& owner,const r14::G20Flood& f,int xoff,int zoff){
            for(const auto& c:f.all_cells()){
                if(c.y<0)return false;
                if(static_cast<std::size_t>(c.y)>=n)continue;
                if(!cells.insert({c.x+xoff,c.y,c.z+zoff}).second)return false;
            }
            // Every certified wet footprint must occur in the measured
            // graph; no dropped or newly fabricated water-bearing column.
            for(const auto& layer:owner.geometry.slices){
                if(layer.head>head+eps)break;
                const int k=static_cast<int>(std::llround((layer.head-bottom)*100.));
                const auto level=std::find(levels.begin(),levels.end(),k);
                if(level==levels.end())return false;
                for(const auto& [x,z]:layer.centers_xz){
                    const double ix=(x-owner.anchor.x)/spacing,iz=(z-owner.anchor.z)/spacing;
                    if(std::abs(ix-std::round(ix))>eps||std::abs(iz-std::round(iz))>eps)return false;
                    const Cell local{static_cast<int>(std::llround(ix)),
                        static_cast<int>(level-levels.begin()),static_cast<int>(std::llround(iz))};
                    if(!f.contains_cell(local)||!old_wet.insert({local.x+xoff,local.y,local.z+zoff}).second)
                        return false;
                }
            }
            return true;
        };
        if(!collect(a,*ga,0,0)||!collect(b,*gb,ox,oz)||
           !cells.contains(root_a)||!cells.contains(root_b)||old_wet.empty())return refuse;
        constexpr std::array<Cell,6> directions={Cell{1,0,0},Cell{-1,0,0},Cell{0,0,1},
            Cell{0,0,-1},Cell{0,1,0},Cell{0,-1,0}};
        const auto world=[&](Cell c){return ga->world(c);};
        r14::RevisionCache cache(rev);cache.next_frame(6000);
        std::array<int,2> axes{0,1};
        if(std::abs(oz)>std::abs(ox))std::swap(axes[0],axes[1]);
        for(const int axis:axes){
            const int delta=axis==0?ox:oz;
            if(!delta)continue;
            const int cut=static_cast<int>(std::floor((static_cast<double>(delta)-1.)*.5));
            const double origin=axis==0?a.anchor.x:a.anchor.z;
            const G21PrismPlane plane{axis,origin+(cut+.5)*spacing,delta>0,rev};
            auto opposite=plane;opposite.negative=!plane.negative;
            const auto side_a=[&](Cell c){const int u=axis==0?c.x:c.z;return plane.negative?u<=cut:u>cut;};
            if(!side_a(root_a)||side_a(root_b))continue;
            // Re-prove every retained spanning-tree edge on its own
            // side. No use of a path looping around the negotiated plane.
            auto build=[&](const Basin& owner,Cell root,bool left,
                           r14::G20RuntimeCertificate& out){
                out.selected=true;out.revision=rev;out.allow_local_partition=false;
                out.seed=owner.anchor;out.seed_reason="prism_wet_repartition";
                auto& geom=out.geometry;geom.initialize(owner.anchor,bottom,rev,spacing);
                geom.allow_local_partition=false;
                auto& f=geom.closed;f.levels=levels;f.fine_horizontal_edges=true;
                const int sx=root.x,sz=root.z;
                auto local=[&](Cell c){return Cell{c.x-sx,c.y,c.z-sz};};
                std::set<Cell> reached{root};std::deque<Cell> queue{root};
                f.insert_cell(local(root));
                while(!queue.empty()){
                    const auto c=queue.front();queue.pop_front();
                    for(const auto& d:directions){
                        const Cell q{c.x+d.x,c.y+d.y,c.z+d.z};
                        if(!cells.contains(q)||side_a(q)!=left||reached.contains(q))continue;
                        const auto ok=r14::g20_owner_segment(world(c),world(q),rev,sdf,cache);
                        if(!ok)return false;
                        if(!*ok)continue;
                        reached.insert(q);queue.push_back(q);
                        f.insert_cell(local(q));f.set_parent(local(q),local(c));
                        f.radius=std::max({f.radius,std::abs(q.x-sx),std::abs(q.z-sz)});
                    }
                }
                const auto expected=static_cast<std::size_t>(std::count_if(cells.begin(),cells.end(),
                    [&](Cell c){return side_a(c)==left;}));
                if(reached.size()!=expected)return false;
                f.done=true;f.seed_done=true;f.allow_partition_work=true;
                r14::G20VolumeCursor volume;
                if(!volume.advance(f,0,rev,sdf,cache))return false;
                volume.commit(f,geom.retained);
                if(!geom.retained.certified()||std::abs(geom.retained.top_m-head)>eps||
                   geom.retained.capacity.back().litres<=0)return false;
                geom.search.local_cm=cm;geom.search.target_cm=cm+10;
                geom.independent_contact_seen=true;
                if(!geom.enable_independent_owner_growth())return false;
                geom.last=r14::CutVerdict::LocalPartition;
                out.state="PENDING_G21_INDEPENDENT_GROWTH";
                out.bed.known=true;out.bed.bottom_m=bottom;out.bed.reason="SDF_PRISM_REMEASURE";
                return true;
            };
            r14::G20RuntimeCertificate pa,pb;
            if(!build(a,root_a,true,pa)||!build(b,root_b,false,pb)){
                if(cache.pending_budget()||cache.pending_unknown())return pending;
                continue;
            }
            const auto& ca=pa.geometry.retained;const auto& cb=pb.geometry.retained;
            const auto aa=g21_prism_box(ca,spacing),bb=g21_prism_box(cb,spacing);
            if(!aa||!bb||!g21_prism_on_side(*aa,plane)||!g21_prism_on_side(*bb,opposite)||
               g21_prism_overlap(*aa,*bb)||g20_domains_overlap(ca,spacing,cb,spacing))continue;
            std::set<Cell> measured;
            auto record=[&](const sandbox::fluids::DomainCertificate& cert){
                for(const auto& layer:cert.slices){
                    const int k=static_cast<int>(std::llround((layer.head-bottom)*100.));
                    const auto l=std::find(levels.begin(),levels.end(),k);
                    if(l==levels.end())return false;
                    for(const auto& [x,z]:layer.centers_xz){
                        const Cell c{static_cast<int>(std::llround((x-a.anchor.x)/spacing)),
                            static_cast<int>(l-levels.begin()),static_cast<int>(std::llround((z-a.anchor.z)/spacing))};
                        if(!measured.insert(c).second)return false;
                    }
                }
                return true;
            };
            if(!record(ca)||!record(cb)||measured.size()!=old_wet.size()||
               !std::equal(measured.begin(),measured.end(),old_wet.begin(),r14::g20_same_cell))continue;
            const Litres va=ca.capacity.back().litres,vb=cb.capacity.back().litres;
            if(add_exact(va,vb)!=add_exact(ra.litres,rb.litres))continue;
            // Require a genuinely submerged connector through the new
            // separating face; no connection inferred from envelope touch.
            std::optional<Vec3> focus;
            for(const auto& c:measured){
                if(!side_a(c))continue;
                const int step=plane.negative?1:-1;
                const Cell q{c.x+(axis==0?step:0),c.y,c.z+(axis==1?step:0)};
                if(!measured.contains(q)||side_a(q))continue;
                const auto p=world(c),z=world(q);
                const auto ok=r14::g20_owner_segment(p,z,rev,sdf,cache);
                if(!ok)return pending;
                if(*ok){focus=(p+z)*.5;break;}
            }
            if(!focus)continue;
            auto third_safe=[&](const Basin& old,const sandbox::fluids::DomainCertificate& cert,
                                const G21PrismBox& box,const Id& peer){
                for(const auto& other:g21_prism_local(box,0.0)){
                    if(other==old.id||other==peer)continue;
                    const auto& foreign=basins_.at(other);
                    const auto reserved=g21_prism_box(foreign);
                    if((reserved&&g21_prism_overlap(box,*reserved))||
                       g20_domains_overlap(cert,spacing,foreign.geometry,foreign.spacing_m))return false;
                }
                const auto planes=g21_prism_planes_.find(old.id);
                if(planes!=g21_prism_planes_.end())for(const auto& [other,stamp]:planes->second){
                    (void)stamp;
                    if(other==peer)continue;
                    const auto* prior=g21_active_prism(old.id,other,rev);
                    if(prior&&!g21_prism_on_side(box,*prior))return false;
                }
                return true;
            };
            if(!third_safe(a,ca,*aa,b.id)||!third_safe(b,cb,*bb,a.id))continue;
            auto curve=[](const sandbox::fluids::DomainCertificate& cert){
                std::vector<CapacityPoint> points;
                for(const auto& k:cert.capacity)points.push_back({k.head_m,k.litres});
                return Capacity(std::move(points));
            };
            const Id aid=a.id,bid=b.id;
            const Litres old_a=ra.litres;
            if(!core_.repartition_live_pair(aid,bid,curve(ca),curve(cb),va,vb,rev))continue;
            auto install=[&](const Id& id,r14::G20RuntimeCertificate& progress){
                auto& owner=basins_.at(id);
                owner.geometry=progress.geometry.retained;owner.spill_m=owner.geometry.top_m;
                owner.r14_status=progress.state;owner.publication_block.reset();
                owner.g20=progress.diagnostic(cache);
                owner.r14_rectangle_radius=static_cast<std::size_t>(progress.geometry.closed.radius);
                g20_owner_progress_.insert_or_assign(id,std::move(progress));
                index_certified_basin(owner);
            };
            install(aid,pa);install(bid,pb);
            g21_prism_planes_[aid][bid]=plane;g21_prism_planes_[bid][aid]=opposite;
            g21_update_owner_index(aid);g21_update_owner_index(bid);
            g21_register_physical_link(aid,bid,*focus,rev,Id{},true);
            // Geometry generations invalidate the previous section proof.
            // This relabeling is deliberately NOT counted as hydraulic Q.
            auto& link=g21_physical_links_.at(key);
            link.awake=true;link.observed=false;link.section.reset();link.section_hint.reset();
            link.prism_sections.clear();
            link.area=0;link.residual=0;link.full_pressure_proved=false;
            g20_wake_interfaces(aid);g20_wake_interfaces(bid);
            ++survey_reasons_["g21_prism_wet_migration_committed"];
            survey_reasons_["g21_prism_wet_relabelled_litres"]+=
                static_cast<std::uint64_t>(va>=old_a?va-old_a:old_a-va);
            return G21WetPrismResult::Committed;
        }
        return refuse;
    }
    // Local event admission through the owner index; at most one pair
    // gets a migration turn every 20 ticks. Sleeping pairs only retry on
    // changed revision, generation or required measured capacity knot.
    using G21PrismMigrationStamp=std::tuple<std::uint64_t,std::uint64_t,std::uint64_t,double,double,double>;
    template<class Sampler>
    void g21_process_prism_migrations(std::uint64_t rev,Sampler&& sdf){
        if(g21_prism_migrations_.empty()||tick_%20!=0)return;
        auto it=g21_last_prism_migration_?g21_prism_migrations_.upper_bound(*g21_last_prism_migration_):
            g21_prism_migrations_.begin();
        if(it==g21_prism_migrations_.end())it=g21_prism_migrations_.begin();
        const auto key=it->first;g21_last_prism_migration_=key;
        const auto a=basins_.find(key.first),b=basins_.find(key.second);
        if(a==basins_.end()||b==basins_.end()){
            g21_prism_migrations_.erase(key);g21_prism_retry_tick_.erase(key);return;
        }
        const auto x=g21_prism_box(a->second),y=g21_prism_box(b->second);
        if(!x||!y||!g21_prism_overlap(*x,*y)){
            g21_prism_migrations_.erase(key);g21_prism_retry_tick_.erase(key);return;
        }
        if(dirty_basins_.contains(key.first)||dirty_basins_.contains(key.second)||
           a->second.revision!=rev||b->second.revision!=rev)return;
        const auto ah=g21_prism_required_top(a->second,core_.reservoir(key.first).litres);
        const auto bh=g21_prism_required_top(b->second,core_.reservoir(key.second).litres);
        if(!ah||!bh)return;
        const double ha=core_.reservoir(key.first).head(),hb=core_.reservoir(key.second).head();
        const double common=std::abs(ha-hb)<=1e-7?ha:-std::numeric_limits<double>::infinity();
        const G21PrismMigrationStamp stamp{rev,a->second.surface_generation,b->second.surface_generation,*ah,*bh,common};
        if(it->second&&*it->second==stamp)return;
        const auto retry=g21_prism_retry_tick_.find(key);
        if(retry!=g21_prism_retry_tick_.end()&&tick_<retry->second)return;
        it->second=stamp;
        if(g21_try_prism_migration(key,rev)){
            g21_prism_migrations_.erase(key);g21_prism_retry_tick_.erase(key);return;
        }
        if(!std::isfinite(common))return;
        const auto result=g21_try_wet_prism_migration(key,rev,sdf);
        if(result==G21WetPrismResult::Committed){
            g21_prism_migrations_.erase(key);g21_prism_retry_tick_.erase(key);
        }else if(result==G21WetPrismResult::Pending){
            // Streamed UNKNOWN/budget debt is not a permanent geometry veto.
            // Throttle unchanged retries without inventing air.
            g21_prism_migrations_.at(key).reset();
            g21_prism_retry_tick_[key]=tick_+200;
            ++survey_reasons_["g21_prism_wet_migration_pending_sdf"];
        }else{
            g21_prism_retry_tick_.erase(key);
            ++survey_reasons_["g21_prism_wet_migration_unproved"];
        }
    }
    void g21_remove_prism_planes(const Id& id){
        for(auto it=g21_prism_migrations_.begin();it!=g21_prism_migrations_.end();){
            if(it->first.first==id||it->first.second==id){
                g21_prism_retry_tick_.erase(it->first);it=g21_prism_migrations_.erase(it);
            }else ++it;
        }
        const auto it=g21_prism_planes_.find(id);
        if(it==g21_prism_planes_.end())return;
        for(const auto& [peer,plane]:it->second){
            (void)plane;
            auto other=g21_prism_planes_.find(peer);
            if(other!=g21_prism_planes_.end())other->second.erase(id);
        }
        g21_prism_planes_.erase(it);
    }
    void g21_remove_owner_index(const Id& owner){
        auto found=g21_owner_index_keys_.find(owner);
        if(found==g21_owner_index_keys_.end())return;
        for(const auto& key:found->second){
            g21_owner_tile_epoch_[key]=++g21_owner_epoch_;
            auto it=g21_owner_index_.find(key);
            if(it==g21_owner_index_.end())continue;
            it->second.erase(owner);if(it->second.empty())g21_owner_index_.erase(it);
        }
        g21_owner_index_keys_.erase(found);
    }
    void g21_update_owner_index(const Id& id){
        g21_remove_owner_index(id);
        const auto it=basins_.find(id);
        if(it==basins_.end()||!it->second.connected_bounds_valid)return;
        it->second.g21_full_storage_reserved=g21_full_storage_disjoint(it->second);
        const auto& b=it->second;
        const auto& box=b.connected_bounds;const double step=b.spacing_m;
        const int x0=g21_owner_tile(b.anchor.x+(box[0]-.5)*step);
        const int x1=g21_owner_tile(b.anchor.x+(box[1]+.5)*step);
        const int z0=g21_owner_tile(b.anchor.z+(box[2]-.5)*step);
        const int z1=g21_owner_tile(b.anchor.z+(box[3]+.5)*step);
        for(int x=x0;x<=x1;++x)for(int z=z0;z<=z1;++z){
            const G21OwnerTile key{x,z};g21_owner_index_[key].insert(id);
            g21_owner_tile_epoch_[key]=++g21_owner_epoch_;
            g21_owner_index_keys_[id].push_back(key);
        }
        if(const auto envelope=g21_prism_box(b))
            for(const auto& peer:g21_prism_local(*envelope,2*step)){
                if(peer==id)continue;
                const auto& other=basins_.at(peer);
                const auto peer_box=g21_prism_box(other);
                if(peer_box&&g21_prism_overlap(*envelope,*peer_box)&&
                   core_.reservoir(id).material==core_.reservoir(peer).material){
                    const G20LinkKey key=id<peer?G20LinkKey{id,peer}:G20LinkKey{peer,id};
                    g21_prism_migrations_.try_emplace(key,std::nullopt);
                }
                g21_negotiate_prism(id,peer,*envelope,b.revision);
            }
    }
    std::vector<r14::G20OwnerBoundary> g21_owner_hits(const Id& self,Vec3 p,
            double low,double high,double spacing,std::uint64_t rev,const Id& jointly_remeasured={},
            bool reserve_full_domain=false)const{
        std::vector<r14::G20OwnerBoundary> hits;
        std::set<Id> local;
        for(int x=g21_owner_tile(p.x-spacing*.5);x<=g21_owner_tile(p.x+spacing*.5);++x)
            for(int z=g21_owner_tile(p.z-spacing*.5);z<=g21_owner_tile(p.z+spacing*.5);++z){
                const auto it=g21_owner_index_.find({x,z});
                if(it!=g21_owner_index_.end())local.insert(it->second.begin(),it->second.end());
            }
        for(const auto& id:local){
            if(id==self||id==jointly_remeasured)continue;
            const auto& b=basins_.at(id);const auto& owner=core_.reservoir(id);
            const auto& slices=b.geometry.slices;
            if(!b.g20.initialized||slices.empty()||!b.geometry.certified())continue;
            const double top=reserve_full_domain?b.geometry.top_m:
                std::min(b.geometry.top_m,g21_formation_reservation_top(b,rev));
            if(high<=b.bottom_m+1e-7||p.y>top+4.0)continue;
            const double step=b.spacing_m,reach=(step+spacing)*.5;
            const int cx=static_cast<int>(std::llround((p.x-b.anchor.x)/step));
            const int cz=static_cast<int>(std::llround((p.z-b.anchor.z)/step));
            const int cells=static_cast<int>(std::ceil(reach/step));
            // Start at the uppermost retained slice intersecting the
            // candidate band, or below it for a projected contact.
            auto stop=std::lower_bound(slices.begin(),slices.end(),std::min(high,top),
                [](const auto& slice,double h){return slice.head<h;});
            if(stop==slices.end())--stop;
            std::optional<r14::G20OwnerBoundary> best;
            double best_distance=std::numeric_limits<double>::infinity();
            for(auto layer=stop;;--layer){
                const auto i=static_cast<int>(layer-slices.begin());
                const double bottom=i?slices[static_cast<std::size_t>(i-1)].head:b.bottom_m;
                const double upper=std::min(layer->head,top);
                if(upper>bottom+1e-7&&p.y-upper<=4.0&&bottom<high-1e-7){
                    const bool overlap=std::min(high,upper)>std::max(low,bottom)+1e-7;
                    for(int x=cx-cells;x<=cx+cells;++x)for(int z=cz-cells;z<=cz+cells;++z){
                        if(!b.connected_index.contains({x,i,z}))continue;
                        const double target_y=reserve_full_domain&&overlap?
                            (std::max(low,bottom)+std::min(high,upper))*.5:
                            std::min(p.y,upper-r14::g20_cut_margin);
                        const Vec3 target{b.anchor.x+x*step,target_y,b.anchor.z+z*step};
                        if(target.y<=bottom||std::abs(target.x-p.x)>=reach-1e-7||std::abs(target.z-p.z)>=reach-1e-7)continue;
                        const double dist=(target-p).norm();
                        if(best&&(!overlap&&best->prism_overlap))continue;
                        if(!best||(overlap&&!best->prism_overlap)||dist<best_distance){
                            best=r14::G20OwnerBoundary{id,b.revision,b.surface_generation,target,
                                bottom,upper,owner.head(),b.bottom_m,top,overlap,
                                b.revision==rev&&!dirty_basins_.contains(id)&&
                                owner.material==core_.reservoir(self).material&&!b.geometry.virtual_partition};
                            best_distance=dist;
                        }
                    }
                }
                if(best)break;
                if(layer==slices.begin()||p.y-upper>4.0)break;
            }
            if(best)hits.push_back(std::move(*best));
        }
        // A plane constrains ownership only, never a physical drop. In
        // an independent survey the entire half-space is protected, so
        // advancing sideways around a finite face cannot wrap the peer.
        if(reserve_full_domain){
            const auto own=g21_prism_planes_.find(self);
            if(own!=g21_prism_planes_.end())for(const auto& [peer,stored]:own->second){
                (void)stored;
                if(peer==jointly_remeasured)continue;
                const auto* plane=g21_active_prism(self,peer,rev);
                if(!plane)continue;
                const double value=plane->axis==0?p.x:p.z;
                if(plane->negative?value+spacing*.5<=plane->coordinate+1e-7:
                                   value-spacing*.5>=plane->coordinate-1e-7)continue;
                if(std::any_of(hits.begin(),hits.end(),[&](const auto& hit){
                    return hit.owner==peer&&hit.prism_overlap;}))continue;
                const auto& b=basins_.at(peer);
                // Canonical potential contact at the facing envelopes;
                // not a claim that this point is wet or even air.
                const auto x=g21_prism_box(basins_.at(self)),y=g21_prism_box(b);
                const auto t=static_cast<std::size_t>(1-plane->axis);
                const double lo=std::max(x->low[t],y->low[t]),hi=std::min(x->high[t],y->high[t]);
                const double along=lo<=hi?(lo+hi)*.5:p.z;
                const double bottom=std::max(x->bottom,y->bottom),top=std::min(x->top,y->top);
                const Vec3 focus=plane->axis==0?Vec3{plane->coordinate,(bottom+top)*.5,along}:
                                                Vec3{along,(bottom+top)*.5,plane->coordinate};
                hits.push_back(r14::G20OwnerBoundary{peer,rev,b.surface_generation,focus,
                    bottom,top,core_.reservoir(peer).head(),b.bottom_m,b.geometry.top_m,true,false,true});
            }
        }
        return hits;
    }
    void g20_remove_interfaces(const Id& owner){
        g21_remove_prism_planes(owner);
        g21_remove_owner_index(owner);
        g21_remap_queue_.set(owner,false);
        g21_spill_resume_.erase(owner);
        g21_capacity_pressure_.erase(owner);
        g2e_windows_.erase(owner);
        for(auto it=g21_physical_links_.begin();it!=g21_physical_links_.end();){
            if(it->first.first==owner||it->first.second==owner)it=g21_physical_links_.erase(it);
            else ++it;
        }
        for(auto it=g20_interfaces_.begin();it!=g20_interfaces_.end();){
            if(it->first.first==owner||it->first.second==owner){
                g20_active_interfaces_.erase(it->first);it=g20_interfaces_.erase(it);
            }else ++it;
        }
    }
    void g20_queue_interfaces(const Id& owner){
        g21_update_owner_index(owner);
        g21_schedule_remap(owner);
        if(!basins_.contains(owner)||!basins_.at(owner).geometry.virtual_partition)return;
        const auto& a=basins_.at(owner);
        for(const auto& [other,b]:basins_){
            if(other==owner||!b.geometry.virtual_partition||
               std::hypot(a.anchor.x-b.anchor.x,a.anchor.z-b.anchor.z)>30.0)continue;
            const G20LinkKey key=owner<other?G20LinkKey{owner,other}:G20LinkKey{other,owner};
            auto& link=g20_interfaces_[key];link.geometry_dirty=true;
            g20_active_interfaces_.insert(key);
            if(rf::active()){
                rf::Tx event("RF22E_DISCOVERY");
                event.args(tick_,rf::token(owner),rf::token(other),
                    a.revision,b.revision,a.anchor.x,a.anchor.y,a.anchor.z,
                    b.anchor.x,b.anchor.y,b.anchor.z);
            }
        }
    }
    void g20_accumulate_provenance(const Id& receiver,const Id& donor){
        if(auto received=received_litres_.find(donor);received!=received_litres_.end()){
            received_litres_[receiver]=add_exact(received_litres_[receiver],received->second);
            received_litres_.erase(received);
        }
        if(auto from=received_from_outlet_.find(donor);from!=received_from_outlet_.end()){
            for(const auto& [outlet,litres]:from->second)
                received_from_outlet_[receiver][outlet]=add_exact(received_from_outlet_[receiver][outlet],litres);
            received_from_outlet_.erase(from);
        }
    }
    void g20_apply_joined(Basin& owner,G20JoinedGeometry joined,std::uint64_t rev){
        owner.geometry=std::move(joined.domain);
        owner.r14_outlets=std::move(joined.mouths);
        owner.bottom_m=owner.geometry.bottom_m;owner.spill_m=owner.geometry.spill_head_m;
        owner.revision=rev;owner.r14_status="G20_MERGED_PARTITIONS";
        owner.g20.initialized=true;owner.g20.virtual_partition=true;
        owner.g20.state=owner.r14_status;
        owner.g20.floor_m=owner.bottom_m;owner.g20.certified_top_m=owner.geometry.top_m;
        owner.g20.capacity_litres=owner.geometry.capacity.back().litres;
        owner.g20.virtual_faces=owner.geometry.virtual_faces.size();
        owner.g20.physical_sill=owner.geometry.physical_sill;
        owner.g20.physical_sill_m=owner.geometry.physical_sill?owner.spill_m:0;
        owner.g20.refined=owner.geometry.physical_sill;
        owner.g20.local_cm=static_cast<int>(std::llround((owner.geometry.top_m-owner.bottom_m)*100));
        index_certified_basin(owner);
    }
    template<class Sampler>
    bool g20_merge_virtual_pair(const G20LinkKey& key,std::uint64_t rev,
            const r14::G20AreaProof& proof,std::size_t sections,Sampler&& sdf,
            Rpl2Report& report,G21CycleOccupancy& occupied){
        // Caller already proved the mutually submerged section at both
        // current heads. Merge is an atomic topology event, not flow.
        auto& a=basins_.at(key.first);auto& b=basins_.at(key.second);
        const auto& ra=core_.reservoir(key.first);const auto& rb=core_.reservoir(key.second);
        if(ra.material!=rb.material||std::abs(ra.head()-rb.head())>0.02||
           proof.state!=GeometryState::Free||proof.area_m2<=0||proof.wet_sections==0)return false;
        // Non-intersecting edits preserve older local certificates by design.
        // The live wet section above is always reproved at rev; dirty owners
        // were excluded by the caller. Record both certificate revisions.
        std::vector<Basin> patches;
        for(const auto& id:{key.first,key.second}){
            if(auto it=g20_merged_patches_.find(id);it!=g20_merged_patches_.end())
                patches.insert(patches.end(),it->second.begin(),it->second.end());
            else patches.push_back(basins_.at(id));
        }
        auto joined=g20_join_disjoint_patches(patches);
        if(!joined){++survey_reasons_["g20_merge_geometry_overlap_or_limit"];return false;}
        std::vector<CapacityPoint> points;
        for(const auto& k:joined->domain.capacity)points.push_back({k.head_m,k.litres});
        Capacity capacity(std::move(points));
        const Litres total=add_exact(ra.litres,rb.litres);
        if(total<=capacity.maximum()&&capacity.head(total)+0.002<std::min(ra.head(),rb.head())){
            ++survey_reasons_["g20_merge_head_incompatible"];return false;
        }
        const Id survivor=key.first,donor=key.second;
        r14::G20MergeReceipt receipt;
        receipt.owner_a=survivor;receipt.owner_b=donor;receipt.material=ra.material;
        receipt.revision=rev;receipt.geometry_revision_a=a.revision;receipt.geometry_revision_b=b.revision;
        receipt.head_a=ra.head();receipt.head_b=rb.head();
        receipt.wet_area_m2=proof.area_m2;receipt.sections=sections;
        receipt.wet_sections=proof.wet_sections;receipt.probes=proof.probes;
        receipt.litres_a=ra.litres;receipt.litres_b=rb.litres;
        receipt.direct_before=g20_direct_litres_;
        receipt.owners_before=basins_.size();
        std::vector<TopologyRelease> releases;
        if(total>capacity.maximum()){
            Basin candidate=a;g20_apply_joined(candidate,*joined,rev);
            const Litres excess=total-capacity.maximum();
            const Litres debit_a=std::min(excess,ra.litres);
            if(!g21_stage_excess(candidate,capacity,total,survivor,debit_a,rev,sdf,occupied,releases)||
               !g21_stage_excess(candidate,capacity,total,donor,excess-debit_a,rev,sdf,occupied,releases)){
                g21_cancel_releases(occupied,releases);
                ++survey_reasons_["g20_merge_capacity_pending"];return false;
            }
            g21_commit_releases(releases,report);
            receipt.displaced_litres=excess;
        }
        std::map<Id,r14::G20RuntimeCertificate> pending;
        for(const auto& id:{survivor,donor}){
            if(auto it=g20_merged_progress_.find(id);it!=g20_merged_progress_.end()){
                pending.merge(it->second);g20_merged_progress_.erase(it);
            }
            if(auto it=g20_owner_progress_.find(id);it!=g20_owner_progress_.end()){
                pending.emplace(id,std::move(it->second));g20_owner_progress_.erase(it);
            }
        }
        core_.merge_finite_owners(survivor,donor,std::move(capacity),rev);
        g20_accumulate_provenance(survivor,donor);
        for(std::size_t i=0;i<a.g20_intake_attempts.size();++i)a.g20_intake_attempts[i]+=b.g20_intake_attempts[i];
        a.g20_intake_queries+=b.g20_intake_queries;
        a.relay_litres=add_exact(a.relay_litres,b.relay_litres);
        a.relay_retained_litres=add_exact(a.relay_retained_litres,b.relay_retained_litres);
        a.relay_count+=b.relay_count;a.relay_partial_count+=b.relay_partial_count;
        a.relay_attempts+=b.relay_attempts;a.relay_sdf_queries+=b.relay_sdf_queries;
        a.relay_occupancy_cache_hits+=b.relay_occupancy_cache_hits;
        a.relay_geometry_cache_hits+=b.relay_geometry_cache_hits;
        a.relay_external_cache_hits+=b.relay_external_cache_hits;
        retired_basins_[survivor].push_back(b);
        if(auto it=retired_basins_.find(donor);it!=retired_basins_.end()){
            auto& history=retired_basins_[survivor];
            history.insert(history.end(),it->second.begin(),it->second.end());
            retired_basins_.erase(it);
        }
        for(const auto& old:b.outlets)spill_outlet_paths_.erase(old);
        g20_remove_interfaces(survivor);g20_remove_interfaces(donor);
        basins_.erase(donor);
        g20_merged_patches_.erase(donor);
        g20_merged_patches_.insert_or_assign(survivor,std::move(patches));
        g20_merged_progress_.insert_or_assign(survivor,std::move(pending));
        g20_merged_exhausted_.erase(survivor);g20_merged_exhausted_.erase(donor);
        for(auto it=r14_pending_owner_.begin();it!=r14_pending_owner_.end();){
            if(it->second==donor||it->second==survivor)it=r14_pending_owner_.erase(it);else ++it;
        }
        g20_apply_joined(a,std::move(*joined),rev);
        rebuild_basin_outlets(a,rev,sdf);
        g20_queue_interfaces(survivor);
        const auto& merged=core_.reservoir(survivor);
        receipt.merged_litres=merged.litres;receipt.merged_head=merged.head();
        receipt.merged_capacity=merged.capacity.maximum();
        receipt.owners_after=basins_.size();
        require(receipt.owners_before==receipt.owners_after+1,"virtual merge must retire one owner");
        require(add_exact(receipt.merged_litres,receipt.displaced_litres)==total,
                "virtual merge must conserve litres");
        g20_last_merge_=std::move(receipt);
        ++g20_auto_merges_;++survey_reasons_["g20_automatic_virtual_merge"];
        return true;
    }
    template<class Sampler>
    void g20_advance_joined(const Id& id,std::uint64_t rev,Sampler&& sdf){
        auto& parts=g20_merged_patches_.at(id);
        auto& pending=g20_merged_progress_.at(id);
        auto lowest=std::min_element(parts.begin(),parts.end(),[](const Basin& a,const Basin& b){
            return a.geometry.top_m<b.geometry.top_m;
        });
        if(lowest==parts.end()||!pending.contains(lowest->id)){
            g20_merged_exhausted_.insert(id);return;
        }
        auto& progress=pending.at(lowest->id);
        r14_shared_cache_.next_frame(1800);
        auto survey=progress.tracked(lowest->anchor,nullptr,rev,sdf,r14_shared_cache_);
        g20_last_cut_=progress.diagnostic(r14_shared_cache_);
        if(!(survey.certified()||survey.retained_certified())||!survey.domain.certified())return;
        const auto& cert=survey.domain;
        if(cert.capacity.back().litres<lowest->geometry.capacity.back().litres)return;
        if(cert.capacity.size()>lowest->geometry.capacity.size() &&
           !r14_same_retained_prefix(lowest->geometry,cert))return;
        lowest->geometry=cert;lowest->r14_outlets=survey.candidates;
        lowest->g20=progress.diagnostic(r14_shared_cache_);
        if(survey.certified())pending.erase(lowest->id);
        auto joined=g20_join_disjoint_patches(parts);
        auto& owner=core_.reservoir(id);
        if(!joined||joined->domain.capacity.back().litres<owner.capacity.maximum())return;
        std::vector<CapacityPoint> points;
        for(const auto& k:joined->domain.capacity)points.push_back({k.head_m,k.litres});
        if(points.back().litres>owner.capacity.maximum()){
            { rf::Tx event("RF22D_CAPACITY"); event.args(tick_,rev);
                event.r('B',core_.reservoir(id));
                core_.revise_capacity(id,Capacity(std::move(points)),rev);
                event.r('A',core_.reservoir(id)); }
            ++survey_reasons_["g20_joined_capacity_extended"];
        }
        auto& basin=basins_.at(id);
        g20_apply_joined(basin,std::move(*joined),rev);
        rebuild_basin_outlets(basin,rev,sdf);g20_queue_interfaces(id);
    }
    template<class Sampler>
    void process_g20_interfaces(double dt,std::uint64_t rev,Sampler&& sdf,Rpl2Report& report,
                                G21CycleOccupancy& occupied){
        // No periodic SDF work for cold reservoirs. One fair active pair
        // per tick; geometry changes or real volume arrivals wake it.
        if(g20_active_interfaces_.empty()){
            if(rf::active()){
                rf::Tx event("RF22E_IDLE");event.args(tick_,rev,g20_interfaces_.size());
            }
            return;
        }
        auto it=g20_last_interface_?g20_active_interfaces_.upper_bound(*g20_last_interface_):
            g20_active_interfaces_.begin();
        if(it==g20_active_interfaces_.end())it=g20_active_interfaces_.begin();
        const auto key=*it;g20_last_interface_=key;
        auto& link=g20_interfaces_.at(key);
        auto sleep=[&](const char* state){
            if(rf::active()){
                rf::Tx event("RF22E_SLEEP");
                event.args(tick_,rev,rf::token(key.first),rf::token(key.second),state,
                    link.head_a,link.head_b,link.residual_litres);
            }
            link.state=state;link.residual_litres=0;g20_active_interfaces_.erase(key);
        };
        if(!basins_.contains(key.first)||!basins_.contains(key.second)){
            sleep("RETIRED_OWNER");return;
        }
        if(dirty_basins_.contains(key.first)||dirty_basins_.contains(key.second)){
            sleep("PENDING_EDIT_REMAP");return;
        }
        const auto& a=basins_.at(key.first);const auto& b=basins_.at(key.second);
        const auto& ra=core_.reservoir(key.first);const auto& rb=core_.reservoir(key.second);
        link.head_a=ra.head();link.head_b=rb.head();
        if(ra.material!=rb.material){sleep("MATERIAL_MISMATCH");return;}
        if(link.geometry_dirty||link.revision!=rev){
            link.sections=r14::g20_match_virtual_faces(a.geometry,b.geometry,
                std::min(a.spacing_m,b.spacing_m));
            link.geometry_dirty=false;link.revision=rev;link.residual_litres=0;
        }
        if(link.sections.empty()){sleep("NO_RECIPROCAL_SECTION");return;}
        const auto proof=r14::g20_wet_section_area(link.sections,ra.head(),rb.head(),rev,sdf);
        link.queries+=proof.probes;link.area_m2=proof.area_m2;
        if(rf::active()){
            rf::Tx event("RF22E_WET_PROOF");
            event.args(tick_,rev,rf::token(key.first),rf::token(key.second),
                static_cast<int>(proof.state),proof.probes,proof.area_m2,ra.head(),rb.head(),
                link.sections.size());
        }
        if(proof.state==GeometryState::Unknown){
            link.residual_litres=0;link.state="PENDING_UNKNOWN";return;
        }
        if(proof.state!=GeometryState::Free){sleep("DRY_OR_BLOCKED_SECTION");return;}
        if(std::abs(ra.head()-rb.head())<=0.02 && g20_merge_virtual_pair(key,rev,proof,link.sections.size(),sdf,report,occupied))return;
        const bool forward=ra.head()>rb.head();
        const auto& from=forward?ra:rb;const auto& to=forward?rb:ra;
        auto& receiver=basins_.at(to.id);
        const Litres limit=g21_admission_limit(receiver,to);
        const bool full_physical=receiver.geometry.physical_sill&&to.litres>=limit;
        if(std::abs(ra.head()-rb.head())<=0.002 ||
           (!full_physical&&r14::g20_equalization_limit(from,to)==0)){
            sleep("WET_EQUILIBRIUM");return;
        }
        Litres amount=0;
        if(rf::active()){
            rf::Tx event("RF22E_HYDRAULIC_INPUT");
            event.args(tick_,rev,rf::token(from.id),rf::token(to.id),
                from.head(),to.head(),proof.area_m2,link.residual_litres,
                limit,full_physical,dt);
            event.r('B',from);event.r('B',to);
        }
        if(full_physical){
            // The measured wet virtual section still determines its own
            // inflow; it is NOT an exterior outlet. Once the receiver is
            // full, do not solve for an artificial rise of its surface.
            const double demand=r14::g20_restricted_discharge_lps(from,to,
                proof.proven_sections,core_.material(from.material))*dt+
                link.residual_litres;
            if(!std::isfinite(demand)||demand<0||demand>1e12){
                if(rf::active()){
                    rf::Tx event("RF22E_INVALID_DEMAND");
                    event.args(tick_,rev,rf::token(from.id),rf::token(to.id),demand,link.residual_litres);
                }
                link.residual_litres=0;return;
            }
            const auto whole=static_cast<Litres>(std::floor(demand));
            link.residual_litres=demand-static_cast<double>(whole);
            amount=std::min(whole,std::max<Litres>(0,from.litres-from.capacity.volume_at(to.head())));
        }else amount=r14::g20_restricted_flow_amount(from,to,
            proof.proven_sections,core_.material(from.material),dt,
            link.residual_litres);
        if(rf::active()){
            rf::Tx event("RF22E_DEMAND");
            event.args(tick_,rev,rf::token(from.id),rf::token(to.id),amount,
                link.residual_litres,limit,to.litres,full_physical,dt);
        }
        if(amount<=0){link.state="WET_FRACTIONAL_FLOW";return;}
        const Litres retained=core_.transfer_finite_owners(from.id,to.id,amount,rev,limit);
        Litres relayed=0;
        if(retained<amount&&receiver.geometry.physical_sill&&to.litres>=limit){
            relayed=g21_static_outflow(receiver,from.id,amount-retained,rev,sdf,report,occupied);
            if(relayed>0){
                ++survey_reasons_["g21_interface_relay"];
                g21_interface_relay_litres_=add_exact(g21_interface_relay_litres_,relayed);
                if(forward)link.relay_a_to_b=add_exact(link.relay_a_to_b,relayed);
                else link.relay_b_to_a=add_exact(link.relay_b_to_a,relayed);
            }
        }
        const Litres moved=add_exact(retained,relayed);
        if(rf::active()){
            rf::Tx event("RF22E_TRANSFER");
            event.args(tick_,rev,rf::token(from.id),rf::token(to.id),amount,
                retained,relayed,moved,link.residual_litres);
        }
        if(moved>0){
            if(forward)link.a_to_b=add_exact(link.a_to_b,moved);
            else link.b_to_a=add_exact(link.b_to_a,moved);
            link.state=relayed>0?"WET_TRANSFER_AND_PHYSICAL_RELAY":"DIRECT_WET_TRANSFER";
            g20_direct_litres_=add_exact(g20_direct_litres_,retained);
            if(retained>0)++survey_reasons_["g20_direct_transfer"];
            g20_wake_interfaces(from.id);g20_wake_interfaces(to.id);
        }
        if(moved<amount&&receiver.geometry.physical_sill&&to.litres>=limit){
            // Unaccepted demand at a full receiver is not stored hydraulic
            // credit. Only the current wet section and downstream proof may
            // authorize a later transfer; blocked/full intervals start fresh.
            link.residual_litres=0;
            link.state="PENDING_PHYSICAL_RELAY";
        }
        if(rf::active()){
            rf::Tx event("RF22E_FINAL");
            event.args(tick_,rev,rf::token(from.id),rf::token(to.id),
                from.litres,to.litres,link.residual_litres,rf::token(link.state));
        }
    }
    // Cheap deterministic hydraulic veto before any parcel/occupancy work.
    // Evaluate current heads/state on every call; no stale negative cache.
    bool g21_relay_mouth_ready(const Basin& basin,const Id& id,std::uint64_t rev)const{
        if(!core_.openings().contains(id)||r14_uncrossed_invalid_.contains(id))return false;
        const auto& out=core_.opening(id);const auto& mouth=out.geometry;
        if(out.state==OutletState::Unknown||out.state==OutletState::Sealed||
           mouth.source!=basin.id||mouth.terrain_revision!=rev||
           !mouth.wet_connection_certified||!mouth.particle_route_certified)return false;
        const auto& receiver=core_.reservoir(basin.id);
        return receiver.litres>=receiver.capacity.volume_at(mouth.sill_m)&&
            !core_.downstream_particle_blocks(mouth,receiver.head());
    }
    bool g21_relay_route_ready(const Basin& basin,std::uint64_t rev)const{
        for(const auto& id:basin.outlets)
            if(g21_relay_mouth_ready(basin,id,rev))return true;
        return false;
    }
    template<class Sampler>
    Litres g21_relay_contact(Basin& basin,std::size_t index,std::uint64_t rev,
            Sampler&& sample,SpatialIndex& occupied,Rpl2Report& result,
            const Id& static_from={},Litres static_litres=0){
        const auto& receiver=core_.reservoir(basin.id);
        const bool static_input=!static_from.empty();
        const bool remap=static_input&&static_from==basin.id;
        const auto size=basin.outlets.size();
        if(!size){++survey_reasons_["g21_relay_no_physical_exit"];return false;}
        for(std::size_t k=0;k<size;++k){
            const auto slot=(basin.relay_cursor+k)%size;
            const auto& id=basin.outlets[slot];
            if(!g21_relay_mouth_ready(basin,id,rev))continue;
            const auto& mouth=core_.opening(id).geometry;
            const auto path=spill_outlet_paths_.find(id);
            if(path==spill_outlet_paths_.end()||path->second.size()<2)continue;
            const auto& chain=path->second;
            // An invariant of the route, not the pose or parcel volume.
            // Fail before any occupancy index query or SDF sweep.
            if(!mouth.particle_route_certified)continue;
            if(!g21_exterior_direction(chain)){
                ++survey_reasons_["g21_relay_guard_terminal_direction:"+id];continue;
            }
            // R1 restores the pre-S2 local birth section at the physical
            // mouth. Keep the certified 3D chain as the independent exterior
            // witness; the entrance, full-body endpoint and sweep are still
            // checked against the authoritative SDF before a parcel is moved.
            const auto& a=chain[chain.size()-2];
            const auto& z=chain.back();
            const Vec3 from{a[0],mouth.exit.y,a[2]},to{z[0],mouth.exit.y,z[2]};
            const Vec3 physical_outward=normalized_or(mouth.exit-mouth.throat,
                normalized_or(mouth.outward));
            auto external=[&](const Parcel& candidate){
                auto proof=[&]()->G21RelayGeometryCache::ExternalProof{
                    if(!crossed_exterior_witness(chain,candidate.position_m,candidate.half_axes_m)){
                        ++survey_reasons_["g21_relay_guard_exterior_crossing:"+id];
                        return {false,false};
                    }
                    if(inside_connected(basin,candidate.position_m,0.8)){
                        ++survey_reasons_["g21_relay_guard_owned_interior:"+id];
                        return {false,false};
                    }
                    ++survey_reasons_["g21_relay_guard_exterior_pass:"+id];
                    return {true,false};
                };
                return relay_geometry_cache_.external(basin.id,basin.surface_generation,
                    from,to,candidate,receiver.head(),rev,proof).clear;
            };
            auto counted=[&](Vec3 p,std::uint64_t revision){
                ++basin.relay_sdf_queries;return sample(p,revision);
            };
            ++basin.relay_attempts;++result.relay_attempts;
            const auto hits_before=occupied.relay_cache_hits();
            const auto geometry_hits_before=relay_geometry_cache_.hits();
            const auto external_hits_before=relay_geometry_cache_.external_hits();
            RelayReceipt receipt;
            std::optional<Parcel> rf_prior;
            if(rf::active()){
                if(static_input){rf_prior.emplace();rf_prior->litres=static_litres;rf_prior->source_opening=id;rf_prior->relay_origin_owner=static_from;rf_prior->material=receiver.material;rf_prior->terrain_revision=rev;rf_prior->position_m=mouth.exit;rf_prior->emission_witness=mouth.emission_witness;}
                else if(index<core_.parcels().size())rf_prior=core_.parcels()[index];
            }
            std::optional<rf::Scope> rf_try;
            if(rf_prior)rf_try.emplace(rf::RelayTry,*rf_prior);
            const auto verdict=motion_.relay_at(index,id,from,to,rev,occupied,counted,external,
                static_from,static_litres,&receipt,&relay_geometry_cache_);
            if(rf_try)rf_try->finish();
            if(rf_prior)rf::gate(*rf_prior,id,rf::RelayVerdict+1+static_cast<unsigned>(verdict),0,receipt.litres);
            basin.relay_occupancy_cache_hits+=occupied.relay_cache_hits()-hits_before;
            const auto geometry_hits=relay_geometry_cache_.hits()-geometry_hits_before;
            basin.relay_geometry_cache_hits+=geometry_hits;
            result.relay_geometry_cache_hits+=geometry_hits;
            const auto external_hits=relay_geometry_cache_.external_hits()-external_hits_before;
            basin.relay_external_cache_hits+=external_hits;
            result.relay_external_cache_hits+=external_hits;
            if(verdict==RelayState::Accepted){
                const Litres litres=receipt.litres;
                basin.relay_cursor=(slot+1)%size;
                if(remap){
                    result.topology_remap_litres=add_exact(result.topology_remap_litres,litres);
                    ++survey_reasons_["g21_topology_remap"];
                }else{
                    basin.relay_litres=add_exact(basin.relay_litres,litres);
                    ++basin.relay_count;++result.relayed;
                    result.relayed_litres=add_exact(result.relayed_litres,litres);
                }
                // Actual departure still requires the older, independent
                // exterior witness. Local birth is not itself that proof.
                const bool departed=crossed_exterior_witness(chain,receipt.birth,receipt.axes);
                if(departed)confirmed_departure_.insert(receipt.departure_id);
                else confirmed_departure_.erase(receipt.departure_id);
                if(rf_prior)rf::witness("RELAY_CONTEXT",*rf_prior,rf::token(basin.id),rf::token(id),receipt.departure_id,receipt.litres,departed,static_input,remap,basin.surface_generation,rev,receipt.birth.x,receipt.birth.y,receipt.birth.z);
                G21RelayBirth sample_birth;
                sample_birth.owner=basin.id;sample_birth.mouth=id;sample_birth.revision=rev;
                sample_birth.parcel=receipt.departure_id;sample_birth.litres=litres;
                sample_birth.sill=mouth.sill_m;sample_birth.throat=mouth.throat;sample_birth.exit=mouth.exit;
                sample_birth.birth=receipt.birth;sample_birth.axes=receipt.axes;sample_birth.velocity=receipt.velocity;
                sample_birth.head=receiver.head();sample_birth.departed=departed;
                sample_birth.longitudinal=dot(receipt.birth-mouth.exit,physical_outward);
                sample_birth.lateral=std::hypot(receipt.birth.x-mouth.exit.x-physical_outward.x*sample_birth.longitudinal,
                    receipt.birth.z-mouth.exit.z-physical_outward.z*sample_birth.longitudinal);
                sample_birth.exterior={chain.back()[0],chain.back()[1],chain.back()[2]};
                if(relay_births_.size()>=32)relay_births_.pop_front();
                relay_births_.push_back(std::move(sample_birth));
                ++survey_reasons_["g21_relay_local_birth"];
                ++survey_reasons_["g21_relay_accepted"];
                ++survey_reasons_["g21_relay_accepted:"+id];
                return litres;
            }
            const char* reason="g21_relay_invalid";
            switch(verdict){
                case RelayState::Accepted:break;
                case RelayState::Unknown:reason="g21_relay_unknown";break;
                case RelayState::Solid:reason="g21_relay_solid";break;
                case RelayState::Occupied:reason="g21_relay_occupied";break;
                case RelayState::Internal:reason="g21_relay_internal_position";break;
                case RelayState::Invalid:break;
            }
            ++survey_reasons_[reason];
            ++survey_reasons_[std::string(reason)+":"+id];
            if(verdict==RelayState::Invalid){
                if(core_.downstream_drowns(mouth))
                    ++survey_reasons_["g21_relay_guard_downstream_drowned:"+id];
                if(core_.downstream_level_blocks(mouth,receiver.head()))
                    ++survey_reasons_["g21_relay_guard_level_deadband:"+id];
                if(core_.opening(id).state==OutletState::Sealed)
                    ++survey_reasons_["g21_relay_guard_sealed:"+id];
            }
        }
        return false;
    }
    // A topology transaction may need to fit into a genuinely smaller
    // geometric curve, before installing it in Core. Stage the necessary
    // exclusive moving owners at proved physical mouths. On failure all
    // staged occupancy is rolled back; the original finite mass is intact.
    template<class Sampler>
    bool g21_stage_excess(const Basin& candidate,const Capacity& curve,Litres share,
            const Id& debit,Litres wanted,std::uint64_t rev,Sampler&& sdf,
            G21CycleOccupancy& cycle,std::vector<TopologyRelease>& plan){
        if(wanted<=0)return true;
        const auto& cert=candidate.geometry;
        if(!cert.certified()||!cert.physical_sill)return false;
        const double head=curve.head(std::min(share,curve.maximum()));
        for(const auto& proof:candidate.r14_outlets){
            if(wanted<=0)break;
            const auto i=proof.candidate;
            if(!proof.accepted||proof.flow_area_m2<=0||proof.flow_width_m<=0||
               proof.sill_m>head+1e-8||i>=cert.spill_edges.size()||
               i>=cert.spill_paths.size())continue;
            const auto& chain=cert.spill_paths[i];
            if(chain.size()<2||chain.size()>8192||!g21_exterior_direction(chain))continue;
            // Revalidate the actual path once for this exceptional topology
            // transaction, using the original G20 sampled clearance policy.
            if(g21_certify_path_3d(chain,rev,sdf)!=GeometryState::Free)continue;
            Opening o;o.id=candidate.id+":remap:staged";o.source=candidate.id;
            o.kind=OpeningKind::Overflow;o.terrain_revision=rev;o.sill_m=proof.sill_m;
            o.downstream_owner=proof.receiving_owner;
            const auto& e=cert.spill_edges[i];
            o.throat={e[0],proof.flow_y,e[2]};o.exit={e[3],proof.flow_y,e[5]};
            o.outward=normalized_or(o.exit-o.throat);o.area_m2=proof.flow_area_m2;
            o.weir_width_m=proof.flow_width_m;o.wet_connection_certified=true;
            const auto terminal=g21_terminal_path_segment(chain);
            if(!terminal)continue;
            const auto [from,to]=*terminal;
            auto exterior=[&](const Parcel& p){
                return crossed_exterior_witness(chain,p.position_m,p.half_axes_m)&&
                    !inside_connected(candidate,p.position_m,.8);
            };
            // Bound by representation geometry, not hydraulic Q. One
            // proven placement per mouth in this atomic topology event.
            for(Litres volume=std::min<Litres>(wanted,33510);volume>0;volume/=2){
                const auto verdict=motion_.stage_topology_release(debit,o,from,to,head,volume,
                    rev,cycle.get(core_),sdf,exterior,plan);
                if(verdict==RelayState::Accepted){wanted-=volume;break;}
                if(verdict!=RelayState::Solid&&verdict!=RelayState::Occupied)break;
            }
        }
        return wanted==0;
    }
    void g21_cancel_releases(G21CycleOccupancy& cycle,std::vector<TopologyRelease>& plan){
        for(const auto& release:plan)cycle.get(core_).erase(release.parcel);
        plan.clear();
    }
    void g21_commit_releases(const std::vector<TopologyRelease>& plan,Rpl2Report& report){
        if(plan.empty())return;
        motion_.commit_topology_releases(plan);
        for(const auto& release:plan){
            report.topology_remap_litres=add_exact(report.topology_remap_litres,release.parcel.litres);
            confirmed_departure_.insert(release.parcel.id);
            ++survey_reasons_["g21_topology_capacity_release"];
        }
    }
    template<class Sampler>
    Litres g21_static_outflow(Basin& receiver,const Id& source,Litres wanted,
            std::uint64_t rev,Sampler&& sample,Rpl2Report& result,G21CycleOccupancy& cycle){
        if(rf::active()){
            rf::Tx event("RF22E_STATIC_BEGIN");
            event.args(tick_,rev,rf::token(source),rf::token(receiver.id),wanted,receiver.outlets.size());
        }
        if(wanted<=0||receiver.outlets.empty()||!g21_relay_route_ready(receiver,rev)){
            if(rf::active()){
                rf::Tx event("RF22E_STATIC_REJECT");
                event.args(tick_,rev,rf::token(source),rf::token(receiver.id),"NO_READY_ROUTE");
            }
            return 0;
        }
        bool has_route=false;
        for(const auto& id:receiver.outlets){
            const auto& mouth=core_.opening(id).geometry;
            const auto path=spill_outlet_paths_.find(id);
            if(path==spill_outlet_paths_.end()||!g21_exterior_direction(path->second)){
                ++survey_reasons_["g21_static_route_pending_terminal_direction:"+id];continue;
            }
            if(mouth.particle_route_certified){has_route=true;break;}
        }
        if(!has_route){
            if(rf::active()){
                rf::Tx event("RF22E_STATIC_REJECT");
                event.args(tick_,rev,rf::token(source),rf::token(receiver.id),"NO_EXTERIOR_DIRECTION");
            }
            return 0;
        } // preserve all mass; do not try nine volumes
        auto& occupied=cycle.get(core_);
        // Static input has no parcel identity to reuse. Try a bounded,
        // volume-conserving body, decreasing only for geometric fit.
        // Unplaced litres remain in the original finite owner.
        for(Litres volume=std::min<Litres>(wanted,500);volume>0;volume/=2){
            const auto accepted=g21_relay_contact(receiver,core_.parcels().size(),rev,sample,occupied,
                                 result,source,volume);
            if(rf::active()){
                rf::Tx event("RF22E_STATIC_TRIAL");
                event.args(tick_,rev,rf::token(source),rf::token(receiver.id),volume,accepted);
            }
            if(accepted)return volume;
        }
        return 0;
    }
    template<class Sampler>
    void g21_remap_excess(std::uint64_t rev,Sampler&& sdf,Rpl2Report& report,
                          G21CycleOccupancy& occupied){
        const auto turn=g21_remap_queue_.next();
        if(!turn)return; // no owner visits, index builds or SDF when cold
        ++report.remap_visits;
        const auto& id=*turn;
        const auto found=basins_.find(id);
        if(found==basins_.end()||dirty_basins_.contains(id)||!g21_has_retention_sill(found->second)){
            g21_remap_queue_.set(id,false);return;
        }
        auto& basin=found->second;
        const auto& owner=core_.reservoir(id);
        const Litres excess=owner.litres-g21_storage_limit(basin,owner);
        if(excess>0){
            if(!g21_static_outflow(basin,id,excess,rev,sdf,report,occupied))
                ++survey_reasons_["g21_topology_remap_pending"];
            else g20_wake_interfaces(id);
        }
        // Retain a failed or partial job for a later fair turn; remove a
        // completed job immediately. No unrelated owners are inspected.
        g21_schedule_remap(id);
    }
    void r9f_record_retention(const Id& destination,const Parcel& p){
        if(!p.emission_witness.adaptive||p.relay_hops!=0||
           !p.relay_origin_opening.empty()||!p.relay_origin_owner.empty()||
           p.emission_witness.revision!=p.terrain_revision||p.litres<=0)return;
        const auto o=core_.openings().find(p.source_opening);
        if(o==core_.openings().end()||o->second.geometry.source==destination)return;
        const auto key=std::make_tuple(o->second.geometry.source,p.source_opening,
            destination,p.emission_witness.version,p.terrain_revision);
        if(!r9f_retention_receipts_.contains(key)&&r9f_retention_receipts_.size()>=1024){
            r9f_receipts_truncated_=true;return;
        }
        auto& receipt=r9f_retention_receipts_[key];
        if(receipt.retained==0){
            receipt.first_s=simulated_seconds_;receipt.first_position=p.position_m;
            receipt.revision=p.terrain_revision;
        }
        receipt.last_s=simulated_seconds_;receipt.last_position=p.position_m;
        receipt.retained=add_exact(receipt.retained,p.litres);
        const bool rf_outside=r9f_source_outside(p);
        const bool rf_confirmed=r9f_confirmed_departure(p.id);
        const bool rf_terminal=r9f_terminal_crossed(p);
        if(rf_outside)receipt.outside=add_exact(receipt.outside,p.litres);
        if(rf_confirmed)receipt.confirmed=add_exact(receipt.confirmed,p.litres);
        if(rf_terminal)receipt.terminal_crossed=add_exact(receipt.terminal_crossed,p.litres);
        if(rf::active())rf::witness("DIRECT_RETENTION",p,rf::token(destination),rf_outside,rf_confirmed,rf_terminal,r9f_disjoint_now(o->second.geometry.source,destination,p.terrain_revision));
    }
    void record_arrival(const Id& basin,const Parcel& parcel){
        g20_wake_interfaces(basin);
        received_litres_[basin]=add_exact(received_litres_[basin],parcel.litres);
        auto& from=received_from_outlet_[basin];
        from[parcel.source_opening]=
            add_exact(from[parcel.source_opening],parcel.litres);
    }
    struct G21SpillResume {
        r14::G20RuntimeCertificate progress;
        double prefix_top=0;
        std::map<Id,G21ControlProof> verified;
        std::map<Id,double> blocked_heads;
        Litres blocked_litres=0;
        std::map<Id,std::uint64_t> peer_generations;
        std::uint64_t retry_tick=0,blocked_epoch=0;
        bool blocked=false;
    };
    // Preserve the measured lower graph, not emission clearance or upper
    // exterior work. No operative capacity changes until new publication.
    void g21_save_spill_resume(const Id& id,r14::G20RuntimeCertificate&& progress){
        auto& g=progress.geometry;
        if(!g.initialized||!g.retained.physical_sill||g.closed.tiled||
           g.closed.joint_horizon()||progress.owner_union_target)return;
        g.discard_owner_bracket();
        g.exclusive_checkpoint.reset();
        g.volume=r14::G20VolumeCursor{};progress.spill=r14::G20SpillWork{};
        progress.finite_ceiling=false;progress.owner_recovery=false;
        progress.wet_routes.clear();progress.joint_coverage.clear();
        if(!g.enable_independent_owner_growth())return;
        G21SpillResume saved;saved.prefix_top=g.retained.top_m;
        saved.progress=std::move(progress);
        g21_spill_resume_.insert_or_assign(id,std::move(saved));
    }
    bool g21_control_drowned(const Id& id,std::uint64_t rev,
            bool revalidating_destination=false)const{
        const auto& out=core_.opening(id);const auto& o=out.geometry;
        // The pending destination may be sampled for a fresh wet proof,
        // never accepted on the strength of its stale state or stamp.
        if(out.state==OutletState::Sealed||
           (!revalidating_destination&&(out.state==OutletState::Unknown||
               g21_downstream_pending_.contains(id)))||
           o.terrain_revision!=rev||!o.wet_connection_certified||
           r14_uncrossed_invalid_.contains(id)||
           o.downstream_owner.empty()||!basins_.contains(o.downstream_owner)||
           !basins_.contains(o.source)||dirty_basins_.contains(o.source)||
           dirty_basins_.contains(o.downstream_owner))return false;
        const auto& target=basins_.at(o.downstream_owner);
        return target.revision==rev&&target.geometry.certified()&&
            core_.reservoir(target.id).material==core_.reservoir(o.source).material&&
            core_.reservoir(target.id).head()>=o.sill_m+.005;
    }
    bool g21_control_stamp_current(const Id& mouth,const G21ControlProof& proof,
            std::uint64_t rev)const{
        if(!g21_control_drowned(mouth,rev))return false;
        const auto& o=core_.opening(mouth).geometry;
        const auto& target=basins_.at(o.downstream_owner);
        return proof.receiver==target.id&&proof.revision==rev&&
            proof.generation==target.surface_generation&&
            core_.reservoir(target.id).head()>=proof.minimum_head;
    }
    template<class Sampler>
    void g21_refresh_conditional_sills(std::uint64_t rev,Sampler&& sdf){
        for(auto& [id,b]:basins_){
            if(b.conditional_mouths.empty()||dirty_basins_.contains(id))continue;
            double sill=std::numeric_limits<double>::infinity();
            for(const auto& mouth:b.conditional_mouths){
                const auto& o=core_.opening(mouth).geometry;
                auto& stamp=b.conditional_proofs[mouth];
                if(!g21_control_drowned(mouth,rev)){
                    stamp=G21ControlProof{};
                    sill=std::min(sill,o.sill_m);continue;
                }
                const auto& target=basins_.at(o.downstream_owner);
                if(g21_control_stamp_current(mouth,stamp,rev))continue;
                if(stamp.receiver!=target.id||stamp.revision!=rev||stamp.generation!=target.surface_generation)
                    stamp=G21ControlProof{target.id,rev,target.surface_generation,0,
                        std::numeric_limits<double>::infinity()};
                if(tick_>=stamp.retry_tick){
                    if(g21_prove_drowned_control(mouth,rev,sdf,&stamp))continue;
                    stamp.retry_tick=tick_+20;
                }
                // UNKNOWN, changed receiving generation, or a falling head
                // restores the old controlling limit until positive proof.
                sill=std::min(sill,o.sill_m);
            }
            if(sill!=b.conditional_external_sill_m){
                b.conditional_external_sill_m=sill;g21_schedule_remap(id);
                ++survey_reasons_["g21_conditional_external_changed"];
            }
        }
    }
    std::optional<r14::G20Diagnostic> g21_investigation_impl(const Id& id)const{
        const auto found=g21_spill_resume_.find(id);
        if(found==g21_spill_resume_.end())return std::nullopt;
        return found->second.progress.diagnostic(r14_shared_cache_);
    }
    // Pressure is observed by the normal intake loop, not manufactured by
    // a synthetic head or by work done on a cold, dormant reservoir.
    bool g21_recent_capacity_pressure(const Id& id)const{
        const auto pressure=g21_capacity_pressure_.find(id);
        return pressure!=g21_capacity_pressure_.end()&&tick_>=pressure->second&&
            tick_-pressure->second<=20;
    }
    bool g21_spill_resume_ready(const Id& id,const G21SpillResume& resume,std::uint64_t rev)const{
        if(!basins_.contains(id)||dirty_basins_.contains(id)||resume.progress.revision!=rev||
           tick_<resume.retry_tick)return false;
        const auto& b=basins_.at(id);const auto& owner=core_.reservoir(id);
        if(resume.blocked&&resume.blocked_epoch==g21_owner_epoch_&&resume.blocked_litres==owner.litres){
            bool unchanged=true;
            for(const auto& [other,head]:resume.blocked_heads)
                if(!basins_.contains(other)||std::abs(core_.reservoir(other).head()-head)>.005){unchanged=false;break;}
            if(unchanged)return false;
        }
        if(b.revision!=rev||b.geometry.virtual_partition||!g21_has_retention_sill(b)||
           owner.litres<g21_retention_limit(b,owner))return false;
        const double current=b.geometry.physical_sill?b.geometry.spill_head_m:b.conditional_external_sill_m;
        if(!std::isfinite(current))return false;
        bool found=false,all_drowned=true;
        for(const auto& mouth:b.outlets){
            const auto& out=core_.opening(mouth);const auto& o=out.geometry;
            if(std::abs(o.sill_m-current)>1e-7)continue;
            found=true;
            all_drowned&=g21_control_drowned(mouth,rev);
        }
        // Retain the historical drowned-control continuation. The new
        // investigation-only mode needs real arriving-water pressure.
        return (found&&all_drowned)||(owner.litres>=g21_admission_limit(b,owner)&&g21_recent_capacity_pressure(id));
    }
    // Actual known mouth route at a live submerged height, terminating
    // in a certified receiving band. The result grants work, not litres.
    template<class Sampler>
    bool g21_prove_drowned_control(const Id& id,std::uint64_t rev,Sampler&& sdf,
            G21ControlProof* receipt=nullptr,bool revalidating_destination=false){
        if(!g21_control_drowned(id,rev,revalidating_destination))return false;
        const auto& o=core_.opening(id).geometry;const auto& b=basins_.at(o.downstream_owner);
        const auto route=spill_outlet_paths_.find(id);
        if(route==spill_outlet_paths_.end()||route->second.size()<2)return false;
        const double head=core_.reservoir(b.id).head();
        const double y=std::min(o.exit.y,head-.005);
        if(y<=o.sill_m+.002)return false;
        const auto& chain=route->second;const auto& end=chain.back();
        const Vec3 at{end[0],y,end[2]};
        r14::RevisionCache cache(rev);cache.next_frame(1800);
        const auto target=g21_owner_wet_point(b,at,head,rev,sdf,cache);
        if(!target||target->y>=head||cache.pending_unknown()||cache.pending_budget())return false;
        for(std::size_t k=1;k<chain.size();++k){
            const Vec3 a{chain[k-1][0],y,chain[k-1][2]},z{chain[k][0],y,chain[k][2]};
            const auto proof=r14::g20_owner_segment(a,z,rev,sdf,cache);
            if(!proof||!*proof)return false;
        }
        const auto proof=r14::g20_owner_segment(at,*target,rev,sdf,cache);
        if(!proof||!*proof||cache.pending_unknown()||cache.pending_budget())return false;
        const double minimum=std::max(y+.005,target->y+.001);
        if(minimum>head+1e-9)return false;
        if(receipt)*receipt=G21ControlProof{b.id,rev,b.surface_generation,0,std::min(head,minimum)};
        return true;
    }
    static bool g21_resume_covers_wet(const Basin& b,
            const sandbox::fluids::DomainCertificate& cert,double head){
        if(cert.bottom_m!=b.geometry.bottom_m||cert.top_m<head-1e-7)return false;
        double old_low=b.geometry.bottom_m;
        for(const auto& old:b.geometry.slices){
            const double high=std::min(old.head,head);
            if(high<=old_low+1e-7)break;
            double low=cert.bottom_m;
            for(const auto& fresh:cert.slices){
                if(std::min(high,fresh.head)>std::max(low,old_low)+1e-7){
                    const std::set<std::pair<double,double>> cells(fresh.centers_xz.begin(),fresh.centers_xz.end());
                    for(const auto& p:old.centers_xz)if(!cells.contains(p))return false;
                }
                low=fresh.head;if(low>=high-1e-7)break;
            }
            old_low=old.head;if(old_low>=head-1e-7)break;
        }
        return true;
    }
    template<class Sampler>
    void g21_advance_spill_resume(const Id& id,std::uint64_t rev,Sampler&& sdf){
        auto& saved=g21_spill_resume_.at(id);
        if(!g21_spill_resume_ready(id,saved,rev))return;
        auto& b=basins_.at(id);auto& progress=saved.progress;
        const auto& owner=core_.reservoir(id);
        if(saved.blocked){
            saved.blocked=false;saved.verified.clear();progress.geometry.discard_owner_bracket();
            progress.spill=r14::G20SpillWork{};progress.finite_ceiling=false;
            progress.geometry.retained.state="r14_retained_pending";
        }
        const double previous_sill=b.geometry.physical_sill?b.geometry.spill_head_m:b.conditional_external_sill_m;
        std::vector<Id> controls;
        std::map<Id,std::uint64_t> peers;
        bool all_drowned=true,reset=false;
        for(const auto& mouth:b.outlets){
            const auto& o=core_.opening(mouth).geometry;
            const auto found=basins_.find(o.downstream_owner);
            const std::string cls=g21_mouth_class(mouth);
            if((cls=="RESERVOIR_LINK"||cls=="RESERVOIR_LINK_SEALED")&&
               o.terrain_revision==rev&&found!=basins_.end()&&found->first!=id&&
               found->second.geometry.certified()&&found->second.revision==rev)
                peers[found->first]=found->second.surface_generation;
            if(std::abs(o.sill_m-previous_sill)>1e-7)continue;
            controls.push_back(mouth);
            if(saved.verified.contains(mouth)&&g21_control_stamp_current(mouth,saved.verified.at(mouth),rev))
                continue;
            if(saved.verified.erase(mouth))reset=true;
            G21ControlProof proof;
            if(!g21_prove_drowned_control(mouth,rev,sdf,&proof)){
                all_drowned=false;
                ++survey_reasons_["g21_spill_resume_pending_control:"+mouth];
                continue;
            }
            saved.verified[mouth]=std::move(proof);
            ++survey_reasons_["g21_spill_resume_control_proved"];
        }
        // A failed wet proof without observed arrival pressure is not
        // permission to switch into independent exterior investigation.
        // Preserve the historical bounded retry after UNKNOWN.
        if(!all_drowned&&!g21_recent_capacity_pressure(id)){
            saved.retry_tick=tick_+20;
            ++survey_reasons_["g21_spill_resume_waiting_control_without_pressure"];
            return;
        }
        if(peers!=saved.peer_generations){reset=true;saved.peer_generations=peers;}
        if(progress.geometry.continuation_search==all_drowned)reset=true;
        if(reset){
            progress.geometry.discard_owner_bracket();progress.spill=r14::G20SpillWork{};
            progress.finite_ceiling=false;
        }
        progress.geometry.continuation_search=!all_drowned;
        progress.geometry.continuation_peers.clear();
        if(!all_drowned){
            // No geometry is waived: only already proved peer-facing
            // outlet candidates are excluded from this additional search.
            for(const auto& [peer,generation]:peers){
                (void)generation;progress.geometry.continuation_peers.insert(peer);
            }
            ++survey_reasons_["g21_independent_outlet_search:"+id];
        }
        r14_shared_cache_.next_frame(1800);
        const r14::G20OwnerQuery owners=[&](Vec3 at,double lo,double hi,double spacing){
            return g21_owner_hits(id,at,lo,hi,spacing,rev,Id{},true);
        };
        auto survey=progress.tracked(b.anchor+Vec3{0,.008,0},nullptr,rev,sdf,r14_shared_cache_,
            std::numeric_limits<double>::quiet_NaN(),&owners);
        ++survey_reasons_["g21_spill_resume_turn"];
        ++survey_reasons_["g21_independent_search_state:"+id+":"+survey.status];
        const auto& cert=survey.domain;const bool terminal=survey.certified();
        if(!survey.retained_certified()&&!terminal)return;
        auto reject=[&](){if(terminal){
            saved.blocked=true;saved.blocked_epoch=g21_owner_epoch_;saved.blocked_litres=owner.litres;
            saved.blocked_heads.clear();
            for(const auto& mouth:controls){
                const auto& other=core_.opening(mouth).geometry.downstream_owner;
                if(!other.empty()&&basins_.contains(other))
                    saved.blocked_heads[other]=core_.reservoir(other).head();
            }
        }};
        // An anonymous external control is still physically active.
        // Investigation may continue, but cannot publish new retained
        // geometry above it simply in response to arrival pressure.
        // Named-peer continuation retains its separate existing contract.
        if(!all_drowned&&std::isfinite(g21_external_admission_top(b))){
            ++survey_reasons_["g21_r9_discharge_before_growth:"+id];
            reject();return;
        }
        // A separate search may publish a different genuine exterior at
        // the same measured crest, but never clone the old mouth. Keep
        // all old controls until independent drowning proof.
        if(!cert.certified()||cert.capacity.size()<2||cert.virtual_partition||
           cert.top_m<=previous_sill+.005||cert.capacity.back().litres<=g21_storage_limit(b,owner)||
           cert.capacity.back().litres<owner.litres){
            if(terminal)++survey_reasons_["g21_independent_search_terminal_old_control:"+id];
            reject();return;
        }
        for(std::size_t i=0;i<b.geometry.capacity.size()&&
            b.geometry.capacity[i].head_m<=saved.prefix_top+1e-7;++i){
            if(i>=cert.capacity.size()||b.geometry.capacity[i].head_m!=cert.capacity[i].head_m||
               b.geometry.capacity[i].litres!=cert.capacity[i].litres){reject();return;}
        }
        if(!g21_resume_covers_wet(b,cert,owner.head())){reject();return;}
        std::map<Id,std::uint64_t> partition_blockers;
        for(const auto& [other,owned]:basins_){
            if(other==id)continue;
            if(g20_domains_overlap(cert,b.spacing_m,owned.geometry,owned.spacing_m))
                partition_blockers.emplace(other,owned.surface_generation);
        }
        for(const auto& [peer,generation]:g21_prism_growth_blockers(id,cert,b.spacing_m,rev))
            partition_blockers.insert_or_assign(peer,generation);
        if(!partition_blockers.empty()){
            ++survey_reasons_["g21_spill_resume_overlap"];
            if(g21_retry_exclusive_publication(id,progress,partition_blockers,terminal)){
                saved.blocked=false;return;
            }
            reject();return;
        }
        for(const auto& mouth:controls){
            G21ControlProof proof;
            if(!g21_prove_drowned_control(mouth,rev,sdf,&proof)){
                // Work above a still-external/UNKNOWN control may prove
                // exclusive geometry, never extra operative retention.
                saved.verified.erase(mouth);
                if(all_drowned){saved.retry_tick=tick_+20;return;}
            }else saved.verified[mouth]=std::move(proof);
        }
        std::vector<CapacityPoint> points;
        for(const auto& p:cert.capacity)points.push_back({p.head_m,p.litres});
        Capacity capacity(std::move(points));
        if(capacity.head(owner.litres)>owner.head()+.01){reject();return;}
        if(cert.physical_sill&&(!progress.geometry.search.refined()||
           survey.candidates.empty())){reject();return;}
        // Only now replace the installed domain; preserve all prior mouth
        // identities and restore their external limits if the receiver falls.
        b.conditional_mouths.insert(b.outlets.begin(),b.outlets.end());
        for(const auto& [mouth,proof]:saved.verified)b.conditional_proofs[mouth]=proof;
        b.geometry=cert;b.spill_m=cert.spill_head_m;b.r14_outlets=survey.candidates;
        b.g21_pending_external_sill_m=survey.certified()?
            std::numeric_limits<double>::infinity():g21_pending_external_crest(survey);
        b.r14_status=survey.status;b.g20=progress.diagnostic(r14_shared_cache_);
        b.publication_block.reset();
        { rf::Tx event("RF22D_CAPACITY"); event.args(tick_,rev);
                event.r('B',core_.reservoir(id));
                core_.revise_capacity(id,std::move(capacity),rev);
                event.r('A',core_.reservoir(id)); }index_certified_basin(b);
        b.g21_full_storage_reserved=true; // full overlap veto passed above
        if(cert.physical_sill)install_g20_lips(b,rev);
        g21_refresh_conditional_sills(rev,sdf);g20_queue_interfaces(id);
        g21_publish_partition_contacts(id,progress,rev);
        progress.geometry.exclusive_checkpoint.reset();
        progress.exclusive_cut_retry_generations.clear();
        ++survey_reasons_["g21_spill_resume_published"];
        if(!all_drowned)
            ++survey_reasons_["g21_independent_search_capacity_published:"+id];
        // A retained search with an active old control must keep its
        // cursor, rather than enter the ordinary provisional scheduler
        // (which correctly skips owners with physical retention limits).
        if(!cert.physical_sill&&!terminal&&std::isfinite(b.conditional_external_sill_m)){
            saved.prefix_top=cert.top_m;return;
        }
        auto next=std::move(progress);g21_spill_resume_.erase(id);
        if(cert.physical_sill)g21_save_spill_resume(id,std::move(next));
        else if(!terminal)g20_owner_progress_.insert_or_assign(id,std::move(next));
    }
    struct G21PhysicalLink {
        // A positive section is a reusable search hint, not cached SDF.
        struct SectionHint {
            std::pair<Vec3,Vec3> pair;
            bool widened=false;
            double area=0;
        };
        using MouthStamp=std::tuple<Id,Id,std::uint64_t,std::uint64_t,bool,bool,bool,
            double,std::array<double,9>>;
        std::vector<MouthStamp> mouth_stamps;
        std::optional<SectionHint> section_hint;
        std::uint64_t section_reuses=0;
        std::vector<Vec3> foci;
        std::set<Id> mouths;
        bool contact=false,awake=true,observed=false;
        // A full receiver can request investigation, never an extra debit.
        // Valid only for the stamped, unchanged owner pair and revision.
        bool full_pressure_proved=false;
        bool negotiated_boundary=false;
        std::uint64_t revision=0,generation_a=0,generation_b=0;
        double head_a=0,head_b=0,residual=0,area=0;
        Litres litres_a=0,litres_b=0,a_to_b=0,b_to_a=0;
        int direction=0;
        std::uint64_t probes=0;
        std::optional<r14::G20WetSection> section;
        // Disjoint, current-turn inset sections on a negotiated plane.
        // The legacy single section remains a compatibility witness.
        std::vector<r14::G20WetSection> prism_sections;
        std::string state="PENDING_SECTION";
    };
    // One conservative active section per unordered owner pair. Reciprocal
    // contact and mouth witnesses cannot allocate a second hydraulic debit.
    // Foci are hints only: every transfer re-proves owned endpoints and SDF.
    void g21_register_physical_link(const Id& a,const Id& b,Vec3 focus,
            std::uint64_t rev,const Id& mouth={},bool negotiated=false){
        if(a==b||!focus.finite()||!basins_.contains(a)||!basins_.contains(b))return;
        const auto& x=basins_.at(a);const auto& y=basins_.at(b);
        if(x.geometry.virtual_partition||y.geometry.virtual_partition||
           !x.g20.initialized||!y.g20.initialized||
           dirty_basins_.contains(a)||dirty_basins_.contains(b)||
           core_.reservoir(a).material!=core_.reservoir(b).material)return;
        const G20LinkKey key=a<b?G20LinkKey{a,b}:G20LinkKey{b,a};
        auto& link=g21_physical_links_[key];
        if(link.revision!=rev){link=G21PhysicalLink{};link.revision=rev;}
        bool added=false;
        if(negotiated&&!link.negotiated_boundary){
            link.negotiated_boundary=true;added=true;
            ++survey_reasons_["g21_negotiated_boundary:"+key.first+":"+key.second];
        }
        if(mouth.empty()){added|=!link.contact;link.contact=true;}
        else added|=link.mouths.insert(mouth).second;
        if(link.foci.size()<8&&std::none_of(link.foci.begin(),link.foci.end(),
            [&](Vec3 p){return (p-focus).norm()<.18;})){
            link.foci.push_back(focus);added=true;
        }
        if(added){link.awake=true;link.full_pressure_proved=false;link.section_hint.reset();}
    }
    // A contact is a canonical pair receipt, not a hydraulic opening.
    // The existing physical-link processor re-proves wet endpoints and
    // SDF before any transfer; a solid/unknown/dry face stays inactive.
    void g21_publish_partition_contacts(const Id& id,const r14::G20RuntimeCertificate& progress,
                                        std::uint64_t rev){
        auto publish=[&](const r14::G20OwnerBoundary& hit,bool connected){
            const auto other=basins_.find(hit.owner);
            if(other==basins_.end()||hit.revision!=rev||
               other->second.surface_generation!=hit.generation||
               other->second.revision!=rev||dirty_basins_.contains(hit.owner))return;
            // Logical-plane receipts are potential contact foci only.
            // No SDF/crest proof is granted; the link solver must measure
            // actual wet endpoints and a free submerged section.
            if(hit.logical_partition&&!g21_active_prism(id,hit.owner,rev))return;
            if(connected||hit.prism_overlap)
                g21_register_physical_link(id,hit.owner,hit.target,rev,Id{},hit.prism_overlap);
        };
        for(const auto& witness:progress.geometry.unresolved_witnesses)
            publish(witness.face.receipt,witness.face.known_connection);
        for(const auto& [peer,faces]:progress.spill.ownership_faces){
            (void)peer;
            for(const auto& hit:faces)publish(hit,false);
        }
    }
    bool g21_retry_exclusive_publication(const Id& id,r14::G20RuntimeCertificate& progress,
            const std::map<Id,std::uint64_t>& blockers,bool terminal){
        auto& g=progress.geometry;
        if(blockers.empty()||!g.independent_owner_growth||g.closed.tiled||g.closed.joint_horizon())return false;
        const auto& own=basins_.at(id);
        auto exclusive=[&](const sandbox::fluids::DomainCertificate& prefix){
            if(prefix.capacity.size()<2)return false;
            for(const auto& [other,b]:basins_){
                if(other==id)continue;
                if(g20_domains_overlap(prefix,g.closed.spacing,b.geometry,b.spacing_m))return false;
            }
            return true;
        };
        if(terminal&&g.retained.physical_sill&&progress.spill.done&&!g.closed.levels.empty()&&
           progress.spill.clearance_retry_generations!=blockers){
            auto lower=g.retained;
            const double top=g.closed.bottom+g.closed.levels.back()*.01;
            while(lower.capacity.size()>1&&lower.capacity.back().head_m>top+1e-7)lower.capacity.pop_back();
            while(!lower.slices.empty()&&lower.slices.back().head>top+1e-7)lower.slices.pop_back();
            if(exclusive(lower)){
                lower.top_m=lower.capacity.back().head_m;lower.spill_head_m=lower.top_m;
                lower.physical_sill=false;lower.open_boundary=false;lower.state="r14_retained_pending";
                lower.spill_edges.clear();lower.spill_exits.clear();lower.spill_paths.clear();
                lower.connected_cells=g.closed.node_count();
                g.retained=std::move(lower);g.certified_mouths.clear();
                progress.spill.clearance_retry_generations=blockers;
                progress.spill.reset_exclusive_clearance();
                ++survey_reasons_["g21_partition_clearance_remeasure:"+id];
                return true;
            }
        }
        if(!terminal&&g.exclusive_checkpoint&&progress.exclusive_cut_retry_generations!=blockers&&
           exclusive(g.exclusive_checkpoint->retained)&&
           g.exclusive_checkpoint->retained.capacity.back().litres>=core_.reservoir(id).litres&&
           g.exclusive_checkpoint->retained.top_m>=own.geometry.top_m-1e-7){
            if(!g.retry_exclusive_cut())return false;
            progress.exclusive_cut_retry_generations=blockers;
            progress.spill=r14::G20SpillWork{};progress.finite_ceiling=false;
            ++survey_reasons_["g21_partition_cut_remeasure:"+id];
            return true;
        }
        return false;
    }
    // Actual common owned band around a candidate endpoint. Do not use
    // dry clearance above an operative external sill as owned wet volume.
    static std::optional<std::pair<double,double>> g21_section_band(
            const Basin& b,Vec3 p,double ceiling){
        const int x=static_cast<int>(std::llround((p.x-b.anchor.x)/b.spacing_m));
        const int z=static_cast<int>(std::llround((p.z-b.anchor.z)/b.spacing_m));
        double low=b.geometry.bottom_m;
        const double top=std::min(ceiling,g21_wet_owned_top(b));
        for(std::size_t i=0;i<b.geometry.slices.size();++i){
            const double high=std::min(top,b.geometry.slices[i].head);
            if(p.y>low&&p.y<high&&b.connected_index.contains({x,static_cast<int>(i),z})){
                // Adjacent measured bands of the same column are one
                // continuous owned interval, not artificial hydraulic walls.
                std::size_t first=i,last=i;
                while(first>0&&b.connected_index.contains({x,static_cast<int>(first-1),z}))--first;
                while(last+1<b.geometry.slices.size()&&b.geometry.slices[last].head<top&&
                      b.connected_index.contains({x,static_cast<int>(last+1),z}))++last;
                return std::make_pair(first?b.geometry.slices[first-1].head:b.geometry.bottom_m,
                    std::min(top,b.geometry.slices[last].head));
            }
            low=b.geometry.slices[i].head;if(low>=top)break;
        }
        return std::nullopt;
    }

    struct G21PrismFaceProof {
        std::vector<r14::G20WetSection> sections;
        double area=0;
        bool pending=false;
    };
    // R8-C: a negotiated plane is a search aperture only. Measure
    // mutually owned strips on its actual wet portions, not the AABB's
    // face area. Normal rays are parallel, and transverse/vertical inset
    // rectangles cannot overlap. Each ray/tube is reproved this turn.
    template<class Sampler>
    G21PrismFaceProof g21_prism_face_sections(const Basin& a,const Basin& b,
            const G21PrismPlane& plane,double common,double crest,
            std::uint64_t rev,Sampler&& sdf,r14::RevisionCache& cache)const{
        G21PrismFaceProof out;
        constexpr double eps=1e-7;
        constexpr std::size_t lane_limit=8,section_limit=12;
        const auto ax=g21_prism_box(a),bx=g21_prism_box(b);
        if(!ax||!bx||plane.revision!=rev||a.spacing_m<=0||b.spacing_m<=0)return out;
        const std::size_t normal=static_cast<std::size_t>(plane.axis),tangent=1-normal;
        const std::array<double,2> origin_a{a.anchor.x,a.anchor.z},origin_b{b.anchor.x,b.anchor.z};
        const auto facing=[&](double origin,double spacing,bool negative){
            const double u=(plane.coordinate-origin)/spacing;
            return static_cast<int>(negative?std::floor(u-.5+eps):std::ceil(u+.5-eps));
        };
        const int na=facing(origin_a[normal],a.spacing_m,plane.negative);
        const int nb=facing(origin_b[normal],b.spacing_m,!plane.negative);
        const double xa=origin_a[normal]+na*a.spacing_m,xb=origin_b[normal]+nb*b.spacing_m;
        if(std::abs(xa-xb)<.01||std::abs(xa-xb)>1.125||
           xa<ax->low[normal]||xa>ax->high[normal]||
           xb<bx->low[normal]||xb>bx->high[normal])return out;
        const double lo=std::max(ax->low[tangent],bx->low[tangent]);
        const double hi=std::min(ax->high[tangent],bx->high[tangent]);
        const double top=std::min({common,g21_wet_owned_top(a),g21_wet_owned_top(b)});
        if(hi-lo<=eps||top<=std::max(a.geometry.bottom_m,b.geometry.bottom_m)+.01)return out;
        const int first=static_cast<int>(std::ceil((lo-origin_a[tangent])/a.spacing_m-.5+eps));
        const int last=static_cast<int>(std::floor((hi-origin_a[tangent])/a.spacing_m+.5-eps));
        if(last<first)return out;
        const auto count=static_cast<std::size_t>(static_cast<long long>(last)-first+1);
        const std::size_t sampled=std::min(count,lane_limit);
        struct Lane {double along,width,low,high;};
        std::vector<Lane> lanes;
        auto cell=[&](int n,int t,std::size_t layer){
            return normal==0?sandbox::fluids::DomainCell{n,static_cast<int>(layer),t}:
                             sandbox::fluids::DomainCell{t,static_cast<int>(layer),n};
        };
        for(std::size_t k=0;k<sampled;++k){
            // Deterministic coverage across the face, not a scan of the
            // reservoir or its whole connected volume. Very large faces
            // deliberately get a conservative sampled lower bound.
            const auto offset=sampled==1?0:(k*(count-1))/(sampled-1);
            const int ta=first+static_cast<int>(offset);
            const double ca=origin_a[tangent]+ta*a.spacing_m;
            const int tb=static_cast<int>(std::llround((ca-origin_b[tangent])/b.spacing_m));
            const double cb=origin_b[tangent]+tb*b.spacing_m;
            const double left=std::max({lo,ca-a.spacing_m*.5,cb-b.spacing_m*.5});
            const double right=std::min({hi,ca+a.spacing_m*.5,cb+b.spacing_m*.5});
            if(right-left<.02)continue;
            // Intersect the actual per-column vertical ownership bands.
            // Only consecutive mutually owned intervals may be joined.
            double low_a=a.geometry.bottom_m,low_b=b.geometry.bottom_m;
            std::size_t i=0,j=0;
            std::vector<std::pair<double,double>> bands;
            while(i<a.geometry.slices.size()&&j<b.geometry.slices.size()){
                const double ha=a.geometry.slices[i].head,hb=b.geometry.slices[j].head;
                const double bottom=std::max({low_a,low_b,crest});
                const double upper=std::min({ha,hb,top});
                if(bottom>=top)break;
                if(upper>bottom+eps&&
                   a.connected_index.contains(cell(na,ta,i))&&b.connected_index.contains(cell(nb,tb,j))){
                    if(!bands.empty()&&bottom<=bands.back().second+eps)
                        bands.back().second=std::max(bands.back().second,upper);
                    else bands.emplace_back(bottom,upper);
                }
                if(ha<=hb){low_a=ha;++i;}
                if(hb<=ha){low_b=hb;++j;}
            }
            if(bands.empty())continue;
            const auto widest=std::max_element(bands.begin(),bands.end(),[](const auto& x,const auto& y){
                return x.second-x.first<y.second-y.first;
            });
            if(widest->second-widest->first>=.025)
                lanes.push_back({(left+right)*.5,right-left,widest->first,widest->second});
        }
        // Preserve the single-column R7 proof and its exact fractional
        // flow baseline. Widen only a genuinely multi-column face.
        if(lanes.size()<2)return out;
        const auto point=[&](double n,double t,double y){
            return normal==0?Vec3{n,y,t}:Vec3{t,y,n};
        };
        for(const auto& lane:lanes){
            const int rows=lane.high-lane.low>=.45?2:1;
            for(int row=0;row<rows;++row){
                if(out.sections.size()>=section_limit||cache.pending_budget()){
                    out.pending|=cache.pending_budget();return out;
                }
                const double height=(lane.high-lane.low)/rows;
                const double y=lane.low+(row+.5)*height;
                const Vec3 p=point(xa,lane.along,y),q=point(xb,lane.along,y);
                const double radius_limit=std::min({.15,.45*lane.width,.45*height,
                    .45*a.spacing_m,.45*b.spacing_m,common-y-2*r14::g20_cut_margin});
                if(radius_limit<.005)continue;
                for(double fraction:{1.,.5}){
                    const double radius=radius_limit*fraction;
                    if(radius<.005)continue;
                    const auto tube=r14::g21_prove_wet_tube(p,q,common,radius,rev,sdf,cache);
                    if(tube==r14::G21WetEdgeState::Unknown||tube==r14::G21WetEdgeState::Pending){
                        out.pending=true;continue;
                    }
                    if(tube!=r14::G21WetEdgeState::Free)continue;
                    r14::G20WetSection section{{p.x,0,p.z},{q.x,0,q.z},
                        y-radius*.5,y+radius*.5,2*radius};
                    // Explicitly sample inset cross-sections as well:
                    // residency can be UNKNOWN off the centreline. All
                    // samples share the current 1800-query turn budget.
                    const auto checked=[&](Vec3 at,std::uint64_t revision){
                        return cache.at(at,revision,sdf);
                    };
                    const auto proof=r14::g20_wet_section_area({section},common,common,rev,checked);
                    if(proof.state==GeometryState::Unknown){out.pending=true;continue;}
                    if(proof.state!=GeometryState::Free||proof.area_m2<=0)continue;
                    // The credited width is radius, not 2*radius.
                    // Separate a-lattice strips have disjoint intervals;
                    // vertical subdivisions are disjoint as well.
                    out.sections.push_back(section);out.area+=proof.area_m2;
                    break;
                }
            }
        }
        return out;
    }
    template<class Sampler>
    void g21_process_physical_links(double dt,std::uint64_t rev,Sampler&& sdf){
        if(g21_physical_links_.empty())return;
        for(auto& [key,link]:g21_physical_links_){
            if(!basins_.contains(key.first)||!basins_.contains(key.second))continue;
            const auto& a=basins_.at(key.first);const auto& b=basins_.at(key.second);
            const auto& ra=core_.reservoir(key.first);const auto& rb=core_.reservoir(key.second);
            // Outlet recertification/retirement can change admissible
            // sections without changing either mass or surface generation.
            std::vector<G21PhysicalLink::MouthStamp> stamps;
            for(const Basin* owner:{&a,&b})for(const auto& id:owner->outlets){
                const auto& out=core_.opening(id);const auto& o=out.geometry;
                const Id& other=owner->id==a.id?b.id:a.id;
                if(o.downstream_owner!=other)continue;
                Vec3 end=o.exit;
                const auto path=spill_outlet_paths_.find(id);
                if(path!=spill_outlet_paths_.end()&&!path->second.empty()){
                    const auto& p=path->second.back();end={p[0],p[1],p[2]};
                }
                stamps.emplace_back(id,o.downstream_owner,o.terrain_revision,o.emission_witness.version,
                    out.state==OutletState::Sealed,out.state==OutletState::Unknown||
                    g21_downstream_pending_.contains(id),o.wet_connection_certified,o.sill_m,
                    std::array<double,9>{o.throat.x,o.throat.y,o.throat.z,o.exit.x,o.exit.y,o.exit.z,
                        end.x,end.y,end.z});
            }
            const bool changed=!link.observed||link.revision!=rev||
                dirty_basins_.contains(key.first)||dirty_basins_.contains(key.second)||
                link.generation_a!=a.surface_generation||link.generation_b!=b.surface_generation||
                link.litres_a!=ra.litres||link.litres_b!=rb.litres||
                link.head_a!=ra.head()||link.head_b!=rb.head()||stamps!=link.mouth_stamps;
            if(changed){
                link.awake=true;link.observed=true;link.full_pressure_proved=false;
                link.section_hint.reset();
            }
            link.mouth_stamps=std::move(stamps);
            link.head_a=ra.head();link.head_b=rb.head();
            // A sleeping full receiver keeps its bounded survey demand alive
            // without repeating section probes on an unchanged certificate.
            if(!changed&&link.full_pressure_proved&&link.state=="RECEIVER_FULL"){
                const auto& low=ra.head()>rb.head()?rb:ra;
                g21_capacity_pressure_[low.id]=tick_;
            }
            link.generation_a=a.surface_generation;link.generation_b=b.surface_generation;
            link.litres_a=ra.litres;link.litres_b=rb.litres;
        }
        auto it=g21_last_physical_link_?g21_physical_links_.upper_bound(*g21_last_physical_link_):
            g21_physical_links_.begin();
        if(it==g21_physical_links_.end())it=g21_physical_links_.begin();
        for(std::size_t n=0;n<g21_physical_links_.size();++n){
            if(it->second.awake)break;
            if(++it==g21_physical_links_.end())it=g21_physical_links_.begin();
        }
        if(!it->second.awake)return;
        const auto key=it->first;auto& link=it->second;g21_last_physical_link_=key;
        auto sleep=[&](const char* state){link.state=state;link.awake=false;link.area=0;
            link.residual=0;link.section.reset();link.section_hint.reset();link.prism_sections.clear();
            link.full_pressure_proved=false;};
        if(link.revision!=rev||!basins_.contains(key.first)||!basins_.contains(key.second)||
           dirty_basins_.contains(key.first)||dirty_basins_.contains(key.second)){
            sleep("PENDING_EDIT_REMAP");return;
        }
        const auto& a=basins_.at(key.first);const auto& b=basins_.at(key.second);
        const auto& ra=core_.reservoir(a.id);const auto& rb=core_.reservoir(b.id);
        if(a.revision!=rev||b.revision!=rev||a.geometry.virtual_partition||b.geometry.virtual_partition||
           ra.material!=rb.material){sleep("STALE_OR_VIRTUAL");return;}
        link.head_a=ra.head();link.head_b=rb.head();
        const double common=std::min(link.head_a,link.head_b);
        const double previous_area=link.area;
        link.section.reset();link.prism_sections.clear();
        // Each live mouth supplies its own wet-section search seeds.
        // A high, dry or pending mouth cannot veto a different submerged
        // passage. Keep one conservative debit per pair; never sum duplicate
        // reciprocal witnesses or transfer through an unproved dry section.
        struct WetFocus {Vec3 point;double crest;};
        std::vector<WetFocus> wet_foci;
        bool named=false,pending_mouth=false;
        auto add_focus=[&](Vec3 p,double crest){
            if(!p.finite())return;
            if(std::none_of(wet_foci.begin(),wet_foci.end(),[&](const WetFocus& q){
                return q.crest==crest&&(q.point-p).norm()<.18;}))
                wet_foci.push_back({p,crest});
        };
        for(const Basin* owner:{&a,&b})for(const auto& id:owner->outlets){
            const auto& out=core_.opening(id);const auto& o=out.geometry;
            const Id& other=owner->id==a.id?b.id:a.id;
            if(o.downstream_owner!=other||out.state==OutletState::Sealed)continue;
            named=true;
            if(o.terrain_revision!=rev||out.state==OutletState::Unknown||
               !o.wet_connection_certified||g21_downstream_pending_.contains(id)){
                pending_mouth=true;continue;
            }
            if(!core_.downstream_drowns(o)||common<o.sill_m-1e-9)continue;
            add_focus(o.throat,o.sill_m);
            const auto path=spill_outlet_paths_.find(id);
            if(path!=spill_outlet_paths_.end()&&!path->second.empty()){
                const auto& end=path->second.back();
                add_focus({end[0],o.exit.y,end[2]},o.sill_m);
            }
        }
        if(named&&wet_foci.empty()){
            if(pending_mouth){link.state="PENDING_MOUTH_PROOF";link.area=0;link.residual=0;return;}
            sleep("FREE_FALL_OR_DRY");return;
        }
        if(!named){
            if(!link.contact){sleep("RETIRED_MOUTH");return;}
            for(const auto& focus:link.foci)add_focus(focus,-std::numeric_limits<double>::infinity());
        }
        const bool forward=link.head_a>link.head_b;
        const auto& from=forward?ra:rb;const auto& to=forward?rb:ra;
        const auto& receiver=forward?b:a;
        const Litres limit=g21_admission_limit(receiver,to);
        const bool full=to.litres>=limit;
        if(std::abs(link.head_a-link.head_b)<=g20_head_equalization_m||
           (!full&&r14::g20_equalization_limit(from,to)==0)){
            sleep("WET_EQUILIBRIUM");return;
        }
        if(link.direction!=(forward?1:-1)){link.direction=forward?1:-1;link.residual=0;}
        r14::RevisionCache cache(rev);cache.next_frame(1800);
        bool pending=false;double area=0;
        if(link.negotiated_boundary)if(const auto* plane=g21_active_prism(a.id,b.id,rev)){
            // A named live control retains its original drowned/UNKNOWN
            // gating above; do not infer submerged flow below its crest.
            double crest=-std::numeric_limits<double>::infinity();
            if(named){
                crest=std::numeric_limits<double>::infinity();
                for(const auto& f:wet_foci)crest=std::min(crest,f.crest);
            }
            auto face=g21_prism_face_sections(a,b,*plane,common,crest,rev,sdf,cache);
            pending=face.pending;
            if(face.area>0&&!face.sections.empty()){
                area=face.area;link.prism_sections=std::move(face.sections);
                link.section=link.prism_sections.front();link.section_hint.reset();
                ++survey_reasons_["g21_prism_face_area_turn"];
                if(pending&&std::abs(previous_area-area)>1e-12)link.residual=0;
            }
        }
        // The previous path chose the nearest positive centreline and
        // stopped, even if it lay just above a crest in a thin band.
        // Prefer a local section halfway between the real controlling
        // crest and common waterline; retain the old alternatives as
        // fallback. Never sum overlapping alternatives.
        auto credit=[&](const std::pair<Vec3,Vec3>& pair,bool widened){
            const auto [p,q]=pair;
            if((p-q).norm()<.01)return;
            if(link.negotiated_boundary)if(const auto* plane=g21_active_prism(a.id,b.id,rev)){
                const double x=plane->axis==0?p.x:p.z,y=plane->axis==0?q.x:q.z;
                if(plane->negative?(x>plane->coordinate+1e-7||y<plane->coordinate-1e-7):
                                   (x<plane->coordinate-1e-7||y>plane->coordinate+1e-7))return;
            }
            const auto band_a=g21_section_band(a,p,common),band_b=g21_section_band(b,q,common);
            if(!band_a||!band_b)return;
            const double geometric_limit=std::min({.075,
                p.y-std::max(band_a->first,band_b->first),
                std::min(band_a->second,band_b->second)-p.y,
                common-p.y-r14::g20_cut_margin});
            if(!std::isfinite(geometric_limit)||geometric_limit<.005)return;
            auto publish=[&](double radius){
                if(radius<.005)return;
                r14::G20WetSection section{{p.x,0,p.z},{q.x,0,q.z},
                    p.y-radius*.5,p.y+radius*.5,2*radius};
                const auto proof=r14::g20_wet_section_area({section},link.head_a,link.head_b,rev,sdf);
                link.probes+=proof.probes;
                if(proof.state==GeometryState::Unknown){pending=true;return;}
                if(proof.state==GeometryState::Free&&proof.area_m2>area){
                    area=proof.area_m2;link.section=section;
                    link.section_hint=G21PhysicalLink::SectionHint{pair,widened,area};
                }
            };
            if(widened){
                // Bounded radius trials. No multiplier on an unproved
                // area: each proposed tube is traced with its full radius.
                for(double fraction:{.5,.25}){
                    const double radius=geometric_limit*fraction;
                    if(radius<.005||.6*radius*radius<=area)continue;
                    const auto proof=r14::g21_prove_wet_tube(p,q,common,radius,rev,sdf,cache);
                    if(proof==r14::G21WetEdgeState::Unknown||proof==r14::G21WetEdgeState::Pending){
                        pending=true;continue;
                    }
                    if(proof==r14::G21WetEdgeState::Free){publish(radius);break;}
                }
                return;
            }
            r14::G21WetSegment segment;std::size_t budget=512;
            const auto proof=segment.advance(p,q,common,rev,sdf,cache,budget);
            if(proof==r14::G21WetEdgeState::Unknown||proof==r14::G21WetEdgeState::Pending){
                pending=true;return;
            }
            if(proof==r14::G21WetEdgeState::Free)publish(std::min(segment.clearance,geometric_limit));
        };
        // Reprove the selected owned endpoints, full tube/segment and
        // inset cross-section on EVERY turn, including fractional flow.
        // If residency or geometry changed, retry the complete search.
        // Never carry a positive SDF result across calls.
        bool reused=false;
        if(area<=0&&link.section_hint){
            const auto hint=*link.section_hint;
            link.section_hint.reset();
            credit(hint.pair,hint.widened);
            reused=!pending&&area>0&&std::abs(area-hint.area)<=1e-12;
            if(reused)++link.section_reuses;
            else{area=0;link.section.reset();link.section_hint.reset();}
        }
        if(area<=0&&!reused)for(const auto& candidate:wet_foci){
            const Vec3 focus=candidate.point;
            const double control=candidate.crest;
            if(std::isfinite(control)&&common-control>.02){
                const double depth=common-control;
                for(double fraction:{.5,.65,.35}){
                    const double y=control+fraction*depth;
                    Vec3 local=focus;local.y=y;
                    const auto pair=g21_adjacent_wet_pair(a,b,local,common,true,y);
                    if(pair)credit(*pair,true);
                    if(area>0)break;
                }
            }
            // Legacy short adjacent pair stays available for contacts,
            // shallow passages or a failed explicit tube.
            for(bool deep:{true,false}){
                const auto pair=g21_adjacent_wet_pair(a,b,focus,common,deep);
                if(pair)credit(*pair,false);
            }
            if(area>0)break;
        }
        link.probes+=cache.queries();
        link.area=area;
        if(area<=0){
            link.residual=0;
            if(pending){link.state="PENDING_UNKNOWN_SECTION";return;}
            sleep("NO_PROVED_SECTION");return;
        }
        if(full){
            // Positive current-revision section and a real head gradient
            // constitute demand, not capacity. No transfer until publication
            // of a larger disjoint receiver certificate or released room.
            g21_capacity_pressure_[receiver.id]=tick_;
            ++survey_reasons_["g21_physical_full_receiver_demand:"+receiver.id];
            link.residual=0;sleep("RECEIVER_FULL");link.full_pressure_proved=true;return;
        }
        const auto requested=link.section?
            r14::g20_restricted_flow_amount(from,to,{*link.section},
                core_.material(from.material),dt,link.residual):0;
        const auto moved=core_.transfer_finite_owners(from.id,to.id,
            std::min(requested,limit-to.litres),rev,limit);
        if(moved<=0){link.state="WET_FRACTIONAL_FLOW";return;}
        if(forward)link.a_to_b=add_exact(link.a_to_b,moved);
        else link.b_to_a=add_exact(link.b_to_a,moved);
        // Preserve the historical G20 counter as virtual-interface-only.
        g21_physical_direct_litres_=add_exact(g21_physical_direct_litres_,moved);
        ++survey_reasons_["g21_physical_direct_transfer"];
        link.state="DIRECT_WET_TRANSFER";
        g20_wake_interfaces(from.id);g20_wake_interfaces(to.id);
    }
    // Bounded continuation of a failed terminal suffix. Never resample or
    // replace the existing terminal edge to manufacture the .10 m shortcut.
    // The existing adaptive local segment and owner-band search supplies
    // independent current-revision evidence. The hydraulic crest, section,
    // original approach and capacity are untouched. No mass is moved here.
    template<class Sampler>
    GeometryState g21_try_terminal_continuation(const Basin& basin,const Opening& mouth,
            const std::vector<std::array<double,3>>& original,std::uint64_t rev,
            Sampler&& sample,std::vector<std::array<double,3>>& repaired,Opening* repaired_mouth=nullptr){
        if(original.size()<2||original.size()>8186||g21_exterior_direction(original)||
           mouth.terrain_revision!=rev||!mouth.wet_connection_certified)return GeometryState::Solid;
        const auto local_path=certify_spill_path(original,mouth.exit.y,rev,sample);
        if(local_path!=GeometryState::Free)return local_path;
        const auto terminal=g21_terminal_path_segment(original);
        if(!terminal)return GeometryState::Solid;
        const auto [a,z]=*terminal;
        const Vec3 horizontal{z.x-a.x,0,z.z-a.z};
        if(horizontal.norm()<1e-8)return GeometryState::Solid;
        const Vec3 dir=horizontal*(1.0/horizontal.norm());
        r14::RevisionCache cache(rev);cache.next_frame(1800);
        auto cached=[&](Vec3 at,std::uint64_t r){return cache.at(at,r,sample);};
        auto chain=original;
        Vec3 previous=z;
        for(int k=1;k<=6;++k){
            const Vec3 next=z+dir*(.025*k);
            const Vec3 flow_a{previous.x,mouth.exit.y,previous.z},flow_z{next.x,mouth.exit.y,next.z};
            const auto segment=r14::g20_owner_segment(previous,next,rev,sample,cache);
            if(!segment)return GeometryState::Unknown;
            if(!*segment)return GeometryState::Solid;
            const auto section=r14::g20_owner_segment(flow_a,flow_z,rev,sample,cache);
            if(!section)return GeometryState::Unknown;
            if(!*section)return GeometryState::Solid;
            // Same raised-path clearance used by G20, not a dry direction test.
            const auto at=cache.at(flow_z,rev,sample);
            const auto mid=cache.at((flow_a+flow_z)*.5,rev,sample);
            if(!at||!mid)return GeometryState::Unknown;
            if(*at<=.09||*mid<=.09)return GeometryState::Solid;
            chain.push_back({next.x,next.y,next.z});previous=next;
            if(!g21_exterior_direction(chain))continue;
            const auto floor=r14::g20_column_floor(next,rev,sample,cache);
            if(!floor)return (cache.pending_unknown()||cache.pending_budget())?
                GeometryState::Unknown:GeometryState::Solid;
            if(*floor>mouth.sill_m-.05)return GeometryState::Solid;
            // Local geometry is independent of a named receiving basin.
            r14::G20PhysicalPath local;
            local.saddle={mouth.throat.x,mouth.throat.y,mouth.throat.z,
                          mouth.exit.x,mouth.exit.y,mouth.exit.z};
            local.path=chain;
            const auto birth=r14::g20_emittable_mouth(local,mouth.exit.y,mouth.weir_width_m,
                                                      mouth.area_m2,rev,sample,cache);
            if(!birth)return (cache.pending_unknown()||cache.pending_budget())?
                GeometryState::Unknown:GeometryState::Solid;
            Opening candidate=mouth;
            if(birth->redirected){
                if(!repaired_mouth)return GeometryState::Solid;
                const auto& e=birth->edge;
                candidate.throat={e[0],e[1],e[2]};candidate.exit={e[3],e[4],e[5]};
                candidate.outward=normalized_or(candidate.exit-candidate.throat,mouth.outward);
                candidate.area_m2=birth->area;candidate.weir_width_m=birth->width;
            }
            // Keep the ordinary birth and terminal relay/body proof separate.
            const auto ordinary=core_.probe_minimum_birth(candidate,rev,cached);
            if(ordinary!=GeometryState::Free)return ordinary;
            Parcel p,placed;p.material=core_.reservoir(basin.id).material;p.litres=1;p.terrain_revision=rev;
            const double radius=equivalent_radius(1);p.half_axes_m={radius,radius,radius};
            SpatialIndex empty;
            const auto outside=[&](const Parcel& candidate){
                return crossed_exterior_witness(chain,candidate.position_m,candidate.half_axes_m)&&
                       !inside_connected(basin,candidate.position_m,.8);
            };
            const auto verdict=MotionCore::prepare_relay(p,candidate,flow_a,flow_z,
                core_.reservoir(basin.id).head(),rev,empty,cached,outside,placed);
            if(verdict==RelayState::Unknown||cache.pending_unknown()||cache.pending_budget())
                return GeometryState::Unknown;
            if(verdict==RelayState::Accepted){
                if(repaired_mouth)*repaired_mouth=candidate;
                repaired=std::move(chain);return GeometryState::Free;
            }
        }
        return GeometryState::Solid;
    }
    // Same exterior classifier as the historical chain, but independent
    // of any subsequent mutation or retirement of that chain.
    static bool g21_crossed_pose(const EmissionWitness& w,Vec3 center,Vec3 axes){
        if(!w.version||!center.finite()||!axes.finite())return false;
        const Vec3 delta=center-w.end;
        const double minimum=std::max(.12,.15*std::min(axes.x,axes.z));
        const double maximum=std::max(.75,2.*std::max(axes.x,axes.z));
        for(const Vec3 dir:{w.direction,w.tangent}){
            const double forward=dot(delta,dir);
            if(!std::isfinite(forward)||forward<minimum||
               (delta-dir*forward).norm()>maximum)return false;
        }
        return true;
    }
    // Conservative prism/body overlap: the indexed footprint is clipped
    // by the real head, not the entire dry clearance certificate. An AABB
    // over the oriented ellipsoid may reject marginal valid poses but
    // cannot permit a known intersecting occupied prism.
    static bool g21_birth_overlaps_wet(const Basin& b,const Parcel& p,double head){
        if(!std::isfinite(head)||!p.position_m.finite()||!p.half_axes_m.finite()||
           !b.geometry.certified()||b.connected_index.empty()||b.spacing_m<=0)return true;
        const Vec3 n=normalized_or(p.forward);
        const double axial=p.half_axes_m.x;
        const double radial=std::max(p.half_axes_m.y,p.half_axes_m.z);
        if(axial<=0||radial<=0)return true;
        const auto extent=[&](double component){
            return std::sqrt(axial*axial*component*component+
                radial*radial*std::max(0.0,1.-component*component))+.005;
        };
        const Vec3 e{extent(n.x),extent(n.y),extent(n.z)};
        const auto at=p.position_m;const double spacing=b.spacing_m;
        const int x0=static_cast<int>(std::ceil((at.x-e.x-b.anchor.x)/spacing-.5));
        const int x1=static_cast<int>(std::floor((at.x+e.x-b.anchor.x)/spacing+.5));
        const int z0=static_cast<int>(std::ceil((at.z-e.z-b.anchor.z)/spacing-.5));
        const int z1=static_cast<int>(std::floor((at.z+e.z-b.anchor.z)/spacing+.5));
        double low=b.geometry.bottom_m;
        const double top=std::min(head,g21_wet_owned_top(b));
        for(std::size_t i=0;i<b.geometry.slices.size()&&low<top;++i){
            const double high=std::min(top,b.geometry.slices[i].head);
            if(high>low&&high>=at.y-e.y&&low<=at.y+e.y)
                for(int x=x0;x<=x1;++x)for(int z=z0;z<=z1;++z)
                    if(b.connected_index.contains({x,static_cast<int>(i),z}))return true;
            low=b.geometry.slices[i].head;
        }
        return false;
    }
    // RF-FIX-0: distinguish a currently internal body from an unavailable
    // certificate or a solid exterior route. Never infer departure merely
    // from a SDF-free centre, a crest direction or a bounding rectangle.
    enum class RF0BirthVerdict {Allowed,Internal,Pending,RouteSolid,AboveHead};
    template<class Sampler>
    static RF0BirthVerdict rf0_body_verdict(const Basin& b,const Parcel& p,
            double head,std::uint64_t rev,Sampler&& sample){
        if(!std::isfinite(head)||!p.position_m.finite()||!p.half_axes_m.finite()||
           p.half_axes_m.x<=0||p.half_axes_m.y<=0||p.half_axes_m.z<=0||
           !b.geometry.certified()||b.connected_index.empty()||
           !std::isfinite(b.spacing_m)||b.spacing_m<=0||b.revision!=rev)
            return RF0BirthVerdict::Pending;
        if(p.emission_witness.adaptive&&p.position_m.y>head+1e-9)
            return RF0BirthVerdict::AboveHead;
        // The existing conservative body-vs-wet-prism test reads the
        // current indexed slices and the actual head, not a dry AABB.
        if(g21_birth_overlaps_wet(b,p,head))return RF0BirthVerdict::Internal;
        // The intake contract can accept a lower flank just outside the
        // occupied prism. Reject precisely an immediately reabsorbable
        // un-crossed birth, without forbidding valid upstream throats.
        if(inside_connected(b,p.position_m,.8)){
            G20ContactEvidence evidence;
            if(g20_parcel_contact(b,p,head,rev,sample,&evidence))
                return RF0BirthVerdict::Internal;
            if(evidence.reason==G20ContactReason::Unknown)
                return RF0BirthVerdict::Pending;
        }
        return RF0BirthVerdict::Allowed;
    }
    template<class Sampler>
    RF0BirthVerdict rf0_birth_verdict(const Parcel& p,std::uint64_t rev,
            Sampler&& sample,std::map<Id,GeometryState>& routes)const{
        const auto& o=core_.opening(p.source_opening).geometry;
        const auto owner=basins_.find(o.source);
        // Primary shoreline and standalone finite/fixed-head sources
        // retain their pre-existing Core certificates. This focal fixes
        // installed G20 connected-domain mouths, not legacy RPL0 policies.
        if(owner==basins_.end()||!owner->second.g20.initialized)
            return p.emission_witness.adaptive?RF0BirthVerdict::Pending:RF0BirthVerdict::Allowed;
        const auto& b=owner->second;
        const auto& source=core_.reservoir(o.source);
        if(dirty_basins_.contains(b.id)||b.revision!=rev||source.terrain_revision!=rev||
           o.terrain_revision!=rev||p.terrain_revision!=rev||
           !o.wet_connection_certified||!o.particle_route_certified||
           source.material!=p.material||
           (p.emission_witness.adaptive&&!b.g21_full_storage_reserved))
            return RF0BirthVerdict::Pending;
        const auto& w=p.emission_witness;
        const auto& current=o.emission_witness;
        const auto path=spill_outlet_paths_.find(o.id);
        if(!w.version||w.version!=current.version||w.revision!=rev||
           current.revision!=rev||w.adaptive!=current.adaptive||
           path==spill_outlet_paths_.end()||path->second.size()<2||
           path->second.size()>8192)return RF0BirthVerdict::Pending;
        const auto direction=g21_exterior_direction(path->second);
        const auto& end=path->second.back();
        const Vec3 terminal{end[0],end[1],end[2]};
        const auto equal=[](Vec3 a,Vec3 z){return a.finite()&&z.finite()&&(a-z).norm()<=1e-8;};
        if(!direction||!equal(w.throat,o.throat)||!equal(w.outward,normalized_or(o.outward))||
           !equal(w.end,terminal)||!equal(w.direction,direction->outward)||
           !equal(w.tangent,direction->tangent))
            return RF0BirthVerdict::Pending;
        const double head=source.head();
        const auto body=rf0_body_verdict(b,p,head,rev,sample);
        if(body!=RF0BirthVerdict::Allowed)return body;
        // The path was physically surveyed and the section certified on
        // publication. Recheck its actual 3D witness for current residency
        // and solid samples, not a flattened path at the new mouth height.
        // This does not assert the parcel has crossed or reached a receiver.
        // A path whose terminal is now in the same wet component is no
        // exterior authority, even when the proposed birth itself is dry.
        if(g21_section_band(b,terminal,head))return RF0BirthVerdict::RouteSolid;
        auto [it,fresh]=routes.try_emplace(o.id,GeometryState::Free);
        if(fresh){
            const auto& chain=path->second;
            for(std::size_t k=1;k<chain.size()&&it->second==GeometryState::Free;++k){
                const Vec3 a{chain[k-1][0],chain[k-1][1],chain[k-1][2]};
                const Vec3 z{chain[k][0],chain[k][1],chain[k][2]};
                const double length=(z-a).norm();
                if(!a.finite()||!z.finite()||!std::isfinite(length)||length>5.0){
                    it->second=GeometryState::Solid;break;
                }
                const int count=std::max(1,static_cast<int>(std::ceil(length/.0625)));
                for(int j=0;j<=count;++j){
                    it->second=known_clear(a+(z-a)*(static_cast<double>(j)/count),
                        r14::g20_cut_margin,rev,sample);
                    if(it->second!=GeometryState::Free)break;
                }
            }
        }
        return it->second==GeometryState::Free?RF0BirthVerdict::Allowed:
            it->second==GeometryState::Unknown?RF0BirthVerdict::Pending:RF0BirthVerdict::RouteSolid;
    }

    // Only a bounded, contiguous suffix of the existing physical path is
    // searched. The upstream approach remains inside the current wet
    // certificate and SDF-known; no relocation to a remote path endpoint.
    template<class Sampler>
    GeometryState g21_try_adaptive_pose(const Basin& b,const Opening& old,
            const std::vector<std::array<double,3>>& chain,std::uint64_t rev,
            Sampler&& sdf,Opening& repaired,bool allow_vertical=false){
        // R9-A: aggregate per attempted pose, never emit per-cell logs.
        std::array<std::uint64_t,12> guards{};
        const std::array<const char*,12> names={"precondition","head","path_distance",
            "height","wet_band","approach_solid","approach_unknown","birth_solid",
            "birth_unknown","inside_owner","energy","budget"};
        auto finish=[&](GeometryState result){
            ++survey_reasons_["g21_r9_pose_attempt:"+old.id];
            for(std::size_t i=0;i<guards.size();++i)
                if(guards[i])survey_reasons_[std::string("g21_r9_pose_guard_")+names[i]+":"+old.id]+=guards[i];
            return result;
        };
        if(!b.g21_full_storage_reserved||b.revision!=rev||old.terrain_revision!=rev||
           chain.size()<2||!g21_exterior_direction(chain)){++guards[0];return finish(GeometryState::Solid);}
        const double head=core_.reservoir(b.id).head();
        if(!std::isfinite(head)||head<=old.sill_m+.035){++guards[1];return finish(GeometryState::Solid);}
        auto point=[&](std::size_t i){return Vec3{chain[i][0],chain[i][1],chain[i][2]};};
        auto flat_distance=[](Vec3 a,Vec3 z){return std::hypot(a.x-z.x,a.z-z.z);};
        std::size_t start=0;double nearest=std::numeric_limits<double>::infinity();
        for(std::size_t i=0;i<chain.size();++i){
            const double distance=flat_distance(point(i),old.exit);
            if(distance<nearest){nearest=distance;start=i;}
        }
        if(nearest>.15){++guards[2];return finish(GeometryState::Solid);}
        r14::RevisionCache cache(rev);cache.next_frame(1800);
        auto sample=[&](Vec3 at,std::uint64_t r){return cache.at(at,r,sdf);};
        bool unknown=false;
        // Try at the old elevation first, then measured live-waterline
        // alternatives. Keep the sill, width, area and downstream owner.
        const std::array<double,5> heights={std::min(old.exit.y,head-.005),
            head-.015,head-.05,head-.10,std::min(head-.005,old.exit.y+.10)};
        // A solid birth or a mouth above the live head can sometimes be
        // repaired at the original XZ approach, without moving the sill.
        // In a known freefall, prove the wet upstream band and exact
        // minimum body at the new elevation. Keep the historical terminal
        // witness; this is not a downstream arrival certificate.
        if(allow_vertical){
            const Vec3 horizontal{old.outward.x,0,old.outward.z};
            const double length=horizontal.norm();
            if(length>1e-8){
                const Vec3 dir=horizontal*(1./length);
                const std::array<double,7> vertical={head-.05,head-.10,head-.15,
                    old.exit.y+.10,old.exit.y-.10,old.exit.y+.20,old.exit.y-.20};
                for(double y:vertical){
                    if(y<=old.sill_m+.025||y>=head||std::abs(y-old.exit.y)>.35||
                       std::abs(y-old.exit.y)<.025){++guards[3];continue;}
                    Opening candidate=old;
                    candidate.throat.y=y;candidate.exit.y=y;candidate.outward=dir;
                    candidate.emission_witness.adaptive=true;
                    const Vec3 upstream=candidate.throat-dir*.025;
                    if(!g21_section_band(b,candidate.throat,head)||
                       !g21_section_band(b,upstream,head)){++guards[4];continue;}
                    const auto approach=certify_line(upstream,candidate.exit,rev,sample);
                    if(approach==GeometryState::Unknown){++guards[6];unknown=true;continue;}
                    if(approach!=GeometryState::Free){++guards[5];continue;}
                    const auto geometry=core_.probe_minimum_birth(candidate,rev,sample);
                    if(geometry==GeometryState::Unknown){++guards[8];unknown=true;continue;}
                    if(geometry!=GeometryState::Free){++guards[7];continue;}
                    const auto parcel=Core::preview_birth(candidate,1,head,rev);
                    if(parcel.position_m.y>head+1e-9){++guards[10];continue;}
                    if(g21_birth_overlaps_wet(b,parcel,head)||
                       inside_connected(b,parcel.position_m,.8)){++guards[9];continue;}
                    repaired=std::move(candidate);return finish(GeometryState::Free);
                }
            }
        }
        // R9-C2: try a local descending birth when no vertical pose fits.
        // The wet throat stays above the certified crest. The actual
        // sloped approach and full one-litre body must be known free.
        if(allow_vertical&&old.downstream_owner.empty()&&head<old.sill_m+.425){
            const Vec3 horizontal{old.outward.x,0,old.outward.z};
            const double norm=horizontal.norm();
            if(norm>1e-8){
                const Vec3 dir=horizontal*(1./norm);
                const std::array<double,3> levels={head-.01,head-.025,
                    old.sill_m+(head-old.sill_m)*.65};
                const Vec3 origin{old.throat.x,0,old.throat.z};
                double previous=dot(Vec3{old.exit.x,0,old.exit.z}-origin,dir);
                for(std::size_t i=start;i<chain.size();++i){
                    const auto q=point(i);const Vec3 flat{q.x,0,q.z};
                    const Vec3 delta=flat-origin;
                    const double along=dot(delta,dir);
                    // Never shortcut a bend or relocate to a distant end.
                    if(along>.40||along<previous-.03||
                       (delta-dir*along).norm()>.025)break;
                    previous=std::max(previous,along);
                    if(along<.075)continue;
                    for(double y:levels){
                        if(y<=old.sill_m+.025||y>=head){++guards[3];continue;}
                        const Vec3 throat{old.throat.x,y,old.throat.z};
                        const Vec3 upstream=throat-dir*.025;
                        if(!g21_section_band(b,throat,head)||
                           !g21_section_band(b,upstream,head)){++guards[4];continue;}
                        for(double grade:{.5,.75,1.0,1.25}){
                            const Vec3 exit{q.x,y-grade*along,q.z};
                            if(exit.y<old.sill_m-.30||std::abs(exit.y-old.exit.y)>.40||
                               (exit-throat).norm()>.50){++guards[3];continue;}
                            Opening candidate=old;
                            candidate.throat=throat;candidate.exit=exit;
                            candidate.outward=normalized_or(exit-throat);
                            candidate.emission_witness.adaptive=true;
                            candidate.target_parcel_litres=1;
                            // The short wet approach is an entrance
                            // segment, not a full parcel transit. Use the
                            // same Lipschitz clearance bound as Core's
                            // check_entrance (10mm + half sample spacing).
                            const double inset=(throat-upstream).norm();
                            const auto a=known_clear(upstream,.01+inset*.5,rev,sample);
                            const auto z=known_clear(throat,.01+inset*.5,rev,sample);
                            if(a==GeometryState::Unknown||z==GeometryState::Unknown){
                                ++guards[6];unknown=true;continue;
                            }
                            if(a!=GeometryState::Free||z!=GeometryState::Free){
                                ++guards[5];continue;
                            }
                            // Core separately proves the complete sloped
                            // entrance and swept full one-litre body.
                            const auto geometry=core_.probe_minimum_birth(candidate,rev,sample);
                            if(geometry==GeometryState::Unknown){++guards[8];unknown=true;continue;}
                            if(geometry!=GeometryState::Free){++guards[7];continue;}
                            const auto p=Core::preview_birth(candidate,1,head,rev);
                            if(p.position_m.y>head+1e-9||p.energy_head_m>head+1e-9){
                                ++guards[10];continue;
                            }
                            if(g21_birth_overlaps_wet(b,p,head)||
                               inside_connected(b,p.position_m,.8)){++guards[9];continue;}
                            ++survey_reasons_["g21_r9_inclined_pose_proved:"+old.id];
                            repaired=std::move(candidate);return finish(GeometryState::Free);
                        }
                    }
                    if(cache.pending_budget()){++guards[11];return finish(GeometryState::Unknown);}
                }
            }
        }
        for(double y:heights){
            if(y<=old.sill_m+.025||y>head||std::abs(y-old.exit.y)>.35){++guards[3];continue;}
            Vec3 prev{old.exit.x,y,old.exit.z};
            double travelled=0;
            for(std::size_t i=start;i<chain.size();++i){
                const auto q=point(i);const Vec3 at{q.x,y,q.z};
                const double length=(at-prev).norm();
                if(length<1e-8)continue;
                if(travelled+length>1.25)break;
                // No jumping across a bend or accepting an unproved
                // approach merely because a terminal point is free.
                const auto segment=certify_line(prev,at,rev,sample);
                if(segment==GeometryState::Unknown){++guards[6];unknown=true;break;}
                if(segment!=GeometryState::Free){++guards[5];break;}
                const int steps=std::max(1,static_cast<int>(std::ceil(length/.025)));
                const Vec3 dir=(at-prev)*(1./length);
                for(int j=1;j<=steps;++j){
                    const Vec3 exit=prev+(at-prev)*(static_cast<double>(j)/steps);
                    const Vec3 throat=exit-dir*.10;
                    if((exit-old.exit).norm()<.025||
                       !g21_section_band(b,throat,head)){++guards[4];continue;}
                    // A contiguous wet approach from the preceding point
                    // (not a detached column beyond a dry intervening gap).
                    const Vec3 upstream=throat-dir*.025;
                    if(!g21_section_band(b,upstream,head)){++guards[4];continue;}
                    const auto approach=certify_line(upstream,exit,rev,sample);
                    if(approach==GeometryState::Unknown){++guards[6];unknown=true;continue;}
                    if(approach!=GeometryState::Free){++guards[5];continue;}
                    Opening candidate=old;candidate.throat=throat;candidate.exit=exit;
                    candidate.outward=dir;
                    candidate.emission_witness.adaptive=true;
                    if(!g21_exterior_direction(chain))continue;
                    const auto geometry=core_.probe_minimum_birth(candidate,rev,sample);
                    if(geometry==GeometryState::Unknown){++guards[8];unknown=true;continue;}
                    if(geometry!=GeometryState::Free){++guards[7];continue;}
                    const auto p=Core::preview_birth(candidate,1,head,rev);
                    if(g21_birth_overlaps_wet(b,p,head)||
                       inside_connected(b,p.position_m,.8)){++guards[9];continue;}
                    // No artificial uphill step or unsupported elevation.
                    if(p.position_m.y>head+1e-9){++guards[10];continue;}
                    // Retain original terminal witness; a local pose is
                    // not itself proof of reaching that exterior or C.
                    repaired=std::move(candidate);return finish(GeometryState::Free);
                }
                travelled+=length;prev=at;
            }
            if(cache.pending_budget()||cache.pending_unknown())unknown=true;
            if(cache.pending_budget()){++guards[11];break;}
        }
        return finish(unknown?GeometryState::Unknown:GeometryState::Solid);
    }

    // R9-E3: the old mouth may be outside the installed wet lattice.
    // Re-anchor on the SAME certified path, not on an arbitrary free point.
    // Build a bounded list of local chords once per stamped search. The
    // cursor advances even if the admission cap holds the head constant.
    template<class Sampler,class Retry>
    GeometryState g21_try_upstream_pose(const Basin& b,const Opening& old,
            const std::vector<std::array<double,3>>& chain,std::uint64_t rev,
            Sampler&& sdf,Opening& repaired,Retry& work){
        const double head=core_.reservoir(b.id).head();
        auto point=[&](std::size_t i){return Vec3{chain[i][0],0,chain[i][2]};};
        auto finish=[&](GeometryState state){
            work.upstream_pending=false;
            ++survey_reasons_[std::string(state==GeometryState::Free?
                "g21_r9e_upstream_proved:":state==GeometryState::Unknown?
                "g21_r9e_upstream_unknown:":"g21_r9e_upstream_exhausted:")+old.id];
            return state;
        };
        if(chain.size()<2||chain.size()>8192||!b.g21_full_storage_reserved||
           b.revision!=rev||old.terrain_revision!=rev||!old.downstream_owner.empty()||
           !old.wet_connection_certified||!old.particle_route_certified||
           !std::isfinite(head)||head<=old.sill_m+.035)
            return finish(GeometryState::Solid);
        if(!work.upstream_initialized){
            work.upstream_initialized=true;
            const Vec3 exit{old.exit.x,0,old.exit.z};
            std::size_t center=0;double nearest=std::numeric_limits<double>::infinity();
            for(std::size_t k=0;k<chain.size();++k){
                const double distance=(point(k)-exit).norm();
                if(distance<nearest){nearest=distance;center=k;}
            }
            if(nearest>.15||center==0)return finish(GeometryState::Solid);
            std::size_t first=center,last=center;
            double arc=0;
            while(first>0&&center-first<96){
                const double edge=(point(first)-point(first-1)).norm();
                if(!std::isfinite(edge)||edge>.15||arc+edge>1.25)break;
                arc+=edge;--first;
            }
            arc=0;
            while(last+1<chain.size()&&last-center<32){
                const double edge=(point(last+1)-point(last)).norm();
                if(!std::isfinite(edge)||edge>.15||arc+edge>.40)break;
                arc+=edge;++last;
            }
            // Prefer the near exterior first, then work upstream.
            // Every chord stays within 25mm of the contiguous path.
            for(std::size_t j=last;j>first;--j){
                double along_path=0;
                for(std::size_t i=j;i>first;){
                    --i;
                    along_path+=(point(i+1)-point(i)).norm();
                    if(along_path>.425)break;
                    if(i>=center)continue;
                    const Vec3 a=point(i),delta=point(j)-a;
                    const double length=delta.norm();
                    if(length<.074||length>.401)continue;
                    const Vec3 dir=delta*(1./length);
                    double previous=0;bool straight=true;
                    for(std::size_t k=i+1;k<j;++k){
                        const Vec3 q=point(k)-a;
                        const double projected=dot(q,dir);
                        if(projected<previous-.001||projected>length+.001||
                           (q-dir*std::clamp(projected,0.,length)).norm()>.0251){
                            straight=false;break;
                        }
                        previous=projected;
                    }
                    if(straight)work.upstream_pairs.emplace_back(i,j);
                }
            }
        }
        const std::array<double,6> levels={head-.005,head-.015,head-.035,
            head-.06,head-.10,old.sill_m+.035};
        constexpr std::array<double,9> drops={0.,.025,.05,.075,.10,.15,.20,.25,.30};
        constexpr std::size_t variants=6*9;
        const std::size_t total=work.upstream_pairs.size()*variants;
        r14::RevisionCache cache(rev);cache.next_frame(1800);
        auto sample=[&](Vec3 p,std::uint64_t r){return cache.at(p,r,sdf);};
        // The spatial index is only a broadphase: actual local owner
        // bands/negotiated planes are checked, not AABB occupancy.
        auto peer_clear=[&](Vec3 p,double extent){
            const auto hits=g21_owner_hits(b.id,p,p.y-extent,p.y+extent,
                2*extent,rev,{},true);
            return std::none_of(hits.begin(),hits.end(),[](const auto& hit){
                return hit.prism_overlap;
            });
        };
        for(std::size_t n=0;n<64&&work.upstream_cursor<total;++n){
            const auto cursor=work.upstream_cursor++;
            const auto [i,j]=work.upstream_pairs[cursor/variants];
            const auto variant=cursor%variants;
            const double y=levels[variant/drops.size()],drop=drops[variant%drops.size()];
            if(y<=old.sill_m+.025||y>=head||y-drop<old.sill_m-.30||
               std::abs(y-old.throat.y)>.40||std::abs(y-drop-old.exit.y)>.40)continue;
            const Vec3 a=point(i),z=point(j),dir=normalized_or(z-a);
            Opening candidate=old;
            candidate.throat={a.x,y,a.z};candidate.exit={z.x,y-drop,z.z};
            const Vec3 delta=candidate.exit-candidate.throat;
            const double length=delta.norm();
            if(length>.50)continue;
            candidate.outward=normalized_or(delta);
            candidate.emission_witness.adaptive=true;
            candidate.target_parcel_litres=1;
            const Vec3 upstream=candidate.throat-dir*.025;
            if(!g21_section_band(b,candidate.throat,head)||
               !g21_section_band(b,upstream,head))continue;
            const auto a_clear=known_clear(upstream,.0225,rev,sample);
            const auto z_clear=known_clear(candidate.throat,.0225,rev,sample);
            auto geometry=GeometryState::Solid;
            if(a_clear==GeometryState::Free&&z_clear==GeometryState::Free)
                geometry=core_.probe_minimum_birth(candidate,rev,sample);
            if(cache.pending_budget()){
                // Retry this candidate with a fresh frame budget.
                --work.upstream_cursor;return GeometryState::Unknown;
            }
            if(a_clear==GeometryState::Unknown||z_clear==GeometryState::Unknown||
               geometry==GeometryState::Unknown){work.upstream_unknown=true;continue;}
            if(geometry!=GeometryState::Free)continue;
            const auto p=Core::preview_birth(candidate,1,head,rev);
            if(p.position_m.y>head+1e-9||p.energy_head_m>head+1e-9||
               g21_birth_overlaps_wet(b,p,head)||inside_connected(b,p.position_m,.8))continue;
            // Check other owners along the actual inlet and swept body.
            // Full SDF proof above remains mandatory, independently of ownership.
            const double extent=std::max({p.half_axes_m.x,p.half_axes_m.y,p.half_axes_m.z})+.01;
            const auto tip=p.position_m+p.forward*p.half_axes_m.x;
            const auto sweep=tip-upstream;
            const int steps=std::max(1,static_cast<int>(std::ceil(sweep.norm()/.025)));
            bool clear=true;
            for(int k=0;k<=steps;++k){
                const Vec3 at=upstream+sweep*(static_cast<double>(k)/steps);
                if(!peer_clear(at,extent)){clear=false;break;}
            }
            if(!clear)continue;
            repaired=std::move(candidate);
            return finish(GeometryState::Free);
        }
        ++survey_reasons_["g21_r9e_upstream_turn:"+old.id];
        if(work.upstream_cursor<total)return GeometryState::Unknown;
        return finish(work.upstream_unknown?GeometryState::Unknown:GeometryState::Solid);
    }

    // A failed ellipsoid birth is not evidence that the submerged
    // hydraulic passage is sealed. Re-prove BOTH actual wet owners and
    // the original approach/path at a common submerged elevation before
    // reclassifying a CORE_BIRTH_SOLID seal as wet-only. No particle
    // authorization and no direct litres are granted by this receipt.
    template<class Sampler>
    GeometryState g21_recover_birth_sealed_wet(const Basin& b,const Opening& old,
            const std::vector<std::array<double,3>>& chain,std::uint64_t rev,Sampler&& sdf){
        const auto found=basins_.find(old.downstream_owner);
        if(found==basins_.end()||found->first==b.id||dirty_basins_.contains(found->first)||
           dirty_basins_.contains(b.id)||b.revision!=rev||found->second.revision!=rev||
           old.terrain_revision!=rev||!old.wet_connection_certified||chain.size()<2||
           chain.size()>8192||!core_.downstream_drowns(old)||
           core_.reservoir(found->first).material!=core_.reservoir(b.id).material)
            return GeometryState::Solid;
        const auto& receiver=found->second;
        const double common=std::min(core_.reservoir(b.id).head(),core_.reservoir(receiver.id).head());
        const double y=std::min(old.exit.y,common-.005);
        if(y<=old.sill_m+.002)return GeometryState::Solid;
        r14::RevisionCache cache(rev);cache.next_frame(1800);
        auto failure=[&](){return cache.pending_unknown()||cache.pending_budget()?
            GeometryState::Unknown:GeometryState::Solid;};
        const auto& first=chain.front();const auto& last=chain.back();
        const Vec3 throat{old.throat.x,y,old.throat.z};
        const Vec3 start{first[0],y,first[2]},end{last[0],y,last[2]};
        const auto source=g21_owner_wet_point(b,throat,common,rev,sdf,cache);
        const auto target=g21_owner_wet_point(receiver,end,common,rev,sdf,cache);
        if(!source||!target)return failure();
        auto known=[&](Vec3 p,Vec3 q){
            const auto ok=r14::g20_owner_segment(p,q,rev,sdf,cache);
            return ok&&*ok;
        };
        if(!known(*source,throat)||!known(throat,start))return failure();
        for(std::size_t k=1;k<chain.size();++k){
            const Vec3 p{chain[k-1][0],y,chain[k-1][2]},q{chain[k][0],y,chain[k][2]};
            if(!known(p,q))return failure();
        }
        if(!known(end,*target)||cache.pending_budget()||cache.pending_unknown())return failure();
        return GeometryState::Free;
    }
    template<class Sampler>
    void g21_refresh_adaptive_emission(std::uint64_t rev,Sampler&& sdf){
        // One bounded investigation per tick: internal return, a pose
        // overtaken by its owner, or a specifically diagnosed birth seal/
        // high mouth. Other seals are not reopened by this mechanism.
        // R9-E4: round-robin over the existing owner/outlet order.
        // No new global work list: begin just after the last serviced mouth,
        // wrap once, and still execute at most one investigation per tick.
        const Id resume_owner=g21_adaptive_last_owner_;
        std::size_t resume_index=0;
        if(const auto it=basins_.find(resume_owner);it!=basins_.end()){
            const auto pos=std::find(it->second.outlets.begin(),it->second.outlets.end(),
                g21_adaptive_last_mouth_);
            if(pos!=it->second.outlets.end())
                resume_index=static_cast<std::size_t>(pos-it->second.outlets.begin())+1;
        }
        for(int pass=0;pass<2;++pass){
        const auto first=pass==0?basins_.lower_bound(resume_owner):basins_.begin();
        const auto last=pass==0?basins_.end():basins_.upper_bound(resume_owner);
        for(auto owner_it=first;owner_it!=last;++owner_it){
            const auto& [id,b]=*owner_it;
            if(dirty_basins_.contains(id)||!b.g21_full_storage_reserved||b.revision!=rev)continue;
            const double head=core_.reservoir(id).head();
            const std::size_t start=pass==0&&id==resume_owner?resume_index:0;
            const std::size_t stop=pass==1&&id==resume_owner?resume_index:b.outlets.size();
            for(std::size_t slot=start;slot<stop;++slot){
                const auto& mouth_id=b.outlets[slot];
                auto serviced=[&](){
                    g21_adaptive_last_owner_=id;g21_adaptive_last_mouth_=mouth_id;
                };
                const auto& stored=core_.opening(mouth_id);const auto old=stored.geometry;
                const bool internal=r14_uncrossed_invalid_.contains(mouth_id);
                const bool birth_seal=stored.state==OutletState::Sealed&&stored.seal_reason=="CORE_BIRTH_SOLID";
                const bool adaptive_floor=old.emission_witness.adaptive&&
                    (stored.state==OutletState::NoHead||stored.state==OutletState::OutOfWater)&&
                    head<=std::max(old.throat.y,old.exit.y)+.002;
                const bool high_mouth=((stored.state==OutletState::NoHead&&old.throat.y>head+1e-9)||
                    adaptive_floor)&&head>old.sill_m+.035;
                if(!internal&&!old.emission_witness.adaptive&&!birth_seal&&!high_mouth)continue;
                if(old.terrain_revision!=rev||!old.wet_connection_certified)continue;
                if(birth_seal&&!internal&&core_.downstream_drowns(old)){
                    const auto path=spill_outlet_paths_.find(mouth_id);
                    if(path==spill_outlet_paths_.end())continue;
                    auto& retry_tick=g21_wet_birth_retry_tick_[mouth_id];
                    if(tick_<retry_tick)continue;
                    retry_tick=tick_+20;
                    serviced();
                    const auto proof=g21_recover_birth_sealed_wet(b,old,path->second,rev,sdf);
                    if(proof==GeometryState::Free){
                        Opening wet=old;wet.particle_route_certified=false;
                        core_.recertify_opening(wet);
                        g21_dynamic_downstream_.insert(mouth_id);
                        g21_downstream_pending_.erase(mouth_id);
                        g21_register_physical_link(id,wet.downstream_owner,wet.throat,rev,mouth_id);
                        const auto& end=path->second.back();
                        g21_register_physical_link(id,wet.downstream_owner,{end[0],wet.exit.y,end[2]},rev,mouth_id);
                        g20_wake_interfaces(id);
                        ++survey_reasons_["g21_birth_seal_wet_only:"+mouth_id];
                    }else ++survey_reasons_[std::string(proof==GeometryState::Unknown?
                        "g21_birth_seal_wet_unknown:":"g21_birth_seal_wet_unproved:")+mouth_id];
                    return;
                }
                if(core_.downstream_drowns(old)||core_.downstream_level_blocks(old,head)||
                   !old.particle_route_certified)continue;
                // A named but pending receiver cannot be reopened as
                // anonymous freefall solely by a local body repair.
                if((birth_seal||high_mouth)&&!old.downstream_owner.empty()&&
                   g21_downstream_pending_.contains(mouth_id))continue;
                if(!internal&&!birth_seal&&!high_mouth){
                    const auto p=Core::preview_birth(old,1,head,rev);
                    if(!g21_birth_overlaps_wet(b,p,head))continue;
                    r14_uncrossed_invalid_.insert(mouth_id);
                    core_.close_opening(mouth_id,"ADAPTIVE_POSE_INTERNALIZED");
                }else if(internal&&stored.seal_reason!="INTERNAL_REABSORPTION"&&
                         stored.seal_reason!="INTERNAL_RELAY_RETURN"&&
                         stored.seal_reason!="ADAPTIVE_POSE_INTERNALIZED"&&
                         stored.seal_reason!="RF_FIX0_INTERNAL_BIRTH")continue;
                const auto path=spill_outlet_paths_.find(mouth_id);
                if(path==spill_outlet_paths_.end())continue;
                auto& stamp=g21_adaptive_retry_[mouth_id];
                const bool same=stamp.observed&&stamp.revision==rev&&stamp.generation==b.surface_generation&&
                   stamp.pose==old.emission_witness.version&&
                   std::abs(stamp.head-head)<((birth_seal||high_mouth)?.01:.05);
                Opening pose=old;
                GeometryState proof=GeometryState::Solid;
                if(same&&stamp.upstream_pending){
                    serviced();
                    proof=g21_try_upstream_pose(b,old,path->second,rev,sdf,pose,stamp);
                    if(stamp.upstream_pending)return;
                    stamp.unknown=stamp.unknown||proof==GeometryState::Unknown;
                }else{
                    if(same&&!(stamp.unknown&&tick_%20==0))continue;
                    serviced();
                    stamp=G21AdaptiveRetry{};
                    stamp.revision=rev;stamp.generation=b.surface_generation;
                    stamp.pose=old.emission_witness.version;stamp.head=head;stamp.observed=true;
                    proof=g21_try_adaptive_pose(b,old,path->second,rev,sdf,pose,birth_seal||high_mouth);
                    stamp.unknown=proof==GeometryState::Unknown;
                    // Preserve every previous successful recovery. Only
                    // a sealed anonymous mouth without a wet throat may
                    // start this new upstream search.
                    Vec3 wet_throat=old.throat;wet_throat.y=std::min(head-.005,old.throat.y);
                    if(proof!=GeometryState::Free&&birth_seal&&!internal&&old.downstream_owner.empty()&&
                       !g21_section_band(b,wet_throat,head)){
                        stamp.upstream_pending=true;
                        ++survey_reasons_["g21_r9e_upstream_started:"+mouth_id];
                        return;
                    }
                }
                if(proof==GeometryState::Free){
                    g21_set_published_particle_direction(pose,path->second);
                    pose.emission_witness.adaptive=true;
                    core_.recertify_opening(pose);
                    r14_uncrossed_invalid_.erase(mouth_id);
                    g21_pose_internal_litres_.erase(mouth_id);
                    ++survey_reasons_["g21_adaptive_pose_recertified:"+mouth_id];
                    if(birth_seal||high_mouth)++survey_reasons_["g21_birth_or_high_mouth_pose_recovered:"+mouth_id];
                }else{
                    ++survey_reasons_[std::string(stamp.unknown?"g21_adaptive_pose_unknown:":"g21_adaptive_pose_blocked:")+mouth_id];
                }
                return;
            }
        }
        }
    }
    // A late receiver can only be named by a live certified footprint at
    // the already proved exterior endpoint and a revisioned SDF connector.
    // A local projected hit alone never authorizes downstream ownership.
    // Reuse existing path certificates, not a global flood or parcel history.
    template<class Sampler>
    void g21_refresh_downstream(std::uint64_t rev,Sampler&& sample){
        const bool changed=g21_downstream_epoch_!=g21_owner_epoch_||
            g21_downstream_revision_!=rev;
        const bool fallback=tick_%20==0;
        if(!changed&&!fallback&&g21_return_pending_.empty())return;
        const auto return_requests=std::move(g21_return_pending_);g21_return_pending_.clear();
        g21_downstream_epoch_=g21_owner_epoch_;g21_downstream_revision_=rev;
        for(const auto& [id,basin]:basins_){
            if(dirty_basins_.contains(id))continue;
            for(const auto& mouth_id:basin.outlets){
                if(r14_uncrossed_invalid_.contains(mouth_id))continue;
                const auto& stored=core_.opening(mouth_id);
                auto mouth=stored.geometry;
                if(mouth.kind!=OpeningKind::Overflow||mouth.source!=id||
                   !mouth.wet_connection_certified||mouth.terrain_revision!=rev)continue;
                const auto path=spill_outlet_paths_.find(mouth_id);
                if(path==spill_outlet_paths_.end()||path->second.size()<2)continue;
                const auto& end=path->second.back();
                Vec3 at{end[0],mouth.exit.y,end[2]};
                std::uint64_t local_epoch=0;
                for(int x=g21_owner_tile(at.x-.375);x<=g21_owner_tile(at.x+.375);++x)
                    for(int z=g21_owner_tile(at.z-.375);z<=g21_owner_tile(at.z+.375);++z){
                        const auto it=g21_owner_tile_epoch_.find({x,z});
                        if(it!=g21_owner_tile_epoch_.end())local_epoch=std::max(local_epoch,it->second);
                    }
                auto& stamp=g21_downstream_checked_[mouth_id];
                const bool sealed=stored.state==OutletState::Sealed;
                const auto known=basins_.find(mouth.downstream_owner);
                const bool receiver_current=known!=basins_.end()&&known->second.revision==rev&&
                    !dirty_basins_.contains(known->first)&&known->second.geometry.certified()&&
                    core_.reservoir(known->first).material==core_.reservoir(id).material;
                bool direction_ok=static_cast<bool>(g21_exterior_direction(path->second));
                if(!direction_ok){
                    // Keep an old hydraulic control even while the route is
                    // pending. Never turn this into a drowned/unknown control
                    // solely because particle direction fails.
                    if(mouth.particle_route_certified){
                        mouth.particle_route_certified=false;
                        const auto state=stored.state;
                        const auto reason=stored.seal_reason;
                        core_.recertify_opening(mouth);
                        if(state==OutletState::Sealed)core_.close_opening(mouth_id,reason.c_str());
                        else if(state==OutletState::Unknown)core_.suspend_opening_unknown(mouth_id);
                        ++survey_reasons_["g21_particle_route_pending_terminal_direction:"+mouth_id];
                    }
                    // One bounded local attempt on a changed revision or
                    // the existing 20-tick refresh. Solid failures retry
                    // only after a local ownership change; UNKNOWN retries
                    // at the existing cadence for streaming residency.
                    auto& retry=g21_terminal_retry_[mouth_id];
                    const bool new_revision=retry.revision!=rev;
                    const bool local_changed=retry.epoch!=local_epoch;
                    if(!sealed&&
                       (new_revision||(fallback&&(local_changed||retry.unknown||return_requests.contains(mouth_id))))){
                        retry.revision=rev;retry.epoch=local_epoch;
                        std::vector<std::array<double,3>> repaired;
                        Opening pose=mouth;
                        const auto state=g21_try_terminal_continuation(basin,mouth,path->second,rev,sample,repaired,&pose);
                        retry.unknown=state==GeometryState::Unknown;
                        if(state==GeometryState::Free){
                            path->second=std::move(repaired);
                            mouth=pose;
                            g21_set_published_particle_direction(mouth,path->second);
                            g21_pose_internal_litres_.erase(mouth_id);
                            core_.recertify_opening(mouth);
                            direction_ok=true;
                            g21_downstream_pending_.insert(mouth_id);
                            g21_dynamic_downstream_.insert(mouth_id);
                            stamp={rev,local_epoch};
                            ++survey_reasons_["g21_terminal_continuation_proved:"+mouth_id];
                            const auto& last=path->second.back();
                            at={last[0],mouth.exit.y,last[2]};
                            g20_wake_interfaces(id);
                        }
                        if(state!=GeometryState::Free)++survey_reasons_[std::string(state==GeometryState::Unknown?
                            "g21_terminal_continuation_unknown:":"g21_terminal_continuation_unproved:")+mouth_id];
                    }
                }
                const bool fresh=return_requests.contains(mouth_id)||stamp.first!=rev||stamp.second!=local_epoch||
                    g21_downstream_pending_.contains(mouth_id)||
                    (!mouth.downstream_owner.empty()&&!receiver_current)||
                    (direction_ok&&!mouth.particle_route_certified);
                // The creation-time directional receipt is authoritative
                // only for the live receiving generation and revision.
                bool original_current=false;
                if(receiver_current&&!g21_dynamic_downstream_.contains(mouth_id)){
                    for(const auto& proof:basin.r14_outlets)
                        if(proof.accepted&&!proof.pending&&proof.receiving_owner==mouth.downstream_owner&&
                           proof.receiving_revision==rev&&proof.receiving_generation==known->second.surface_generation&&
                           std::abs(proof.sill_m-mouth.sill_m)<1e-7&&
                           std::abs(proof.flow_y-mouth.throat.y)<1e-7){original_current=true;break;}
                }
                if(original_current&&!return_requests.contains(mouth_id)&&!sealed&&stored.state!=OutletState::Unknown&&
                   (mouth.particle_route_certified||!direction_ok)){
                    stamp={rev,local_epoch};
                    g21_downstream_pending_.erase(mouth_id);
                    g21_register_physical_link(id,mouth.downstream_owner,mouth.throat,rev,mouth_id);
                    g21_register_physical_link(id,mouth.downstream_owner,at,rev,mouth_id);
                    continue;
                }
                if(!fresh&&(!fallback||sealed||(!mouth.downstream_owner.empty()&&
                    stored.state!=OutletState::Unknown)))continue;
                if(mouth.downstream_owner.empty()&&stored.state!=OutletState::Unknown&&
                   core_.reservoir(id).head()<=mouth.sill_m&&!fresh)continue;
                stamp={rev,local_epoch};
                const auto hits=g21_owner_hits(id,at,at.y-4.0,at.y+.002,.002,rev);
                Id target;bool unresolved=false,local_failed=false;
                r14::RevisionCache cache(rev);cache.next_frame(1800);
                for(const auto& hit:hits){
                    const auto found=basins_.find(hit.owner);
                    if(found==basins_.end()||dirty_basins_.contains(hit.owner)||
                       found->second.revision>rev||found->second.geometry.virtual_partition||
                       core_.reservoir(hit.owner).material!=core_.reservoir(id).material){
                        unresolved=true;continue;
                    }
                    if(hit.target.y>at.y+1e-7)continue;
                    const auto proof=r14::g20_owner_segment(at,hit.target,rev,sample,cache);
                    if(!proof){unresolved=true;continue;}
                    if(!*proof)continue;
                    if(!target.empty()&&target!=hit.owner){unresolved=true;break;}
                    target=hit.owner;
                }
                bool reopen=false;
                if(sealed&&!unresolved&&(!target.empty()||mouth.downstream_owner.empty())){
                    const auto route=certify_spill_path(path->second,mouth.exit.y,rev,sample);
                    const auto birth=route==GeometryState::Free?
                        core_.probe_minimum_birth(mouth,rev,sample):route;
                    reopen=direction_ok&&route==GeometryState::Free&&birth==GeometryState::Free;
                    if(reopen)++survey_reasons_["g21_sealed_mouth_reproved:"+mouth_id];
                    else ++survey_reasons_[route!=GeometryState::Free?
                        (route==GeometryState::Unknown?"g21_sealed_route_unknown:"+mouth_id:"g21_sealed_route_solid:"+mouth_id):
                        (birth==GeometryState::Unknown?"g21_sealed_birth_unknown:"+mouth_id:"g21_sealed_birth_solid:"+mouth_id)];
                    if(!reopen&&birth==GeometryState::Unknown)unresolved=true;
                }
                if(!target.empty()&&!unresolved){
                    // Check actual mouth/path before promoting the late hit.
                    const auto path_proof=certify_spill_path(path->second,mouth.exit.y,rev,sample);
                    const auto entrance=certify_line(mouth.throat,mouth.exit,rev,sample);
                    if(path_proof==GeometryState::Free&&entrance==GeometryState::Free){
                        // A wet-only or failed directional receipt cannot
                        // be promoted by the destination-name refresh.
                        // A previously unproved birth needs its own SDF proof.
                        const bool particle_ok=direction_ok&&(mouth.particle_route_certified||
                            core_.probe_minimum_birth(mouth,rev,sample)==GeometryState::Free);
                        if(mouth.downstream_owner!=target||stored.state==OutletState::Unknown||reopen||
                           mouth.particle_route_certified!=particle_ok){
                            mouth.downstream_owner=target;
                            mouth.particle_route_certified=particle_ok;
                            const std::string seal_reason=stored.seal_reason;
                            core_.recertify_opening(mouth);
                            if(sealed&&!reopen)core_.close_opening(mouth_id,seal_reason.c_str());
                            g21_dynamic_downstream_.insert(mouth_id);
                            ++survey_reasons_["g21_late_downstream_certified"];
                        }
                        g21_downstream_pending_.erase(mouth_id);
                        ++survey_reasons_["g21_destination_proof_current:"+mouth_id];
                        g21_register_physical_link(id,target,mouth.throat,rev,mouth_id);
                        g21_register_physical_link(id,target,at,rev,mouth_id);
                        continue;
                    }
                    // A narrow, known submerged route is not a particle
                    // corridor. Reprove the SAME live receiver and the
                    // historical submerged chain with its original adaptive
                    // SDF margin. Never reopen a seal or authorize particles
                    // with this proof. UNKNOWN at either check stays pending.
                    if(!sealed&&receiver_current&&target==mouth.downstream_owner&&
                       path_proof!=GeometryState::Unknown&&entrance!=GeometryState::Unknown&&
                       g21_prove_drowned_control(mouth_id,rev,sample,nullptr,true)){
                        if(mouth.particle_route_certified||stored.state==OutletState::Unknown){
                            mouth.particle_route_certified=false;
                            core_.recertify_opening(mouth);
                        }
                        g21_dynamic_downstream_.insert(mouth_id);
                        g21_downstream_pending_.erase(mouth_id);
                        ++survey_reasons_["g21_destination_wet_only:"+mouth_id];
                        g21_register_physical_link(id,target,mouth.throat,rev,mouth_id);
                        g21_register_physical_link(id,target,at,rev,mouth_id);
                        continue;
                    }
                    unresolved=true;local_failed=true;
                    ++survey_reasons_[path_proof==GeometryState::Unknown||entrance==GeometryState::Unknown?
                        "g21_destination_route_unknown:"+mouth_id:"g21_destination_route_solid:"+mouth_id];
                }
                if(reopen&&target.empty()&&mouth.downstream_owner.empty()&&!unresolved){
                    core_.recertify_opening(mouth);
                    g21_downstream_pending_.erase(mouth_id);
                    continue;
                }
                // A pending destination is not a pending local corridor.
                // Reprove the local path and minimum birth before detaching
                // a stale receiving owner. Keep the mouth ID and all receipts.
                if(unresolved||!mouth.downstream_owner.empty()){
                    g21_downstream_pending_.insert(mouth_id);
                    if(!sealed){
                        GeometryState local=GeometryState::Solid;
                        if(!local_failed&&direction_ok){
                            local=certify_spill_path(path->second,mouth.exit.y,rev,sample);
                            if(local==GeometryState::Free)
                                local=core_.probe_minimum_birth(mouth,rev,sample);
                        }
                        if(local==GeometryState::Free){
                            if(!mouth.downstream_owner.empty()||!mouth.particle_route_certified||
                               stored.state==OutletState::Unknown){
                                mouth.downstream_owner.clear();
                                mouth.particle_route_certified=true;
                                core_.recertify_opening(mouth);
                            }
                            ++survey_reasons_["g21_local_route_destination_pending:"+mouth_id];
                        }else{
                            core_.suspend_opening_unknown(mouth_id);
                            ++survey_reasons_["g21_local_route_pending:"+mouth_id];
                        }
                    }
                    ++survey_reasons_["g21_downstream_pending_proof"];
                    ++survey_reasons_["g21_downstream_pending_proof:"+mouth_id];
                }else if(direction_ok&&stored.state==OutletState::Unknown&&!sealed){
                    const auto local=certify_spill_path(path->second,mouth.exit.y,rev,sample);
                    if(local==GeometryState::Free&&core_.probe_minimum_birth(mouth,rev,sample)==GeometryState::Free){
                        mouth.particle_route_certified=true;core_.recertify_opening(mouth);
                        g21_downstream_pending_.erase(mouth_id);
                    }
                }
            }
        }
    }
    template<class Sampler>
    void refresh_openings(std::uint64_t revision,Sampler&& sample){
        // An accepted edit anywhere advances the authoritative VoxelTool
        // revision. A physically unchanged opening must not become permanently
        // UNKNOWN merely because another terrain brush was accepted.
        // Every 20 physical ticks also retries unloaded SDF after residency
        // returns without requiring an additional edit.
        const bool revision_changed=last_openings_checked_revision_!=revision;
        if(!revision_changed && tick_%20!=0)return;
        for(const auto& id:known_outlets_){
            const auto& stored=core_.opening(id);
            if(!revision_changed &&
                   stored.state!=OutletState::Unknown)continue;
            Opening opening=stored.geometry;
            const Vec3 outward=normalized_or(opening.outward);
            const Vec3 inside{
                recipe_.center_x+outward.x*(recipe_.radius-1.25),
                opening.throat.y,
                recipe_.center_z+outward.z*(recipe_.radius-1.25)};
            const auto proof=certify_line(inside,opening.exit,revision,sample);
            if(proof==GeometryState::Free){
                opening.terrain_revision=revision;
                core_.recertify_opening(std::move(opening));
            }else if(proof==GeometryState::Unknown){
                core_.suspend_opening_unknown(id);
            }else core_.close_opening(id);
        }
        for(const auto& [id,basin]:basins_){
            if(dirty_basins_.contains(id))continue;
            for(const Id& outlet_id:basin.outlets){
                if(r14_uncrossed_invalid_.contains(outlet_id))continue;
                const auto& stored=core_.opening(outlet_id);
                if(!revision_changed &&
                   stored.state!=OutletState::Unknown)continue;
                auto opening=stored.geometry;
                const auto existing_path=spill_outlet_paths_.find(outlet_id);
                if(existing_path==spill_outlet_paths_.end()||!g21_exterior_direction(existing_path->second))
                    opening.particle_route_certified=false;
                if(revision_changed &&
                   stored.state!=OutletState::Unknown &&
                   stored.state!=OutletState::Sealed){
                    // Edit was geographically remote: local certificate
                    // remained unmodified. No full flood/reprobe required.
                    // Remote edit already proved disjoint from this owner
                    // AND all its routes. Rebind only the current published
                    // pose; in-flight immutable witnesses stay unchanged.
                    if(opening.emission_witness.version&&
                       opening.emission_witness.revision==opening.terrain_revision&&
                       basin.revision==revision&&opening.particle_route_certified)
                        opening.emission_witness.revision=revision;
                    opening.terrain_revision=revision;
                    core_.recertify_opening(std::move(opening));
                    continue;
                }
                const auto path=spill_outlet_paths_.find(outlet_id);
                GeometryState proof=path==spill_outlet_paths_.end()?
                    GeometryState::Solid:certify_spill_path(
                        path->second,opening.throat.y,revision,sample);
                const bool path_free=proof==GeometryState::Free;
                if(path_free)
                    proof=certify_line(opening.throat,opening.exit,
                                       revision,sample);
                if(proof==GeometryState::Free){
                    if(opening.emission_witness.version&&basin.revision==revision&&
                       opening.particle_route_certified&&
                       opening.emission_witness.revision==opening.terrain_revision)
                        opening.emission_witness.revision=revision;
                    opening.terrain_revision=revision;
                    core_.recertify_opening(std::move(opening));
                }else if(proof==GeometryState::Unknown){
                    core_.suspend_opening_unknown(outlet_id);
                }else core_.close_opening(outlet_id,path_free?"REFRESH_ENTRANCE_SOLID":"REFRESH_SPILL_PATH_SOLID");
            }
        }
        last_openings_checked_revision_=revision;
    }
    template<class Sampler>
    static GeometryState certify_line(Vec3 a,Vec3 b,std::uint64_t rev,
                                      Sampler&& sample){
        const double length=(b-a).norm();
        if(!std::isfinite(length)||length>24)return GeometryState::Solid;
        const int count=std::max(1,static_cast<int>(std::ceil(length/0.125)));
        for(int i=0;i<=count;++i){
            const Vec3 p=a+(b-a)*(static_cast<double>(i)/count);
            const auto val=sample(p,rev);
            if(!val||!std::isfinite(*val))return GeometryState::Unknown;
            if(*val<=0.07+length/(2.0*count))return GeometryState::Solid;
        }
        return GeometryState::Free;
    }
    template<class Sampler>
    static bool open_line(Vec3 a,Vec3 b,std::uint64_t rev,Sampler&& sample){
        return certify_line(a,b,rev,sample)==GeometryState::Free;
    }
    static bool inside_connected(const Basin& basin,Vec3 position,
                                 double radius_multiplier=1.8){
        if(basin.connected_index.empty())return false;
        const double s=basin.spacing_m;
        if(basin.g20.initialized){
            const int cx=static_cast<int>(std::llround((position.x-basin.anchor.x)/s));
            const int cz=static_cast<int>(std::llround((position.z-basin.anchor.z)/s));
            const auto& slices=basin.geometry.slices;
            const double reach=s*radius_multiplier;
            auto first=std::lower_bound(slices.begin(),slices.end(),position.y-reach,
                [](const auto& layer,double y){return layer.head<y;});
            for(auto it=first;it!=slices.end() && it->head<=position.y+reach;++it){
                const int y=static_cast<int>(it-slices.begin());
                for(int x=cx-2;x<=cx+2;++x)for(int z=cz-2;z<=cz+2;++z){
                    if(!basin.connected_index.contains({x,y,z}))continue;
                    const Vec3 at{basin.anchor.x+s*x,it->head-r14::g20_cut_margin,basin.anchor.z+s*z};
                    if((position-at).norm()<=reach)return true;
                }
            }
            return false;
        }
        const int cx=static_cast<int>(std::llround(
            (position.x-basin.anchor.x)/s));
        const int cy=static_cast<int>(std::llround(
            (position.y-basin.bottom_m)/s-0.5));
        const int cz=static_cast<int>(std::llround(
            (position.z-basin.anchor.z)/s));
        // Bounded 3D-neighborhood, including Y to exclude dry cavities with
        // same horizontal projection. No scan of all historic basin cells.
        for(int x=cx-2;x<=cx+2;++x)
            for(int y=cy-2;y<=cy+2;++y)
                for(int z=cz-2;z<=cz+2;++z) {
                    if(!basin.connected_index.contains({x,y,z}))continue;
                    const Vec3 center{basin.anchor.x+s*x,
                        basin.bottom_m+s*(y+0.5),basin.anchor.z+s*z};
                    if((position-center).norm()<=s*radius_multiplier)
                        return true;
                }
        return false;
    }
    sandbox::fluids::StaticRecipe recipe_;
    Core core_;
    MotionCore motion_;
    G21RelayGeometryCache relay_geometry_cache_;
    int stress_scale_=1;
    Id primary_id_;
    std::map<Id,Basin> basins_;
    std::set<Id> g21_joined_internal_mouths_;
    std::map<Id,std::map<Id,G21PrismPlane>> g21_prism_planes_;
    std::map<G20LinkKey,std::optional<G21PrismMigrationStamp>> g21_prism_migrations_;
    std::map<G20LinkKey,std::uint64_t> g21_prism_retry_tick_;
    std::optional<G20LinkKey> g21_last_prism_migration_;
    std::map<G21OwnerTile,std::set<Id>> g21_owner_index_;
    std::map<Id,std::vector<G21OwnerTile>> g21_owner_index_keys_;
    std::map<G21OwnerTile,std::uint64_t> g21_owner_tile_epoch_;
    std::uint64_t g21_owner_epoch_=0,g21_downstream_epoch_=0;
    std::uint64_t g21_downstream_revision_=std::numeric_limits<std::uint64_t>::max();
    struct G21TerminalRetry {
        std::uint64_t revision=std::numeric_limits<std::uint64_t>::max(),epoch=0;
        bool unknown=false;
    };
    std::map<Id,G21TerminalRetry> g21_terminal_retry_;
    std::map<Id,std::pair<std::uint64_t,std::uint64_t>> g21_downstream_checked_;
    std::set<Id> g21_dynamic_downstream_,g21_downstream_pending_;
    using R14Key=std::tuple<std::int32_t,std::int32_t,std::int32_t,
                            std::uint64_t>;
    // Revision-shared SDF samples are immutable until the next accepted
    // VoxelTools edit.  Patch-anchored witnesses keep each interrupted
    // search deterministic and reuse work among neighboring water parcels.
    r14::RevisionCache r14_shared_cache_;
    std::map<R14Key,Vec3> r14_witness_origins_;
    std::map<R14Key,G21FormationConflict> g21_formation_conflicts_;
    std::map<R14Key,G21FormationRetry> g21_formation_retries_;
    std::map<R14Key,Id> r14_pending_owner_;
    std::optional<Id> r14_last_pending_owner_;
    std::set<R14Key> r14_pending_keys_;
    std::map<R14Key,r14::G20RuntimeCertificate> r14_incremental_;
    bool g2e_enabled_=false,g2e_early_publication_=false,g2e_profile_enabled_=false;
    bool g2e_fair_loan_=false;
    G2eOwnerTurnCredit g2e_turn_credit_{};
    std::uint64_t g2e_credit_revision_=0;
    G2eProfile g2e_profile_{};
    bool g2f_enabled_=false,g2f_profile_enabled_=false;
    G2fProfile g2f_profile_{};
    std::map<std::pair<Id,std::uint64_t>,G2eOwnerProfile> g2e_owner_profiles_;
    std::uint64_t g2e_profile_revision_=0;
    std::map<Id,unsigned> g2e_profile_owner_bits_;
    std::map<Id,G2eDemandWindow> g2e_windows_;
    std::optional<Id> g2e_last_owner_;
    std::map<Id,r14::G20RuntimeCertificate> g20_owner_progress_;
    std::map<Id,G21SpillResume> g21_spill_resume_;
    std::map<Id,std::uint64_t> g21_capacity_pressure_;
    r14::G20Diagnostic g20_last_cut_;
    std::map<R14Key,std::uint64_t> r14_incremental_last_tick_;
    std::map<Id,r14::RevisionCache> r14_basin_caches_;
    std::map<Id,r14::G20RuntimeCertificate> r14_basin_incremental_;
    std::map<Id,r14::SurveyResult> g20_remap_ready_;
    std::map<G20LinkKey,r14::G20InterfaceReceipt> g20_interfaces_;
    std::map<G20LinkKey,G21PhysicalLink> g21_physical_links_;
    std::optional<G20LinkKey> g21_last_physical_link_;
    Litres g21_physical_direct_litres_=0;
    std::set<G20LinkKey> g20_active_interfaces_;
    std::optional<G20LinkKey> g20_last_interface_;
    std::optional<r14::G20MergeReceipt> g20_last_merge_;
    Litres g20_direct_litres_=0,g21_interface_relay_litres_=0;
    std::uint64_t next_mouth_generation_=1;
    std::uint64_t g20_auto_merges_=0,g20_virtual_splits_=0;
    std::map<Id,std::vector<Basin>> g20_merged_patches_;
    std::map<Id,std::map<Id,r14::G20RuntimeCertificate>> g20_merged_progress_;
    std::set<Id> g20_merged_exhausted_;
    std::map<Id,std::vector<Basin>> retired_basins_;
    std::set<std::uint64_t> confirmed_departure_;
    std::map<std::tuple<Id,Id,Id,std::uint64_t,std::uint64_t>,R9FRetentionReceipt> r9f_retention_receipts_;
    bool r9f_receipts_truncated_=false;
    std::uint64_t next_emission_pose_=1;
    std::map<Id,Litres> g21_pose_internal_litres_;
    struct G21AdaptiveRetry {
        std::uint64_t revision=0,generation=0,pose=0;
        double head=0;
        bool observed=false,unknown=false;
        // R9-E3: a finite local chord sweep, persistent at constant head.
        bool upstream_pending=false,upstream_unknown=false,upstream_initialized=false;
        std::size_t upstream_cursor=0;
        std::vector<std::pair<std::size_t,std::size_t>> upstream_pairs;
    };
    std::map<Id,G21AdaptiveRetry> g21_adaptive_retry_;
    Id g21_adaptive_last_owner_,g21_adaptive_last_mouth_;
    std::map<Id,std::uint64_t> g21_wet_birth_retry_tick_;
    std::set<Id> r14_uncrossed_invalid_;
    std::set<Id> g21_return_pending_;
    std::map<Id,Litres> r14_uncrossed_litres_;
    std::set<Id> dirty_basins_;
    G21RemapQueue g21_remap_queue_;
    std::map<Id,std::uint64_t> failed_remap_revision_,unknown_remap_retry_;
    std::uint64_t remapped_basins_=0;
    std::set<Id> known_outlets_;
    std::map<Id,std::vector<std::array<double,3>>> spill_outlet_paths_;
    std::deque<G21RelayBirth> relay_births_;
    std::map<std::tuple<std::int32_t,std::int32_t,std::int32_t,
                        std::uint64_t>,std::uint64_t>
        last_survey_tick_;
    std::map<std::string,std::uint64_t> survey_reasons_;
    std::string last_survey_reason_="never_surveyed";
    Vec3 last_survey_position_{};
    std::size_t last_survey_probes_=0;
    double last_survey_sill_m_=0;
    std::map<Id,Litres> received_litres_;
    std::map<Id,std::map<Id,Litres>> received_from_outlet_;
    std::uint64_t revision_=0,tick_=0,next_basin_=1;
    double simulated_seconds_=0;
    RetentionHistory last_temporal_candidate_;
    std::uint64_t last_temporal_parcel_=0;
    Vec3 last_temporal_velocity_{};
    r14::BedProof last_temporal_bed_;
    bool g2c_profile_enabled_=false;
    G2cConsolidateProfile g2c_consolidate_profile_{};
    bool g2b_profile_enabled_=false;
    G2bProfile g2b_profile_{};
    bool g2b_enabled_=false,g2b_next_small_turn_=true;
    std::uint64_t g2b_small_round_robin_=0;
    std::uint64_t coalesce_round_robin_=0;
    std::uint64_t last_edit_tick_=0;
    std::uint64_t last_openings_checked_revision_=
        std::numeric_limits<std::uint64_t>::max();
};
} // namespace sandbox::rpl
