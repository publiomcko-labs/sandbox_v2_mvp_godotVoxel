#pragma once
// G20.2 bridge from revisioned SDF geometry to reservoir certificates.
// No owner, volume debit, terrain edit or hydraulic transfer occurs here.
#include "g20_cut_geometry.hpp"
#include <chrono>

namespace sandbox::rpl::r14 {

inline const char* g20_verdict_name(CutVerdict v){
    switch(v){
        case CutVerdict::Closed:return "CLOSED_CUT";
        case CutVerdict::PhysicalOpen:return "PHYSICAL_OPEN_CUT";
        case CutVerdict::Frontier:return "PENDING_OPEN_FRONTIER";
        case CutVerdict::Unknown:return "PENDING_UNKNOWN";
        case CutVerdict::CpuDebt:return "PENDING_CPU_BUDGET";
        case CutVerdict::LocalPartition:return "LOCAL_PARTITION_CUT";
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

struct G20BedCursor {
    Vec3 seed{},minimum{};
    std::vector<Vec3> queue;
    std::set<std::pair<int,int>> visited;
    std::size_t next=0;
    int direction=0;
    bool seeded=false,done=false,downward_open=false;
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
                for(int j=1;j<=6;++j){
                    const auto v=cache.at(from+(to-from)*(static_cast<double>(j)/6),rev,sdf);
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
        const double length=(next-at).norm();
        if(length<0.12)continue;
        const auto dir=unit(next-at);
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
    template<class Sampler>
    bool advance_mouths(std::vector<G20PhysicalPath>& paths,std::uint64_t rev,
                        Sampler&& sdf,RevisionCache& cache){
        constexpr std::array<double,4> rises={0.14,0.20,0.30,0.40};
        while(mouth_index<paths.size()){
        auto& opening=paths[mouth_index];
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
        return true;
    }
    template<class Sampler>
    bool advance(G20Geometry& g,std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
        if(done)return true;
        if(!g.opening || g.retained.slices.empty())return false;
        if(!g.collect_open_paths(rev,sdf,cache)){
            reason="PENDING_G20_RELEVANT_OUTLETS";return false;
        }
        if(!advance_mouths(g.open_paths,rev,sdf,cache))return false;
        flow_y=highest_flow_y;
        if(!interior_ready){
            interior=g.closed;
            prefix=static_cast<int>(interior.levels.size());
            const int top=std::max(g.search.retained_cm()+1,static_cast<int>(
                std::ceil((flow_y+0.10-interior.bottom)*100.0)));
            interior.extend(top);
            interior.visited.clear();interior.queue.clear();interior.parents.clear();
            interior.cursor.reset();interior.frontier.clear();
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
            bool clear=true;
            const int steps=std::max(1,static_cast<int>(std::ceil((b-a).norm()/0.025)));
            for(int i=0;i<=steps;++i){
                const auto v=cache.at(a+(b-a)*(static_cast<double>(i)/steps),rev,sdf);
                if(!v)return false;
                if(*v<=g20_cut_margin){clear=false;break;}
            }
            if(clear){interior.visited.insert(n);next_columns.push_back(n);}
            ++column;++work;
        }
        if(layer<static_cast<int>(interior.levels.size()))return false;
        if(!volume.advance(interior,prefix,rev,sdf,cache))return false;
        auto cert=g.retained;
        volume.commit(interior,cert);
        if(cert.top_m<flow_y+0.05 || cert.capacity.back().litres<=g.retained.capacity.back().litres){
            reason="PENDING_G20_INTERIOR_HEAD";return false;
        }
        cert.spill_edges.clear();cert.spill_exits.clear();cert.spill_paths.clear();
        cert.spill_head_m=std::numeric_limits<double>::infinity();
        for(auto& mouth:mouths){
            mouth.proof.candidate=cert.spill_edges.size();
            cert.spill_edges.push_back(mouth.saddle);cert.spill_exits.push_back(mouth.exit);
            cert.spill_paths.push_back(mouth.path);
            cert.spill_head_m=std::min(cert.spill_head_m,mouth.proof.sill_m);
        }
        g.certified_mouths=mouths;g.opening=mouths.front();
        cert.physical_sill=true;cert.open_boundary=true;
        cert.state="r14_spill_bounded";
        g.retained=std::move(cert);
        done=true;reason="SPILL_CERTIFIED";return true;
    }
};

// G21.1: demand-driven connected upper band, with an explicit perimeter.
// A free vertical column is necessary but not sufficient for storage.
// A lateral edge must terminate in terrain, an existing physical exit,
// a canonical virtual partition, or a newly opened bank column. An
// unclassified escape is not a wall; the demand stays in mobile owners.
inline bool g21_same_xz(Vec3 p,const std::array<double,3>& a,double tolerance){
    return std::hypot(p.x-a[0],p.z-a[2])<=tolerance;
}
template<class Sampler>
std::optional<bool> g21_existing_spill_crossing(const DomainCertificate& cert,
        Vec3 p,Vec3 q,const G20Flood& layer,const std::set<DomainCell>& prior,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
    // G20 groups nearby physical saddles into one hydraulic mouth. Its
    // representative centreline is not the full wetted section. A
    // parallel crossing may belong to that same mouth only if its two
    // sides connect at the new cut and the exterior side has a proved
    // descending connection to the original cut. Do not widen the mouth's
    // hydraulic area, or credit the exterior column as storage.
    const double spacing=layer.spacing;
    auto cell=[&](Vec3 at){
        return DomainCell{static_cast<int>(std::llround((at.x-layer.anchor.x)/spacing)),
            0,static_cast<int>(std::llround((at.z-layer.anchor.z)/spacing))};
    };
    auto line=[&](Vec3 from,Vec3 to)->std::optional<bool>{
        const int count=std::max(1,static_cast<int>(std::ceil((to-from).norm()/0.0625)));
        for(int j=0;j<=count;++j){
            const auto v=cache.at(from+(to-from)*(static_cast<double>(j)/count),rev,sdf);
            if(!v)return std::nullopt;
            if(*v<=g20_cut_margin)return false;
        }
        return true;
    };
    for(const auto& path:cert.spill_paths){
        for(std::size_t i=1;i<path.size();++i){
            const auto& aa=path[i-1];const auto& bb=path[i];
            if(g21_same_xz(p,aa,spacing*0.51)&&
               g21_same_xz(q,bb,spacing*0.51))return true;
            const Vec3 a{aa[0],p.y,aa[2]},b{bb[0],p.y,bb[2]};
            // Only an outward crossing of the retained footprint, never
            // an arbitrary nearby interior segment of the route.
            if(!prior.contains(cell(a))||prior.contains(cell(b)))continue;
            const auto direction=b-a;
            if(std::abs(direction.norm()-spacing)>spacing*0.1)continue;
            const auto offset=q-b;
            // Classification belongs to the exterior cell, not to the
            // direction from which this connected upper band reached it.
            // Several high-bank edges can drain to the same low section.
            if(std::abs((offset.x*direction.x+offset.z*direction.z)/spacing)>spacing*0.51||
               offset.norm()>1.25)continue;
            const double cut=std::max(aa[1],bb[1]);
            if(cut>p.y)continue;
            const Vec3 low_a{a.x,cut,a.z},low_b{b.x,cut,b.z};
            const Vec3 low_q{q.x,cut,q.z};
            bool connected=true;
            // A newly inundated bank was solid at the original sill
            // elevation. Requiring its upstream side to be open down to
            // that old cut rejects legitimate high-bank overtopping.
            // Instead prove the high section and the continuous descending
            // connection on its OUTSIDE to the existing lower exit.
            // The new bank remains credited only in this upper band.
            for(const auto& edge:std::array<std::pair<Vec3,Vec3>,6>{
                    std::pair{low_b,low_q},std::pair{low_a,low_b},
                    std::pair{p,q},std::pair{b,q},std::pair{a,b},
                    std::pair{q,low_q}}){
                const auto proof=line(edge.first,edge.second);
                if(!proof)return std::nullopt;
                if(!*proof){connected=false;break;}
            }
            if(connected)return true;
        }
    }
    return false;
}
// A new overtopping edge must yield the same SDF crest, exterior-drop
// and section proof as an original G20 mouth. Reuse the actual connected
// bank parent chain; only the three downstream witnesses are new probes.
// Route and mouth cursors survive budget/UNKNOWN. No exterior litres
// are credited by this work.
struct G21LateralEscapeWork {
    G20Exterior exterior;
    G20Flood witness;
    G20SpillWork section;
    std::vector<G20PhysicalPath> paths;
    std::size_t attempt=0;
    bool exhausted=false;
    std::optional<G20PhysicalPath> proved;
    // Continue connected exterior search on demand after local rays.
    // These nodes are never credited as retained volume.
    std::vector<DomainCell> search_queue;
    std::map<DomainCell,DomainCell> search_parents;
    std::set<DomainCell> search_seen;
    std::size_t search_cursor=0,search_edge=0,extended_turns=0;
    bool search_seeded=false;
    std::map<std::string,std::uint64_t> rejections;
    std::map<std::string,G20Exterior> rejection_examples;
    void note_rejection(const std::string& why){++rejections[why];}
    template<class Sampler>
    bool advance(const DomainCertificate& cert,const G20Flood& band,
            DomainCell from,DomainCell to,std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
            bool extended=false){
        if(proved)return true;
        if(exhausted)return false;
        constexpr std::array<DomainCell,4> dirs={DomainCell{1,0,0},DomainCell{-1,0,0},
            DomainCell{0,0,1},DomainCell{0,0,-1}};
        if(extended&&!search_seeded){
            search_seeded=true;search_queue.push_back(to);search_seen.insert(to);
        }
        std::size_t work=0;
        while(work<32){
            if(attempt>=16){
                if(!extended){exhausted=true;return false;}
                if(search_cursor>=search_queue.size()){exhausted=true;return false;}
                ++extended_turns;
                const auto current=search_queue[search_cursor];
                for(;search_edge<dirs.size()&&work<32;++search_edge,++work){
                    const auto dir=dirs[search_edge];
                    const DomainCell n{current.x+dir.x,0,current.z+dir.z};
                    if(search_seen.contains(n)||band.visited.contains(n))continue;
                    const auto p=band.world(current),q=band.world(n);
                    const int count=std::max(1,static_cast<int>(std::ceil(band.spacing/0.0625)));
                    bool clear=true;
                    for(int j=1;j<=count;++j){
                        const auto v=cache.at(p+(q-p)*(static_cast<double>(j)/count),rev,sdf);
                        if(!v)return false;
                        if(*v<=g20_cut_margin){clear=false;break;}
                    }
                    if(clear&&search_seen.insert(n).second){
                        search_parents.emplace(n,current);search_queue.push_back(n);
                    }
                }
                if(search_edge<dirs.size())return false;
                ++search_cursor;search_edge=0;attempt=0;
                if(search_cursor>=search_queue.size()){exhausted=true;return false;}
                continue;
            }
            ++work;
            if(paths.empty()){
                if(exterior.path.empty()){
                    std::vector<Vec3> route{band.world(from)};
                    auto at=from;
                    for(;;){
                        const auto parent=band.parents.find(at);
                        if(parent==band.parents.end())break;
                        at=parent->second;route.push_back(band.world(at));
                    }
                    if(route.size()==1){
                        const auto d=dirs[attempt/4];
                        const DomainCell inside{from.x+d.x,0,from.z+d.z};
                        if(!band.visited.contains(inside)||g20_same_cell(inside,to)){
                            note_rejection("NO_INTERIOR_PARENT");++attempt;continue;
                        }
                        route.push_back(band.world(inside));
                    }
                    std::reverse(route.begin(),route.end());
                    std::vector<DomainCell> tail;
                    if(extended){
                        auto exterior_cell=search_queue[search_cursor];
                        for(;;){
                            tail.push_back(exterior_cell);
                            if(g20_same_cell(exterior_cell,to))break;
                            exterior_cell=search_parents.at(exterior_cell);
                        }
                        std::reverse(tail.begin(),tail.end());
                    }else tail.push_back(to);
                    for(const auto& c:tail)route.push_back(band.world(c));
                    const auto q=route.back();
                    const auto d=dirs[attempt%4];
                    const auto previous=tail.size()>1?tail[tail.size()-2]:from;
                    const auto endpoint=tail.back();
                    if(d.x==previous.x-endpoint.x&&d.z==previous.z-endpoint.z){++attempt;continue;}
                    const Vec3 dir{static_cast<double>(d.x),0,static_cast<double>(d.z)};
                    // The downhill profile must remain exterior. A ray
                    // returning through an already retained column cannot
                    // serve as a new physical overflow.
                    bool returns=false;
                    for(int step=1;step<=4;++step){
                        const DomainCell out{endpoint.x+step*d.x,0,endpoint.z+step*d.z};
                        if(band.visited.contains(out)){returns=true;break;}
                    }
                    if(returns){note_rejection("RETURNS_TO_RETAINED_BAND");++attempt;continue;}
                    for(double distance:{0.375,0.75,1.5})route.push_back(q+dir*distance);
                    witness.bottom=cert.bottom_m;
                    witness.frontier={{from,to}};
                    exterior.path=std::move(route);
                }
                auto path=g20_exterior(witness,exterior,rev,sdf,cache);
                if(!path){
                    if(cache.pending_unknown()||cache.pending_budget())return false;
                    note_rejection(exterior.last_rejection);
                    if(!rejection_examples.contains(exterior.last_rejection))
                        rejection_examples.emplace(exterior.last_rejection,std::move(exterior));
                    exterior=G20Exterior{};++attempt;continue;
                }
                // A lower controlling crest would invalidate the old
                // prefix. Never silently change the nominal sill here.
                if(path->proof.sill_m<cert.spill_head_m-0.005){
                    note_rejection("LOWER_CREST_THAN_CERTIFIED_SILL");
                    exterior=G20Exterior{};++attempt;continue;
                }
                paths.push_back(std::move(*path));
            }
            if(section.advance_mouths(paths,rev,sdf,cache)){
                proved=section.mouths.front();return true;
            }
            if(cache.pending_unknown()||cache.pending_budget()||
               section.mouth_index<paths.size())return false;
            note_rejection("NO_HYDRAULIC_PASSAGE");
            paths.clear();section=G20SpillWork{};exterior=G20Exterior{};++attempt;
        }
        return false;
    }
};
// A gap in an inherited footprint is not necessarily an exterior.
// Reconnect a bank notch only with a known bed above the nominal spill
// and a closed perimeter at the current cut. The old band's volume is
// never backfilled. Returning to retained columns cannot prove a mouth.
template<class Sampler>
std::optional<bool> g21_enclosed_bank_notch(const DomainCertificate& cert,
        const G20Flood& band,DomainCell cell,std::uint64_t rev,Sampler&& sdf,
        RevisionCache& cache){
    const Vec3 q=band.world(cell);
    const auto floor=g20_column_floor(q,rev,sdf,cache);
    if(!floor){
        if(cache.pending_unknown()||cache.pending_budget())return std::nullopt;
        return false;
    }
    if(*floor<=cert.spill_head_m+g20_cut_margin)return false;
    constexpr std::array<DomainCell,4> dirs={DomainCell{1,0,0},
        DomainCell{-1,0,0},DomainCell{0,0,1},DomainCell{0,0,-1}};
    const int steps=std::max(1,static_cast<int>(std::ceil(band.spacing/0.0625)));
    for(const auto d:dirs){
        const DomainCell n{cell.x+d.x,0,cell.z+d.z};
        if(band.visited.contains(n))continue;
        const Vec3 end=band.world(n);
        bool open=true;
        for(int i=1;i<=steps;++i){
            const auto v=cache.at(q+(end-q)*(static_cast<double>(i)/steps),rev,sdf);
            if(!v)return std::nullopt;
            if(*v<=g20_cut_margin){open=false;break;}
        }
        if(open)return false;
    }
    return true;
}
struct G21SurchargeWork {
    G20Flood layer;
    G20VolumeCursor volume;
    std::vector<std::pair<double,double>> columns;
    std::size_t cursor=0;
    std::set<DomainCell> prior_columns;
    std::deque<DomainCell> lateral_queue;
    std::optional<DomainCell> lateral_cell;
    std::size_t lateral_neighbor=0;
    bool perimeter_started=false;
    std::set<DomainCell> exterior_columns;
    G21LateralEscapeWork lateral_escape;
    std::vector<G20PhysicalPath> new_mouths;
    std::vector<sandbox::fluids::DomainInterfaceFace> upper_faces;
    std::size_t rock_edges=0,physical_edges=0,lateral_columns=0;
    std::size_t enclosed_patch_cursor=0;
    std::uint64_t advance_calls=0,queries=0,hits=0;
    double elapsed_ms=0;
    Vec3 escape_from{},escape_to{};
    std::uint64_t revision=0;
    double base_top=0,depth=0.10;
    Litres base_capacity=0;
    bool initialized=false,blocked=false,ready=false;
    std::string state="IDLE";
    template<class Sampler>
    bool advance(const DomainCertificate& cert,Vec3 anchor,double spacing,
            std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
        if(!cert.certified()||cert.slices.empty()||!cert.physical_sill){
            state="NO_PHYSICAL_SILL";return false;
        }
        if(!initialized||revision!=rev||base_top!=cert.top_m||
           base_capacity!=cert.capacity.back().litres||
           (layer.anchor-anchor).norm()>1e-9||layer.spacing!=spacing){
            *this=G21SurchargeWork{};
            initialized=true;revision=rev;base_top=cert.top_m;
            base_capacity=cert.capacity.back().litres;
            columns=cert.slices.back().centers_xz;
            layer.anchor=anchor;layer.spacing=spacing;layer.bottom=base_top;
            layer.levels={10};
            for(const auto& [x,z]:columns)
                prior_columns.insert({static_cast<int>(std::llround((x-anchor.x)/spacing)),
                    0,static_cast<int>(std::llround((z-anchor.z)/spacing))});
        }
        if(blocked)return false;
        if(ready)return true;
        for(std::size_t work=0;cursor<columns.size()&&work<280;++work){
            const auto [x,z]=columns[cursor];
            const DomainCell c{static_cast<int>(std::llround((x-anchor.x)/spacing)),
                0,static_cast<int>(std::llround((z-anchor.z)/spacing))};
            const Vec3 top=layer.world(c);
            if(std::abs(top.x-x)>1e-6||std::abs(top.z-z)>1e-6){
                state="LATTICE_MISMATCH";blocked=true;return false;
            }
            bool clear=true;
            for(int n=0;n<=5;++n){
                const Vec3 at{x,base_top-g20_cut_margin+depth*static_cast<double>(n)/5.0,z};
                const auto v=cache.at(at,rev,sdf);
                if(!v){state=cache.pending_unknown()?"PENDING_UNKNOWN":"PENDING_BUDGET";return false;}
                if(*v<=g20_cut_margin){clear=false;break;}
            }
            if(clear)layer.visited.insert(c);
            ++cursor;
        }
        if(cursor<columns.size()){state="PENDING_COLUMN_WORK";return false;}
        if(!perimeter_started){
            for(const auto& c:layer.visited)lateral_queue.push_back(c);
            perimeter_started=true;
        }
        // Process actual perimeter edges, including newly wet bank cells.
        // Every accepted cell is connected to an old vertically proved
        // cell, and the new band alone is credited (not its lower void).
        constexpr std::array<DomainCell,4> dirs={DomainCell{1,0,0},
            DomainCell{-1,0,0},DomainCell{0,0,1},DomainCell{0,0,-1}};
        const auto pause=[&](){
            state=cache.pending_unknown()?"PENDING_UNKNOWN":"PENDING_BUDGET";
            return false;
        };
        const auto smaller=[&](){
            if(depth<=0.021)return false;
            depth=depth>0.051?0.05:0.02;
            layer.levels={static_cast<int>(std::llround(depth*100.0))};
            layer.visited.clear();volume=G20VolumeCursor{};cursor=0;
            lateral_queue.clear();lateral_cell.reset();lateral_neighbor=0;
            perimeter_started=false;upper_faces.clear();layer.parents.clear();
            exterior_columns.clear();lateral_escape=G21LateralEscapeWork{};new_mouths.clear();
            rock_edges=physical_edges=lateral_columns=0;enclosed_patch_cursor=0;
            state="PENDING_SMALLER_BAND";return true;
        };
        for(std::size_t work=0;work<280;++work){
            if(!lateral_cell){
                if(lateral_queue.empty())break;
                lateral_cell=lateral_queue.front();lateral_queue.pop_front();
                lateral_neighbor=0;
            }
            if(lateral_neighbor>=dirs.size()){lateral_cell.reset();continue;}
            const auto c=*lateral_cell,d=dirs[lateral_neighbor];
            const DomainCell n{c.x+d.x,0,c.z+d.z};
            if(layer.visited.contains(n)){++lateral_neighbor;continue;}
            const Vec3 p=layer.world(c),q=layer.world(n);
            bool open=true;
            const int steps=std::max(1,static_cast<int>(std::ceil(spacing/0.0625)));
            for(int i=1;i<=steps;++i){
                const auto v=cache.at(p+(q-p)*(static_cast<double>(i)/steps),rev,sdf);
                if(!v)return pause();
                if(*v<=g20_cut_margin){open=false;break;}
            }
            if(!open){++rock_edges;++lateral_neighbor;continue;}
            if(exterior_columns.contains(n)){++physical_edges;++lateral_neighbor;continue;}
            const auto witness=cert.physical_escape_columns.find({q.x,q.z});
            if(!prior_columns.contains(n)&&witness!=cert.physical_escape_columns.end()&&
               witness->second.revision==rev&&witness->second.cut_m<=q.y){
                // A previous upper band proved this actual exterior
                // column. Reconnect vertically to that known cut rather
                // than re-discovering its crest from an already wet bank.
                const Vec3 lower{q.x,witness->second.cut_m,q.z};
                const int count=std::max(1,static_cast<int>(std::ceil((q.y-lower.y)/0.025)));
                bool connected=true;
                for(int i=0;i<=count;++i){
                    const auto v=cache.at(lower+(q-lower)*(static_cast<double>(i)/count),rev,sdf);
                    if(!v)return pause();
                    if(*v<=g20_cut_margin){connected=false;break;}
                }
                if(connected){
                    exterior_columns.insert(n);++physical_edges;++lateral_neighbor;continue;
                }
            }
            if(cert.virtual_partition&&g20_tile_of(p)!=g20_tile_of(q)){
                // This is a virtual boundary, not a sill. Flow/merge
                // remains subject to reciprocal known wet sections.
                upper_faces.push_back({{p.x,p.y,p.z},{q.x,q.y,q.z},
                    base_top,base_top+depth});
                ++lateral_neighbor;continue;
            }
            const auto spill_crossing=g21_existing_spill_crossing(
                cert,p,q,layer,prior_columns,rev,sdf,cache);
            if(!spill_crossing)return pause();
            if(*spill_crossing){
                exterior_columns.insert(n);++physical_edges;++lateral_neighbor;continue;
            }
            // A new bank cell may be credited only if the lower band
            // contributed no positive certified volume at this position.
            // Reuse the exact G20 quadrature, not a radial wall or a
            // fabricated bottom. A previously owned column interrupted
            // by rock cannot reconnect above the obstruction.
            bool bank=false;
            if(!prior_columns.contains(n)){
                const Vec3 old{q.x,base_top-g20_cut_margin,q.z};
                const auto v=cache.at(old,rev,sdf);
                if(!v)return pause();
                if(*v<=g20_cut_margin)bank=true;
                else{
                    double old_volume=0;
                    const double old_depth=std::max(0.0,old.y-cert.capacity[cert.capacity.size()-2].head_m);
                    for(double dx:{-0.25,0.25})for(double dz:{-0.25,0.25}){
                        double clearance=*v;
                        for(double x:{-0.25,0.0,0.25})for(double z:{-0.25,0.0,0.25}){
                            const auto value=cache.at(old+Vec3{(dx+x)*spacing,0,(dz+z)*spacing},rev,sdf);
                            if(!value)return pause();
                            clearance=std::min(clearance,*value);
                        }
                        old_volume+=spacing*spacing*0.25*std::clamp(
                            clearance-g20_cut_margin,0.0,old_depth)*1000.0;
                    }
                    bank=old_volume<=1e-8;
                }
            }
            if(!bank&&!prior_columns.contains(n)){
                const auto enclosed=g21_enclosed_bank_notch(cert,layer,n,rev,sdf,cache);
                if(!enclosed)return pause();
                bank=*enclosed;
            }
            if(bank){
                lateral_escape=G21LateralEscapeWork{};enclosed_patch_cursor=0;
                // This is a geometric work limit, NOT a retained wall.
                // The unresolved band is never committed on exhaustion.
                if(layer.visited.size()>=layer.max_nodes){
                    // The watermark is a scheduling batch, not a
                    // hydraulic wall. Preserve the exact frontier and
                    // grant another bounded chunk on the next owner turn.
                    layer.max_nodes+=280;
                    state="PENDING_LATERAL_WORK_LIMIT";return false;
                }
                if(layer.visited.insert(n).second){
                    layer.parents.emplace(n,c);
                    lateral_queue.push_back(n);++lateral_columns;
                }
                ++lateral_neighbor;continue;
            }
            // A known-free lateral crossing into unowned lower space is
            // evidence against the old vertical-column-only assumption.
            // It needs a new physical escape or a separate retained
            // certificate; neither is inferred from an open air sample.
            escape_from=p;escape_to=q;
            if(!cert.spill_paths.empty()){
                if(lateral_escape.advance(cert,layer,c,n,rev,sdf,cache,depth<=0.021)){
                    auto mouth=*lateral_escape.proved;
                    const auto same_saddle=[&](const std::array<double,6>& edge){
                        return std::hypot((edge[0]+edge[3]-mouth.saddle[0]-mouth.saddle[3])*0.5,
                            (edge[2]+edge[5]-mouth.saddle[2]-mouth.saddle[5])*0.5)<1.25 &&
                            std::abs(edge[1]-mouth.saddle[1])<0.10;
                    };
                    // G20's local mouth grouping, after independent
                    // crest/route proof, not a proximity-only escape.
                    bool duplicate=false;
                    for(const auto& edge:cert.spill_edges)if(same_saddle(edge)){duplicate=true;break;}
                    for(const auto& old:new_mouths)if(same_saddle(old.saddle)){duplicate=true;break;}
                    if(!duplicate)new_mouths.push_back(std::move(mouth));
                    exterior_columns.insert(n);lateral_escape=G21LateralEscapeWork{};enclosed_patch_cursor=0;
                    ++physical_edges;++lateral_neighbor;continue;
                }
                if(!lateral_escape.exhausted){
                    state=cache.pending_unknown()?"PENDING_UNKNOWN":
                        cache.pending_budget()?"PENDING_BUDGET":"PENDING_LATERAL_ESCAPE_PROOF";
                    return false;
                }
            }
            if(smaller())return false;
            // The connected exterior search has finished, not merely
            // run out of ray attempts. Its complement may be a finite
            // bank patch rather than a downhill route. All cells must
            // have a real floor above the nominal sill; exclude already
            // certified escape columns, old interrupted columns, spill
            // paths and virtual tile crossings. Never backfill old
            // volume, nor accept a partially checked component.
            if(lateral_escape.exhausted&&lateral_escape.search_seeded&&
               !lateral_escape.search_queue.empty()&&
               lateral_escape.search_cursor==lateral_escape.search_queue.size()){
                const auto& patch=lateral_escape.search_queue;
                bool contained=true;
                for(std::size_t check=0;enclosed_patch_cursor<patch.size()&&check<32;++check){
                    const auto cell=patch[enclosed_patch_cursor];
                    const auto at=layer.world(cell);
                    if(prior_columns.contains(cell)||exterior_columns.contains(cell)||
                       (cert.virtual_partition&&g20_tile_of(p)!=g20_tile_of(at))||
                       cert.physical_escape_columns.contains({at.x,at.z})){
                        contained=false;break;
                    }
                    for(const auto& path:cert.spill_paths){
                        for(const auto& point:path)if(g21_same_xz(at,point,spacing*0.51)){
                            contained=false;break;
                        }
                        if(!contained)break;
                    }
                    if(!contained)break;
                    const auto floor=g20_column_floor(at,rev,sdf,cache);
                    if(!floor){
                        if(cache.pending_unknown()||cache.pending_budget())return pause();
                        contained=false;break;
                    }
                    if(*floor<=cert.spill_head_m+g20_cut_margin){contained=false;break;}
                    ++enclosed_patch_cursor;
                }
                if(contained){
                    if(enclosed_patch_cursor<patch.size()){
                        state="PENDING_ENCLOSED_PATCH_PROOF";return false;
                    }
                    if(layer.visited.size()+patch.size()>layer.max_nodes){
                        layer.max_nodes+=280;
                        state="PENDING_LATERAL_WORK_LIMIT";return false;
                    }
                    for(const auto cell:patch)if(layer.visited.insert(cell).second){
                        const auto parent=lateral_escape.search_parents.find(cell);
                        layer.parents.emplace(cell,parent==lateral_escape.search_parents.end()?c:parent->second);
                        lateral_queue.push_back(cell);++lateral_columns;
                    }
                    lateral_escape=G21LateralEscapeWork{};enclosed_patch_cursor=0;
                    ++lateral_neighbor;continue;
                }
            }
            // Finite search without a proved route cannot credit this band.
            state=cert.spill_paths.empty()?"PENDING_LATERAL_ESCAPE_OR_OWNER":
                "NO_PROVED_LATERAL_ESCAPE_OR_OWNER";
            blocked=true;return false;
        }
        if(lateral_cell||!lateral_queue.empty()){state="PENDING_LATERAL_WORK";return false;}
        if(!volume.advance(layer,0,rev,sdf,cache)){
            state=cache.pending_unknown()?"PENDING_UNKNOWN":cache.pending_budget()?"PENDING_BUDGET":"PENDING_VOLUME_WORK";
            return false;
        }
        if(volume.litres.empty()||std::floor(volume.litres.front()+1e-8)<1.0){
            // Retry a smaller numerical band before declaring no certified
            // space. The previous prefix is unchanged, not a solid wall.
            if(smaller())return false;
            state="NO_POSITIVE_UPPER_BAND";blocked=true;return false;
        }
        ready=true;state="EXTENSION_PROVED";
        return true;
    }
    DomainCertificate delta()const{
        require(ready,"unproved G21 surcharge delta");
        DomainCertificate band;
        band.bottom_m=base_top;band.top_m=base_top;
        band.capacity.push_back({base_top,base_capacity});
        volume.commit(layer,band);
        require(band.capacity.size()==2&&band.slices.size()==1,
                "surcharge must produce exactly one positive band");
        return band;
    }
    void commit(DomainCertificate& cert)const{
        require(ready&&cert.top_m==base_top&&cert.capacity.back().litres==base_capacity,
            "stale G21 surcharge proof");
        const double sill=cert.spill_head_m;
        const auto old_state=cert.state;
        const auto old_cells=cert.connected_cells;
        volume.commit(layer,cert);
        cert.spill_head_m=sill;cert.physical_sill=true;cert.open_boundary=true;
        cert.state=old_state;cert.connected_cells+=old_cells;
        cert.virtual_faces.insert(cert.virtual_faces.end(),upper_faces.begin(),upper_faces.end());
        for(const auto& c:exterior_columns){
            const auto q=layer.world(c);
            const auto key=std::make_pair(q.x,q.z);
            const auto found=cert.physical_escape_columns.find(key);
            if(found==cert.physical_escape_columns.end()||found->second.revision!=revision||
               q.y>found->second.cut_m)
                cert.physical_escape_columns.insert_or_assign(key,
                    sandbox::fluids::DomainPhysicalEscapeWitness{q.y,revision});
        }
        for(const auto& mouth:new_mouths){
            cert.spill_edges.push_back(mouth.saddle);
            cert.spill_exits.push_back(mouth.exit);
            cert.spill_paths.push_back(mouth.path);
        }
    }
    std::vector<G20PhysicalPath> appended_mouths(std::size_t first)const{
        auto result=new_mouths;
        for(auto& mouth:result)mouth.proof.candidate=first++;
        return result;
    }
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
    Litres capacity_litres=0;
    bool initialized=false,minimum_used=false,physical_sill=false,refined=false;
    std::string state="PENDING_CONNECTED_BED",seed_reason="not_selected";
    std::vector<CutReceipt> cuts;
};
struct G20RuntimeCertificate {
    G20Geometry geometry;
    G20BedCursor bed_cursor;
    BedProof bed;
    G20SpillWork spill;
    G21SurchargeWork surcharge;
    Vec3 seed{};
    bool selected=false,minimum_used=false,finite_ceiling=false;
    bool allow_local_partition=true;
    std::optional<Vec3> forced_tile_anchor;
    std::string seed_reason="not_selected",state="PENDING_CONNECTED_BED";
    std::uint64_t revision=0;
    std::size_t query_base=0,hit_base=0,own_queries=0,own_hits=0;
    double work_ms=0,started_sim_s=-1;
    void begin(double sim_s){if(started_sim_s<0)started_sim_s=sim_s;}
    G20Diagnostic diagnostic(const RevisionCache& cache) const {
        G20Diagnostic d;
        d.initialized=geometry.initialized;d.minimum_used=minimum_used;d.seed_reason=seed_reason;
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
        d.nodes=geometry.active_cm?geometry.trial.visited.size():geometry.closed.visited.size();
        d.queue=geometry.trial.queue.size();d.steps=geometry.active_cm?geometry.trial.steps:geometry.closed.steps;
        d.expansions=geometry.expansions;d.starts=geometry.trial_starts;
        d.frontier_expansions=geometry.frontier_expansions;d.attempts=geometry.search.attempts;
        (void)cache;
        d.queries=own_queries;d.cache_hits=own_hits;
        d.work_ms=work_ms;d.started_sim_s=started_sim_s;
        d.capacity_litres=geometry.retained.capacity.empty()?0:geometry.retained.capacity.back().litres;
        d.cuts=geometry.search.cuts;return d;
    }
    void rebind_revision(std::uint64_t rev){revision=rev;geometry.revision=rev;query_base=0;hit_base=0;}
    template<class Sampler>
    SurveyResult tracked(Vec3 witness,const RetentionHistory* history,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
        double recertify_top=std::numeric_limits<double>::quiet_NaN(),
        Litres recertify_volume=0){
        const auto start=std::chrono::steady_clock::now();
        const auto q=cache.queries(),h=cache.cache_hits();
        auto result=advance(witness,history,rev,sdf,cache,recertify_top,recertify_volume);
        own_queries+=cache.queries()>=q?cache.queries()-q:cache.queries();
        own_hits+=cache.cache_hits()>=h?cache.cache_hits()-h:cache.cache_hits();
        work_ms+=std::chrono::duration<double,std::milli>(
            std::chrono::steady_clock::now()-start).count();
        return result;
    }
    template<class Sampler>
    SurveyResult advance(Vec3 witness,const RetentionHistory* history,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
        double recertify_top=std::numeric_limits<double>::quiet_NaN(),
        Litres recertify_volume=0){
        SurveyResult out;out.revision=rev;out.spacing_m=g20_horizontal_spacing;
        if(selected && revision!=rev)*this=G20RuntimeCertificate{};
        if(!selected){
            seed=witness;revision=rev;query_base=cache.queries();hit_base=cache.cache_hits();
            seed_reason="current_witness";
            // An explicitly reanchored tile uses the proved current seed.
            // Historical minima cannot pull it back across the tile face.
            if(history && !forced_tile_anchor){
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
            if(spill.advance(geometry,rev,sdf,cache)){
                // Revision repair must also reprove already-owned surcharge,
                // never truncate its volume to the first certified spill top.
                const auto needs_repair=[&](){
                    return (std::isfinite(recertify_top)&&geometry.retained.top_m<recertify_top-0.005)||
                        geometry.retained.capacity.back().litres<recertify_volume;
                };
                if(needs_repair()){
                    if(surcharge.advance(geometry.retained,geometry.closed.anchor,
                            geometry.closed.spacing,rev,sdf,cache)){
                        auto mouths=surcharge.appended_mouths(geometry.retained.spill_edges.size());
                        surcharge.commit(geometry.retained);
                        geometry.certified_mouths.insert(geometry.certified_mouths.end(),mouths.begin(),mouths.end());
                        surcharge=G21SurchargeWork{};
                        if(!needs_repair())
                            return finish("SPILL_CERTIFIED");
                        return finish("PENDING_G21_REMAP_SURCHARGE");
                    }
                    if(surcharge.blocked)return finish("SPILL_CERTIFIED");
                    return finish(surcharge.state);
                }
                return finish("SPILL_CERTIFIED");
            }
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
        const auto verdict=geometry.advance(rev,sdf,cache);
        if(verdict==CutVerdict::Closed || verdict==CutVerdict::LocalPartition){
            bool new_nodes=false;
            for(const auto& c:geometry.closed.visited)
                if(static_cast<std::size_t>(c.y)>=old_levels){new_nodes=true;break;}
            if(!new_nodes && old_levels>0 && geometry.retained.capacity.size()>=2){
                finite_ceiling=true;geometry.retained.state="domain_bounded_closed";
                return finish("CLOSED");
            }
            return finish("PENDING_G20_DEMAND");
        }
        if(verdict==CutVerdict::PhysicalOpen)return finish("PENDING_G20_BRACKET");
        if(cache.pending_budget())return finish("PENDING_BUDGET");
        return finish(g20_verdict_name(verdict));
    }
};
} // namespace sandbox::rpl::r14
