#pragma once
// G20.2 geometry only: a revisioned connected air graph at independent XZ/Y
// resolution. No voxel owns liquid. The frontier is NOT a hydraulic boundary.
// Closed prefixes and interrupted edge cursors survive demand and CPU pauses.
#include "rpl3_adaptive_certificate.hpp"
#include "g20_vertical_search.hpp"
#include "rpl3_temporal_retention.hpp"
#include <deque>
#include <set>
#include <map>

namespace sandbox::rpl::r14 {
using sandbox::fluids::DomainCell;
using sandbox::fluids::DomainFootprint;

inline bool g20_same_cell(DomainCell a,DomainCell b){
    return a.x==b.x && a.y==b.y && a.z==b.z;
}
inline constexpr double g20_cut_margin=0.001;
inline constexpr double g20_horizontal_spacing=0.375;

// Revalidate the temporal minimum and the current contact at the same SDF
// revision. A blocked or missing connecting path falls back to the current
// parcel; it must never re-anchor ownership in a detached cave.
template<class Sampler>
std::optional<Vec3> g20_connected_minimum(const RetentionHistory& h,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
    if(!h.valid || !h.current_known || !h.current_floor ||
       h.revision!=rev || !h.minimum.finite() || !h.current.finite())
        return std::nullopt;
    auto a=h.minimum,b=h.current;
    for(Vec3 p:{a,b}){
        const auto lo=cache.at(p-Vec3{0,0.006,0},rev,sdf);
        const auto hi=cache.at(p+Vec3{0,0.006,0},rev,sdf);
        if(!lo || !hi || *lo>0.0 || *hi<=0.0)return std::nullopt;
    }
    // Try several known-free elevations, including a shallow wet path.
    // No inference from two matching XZ footprints or a shared region key.
    for(double rise:{0.025,0.075}){
        const double y=std::max(a.y,b.y)+rise;
        Vec3 from{a.x,y,a.z},to{b.x,y,b.z};
        const double length=(to-from).norm();
        if(length>12.0)continue;
        bool free=true;
        auto line=[&](Vec3 p,Vec3 q){
            const int n=std::max(1,static_cast<int>(std::ceil((q-p).norm()/0.04)));
            for(int i=0;i<=n;++i){
                const auto v=cache.at(p+(q-p)*(static_cast<double>(i)/n),rev,sdf);
                if(!v || *v<=g20_cut_margin)return false;
            }
            return true;
        };
        free=line(a+Vec3{0,0.006,0},from) && line(from,to) &&
             line(to,b+Vec3{0,0.006,0});
        if(free)return a;
        if(cache.pending_budget() || cache.pending_unknown())return std::nullopt;
    }
    return std::nullopt;
}

// Local bed along a *known connected* air column. The last few millimetres
// are a numerical bracket, not a promise of terrain physical resolution.
template<class Sampler>
std::optional<double> g20_column_floor(Vec3 high,std::uint64_t rev,
        Sampler&& sdf,RevisionCache& cache,double depth=4.0){
    auto v=cache.at(high,rev,sdf);
    if(!v || *v<=g20_cut_margin)return std::nullopt;
    const double limit=high.y-depth;
    while(high.y>limit+1e-8){
        Vec3 low=high;
        low.y-=std::min(high.y-limit,std::clamp(*v*0.8,0.005,0.08));
        auto w=cache.at(low,rev,sdf);
        if(!w)return std::nullopt;
        if(*w<=0.0){
            for(int k=0;k<8 && high.y-low.y>0.0005;++k){
                const Vec3 mid=(high+low)*0.5;
                const auto m=cache.at(mid,rev,sdf);
                if(!m)return std::nullopt;
                if(*m>0)high=mid;else low=mid;
            }
            return high.y; // known-free upper endpoint of the floor bracket
        }
        high=low;v=w;
    }
    return std::nullopt;
}

struct G20Flood {
    Vec3 anchor{};
    double bottom=0,spacing=g20_horizontal_spacing;
    int radius=12;
    std::size_t max_nodes=32768,steps=0;
    std::vector<int> levels; // top of each vertical integration band in cm
    std::set<DomainCell> visited;
    std::map<DomainCell,DomainCell> parents;
    std::deque<DomainCell> queue;
    std::optional<DomainCell> cursor;
    int neighbor=0,edge_probe=0;
    std::vector<std::pair<DomainCell,DomainCell>> frontier;
    bool seed_done=false,done=false;
    Vec3 world(DomainCell c) const{
        return {anchor.x+c.x*spacing,
            bottom+static_cast<double>(levels.at(static_cast<std::size_t>(c.y)))*0.01-g20_cut_margin,
            anchor.z+c.z*spacing};
    }
    void extend(int target){
        const int old=levels.empty()?0:levels.back();
        if(target<=old)throw std::logic_error("non-increasing G20 trial");
        const int previous_count=static_cast<int>(levels.size());
        for(int cm=old;cm<target;){
            const int gap=cm<10?5:10;
            cm=std::min(target,cm+gap);levels.push_back(cm);
        }
        // Preserve the complete previous flood. Only its former top layer
        // needs new vertical edges; new nodes may then reach lower cavities.
        for(const auto& c:visited)
            if(c.y==previous_count-1)queue.push_back(c);
        cursor.reset();neighbor=0;edge_probe=0;done=false;frontier.clear();
    }
    void expand(int next_radius){
        radius=next_radius;
        for(const auto& [from,to]:frontier)
            if(visited.insert(to).second){parents.emplace(to,from);queue.push_back(to);}
        frontier.clear();done=false;
    }
    template<class Sampler>
    bool advance(std::uint64_t rev,Sampler&& sdf,RevisionCache& cache,
                 std::size_t work=280){
        if(done)return true;
        if(!seed_done){
            const DomainCell seed{0,0,0};
            const auto s=cache.at(world(seed),rev,sdf);
            if(!s || *s<=g20_cut_margin)return false;
            visited.insert(seed);queue.push_back(seed);seed_done=true;
        }
        constexpr std::array<DomainCell,6> directions={
            DomainCell{1,0,0},DomainCell{-1,0,0},DomainCell{0,0,1},
            DomainCell{0,0,-1},DomainCell{0,1,0},DomainCell{0,-1,0}};
        std::size_t performed=0;
        while(performed<work){
            if(!cursor){
                if(queue.empty()){done=true;return true;}
                cursor=queue.front();queue.pop_front();neighbor=0;edge_probe=0;
            }
            if(visited.size()>max_nodes)return false;
            if(neighbor>=6){cursor.reset();++steps;++performed;continue;}
            const auto c=*cursor,d=directions[static_cast<std::size_t>(neighbor)];
            const DomainCell n{c.x+d.x,c.y+d.y,c.z+d.z};
            if(n.y<0 || n.y>=static_cast<int>(levels.size()) || visited.contains(n)){
                ++neighbor;edge_probe=0;continue;
            }
            const auto p=world(c),q=world(n);
            const auto end=cache.at(q,rev,sdf);
            if(!end)return false;
            if(*end<=g20_cut_margin){++neighbor;edge_probe=0;continue;}
            const int count=std::max(1,static_cast<int>(std::ceil(
                (q-p).norm()/(n.y==c.y?0.0625:0.025))));
            bool blocked=false;
            for(int i=std::max(1,edge_probe);i<count;++i){
                const auto v=cache.at(p+(q-p)*(static_cast<double>(i)/count),rev,sdf);
                if(!v){edge_probe=i;return false;}
                if(*v<=g20_cut_margin){blocked=true;break;}
            }
            if(!blocked){
                if(std::abs(n.x)>radius || std::abs(n.z)>radius)
                    frontier.emplace_back(c,n);
                else if(visited.insert(n).second){
                    parents.emplace(n,c);queue.push_back(n);
                }
            }
            ++neighbor;edge_probe=0;
        }
        return false;
    }
    std::vector<Vec3> path(std::pair<DomainCell,DomainCell> edge)const{
        std::vector<Vec3> result{world(edge.second)};
        DomainCell at=edge.first;
        while(true){
            result.push_back(world(at));
            const auto prev=parents.find(at);
            if(prev==parents.end())break;
            at=prev->second;
            if(result.size()>max_nodes)return {};
        }
        std::reverse(result.begin(),result.end());
        return result;
    }
};

struct G20PhysicalPath {
    SillProof proof;
    std::vector<std::array<double,3>> path;
    std::array<double,6> saddle{},exit{};
};

struct G20Exterior {
    std::size_t index=0,point=0;
    double crest=-std::numeric_limits<double>::infinity();
    std::size_t crest_index=0;
    std::vector<double> beds;
    std::vector<Vec3> path;
    void reset_candidate(){point=0;crest=-std::numeric_limits<double>::infinity();
        crest_index=0;beds.clear();path.clear();}
};

inline CutVerdict g20_debt(const RevisionCache& cache){
    return cache.pending_unknown()?CutVerdict::Unknown:CutVerdict::CpuDebt;
}

// Physical-open evidence requires a rock rise on a connected route AND
// a measured downhill exterior. A rectangle crossing alone never narrows
// the bracket. All route points are at or below this trial cut.
template<class Sampler>
std::optional<G20PhysicalPath> g20_exterior(G20Flood& flood,G20Exterior& work,
        std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
    const std::size_t candidate_end=std::min(flood.frontier.size(),work.index+4);
    while(work.index<candidate_end){
        if(work.path.empty()){
            auto route=flood.path(flood.frontier[work.index]);
            if(route.size()<2){++work.index;continue;}
            const double y=route.back().y;
            for(auto p:route){
                p.y=y;
                if(work.path.empty()||(p-work.path.back()).norm()>0.0001)
                    work.path.push_back(p);
            }
            if(work.path.size()<2){++work.index;work.reset_candidate();continue;}
            const Vec3 dir=unit(work.path.back()-work.path[work.path.size()-2]);
            const Vec3 end=work.path.back();
            for(double d:{0.375,0.75,1.5})work.path.push_back(end+dir*d);
        }
        bool rejected=false;
        const std::size_t exterior_start=work.path.size()-3;
        for(;work.point<work.path.size();++work.point){
            const Vec3 p=work.path[work.point];
            const Vec3 a=work.point?work.path[work.point-1]:p;
            const int n=std::max(1,static_cast<int>(std::ceil((p-a).norm()/0.0625)));
            for(int j=0;j<=n;++j){
                const auto v=cache.at(a+(p-a)*(static_cast<double>(j)/n),rev,sdf);
                if(!v)return std::nullopt;
                if(*v<=g20_cut_margin){rejected=true;break;}
            }
            if(rejected)break;
            const auto floor=g20_column_floor(p,rev,sdf,cache);
            if(!floor){
                if(cache.pending_budget()||cache.pending_unknown())return std::nullopt;
                rejected=true;break;
            }
            work.beds.push_back(*floor);
            if(work.point<exterior_start && *floor>work.crest){
                work.crest=*floor;work.crest_index=work.point;
            }
        }
        if(!rejected && work.point==work.path.size() &&
           work.crest_index>0 && work.crest_index+1<exterior_start &&
           work.crest>flood.bottom+0.004 &&
           work.crest-work.beds[work.beds.size()-1]>=0.05 &&
           work.crest-work.beds[work.beds.size()-2]>=0.05){
            G20PhysicalPath result;
            auto& p=result.proof;
            p.accepted=true;p.reason="G20_SDF_CONNECTED_EXTERNAL_DROP";
            p.sill_m=work.crest;p.drop_m=work.crest-work.beds.back();
            p.bed_m=work.beds;p.profile_length_m=1.5;
            const auto from=work.path[work.crest_index-1];
            const auto to=work.path[work.crest_index];
            const auto last_in=work.path[exterior_start-2];
            const auto last_out=work.path[exterior_start-1];
            result.saddle={from.x,from.y,from.z,to.x,to.y,to.z};
            result.exit={last_in.x,last_in.y,last_in.z,last_out.x,last_out.y,last_out.z};
            p.departure_x=from.x;p.departure_z=from.z;
            p.exit_x=last_out.x;p.exit_z=last_out.z;
            for(std::size_t i=0;i<exterior_start;++i){
                const auto at=work.path[i];result.path.push_back({at.x,at.y,at.z});
                p.clearance_m.push_back(at.y-work.beds[i]);
            }
            return result;
        }
        ++work.index;work.reset_candidate();
    }
    return std::nullopt;
}

// Incremental conservative sampled C(h). Each new band contributes only
// its measured connected columns. Four inset quadrants and the centre
// must be known free at the upper sample; the minimum SDF clearance limits
// the vertical extent counted. This is discretized geometry, not cm-accurate
// physical terrain. No reached exterior air enters capacity.
struct G20VolumeCursor {
    std::vector<DomainCell> cells;
    std::size_t next=0;
    std::vector<double> litres;
    std::vector<DomainFootprint> footprints;
    int old_levels=0;
    bool prepared=false;
    template<class Sampler>
    bool advance(const G20Flood& flood,int prefix,std::uint64_t rev,
                 Sampler&& sdf,RevisionCache& cache,std::size_t budget=280){
        if(!prepared){
            old_levels=prefix;prepared=true;
            for(const auto& c:flood.visited)
                if(c.y>=prefix)cells.push_back(c);
            litres.resize(flood.levels.size(),0.0);
            footprints.resize(flood.levels.size());
        }
        for(std::size_t count=0;next<cells.size()&&count<budget;++count){
            const auto c=cells[next];const Vec3 p=flood.world(c);
            const auto level=static_cast<std::size_t>(c.y);
            const double low=flood.bottom+(level?flood.levels[level-1]:0)*0.01;
            const double depth=std::max(0.0,p.y-low);
            const double s=flood.spacing;
            double volume=0;
            const auto center=cache.at(p,rev,sdf);
            if(!center)return false;
            for(double dx:{-0.25,0.25})for(double dz:{-0.25,0.25}){
                const auto q=p+Vec3{dx*s,0,dz*s};
                double clearance=*center;
                // Include quadrant centre and its four corners. No unknown
                // or solid sample is counted as interior volume.
                for(double x:{-0.25,0.0,0.25})for(double z:{-0.25,0.0,0.25}){
                    const auto v=cache.at(q+Vec3{x*s,0,z*s},rev,sdf);
                    if(!v)return false;
                    clearance=std::min(clearance,*v);
                }
                volume+=s*s*0.25*std::clamp(clearance-g20_cut_margin,0.0,depth)*1000.0;
            }
            litres[level]+=volume;
            if(volume>0.0)footprints[level].centers_xz.emplace_back(p.x,p.z);
            ++next;
        }
        return next==cells.size();
    }
    void commit(const G20Flood& flood,DomainCertificate& cert)const{
        for(std::size_t i=static_cast<std::size_t>(old_levels);i<litres.size();++i){
            const auto increment=static_cast<sandbox::fluids::Litres>(std::floor(litres[i]+1e-8));
            if(increment<=0)continue;
            const double head=flood.bottom+flood.levels[i]*0.01;
            const auto sum=sandbox::fluids::checked_sum(cert.capacity.back().litres,increment);
            auto footprint=footprints[i];
            footprint.head=head;footprint.connected_volume=sum;
            cert.capacity.push_back({head,sum});
            cert.slices.push_back(std::move(footprint));
        }
        cert.connected_cells=flood.visited.size();
        cert.top_m=cert.capacity.back().head_m;cert.spill_head_m=cert.top_m;
        cert.state="r14_retained_pending";
        cert.open_boundary=false;cert.physical_sill=false;
    }
};

struct G20Geometry {
    VerticalSearch search;
    G20Flood closed,trial;
    G20Exterior exterior;
    G20VolumeCursor volume;
    DomainCertificate retained;
    std::optional<G20PhysicalPath> opening;
    std::uint64_t revision=0;
    int active_cm=0;
    std::size_t expansions=0,trial_starts=0,frontier_expansions=0;
    bool initialized=false;
    CutVerdict last=CutVerdict::CpuDebt;
    void initialize(Vec3 anchor,double floor,std::uint64_t rev,double spacing=g20_horizontal_spacing){
        *this=G20Geometry{};initialized=true;revision=rev;
        closed.anchor=anchor;closed.bottom=floor;closed.spacing=spacing;
        retained.bottom_m=floor;retained.top_m=floor;retained.spill_head_m=floor;
        retained.capacity.push_back({floor,0});
    }
    // Exactly one completed cut per call. A caller with a cold owner must
    // not invoke this routine again unless capacity is demanded.
    template<class Sampler>
    CutVerdict advance(std::uint64_t rev,Sampler&& sdf,RevisionCache& cache){
        if(!initialized || revision!=rev || search.refined())
            throw std::logic_error("invalid G20 survey lifecycle");
        if(active_cm!=search.target_cm){
            trial=closed;active_cm=search.target_cm;trial.extend(active_cm);
            exterior=G20Exterior{};volume=G20VolumeCursor{};++trial_starts;
        }
        const auto pause=[&](CutVerdict v){
            last=v;search.observe(v);return v;
        };
        const bool flooded=trial.advance(rev,sdf,cache);
        if(!trial.frontier.empty()){
            auto proved=g20_exterior(trial,exterior,rev,sdf,cache);
            if(proved){
                opening=std::move(proved);
                last=CutVerdict::PhysicalOpen;search.observe(last);active_cm=0;
                return last;
            }
            if(cache.pending_budget()||cache.pending_unknown() ||
               exterior.index<trial.frontier.size() || !flooded)
                return pause(g20_debt(cache));
            if(trial.radius<64){
                const int next=trial.radius<18?18:trial.radius<24?24:
                    trial.radius<32?32:trial.radius<48?48:64;
                trial.expand(next);exterior=G20Exterior{};++frontier_expansions;
            }
            return pause(CutVerdict::Frontier);
        }
        if(!flooded)return pause(g20_debt(cache));
        if(retained.capacity.size()+trial.levels.size()-closed.levels.size()>256)
            return pause(CutVerdict::CpuDebt);
        if(!volume.advance(trial,static_cast<int>(closed.levels.size()),rev,sdf,cache))
            return pause(g20_debt(cache));
        const auto before=retained.capacity.back().litres;
        volume.commit(trial,retained);
        if(before>0 && retained.capacity.back().litres>before)++expansions;
        closed=std::move(trial);last=CutVerdict::Closed;
        search.observe(last);active_cm=0;
        return last;
    }
};
} // namespace sandbox::rpl::r14
