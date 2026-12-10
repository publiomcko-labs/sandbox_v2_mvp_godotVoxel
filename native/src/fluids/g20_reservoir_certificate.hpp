#pragma once
// G20.2 bridge from revisioned SDF geometry to reservoir certificates.
// No owner, volume debit, terrain edit or hydraulic transfer occurs here.
#include "g20_cut_geometry.hpp"
#include "g21_wet_route.hpp"
#include <chrono>

namespace sandbox::rpl::r14 {

inline const char* g20_verdict_name(CutVerdict v){
    switch(v){
        case CutVerdict::Closed:return "CLOSED_CUT";
        case CutVerdict::PhysicalOpen:return "PHYSICAL_OPEN_CUT";
        case CutVerdict::Frontier:return "PENDING_OPEN_FRONTIER";
        case CutVerdict::FrontierExhausted:return "PENDING_G21_FRONTIER_EXHAUSTED";
        case CutVerdict::FrontierPaging:return "PENDING_G21_FRONTIER_PAGING";
        case CutVerdict::Unknown:return "PENDING_UNKNOWN";
        case CutVerdict::CpuDebt:return "PENDING_CPU_BUDGET";
        case CutVerdict::LocalPartition:return "LOCAL_PARTITION_CUT";
        case CutVerdict::OwnerContact:return "PENDING_G21_OWNER_CONTACT";
    }
    return "PENDING";
}

// Canonical tile identity is geometric, not a scheduling patch key.
inline std::pair<int,int> g20_tile_of(Vec3 p){
    return {g20_tile_index(static_cast<int>(std::floor(p.x/g20_horizontal_spacing))),
            g20_tile_index(static_cast<int>(std::floor(p.z/g20_horizontal_spacing)))};
}
// A retained parcel can have a perfectly valid historical minimum in
// another tile. After an overlapping certificate, use its CURRENT known
// floor to seed the adjacent tile, not the already-owned minimum.
// The caller must have found a certified virtual face into this tile.
// No owner is created here; the subsequent flood, overlap and intake
// gates still decide whether any litres may be stored.
template<class Sampler>
std::optional<Vec3> g20_adjacent_tile_seed(const RetentionHistory& h,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
    if(!h.valid||!h.current_known||!h.current_floor||h.revision!=rev||
       !h.current.finite())return std::nullopt;
    const double s=g20_horizontal_spacing;
    const int ix=static_cast<int>(std::floor(h.current.x/s));
    const int iz=static_cast<int>(std::floor(h.current.z/s));
    const Vec3 from=h.current+Vec3{0,0.045,0};
    const Vec3 to{(ix+0.5)*s,from.y,(iz+0.5)*s};
    const int n=std::max(1,static_cast<int>(std::ceil((to-from).norm()/0.035)));
    for(int j=0;j<=n;++j){
        const auto v=cache.at(from+(to-from)*(static_cast<double>(j)/n),rev,sdf);
        if(!v||*v<=g20_cut_margin)return std::nullopt;
    }
    const auto floor=g20_column_floor(to,rev,sdf,cache);
    if(!floor||std::abs(*floor-h.current.y)>0.025)return std::nullopt;
    return Vec3{to.x,*floor+0.045,to.z};
}

// Retry a non-canonical survey on the blocking owner's actual XZ lattice.
// This is a seed proof ONLY. The complete unmodified flood, retained
// prism overlap and intake must still succeed; never subtract a cell or
// force a new hydraulic boundary. Unknown and solid are not interchangeable.
template<class Sampler>
std::optional<Vec3> g20_formation_seed(const RetentionHistory& h,
        const std::optional<Vec3>& lattice,std::uint64_t rev,
        Sampler&& sdf,RevisionCache& cache,double tolerance){
    if(!h.valid||!h.current_known||!h.current_floor||h.revision!=rev||
       !h.current.finite())return std::nullopt;
    const Vec3 at=h.current;
    const auto low=cache.at(at-Vec3{0,.006,0},rev,sdf);
    const auto high=cache.at(at+Vec3{0,.008,0},rev,sdf);
    if(!low||!high||*low>0||*high<=g20_cut_margin)return std::nullopt;
    if(!lattice)return at+Vec3{0,.008,0};
    const double s=g20_horizontal_spacing;
    const Vec3 center{lattice->x+std::round((at.x-lattice->x)/s)*s,
                      at.y,
                      lattice->z+std::round((at.z-lattice->z)/s)*s};
    if(std::hypot(center.x-at.x,center.z-at.z)<1e-6)
        return std::nullopt;
    for(double rise:{.025,.075}){
        const Vec3 from=at+Vec3{0,rise,0},to=center+Vec3{0,rise,0};
        const int n=std::max(1,static_cast<int>(std::ceil((to-from).norm()/.025)));
        bool clear=true;
        for(int i=0;i<=n;++i){
            const auto v=cache.at(from+(to-from)*(static_cast<double>(i)/n),rev,sdf);
            if(!v)return std::nullopt;
            if(*v<=g20_cut_margin){clear=false;break;}
        }
        if(!clear)continue;
        const auto floor=g20_column_floor(to,rev,sdf,cache);
        if(!floor){
            if(cache.pending_budget()||cache.pending_unknown())return std::nullopt;
            continue;
        }
        if(std::abs(*floor-at.y)>tolerance)continue;
        const Vec3 seed{to.x,*floor+.008,to.z};
        const auto v=cache.at(seed,rev,sdf);
        if(!v)return std::nullopt;
        if(*v>g20_cut_margin)return seed;
    }
    return std::nullopt;
}

struct G20BedCursor {
    Vec3 seed{},minimum{};
    std::vector<Vec3> queue;
    std::set<std::pair<int,int>> visited;
    std::size_t next=0;
    int direction=0;
    bool seeded=false,done=false,downward_open=false;
    bool fine_horizontal_edges=false;
    std::optional<std::pair<int,int>> fixed_tile;
    std::string reason="PENDING_CONNECTED_BED";
    template<class Sampler>
    bool advance(Vec3 witness,std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
        if(done)return true;
        if(!seeded){
            const auto floor=g20_column_floor(witness,rev,sdf,cache,14.0);
            if(!floor){
                reason=cache.pending_budget()?"PENDING_BUDGET":
                    cache.pending_unknown()?"PENDING_UNKNOWN":"PENDING_CONNECTED_BED";
                return false;
            }
            seed={witness.x,*floor,witness.z};minimum=seed;
            queue.push_back(seed);visited.insert({0,0});seeded=true;
        }
        constexpr double step=g20_horizontal_spacing;
        const std::array<Vec3,4> dirs={Vec3{step,0,0},Vec3{-step,0,0},
                                      Vec3{0,0,step},Vec3{0,0,-step}};
        std::size_t work=0;
        while(next<queue.size() && work<96){
            const Vec3 base=queue[next];
            for(;direction<4;++direction){
                const Vec3 q=base+dirs[static_cast<std::size_t>(direction)];
                const int x=static_cast<int>(std::llround((q.x-seed.x)/step));
                const int z=static_cast<int>(std::llround((q.z-seed.z)/step));
                if(visited.contains({x,z}))continue;
                if(fixed_tile && (g20_tile_index(static_cast<int>(std::floor(q.x/step)))!=fixed_tile->first ||
                    g20_tile_index(static_cast<int>(std::floor(q.z/step)))!=fixed_tile->second))continue;
                // Investigate below any plausible rim, not at a fixed 48cm
                // above the bed (which crossed real shallow saddles).
                const Vec3 from=base+Vec3{0,0.018,0};
                const Vec3 to=q+Vec3{0,0.018,0};
                bool open=true;
                const int count=fine_horizontal_edges?15:6;
                for(int j=1;j<=count;++j){
                    const auto v=cache.at(from+(to-from)*(static_cast<double>(j)/count),rev,sdf);
                    if(!v){reason=cache.pending_budget()?"PENDING_BUDGET":"PENDING_UNKNOWN";return false;}
                    if(*v<=g20_cut_margin){open=false;break;}
                }
                if(!open)continue;
                // Most adjacent floor points are on the same bed band.
                // Avoid tracing a whole column when two local samples
                // already bracket its floor to within 5mm.
                const auto lower=cache.at(q-Vec3{0,0.003,0},rev,sdf);
                const auto upper=cache.at(q+Vec3{0,0.002,0},rev,sdf);
                if(!lower||!upper){reason=cache.pending_budget()?"PENDING_BUDGET":"PENDING_UNKNOWN";return false;}
                std::optional<double> floor;
                if(*lower<=0 && *upper>0)floor=q.y+0.002;
                else floor=g20_column_floor(to,rev,sdf,cache,4.0);
                if(!floor){
                    if(cache.pending_budget()||cache.pending_unknown()){
                        reason=cache.pending_budget()?"PENDING_BUDGET":"PENDING_UNKNOWN";return false;
                    }
                    downward_open=true;continue;
                }
                if(*floor>base.y+0.005)continue;
                if(std::abs(x)>12 || std::abs(z)>12){
                    // A continuing downhill front is not a retained bed.
                    if(*floor<base.y-0.01)downward_open=true;
                    continue;
                }
                visited.insert({x,z});
                const Vec3 at{q.x,*floor,q.z};
                if(at.y<minimum.y)minimum=at;
                queue.push_back(at);
            }
            direction=0;++next;++work;
        }
        if(next<queue.size()){reason="PENDING_CPU_BUDGET";return false;}
        done=true;reason=downward_open?"CONNECTED_DESCENT_OPEN":"SDF_BED_CERTIFIED";
        return true;
    }
};

// A certified connected route can turn immediately AFTER the controlling
// crest. The old mouth always prolonged the incoming edge through the
// turn, whereas the Core correctly rejects a swept parcel in solid rock.
// Prefer the original geometry if its minimum birth is feasible. Otherwise
// try ONLY the next segment of the already certified exterior path, with a
// short exit after the crest, a newly measured cross-section, and the SAME
// Core entrance/swept-birth proof. No new destination or hydraulic head.
struct G20BirthMouth {
    std::array<double,6> edge{};
    double width=0,area=0;
    bool redirected=false;
};
template<class Sampler>
std::optional<G20BirthMouth> g20_emittable_mouth(const G20PhysicalPath& path,
        double y,double width,double area,std::uint64_t rev,
        Sampler&& sdf,RevisionCache& cache){
    auto checked=[&](const std::array<double,6>& edge,double a){
        Opening o;
        o.throat={edge[0],y,edge[2]};o.exit={edge[3],y,edge[5]};
        o.outward=unit(o.exit-o.throat);o.area_m2=a;
        auto sample=[&](Vec3 at,std::uint64_t r){return cache.at(at,r,sdf);};
        return Core::minimum_birth_geometry(o,rev,sample);
    };
    const auto original=checked(path.saddle,area);
    if(original==GeometryState::Free)return G20BirthMouth{path.saddle,width,area,false};
    if(original==GeometryState::Unknown)return std::nullopt;
    const Vec3 crest{path.saddle[3],y,path.saddle[5]};
    for(std::size_t i=0;i+1<path.path.size();++i){
        const Vec3 at{path.path[i][0],y,path.path[i][2]};
        if((at-crest).norm()>1e-6)continue;
        const Vec3 next{path.path[i+1][0],y,path.path[i+1][2]};
        if((next-at).norm()<1e-8)continue;
        const auto dir=unit(next-at);
        // Consecutive certified, aligned short edges constitute a run.
        // Never bridge a bend or replace the section/body SDF checks.
        double length=0;
        Vec3 prev=at;
        for(std::size_t j=i+1;j<path.path.size();++j){
            const Vec3 q{path.path[j][0],y,path.path[j][2]};
            const auto delta=q-prev;
            if(delta.norm()<1e-8||(unit(delta)-dir).norm()>.045)break;
            length+=(q-prev).norm();prev=q;
            if(length>=.12)break;
        }
        if(length<.12||(prev-at).norm()<.12)continue;
        const Vec3 end=at+dir*std::min(0.08,length*0.25);
        const Vec3 side{-dir.z,0,dir.x};
        const std::array<double,6> edge={at.x,y,at.z,end.x,y,end.z};
        // Width is never increased beyond the controlling crest section.
        // Re-measure the outgoing section; do not assume a curved passage
        // accepts the same cross section everywhere.
        double proved_width=0;
        for(double half:{0.08,0.12,0.18,0.25,0.375}){
            if(2*half>width+1e-8)break;
            bool free=true;
            for(int k=0;k<=8&&free;++k){
                const auto mid=at+(end-at)*(static_cast<double>(k)/8);
                for(double x:{-half,0.,half})for(double dy:{-0.04,0.,0.04}){
                    const auto v=cache.at(mid+side*x+Vec3{0,dy,0},rev,sdf);
                    if(!v)return std::nullopt;
                    if(*v<=0.012)free=false;
                }
            }
            if(!free)break;
            proved_width=2*half;
        }
        if(proved_width<=0)break;
        const double proved_area=std::min(area,proved_width*0.08);
        if(proved_area<0.006)break;
        const auto proof=checked(edge,proved_area);
        if(proof==GeometryState::Free)
            return G20BirthMouth{edge,proved_width,proved_area,true};
        break;
    }
    return std::nullopt;
}

// After locating a sill we still need an actual passage wide enough for
// RPL parcels at a reachable hydraulic head. Do not install an outlet at
// an abstract cut or inflate the owner with all exterior air above the lip.
struct G20SpillWork {
    int rise_index=0;
    std::size_t segment=1;
    int sample_index=0;
    bool path_ready=false,mouth_ready=false,interior_ready=false,done=false;
    double flow_y=0,width=0,area=0;
    double highest_flow_y=-std::numeric_limits<double>::infinity();
    std::size_t mouth_index=0;
    std::vector<G20PhysicalPath> mouths;
    G20Flood interior;
    G20VolumeCursor volume;
    std::vector<DomainCell> columns,next_columns;
    std::size_t column=0;
    int layer=0,prefix=0;
    std::string reason="PENDING_G20_SPILL_HEAD";
    std::map<Id,std::vector<G20OwnerBoundary>> ownership_faces;
    std::map<Id,std::uint64_t> clearance_retry_generations;
    bool claim_clearance(Vec3 at,double low,double high,double spacing,
                         const G20OwnerQuery* owners){
        if(!owners)return true;
        bool exclusive=true;
        for(const auto& hit:(*owners)(at,low,high,spacing)){
            if(!hit.prism_overlap)continue;
            exclusive=false;
            auto& faces=ownership_faces[hit.owner];
            if(faces.size()<8&&std::none_of(faces.begin(),faces.end(),
                [&](const G20OwnerBoundary& old){
                    return (old.target-hit.target).norm()<.18;
                }))faces.push_back(hit);
        }
        return exclusive;
    }
    void reset_exclusive_clearance(){
        interior=G20Flood{};volume=G20VolumeCursor{};
        columns.clear();next_columns.clear();ownership_faces.clear();
        column=0;layer=0;prefix=0;interior_ready=false;done=false;
        reason="PENDING_G21_PARTITION_CLEARANCE";
    }
    template<class Sampler>
    bool advance(G20Geometry& g,std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,const G20OwnerQuery* owners=nullptr){
        if(done)return true;
        if(!g.opening || g.retained.slices.empty())return false;
        if(!g.collect_open_paths(rev,sdf,cache,owners)){
            reason="PENDING_G20_RELEVANT_OUTLETS";return false;
        }
        constexpr std::array<double,4> rises={0.14,0.20,0.30,0.40};
        while(mouth_index<g.open_paths.size()){
        auto& opening=g.open_paths[mouth_index];
        const double crest=opening.proof.sill_m;
        while(!mouth_ready && rise_index<static_cast<int>(rises.size())){
            flow_y=crest+rises[static_cast<std::size_t>(rise_index)];
            bool blocked=false;
            if(!path_ready){
                for(;segment<opening.path.size();++segment){
                    const auto& aa=opening.path[segment-1];const auto& bb=opening.path[segment];
                    const Vec3 a{aa[0],flow_y,aa[2]},b{bb[0],flow_y,bb[2]};
                    const int n=std::max(1,static_cast<int>(std::ceil((b-a).norm()/0.0625)));
                    for(int j=sample_index;j<=n;++j){
                        const auto v=cache.at(a+(b-a)*(static_cast<double>(j)/n),rev,sdf);
                        if(!v){sample_index=j;return false;}
                        if(*v<=0.09){blocked=true;break;}
                    }
                    if(blocked)break;
                    sample_index=0;
                }
                if(!blocked)path_ready=true;
            }
            const auto& e=opening.saddle;
            const Vec3 from{e[0],flow_y,e[2]},to{e[3],flow_y,e[5]};
            const Vec3 dir=unit(to-from),side{-dir.z,0,dir.x};
            if(!blocked){
                for(double half:{0.08,0.12,0.18,0.25,0.375}){
                    bool clear=true;
                    for(int i=0;i<=8&&clear;++i){
                        const Vec3 p=from+(to-from)*(static_cast<double>(i)/8);
                        for(double x:{-half,0.0,half})for(double y:{-0.04,0.0,0.04}){
                            const auto v=cache.at(p+side*x+Vec3{0,y,0},rev,sdf);
                            if(!v)return false;
                            if(*v<=0.012)clear=false;
                        }
                    }
                    if(!clear)break;
                    width=2*half;area=width*0.08;
                }
                if(area>=0.006){
                    const auto birth=g20_emittable_mouth(opening,flow_y,width,area,rev,sdf,cache);
                    if(cache.pending_unknown()||cache.pending_budget())return false;
                    // A physical sill is not invalidated by a limitation of
                    // the discrete parcel representation. Keep the known
                    // original section if no alternate birth is certified;
                    // Core remains the final authority and will refuse it.
                    opening.proof.minimum_birth_certified=static_cast<bool>(birth);
                    opening.proof.birth_redirected=birth&&birth->redirected;
                    if(birth){
                        opening.saddle=birth->edge;
                        width=birth->width;area=birth->area;
                        opening.proof.departure_x=birth->edge[0];
                        opening.proof.departure_z=birth->edge[2];
                    }
                    mouth_ready=true;break;
                }
            }
            ++rise_index;segment=1;sample_index=0;path_ready=false;width=0;area=0;
        }
        if(mouth_ready){
            opening.proof.flow_y=flow_y;
            opening.proof.flow_width_m=width;opening.proof.flow_area_m2=area;
            highest_flow_y=std::max(highest_flow_y,flow_y);
            mouths.push_back(opening);
        }
        ++mouth_index;rise_index=0;segment=1;sample_index=0;
        path_ready=false;mouth_ready=false;width=0;area=0;
        }
        if(mouths.empty()){reason="PENDING_G20_NO_HYDRAULIC_PASSAGE";return false;}
        flow_y=highest_flow_y;
        if(!interior_ready){
            interior=g.closed;
            prefix=static_cast<int>(interior.levels.size());
            const int top=std::max(g.search.retained_cm()+1,static_cast<int>(
                std::ceil((flow_y+0.10-interior.bottom)*100.0)));
            interior.extend(top);
            interior.clear_graph();interior.frontier.clear();
            for(const auto& [x,z]:g.retained.slices.back().centers_xz)
                columns.push_back({static_cast<int>(std::llround((x-interior.anchor.x)/interior.spacing)),
                    prefix-1,static_cast<int>(std::llround((z-interior.anchor.z)/interior.spacing))});
            layer=prefix;interior_ready=true;
        }
        std::size_t work=0;
        while(layer<static_cast<int>(interior.levels.size()) && work<280){
            if(column>=columns.size()){
                columns=std::move(next_columns);next_columns.clear();column=0;++layer;
                continue;
            }
            auto c=columns[column];c.y=layer-1;
            auto n=c;n.y=layer;
            const Vec3 a=interior.world(c),b=interior.world(n);
            // Same local, positive-volume ownership exclusion as the
            // independent flood. A disputed vertical prism is not
            // admitted, nor are cells above it reached via this column.
            const double low=interior.bottom+interior.levels[static_cast<std::size_t>(layer-1)]*.01;
            const double high=interior.bottom+interior.levels[static_cast<std::size_t>(layer)]*.01;
            if(g.independent_owner_growth&&!claim_clearance(b,low,high,interior.spacing,owners)){
                ++column;++work;continue;
            }
            bool clear=true;
            const int steps=std::max(1,static_cast<int>(std::ceil((b-a).norm()/0.025)));
            for(int i=0;i<=steps;++i){
                const auto v=cache.at(a+(b-a)*(static_cast<double>(i)/steps),rev,sdf);
                if(!v)return false;
                if(*v<=g20_cut_margin){clear=false;break;}
            }
            if(clear){interior.insert_cell(n);next_columns.push_back(n);}
            ++column;++work;
        }
        if(layer<static_cast<int>(interior.levels.size()))return false;
        if(!volume.advance(interior,prefix,rev,sdf,cache))return false;
        auto cert=g.retained;
        if(cert.capacity.size()+interior.levels.size()-static_cast<std::size_t>(prefix)>256){
            reason="PENDING_G20_CAPACITY_KNOT_LIMIT";return false;
        }
        volume.commit(interior,cert);
        if(cert.top_m<flow_y+0.05 || cert.capacity.back().litres<=g.retained.capacity.back().litres){
            reason=ownership_faces.empty()?"PENDING_G20_INTERIOR_HEAD":
                "PENDING_G21_PARTITION_CLEARANCE";return false;
        }
        cert.spill_edges.clear();cert.spill_exits.clear();cert.spill_paths.clear();
        cert.spill_head_m=std::numeric_limits<double>::infinity();
        for(auto& mouth:mouths){
            mouth.proof.candidate=cert.spill_edges.size();
            cert.spill_edges.push_back(mouth.saddle);cert.spill_exits.push_back(mouth.exit);
            auto witness=mouth.path;
            witness.insert(witness.end(),mouth.exterior_witness.begin(),
                           mouth.exterior_witness.end());
            cert.spill_paths.push_back(std::move(witness));
            cert.spill_head_m=std::min(cert.spill_head_m,mouth.proof.sill_m);
        }
        g.certified_mouths=mouths;g.opening=mouths.front();
        cert.physical_sill=true;cert.open_boundary=true;
        cert.state="r14_spill_bounded";
        g.retained=std::move(cert);
        done=true;reason="SPILL_CERTIFIED";return true;
    }
};

struct G21WetDiagnostic {
    Id owner;
    std::string state;
    Vec3 focus{},from{},to{};
    double ceiling=0,passage_upper=0,section_radius=0;
    std::uint64_t revision=0,self_generation=0,other_generation=0;
    std::size_t probes=0;
    bool endpoints_selected=false;
    std::vector<Vec3> path;
    Vec3 active_focus{};
    std::size_t focus_count=0,focus_cursor=0,endpoint_probes=0,missing_self=0,missing_other=0;
    std::size_t fast_turns=0,fallback_turns=0,fast_probes=0,fallback_probes=0;
    std::string proof_kind;
};
struct G21JointCoverageCursor {
    using Key=std::pair<int,int>;
    bool prepared=false;
    double head=0,top=0,candidate_bottom=0;
    std::uint64_t revision=0,generation=0;
    std::size_t candidate_slices=0,candidate_cells=0,candidate_capacity_points=0;
    std::size_t old_layer=0,new_layer=0,cell=0,subarea=0,covered=0;
    std::vector<double> candidate_layer_heads;
    std::vector<std::vector<std::pair<double,double>>> candidate_centers;
    double anchor_x=0,anchor_z=0,missing_old_x=0,missing_old_y=0,missing_old_z=0;
    double missing_support_x=0,missing_support_y=0,missing_support_z=0,missing_probe_y=0;
    double missing_overlap_low=0,missing_overlap_high=0;
    double missing_candidate_head=0;
    int missing_key_x=0,missing_key_z=0;
    std::size_t missing_old_layer=0,missing_old_cell=0,missing_new_layer=0,missing_layer_cells=0;
    std::size_t missing_subarea=0;
    std::vector<Key> missing_candidate_keys,missing_present_keys;
    bool missing_cell_valid=false;
    std::vector<std::map<Key,std::pair<double,double>>> lattice;
    std::string state="PENDING";
};
struct G21JointDiagnostic {
    Id target;
    std::string state="INVESTIGATING";
    Litres mass=0,capacity=0,retention=0,displaced=0;
    std::size_t imported=0,reused=0,rejected=0,coverage_self=0,coverage_other=0,internal_mouths=0;
    bool provisional=false;
    double common_head=0;
    std::size_t reject_outside=0,reject_connector=0,reject_owner=0,import_bent=0;
    Id coverage_missing_owner;
    double coverage_anchor_x=0,coverage_anchor_z=0;
    double coverage_missing_old_x=0,coverage_missing_old_y=0,coverage_missing_old_z=0;
    double coverage_missing_support_x=0,coverage_missing_support_y=0,coverage_missing_support_z=0;
    double coverage_missing_overlap_low=0,coverage_missing_overlap_high=0;
    double coverage_missing_candidate_head=0;
    int coverage_missing_key_x=0,coverage_missing_key_z=0;
    std::size_t coverage_missing_old_layer=0,coverage_missing_old_cell=0,coverage_missing_new_layer=0,
        coverage_missing_subarea=0;
    std::size_t coverage_missing_layer_cells=0,coverage_candidate_slices=0;
    std::size_t coverage_candidate_cells=0,coverage_candidate_capacity_points=0;
    std::vector<G21JointCoverageCursor::Key> coverage_missing_candidate_keys,
        coverage_missing_present_keys;
    bool coverage_missing_cell_valid=false;
};
struct G20Diagnostic {
    Vec3 anchor{};
    double floor_m=0,certified_top_m=0,physical_sill_m=0;
    int target_cm=10,increment_cm=10,closed_cm=0,open_cm=-1,radius=0,local_cm=0;
    bool virtual_partition=false;
    std::size_t virtual_faces=0;
    std::size_t queries=0,cache_hits=0,nodes=0,queue=0,steps=0,expansions=0,starts=0,frontier_expansions=0;
    std::uint64_t attempts=0;
    double work_ms=0,started_sim_s=-1;
    Litres capacity_litres=0,investigated_capacity_litres=0;
    Litres operational_capacity_litres=0,physical_sill_capacity_litres=-1;
    double investigated_top_m=0;
    std::size_t work_pages=0,work_page_migrations=0;
    bool partition_migrating=false,structural_limit=false,owner_recovery=false;
    int owner_upper_cm=-1;
    std::size_t owner_lookups=0,owner_contact_cuts=0;
    std::size_t horizontal_pages=0,horizontal_edges=0,horizontal_waves=0,frontier_remaining=0,frontier_examined=0;
    std::size_t frontier_admission_remaining=0,parked_nodes=0;
    std::size_t frontier_exhaustions=0,directed_frontier_cuts=0,frontier_resumes=0,frontier_rebases=0;
    std::size_t exterior_short=0,exterior_solid=0,exterior_floor=0,exterior_crest=0,exterior_drop=0,exterior_accepted=0;
    int frontier_hint_cm=-1;
    std::size_t mixed_drop_candidates=0,mixed_drop_peer_rejected=0,mixed_drop_profile_rejected=0;
    bool mixed_drop_guard_limited=false,mixed_drop_trial=false;
    std::vector<G20ExteriorNote> exterior_rejections;
    std::size_t exterior_priority_base=0;
    std::vector<G20ExteriorCandidateNote> exterior_candidate_order;
    std::optional<G20OwnerBoundary> owner_boundary;
    double owner_passage_m=0;
    bool owner_path_proved=false,owner_contact_known=false;
    std::size_t owner_witness_count=0,owner_witness_cursor=0;
    std::vector<G21WetDiagnostic> local_wet;
    std::optional<G21JointDiagnostic> joint;
    bool initialized=false,minimum_used=false,physical_sill=false,refined=false;
    bool containment_closed_proven=false;
    std::string capacity_limit_state="PENDING_GEOMETRY";
    bool fine_horizontal_edges=false;
    std::string state="PENDING_CONNECTED_BED",seed_reason="not_selected";
    std::vector<CutReceipt> cuts;
};
struct G20RuntimeCertificate {
    G20Geometry geometry;
    G20BedCursor bed_cursor;
    BedProof bed;
    G20SpillWork spill;
    Vec3 seed{};
    bool selected=false,minimum_used=false,finite_ceiling=false;
    bool allow_local_partition=true;
    std::optional<Vec3> forced_tile_anchor;
    // Formation-only retry on a freshly witnessed physical floor. Unlike
    // forced_tile_anchor this does not impose a virtual tile boundary.
    std::optional<Vec3> forced_formation_seed;
    bool owner_recovery=false;
    std::optional<G20OwnerBoundary> owner_union_target;
    std::map<Id,G21OwnerWetWork> wet_routes;
    std::map<Id,std::uint64_t> exclusive_cut_retry_generations;
    std::map<Id,G21JointCoverageCursor> joint_coverage;
    G21JointDiagnostic joint;
    std::set<Id> joint_internal_mouths;
    void joint_diagnostic(G20Diagnostic& d)const{
        if(!owner_union_target&&!geometry.closed.joint_seeds){
            if(joint.state=="COMMITTED")d.joint=joint;
            return;
        }
        auto receipt=joint;
        if(owner_union_target)receipt.target=owner_union_target->owner;
        const auto& f=geometry.active_cm?geometry.trial:geometry.closed;
        receipt.imported=f.joint_imported;receipt.reused=f.joint_reused;receipt.rejected=f.joint_rejected;
        receipt.reject_outside=f.joint_reject_outside;receipt.reject_connector=f.joint_reject_connector;
        receipt.reject_owner=f.joint_reject_owner;receipt.import_bent=f.joint_import_bent;
        for(const auto& [owner,cursor]:joint_coverage){
            if(!cursor.missing_cell_valid)continue;
            receipt.coverage_missing_owner=owner;
            receipt.coverage_anchor_x=cursor.anchor_x;receipt.coverage_anchor_z=cursor.anchor_z;
            receipt.coverage_missing_old_x=cursor.missing_old_x;receipt.coverage_missing_old_y=cursor.missing_old_y;
            receipt.coverage_missing_old_z=cursor.missing_old_z;
            receipt.coverage_missing_support_x=cursor.missing_support_x;
            receipt.coverage_missing_support_y=cursor.missing_support_y;
            receipt.coverage_missing_support_z=cursor.missing_support_z;
            receipt.coverage_missing_overlap_low=cursor.missing_overlap_low;
            receipt.coverage_missing_overlap_high=cursor.missing_overlap_high;
            receipt.coverage_missing_candidate_head=cursor.missing_candidate_head;
            receipt.coverage_missing_key_x=cursor.missing_key_x;receipt.coverage_missing_key_z=cursor.missing_key_z;
            receipt.coverage_missing_old_layer=cursor.missing_old_layer;
            receipt.coverage_missing_old_cell=cursor.missing_old_cell;
            receipt.coverage_missing_new_layer=cursor.missing_new_layer;
            receipt.coverage_missing_subarea=cursor.missing_subarea;
            receipt.coverage_missing_candidate_keys=cursor.missing_candidate_keys;
            receipt.coverage_missing_present_keys=cursor.missing_present_keys;
            receipt.coverage_missing_layer_cells=cursor.missing_layer_cells;
            receipt.coverage_candidate_slices=cursor.candidate_slices;
            receipt.coverage_candidate_cells=cursor.candidate_cells;
            receipt.coverage_candidate_capacity_points=cursor.candidate_capacity_points;
            receipt.coverage_missing_cell_valid=true;break;
        }
        d.joint=std::move(receipt);
    }
    std::size_t wet_contact_cut=0,wet_contact_cursor=0;
    void wet_diagnostic(G20Diagnostic& d)const{
        d.owner_witness_count=geometry.unresolved_witnesses.size();
        d.owner_witness_cursor=wet_contact_cursor;
        d.local_wet.clear();
        for(const auto& [id,w]:wet_routes){
            d.local_wet.push_back({id,g21_wet_state_name(w.route.state),w.focus,w.route.from,w.route.to,
                w.ceiling,w.route.passage_upper,w.route.section_radius,w.revision,w.self_generation,
                w.other_generation,w.route.probes+w.prior_route_probes,w.endpoints_selected,w.route.witness,
                w.active_focus,w.foci.size(),w.focus_cursor,w.endpoint_probes,w.missing_self,w.missing_other,
                w.fast_turns,w.fallback_turns,w.fast_probes,w.fallback_probes,w.proof_kind});
        }
    }
    std::string seed_reason="not_selected",state="PENDING_CONNECTED_BED";
    std::uint64_t revision=0;
    std::size_t query_base=0,hit_base=0,own_queries=0,own_hits=0;
    double work_ms=0,started_sim_s=-1;
    void begin(double sim_s){if(started_sim_s<0)started_sim_s=sim_s;}
    G20Diagnostic diagnostic(const RevisionCache& cache) const {
        G20Diagnostic d;
        d.initialized=geometry.initialized;d.minimum_used=minimum_used;d.seed_reason=seed_reason;
        d.fine_horizontal_edges=bed_cursor.fine_horizontal_edges;
        d.state=state;d.anchor=geometry.initialized?geometry.closed.anchor:seed;
        d.floor_m=geometry.initialized?geometry.closed.bottom:bed.bottom_m;
        d.certified_top_m=geometry.retained.top_m;d.physical_sill_m=geometry.retained.physical_sill?geometry.retained.spill_head_m:0;
        d.physical_sill=geometry.retained.physical_sill;d.refined=geometry.search.refined();
        d.target_cm=geometry.search.target_cm;d.increment_cm=geometry.search.increment_cm;
        d.closed_cm=geometry.search.closed_cm;d.open_cm=geometry.search.open_cm;
        d.local_cm=geometry.search.local_cm;
        d.virtual_partition=geometry.retained.virtual_partition;
        d.virtual_faces=geometry.retained.virtual_faces.size();
        d.radius=geometry.active_cm?geometry.trial.radius:geometry.closed.radius;
        const auto& flood=geometry.active_cm?geometry.trial:geometry.closed;
        d.owner_upper_cm=geometry.search.owner_cm;d.owner_contact_cuts=geometry.owner_contact_cuts;
        const auto& work=geometry.search.refined()?geometry.open_exterior:geometry.exterior;
        const auto& front=geometry.search.refined()?geometry.open_trial:flood;
        d.horizontal_pages=front.horizontal_pages.size();d.horizontal_edges=front.horizontal_edges;d.horizontal_waves=front.horizontal_waves;
        d.frontier_remaining=front.frontier.size()-std::min(work.index,front.frontier.size());
        d.frontier_examined=work.index;d.frontier_exhaustions=geometry.frontier_exhaustions;
        d.frontier_admission_remaining=front.horizontal_admitting?front.frontier.size()-std::min(front.frontier_resume,front.frontier.size()):0;
        d.parked_nodes=geometry.parked_frontier?geometry.parked_frontier->node_count():0;
        d.directed_frontier_cuts=geometry.search.directed_frontier_cuts;
        d.frontier_hint_cm=geometry.search.frontier_hint_cm;
        d.frontier_resumes=geometry.frontier_resumes;d.frontier_rebases=geometry.frontier_rebases;
        d.exterior_short=geometry.exterior_short+work.reject_short;
        d.exterior_solid=geometry.exterior_solid+work.reject_solid;
        d.exterior_floor=geometry.exterior_floor+work.reject_floor;
        d.exterior_crest=geometry.exterior_crest+work.reject_crest;
        d.exterior_drop=geometry.exterior_drop+work.reject_drop;
        d.exterior_accepted=geometry.exterior_accepted+work.accepted+
            (geometry.search.refined()?geometry.open_internal_drop.profile.accepted:
                geometry.internal_drop.profile.accepted);
        const auto& internal=geometry.search.refined()?geometry.open_internal_drop:geometry.internal_drop;
        d.mixed_drop_trial=internal.mixed;d.mixed_drop_guard_limited=internal.guard_limited;
        if(internal.mixed){
            d.mixed_drop_candidates=internal.edges.size();
            d.mixed_drop_peer_rejected=internal.rejected_peer_branches;
            d.mixed_drop_profile_rejected=internal.profile.reject_peer_route;
        }
        d.exterior_rejections=geometry.exterior_rejections;
        if(work.prioritized_index==work.index){
            d.exterior_priority_base=work.priority_base;
            d.exterior_candidate_order=work.priority_notes;
        }
        for(const auto& note:work.rejection_notes){
            if(d.exterior_rejections.size()>=8)d.exterior_rejections.erase(d.exterior_rejections.begin());
            d.exterior_rejections.push_back(note);
        }
        d.owner_lookups=flood.owner_lookups;
        if(geometry.opening&&geometry.opening->receiving_owner){
            d.owner_boundary=geometry.opening->receiving_owner;d.owner_path_proved=true;
            d.owner_passage_m=geometry.opening->proof.sill_m;
        }else if(geometry.unresolved_owner){
            d.owner_boundary=geometry.unresolved_owner->receipt;
            d.owner_contact_known=geometry.unresolved_owner->known_connection;
        }else if(owner_union_target){
            d.owner_boundary=owner_union_target;
        }else if(!flood.owner_frontier.empty()){
            d.owner_boundary=flood.owner_frontier.front().receipt;
            d.owner_contact_known=flood.owner_frontier.front().known_connection;
        }
        d.nodes=flood.node_count();d.queue=geometry.trial.queued_count();d.steps=flood.steps;
        d.work_pages=flood.pages.size();d.work_page_migrations=flood.migrations;
        d.partition_migrating=flood.migrating;d.structural_limit=flood.structural_limit;d.owner_recovery=owner_recovery;
        d.investigated_capacity_litres=geometry.retained.capacity.empty()?0:geometry.retained.capacity.back().litres;
        d.investigated_top_m=geometry.retained.top_m;
        d.expansions=geometry.expansions;d.starts=geometry.trial_starts;
        d.frontier_expansions=geometry.frontier_expansions;d.attempts=geometry.search.attempts;
        (void)cache;
        d.queries=own_queries;d.cache_hits=own_hits;
        d.work_ms=work_ms;d.started_sim_s=started_sim_s;
        d.capacity_litres=geometry.retained.capacity.empty()?0:geometry.retained.capacity.back().litres;
        d.operational_capacity_litres=d.capacity_litres;
        if(geometry.retained.physical_sill&&geometry.retained.capacity.size()>=2){
            std::vector<sandbox::rpl::CapacityPoint> knots;knots.reserve(geometry.retained.capacity.size());
            for(const auto& point:geometry.retained.capacity)knots.push_back({point.head_m,point.litres});
            d.operational_capacity_litres=sandbox::rpl::Capacity(std::move(knots)).volume_at(
                geometry.retained.spill_head_m);
            d.physical_sill_capacity_litres=d.operational_capacity_litres;
            d.capacity_limit_state="PHYSICAL_SILL_CERTIFIED";
        }else if(geometry.initialized){
            d.capacity_limit_state="PROVISIONAL_NO_PHYSICAL_SILL";
        }
        d.cuts=geometry.search.cuts;wet_diagnostic(d);joint_diagnostic(d);return d;
    }
    void rebind_revision(std::uint64_t rev){revision=rev;geometry.revision=rev;query_base=0;hit_base=0;}
    template<class Sampler>
    SurveyResult tracked(Vec3 witness,const RetentionHistory* history,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
        double recertify_top=std::numeric_limits<double>::quiet_NaN(),const G20OwnerQuery* owners=nullptr){
        const auto start=std::chrono::steady_clock::now();
        const auto q=cache.queries(),h=cache.cache_hits();
        auto result=advance(witness,history,rev,sdf,cache,recertify_top,owners);
        own_queries+=cache.queries()>=q?cache.queries()-q:cache.queries();
        own_hits+=cache.cache_hits()>=h?cache.cache_hits()-h:cache.cache_hits();
        work_ms+=std::chrono::duration<double,std::milli>(
            std::chrono::steady_clock::now()-start).count();
        return result;
    }
    template<class Sampler>
    SurveyResult advance(Vec3 witness,const RetentionHistory* history,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
        double recertify_top=std::numeric_limits<double>::quiet_NaN(),const G20OwnerQuery* owners=nullptr){
        SurveyResult out;out.revision=rev;out.spacing_m=g20_horizontal_spacing;
        if(selected && revision!=rev)*this=G20RuntimeCertificate{};
        if(!selected){
            seed=witness;revision=rev;query_base=cache.queries();hit_base=cache.cache_hits();
            seed_reason="current_witness";
            // An explicitly reanchored tile uses the proved current seed.
            // Historical minima cannot pull it back across the tile face.
            if(forced_formation_seed){
                seed=*forced_formation_seed;seed_reason="current_formation_sdf";
                bed_cursor.fine_horizontal_edges=true;
            }else if(history && !forced_tile_anchor){
                auto minimum=g20_connected_minimum(*history,rev,sdf,cache);
                if(minimum){seed=*minimum+Vec3{0,0.008,0};minimum_used=true;seed_reason="historical_minimum_sdf_connected";}
                else if(history->current_known && history->current_floor){
                    seed=history->current+Vec3{0,0.008,0};seed_reason="current_floor_fallback";
                }
                if(cache.pending_budget()){
                    out.status="PENDING_BUDGET";state=out.status;return out;
                }
            }
            if(forced_tile_anchor){
                if(history)seed_reason="current_adjacent_tile_sdf";
                const auto tile=*forced_tile_anchor;
                bed_cursor.fixed_tile=std::make_pair(
                    g20_tile_index(static_cast<int>(std::floor(tile.x/g20_horizontal_spacing))),
                    g20_tile_index(static_cast<int>(std::floor(tile.z/g20_horizontal_spacing))));
            }
            selected=true;
        }
        auto finish=[&](const std::string& status){
            out.bed=bed;out.status=status;state=status;
            out.domain=geometry.retained;out.queries=cache.queries();out.cache_hits=cache.cache_hits();
            out.rectangle_radius=static_cast<std::size_t>(geometry.active_cm?geometry.trial.radius:geometry.closed.radius);
            out.pending_fronts=geometry.trial.frontier.size();
            if(!geometry.certified_mouths.empty()){
                for(const auto& mouth:geometry.certified_mouths)out.candidates.push_back(mouth.proof);
            }else if(geometry.opening)out.candidates.push_back(geometry.opening->proof);
            return out;
        };
        if(!geometry.initialized){
            if(!bed_cursor.advance(seed,rev,sdf,cache)){
                bed.reason=bed_cursor.reason;return finish(bed.reason);
            }
            bed.bottom_m=bed_cursor.minimum.y;bed.probes=cache.queries();
            bed.downward_open=bed_cursor.downward_open;
            bed.known=!bed.downward_open;bed.reason=bed_cursor.reason;
            if(!bed.known)return finish("PENDING_CONNECTED_DESCENT");
            geometry.initialize(bed_cursor.minimum,bed.bottom_m,rev);
            geometry.allow_local_partition=allow_local_partition;
            geometry.closed.fine_horizontal_edges=bed_cursor.fine_horizontal_edges;
            if(forced_tile_anchor){
                auto& tile=geometry.closed;
                const double s=tile.spacing;
                const int ix=static_cast<int>(std::floor(tile.anchor.x/s));
                const int iz=static_cast<int>(std::floor(tile.anchor.z/s));
                if(!bed_cursor.fixed_tile ||
                    g20_tile_index(ix)!=bed_cursor.fixed_tile->first ||
                    g20_tile_index(iz)!=bed_cursor.fixed_tile->second ||
                    std::abs(tile.anchor.x-(ix+0.5)*s)>1e-6 ||
                    std::abs(tile.anchor.z-(iz+0.5)*s)>1e-6){
                    geometry.initialized=false;
                    return finish("PENDING_G20_TILE_SEED");
                }
                tile.tiled=true;tile.radius=g20_tile_cells;
                tile.min_x=g20_tile_index(ix)*g20_tile_cells-ix;
                tile.max_x=tile.min_x+g20_tile_cells-1;
                tile.min_z=g20_tile_index(iz)*g20_tile_cells-iz;
                tile.max_z=tile.min_z+g20_tile_cells-1;
            }
        }
        if(finite_ceiling)return finish("CLOSED");
        if(geometry.search.refined()){
            if(spill.advance(geometry,rev,sdf,cache,owners))return finish("SPILL_CERTIFIED");
            return finish(cache.pending_unknown()?"PENDING_UNKNOWN":
                cache.pending_budget()?"PENDING_BUDGET":spill.reason);
        }
        // Revision repair may target the previous ABSOLUTE certified top,
        // avoiding a spurious head/capacity shift after excavation.
        if(std::isfinite(recertify_top) && !geometry.search.bracketed() && geometry.active_cm==0){
            const int needed=std::max(1,static_cast<int>(std::ceil(
                (recertify_top-geometry.closed.bottom)*100.0-1e-7)));
            if(needed>geometry.search.retained_cm() && needed<geometry.search.target_cm)
                geometry.search.target_cm=needed;
        }
        const auto old_levels=geometry.closed.levels.size();
        const auto verdict=geometry.advance(rev,sdf,cache,owners);
        if(verdict==CutVerdict::Closed || verdict==CutVerdict::LocalPartition){
            bool new_nodes=false;
            for(const auto& c:geometry.closed.all_cells())
                if(static_cast<std::size_t>(c.y)>=old_levels){new_nodes=true;break;}
            if(!new_nodes && old_levels>0 && geometry.retained.capacity.size()>=2 &&
               !(geometry.independent_owner_growth&&geometry.independent_contact_seen)){
                finite_ceiling=true;geometry.retained.state="domain_bounded_closed";
                return finish("CLOSED");
            }
            return finish(geometry.independent_owner_growth&&geometry.independent_contact_seen?
                "PENDING_G21_INDEPENDENT_GROWTH":"PENDING_G20_DEMAND");
        }
        if(verdict==CutVerdict::PhysicalOpen)return finish("PENDING_G20_BRACKET");
        if(verdict==CutVerdict::OwnerContact)return finish("PENDING_G21_OWNER_CONTACT");
        if(geometry.retention_ambiguous)return finish("PENDING_G21_RETENTION_AMBIGUOUS");
        if(geometry.trial.structural_limit)return finish("PENDING_G20_STRUCTURAL_LIMIT");
        if(geometry.trial.migrating)return finish("PENDING_G20_PARTITION_MIGRATION");
        if(cache.pending_budget())return finish("PENDING_BUDGET");
        return finish(g20_verdict_name(verdict));
    }
};
} // namespace sandbox::rpl::r14
