#pragma once
// RPL3-R14: bounded, revisioned, resumable connected-domain certificate.
// A work horizon is NEVER terrain. This stores no water and is isolated
// from the ED-DFL domain search. Every resumed edge is re-probed only if
// its authoritative SDF is missing or its map entry was evicted.
#include "dfl4_domain.hpp"
#include <array>
#include <deque>
#include <map>
#include <set>
#include <vector>
#include <numeric>
#include <algorithm>
#include <optional>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

namespace sandbox::fluids {
struct R14IncrementalDomain {
    enum class Phase {Seed,Flood,Sills,Integrate,Ready};
    std::uint64_t revision=0;
    double anchor_x=0,anchor_z=0,bottom=0,upper=0,spacing=0,wet_head=0;
    int radius=0,levels=0,layer=0;
    std::size_t max_cells=0,steps_total=0,resumes=0,completed_layers=0;
    Phase phase=Phase::Seed;
    DomainCertificate cert;
    std::vector<double> candidate_sills;
    std::string pending="PENDING_GEOMETRY";
    bool configured=false,breached=false,ready=false;
    std::deque<DomainCell> queue;
    std::set<DomainCell> visited;
    std::map<DomainCell,DomainCell> predecessor;
    std::map<DomainCell,double> known_cells;
    std::vector<std::pair<DomainCell,DomainCell>> frontier;
    std::optional<DomainCell> cursor;
    int neighbor=0;
    std::size_t sill_index=0;
    std::array<DomainCell,6> adjacent={
        DomainCell{1,0,0},DomainCell{-1,0,0},
        DomainCell{0,0,1},DomainCell{0,0,-1},
        DomainCell{0,1,0},DomainCell{0,-1,0}
    };

    void reset(std::uint64_t rev,double x,double z,double floor,double top,
               double step,int r,std::size_t cells,double head) {
        *this=R14IncrementalDomain{};
        configured=true;revision=rev;anchor_x=x;anchor_z=z;
        bottom=floor;upper=top;spacing=step;wet_head=head;
        radius=r;max_cells=cells;
        levels=std::min(24,static_cast<int>(
            std::ceil((upper-bottom)/spacing-1e-9)));
        cert.bottom_m=bottom;cert.top_m=upper;cert.spill_head_m=upper;
        cert.capacity.push_back({bottom,0});
    }
    bool same(std::uint64_t rev,double x,double z,double floor,double top,
              double step)const{
        const auto close=[](double a,double b){return std::abs(a-b)<1e-6;};
        return configured && rev==revision &&
               close(x,anchor_x)&&close(z,anchor_z)&&
               close(floor,bottom)&&close(top,upper)&&
               close(step,spacing);
    }
    // A truncated fine-level CLOSED proof means "closed up to this
    // requested elevation", NOT a globally closed basin. Raising its upper
    // elevation can continue from the next layer while retaining every
    // previously SDF-certified slice. Reset only if the lattice, geometry,
    // revision or a partial top-cell boundary changes.
    bool extend_upper(double new_top,int requested_radius,
                      std::size_t new_cells){
        if(!ready || phase!=Phase::Ready || cert.open_boundary ||
           cert.state!="domain_bounded_closed" ||
           new_top<=upper+1e-7)return false;
        const double old_count=(upper-bottom)/spacing;
        const double new_count=(new_top-bottom)/spacing;
        if(std::abs(old_count-std::round(old_count))>1e-6 ||
           std::abs(new_count-std::round(new_count))>1e-6 ||
           new_count>24.0+1e-6)return false;
        const int target=static_cast<int>(std::llround(new_count));
        if(target<=levels || layer+1!=levels)return false;
        upper=new_top;levels=target;
        radius=std::max(radius,requested_radius);
        max_cells=std::max(max_cells,new_cells);
        cert.spill_head_m=new_top; // an unproved work horizon, NOT a sill
        cert.state="domain_extending_retained_prefix";
        ready=false;
        next_layer();
        pending="PENDING_EXPANDED_UPPER";
        return true;
    }
    void prepare(std::uint64_t rev,double x,double z,double floor,double top,
                 double step,int r,std::size_t cells,double head){
        if(!same(rev,x,z,floor,top,step)){
            const auto close=[](double a,double b){
                return std::abs(a-b)<1e-6;
            };
            if(configured && revision==rev &&
               close(x,anchor_x)&&close(z,anchor_z)&&
               close(floor,bottom)&&close(step,spacing) &&
               extend_upper(top,r,cells))return;
            reset(rev,x,z,floor,top,step,r,cells,head);return;
        }
        if(r>radius)expand(r,cells);
    }
    std::array<double,3> world(DomainCell c)const{
        const double rem=std::clamp(
            upper-(bottom+spacing*(levels-1)),0.0,spacing);
        return {anchor_x+spacing*c.x,
                bottom+spacing*c.y+(c.y==levels-1?rem:spacing)*0.5,
                anchor_z+spacing*c.z};
    }
    void expand(int new_radius,std::size_t new_max_cells){
        if(new_radius<=radius)return;
        radius=new_radius;max_cells=new_max_cells;
        // The air section on the previous rectangular horizon was already
        // measured and midpoint-certified. Promote only those frontier
        // vertices, retaining every interior visited cell and predecessor.
        if(phase==Phase::Ready && cert.open_boundary && layer<levels){
            // Reconsider the breached top layer at the larger physical
            // window. Its old volume MUST NOT be counted twice.
            if(!cert.slices.empty() &&
               std::abs(cert.slices.back().head-height())<1e-8 &&
               cert.capacity.size()>1){
                cert.slices.pop_back();cert.capacity.pop_back();
            }
            cert.wet_connected_cells.clear();
            for(const auto& edge:frontier){
                if(visited.insert(edge.second).second){
                    predecessor.emplace(edge.second,edge.first);
                    queue.push_back(edge.second);
                }
            }
            frontier.clear();cursor.reset();neighbor=0;
            candidate_sills.clear();
            cert.spill_edges.clear();cert.spill_exits.clear();
            cert.spill_paths.clear();cert.spill_frontier.clear();
            cert.physical_sill=false;cert.open_boundary=false;
            // The breached top slice is not a bounded physical volume.
            // It was not integrated until after outlet resolution.
            breached=false;phase=Phase::Flood;ready=false;
            pending="PENDING_EXPANDED_FRONT";
        }
    }
    void next_layer(){
        ++layer;++completed_layers;
        visited.clear();predecessor.clear();known_cells.clear();
        queue.clear();frontier.clear();cursor.reset();neighbor=0;
        sill_index=0;breached=false;candidate_sills.clear();
        phase=Phase::Seed;
    }
    double height()const{
        return std::min(upper,bottom+spacing*(layer+1));
    }
    // The return value is true ONLY on a completed finite SDF survey.
    // If the SDF is UNKNOWN or the per-frame budget expires, the in-flight
    // queue, frontier, visited index and node+neighbor cursor stay intact.
    template<class Sampler,class Cut>
    bool advance(Sampler&& sampler,Cut&& source_cut,
                 std::size_t work_budget=320){
        if(ready)return true;
        ++resumes;
        const auto valid=[&](DomainCell cell,double& value)->bool{
            const auto it=known_cells.find(cell);
            if(it!=known_cells.end()){value=it->second;return true;}
            const auto p=world(cell);++cert.sdf_probes;
            if(!sampler(p[0],p[1],p[2],value))return false;
            known_cells.emplace(cell,value);
            return true;
        };
        const auto point_known=[&](double x,double y,double z,
                                   double& value)->bool{
            ++cert.sdf_probes;return sampler(x,y,z,value);
        };
        std::size_t work=0;
        while(work<work_budget){
            if(phase==Phase::Seed){
                DomainCell seed{0,0,0};
                double v=0;
                if(!valid(seed,v)){
                    pending="PENDING_SDF";return false;
                }
                if(v<=0.16){
                    pending="PENDING_SEED_SOLID";
                    cert.state="domain_seed_solid";ready=true;
                    phase=Phase::Ready;return true;
                }
                visited.insert(seed);queue.push_back(seed);
                phase=Phase::Flood;
            }else if(phase==Phase::Flood){
                if(!cursor){
                    if(queue.empty()){
                        if(breached && layer==0){
                            cert.open_boundary=true;
                            cert.state="domain_unbounded_at_floor";
                            ready=true;phase=Phase::Ready;
                            return true; // Open flowing corridor, not a basin
                        }
                        phase=breached?Phase::Sills:Phase::Integrate;
                        continue;
                    }
                    cursor=queue.front();queue.pop_front();neighbor=0;
                }
                if(visited.size()>max_cells){
                    pending="PENDING_DOMAIN_BUDGET";
                    cert.state="domain_work_budget";
                    return false;
                }
                if(neighbor>=6){
                    cursor.reset();++work;++steps_total;continue;
                }
                const auto node=*cursor;
                const auto delta=adjacent[neighbor];
                const DomainCell next{node.x+delta.x,
                    node.y+delta.y,node.z+delta.z};
                if(next.y<0||next.y>layer || visited.contains(next)){
                    ++neighbor;continue;
                }
                const auto p=world(node),q=world(next);
                if(source_cut(q[0],q[1],q[2])){
                    cert.source_aperture=true;++neighbor;continue;
                }
                double v=0;
                if(!valid(next,v)){
                    pending="PENDING_SDF";return false;
                }
                if(v<=0.16){++neighbor;continue;}
                double middle=0;
                if(!point_known((p[0]+q[0])*0.5,
                                (p[1]+q[1])*0.5,
                                (p[2]+q[2])*0.5,middle)){
                    pending="PENDING_SDF";return false;
                }
                if(middle<=0.16){++neighbor;continue;}
                if(std::abs(next.x)>radius || std::abs(next.z)>radius){
                    breached=true;
                    // Preserve all horizon interfaces for later expansion,
                    // not only the first 64 overflow candidates.
                    frontier.emplace_back(node,next);
                }else{
                    visited.insert(next);predecessor.emplace(next,node);
                    queue.push_back(next);
                }
                ++neighbor;
            }else if(phase==Phase::Sills){
                if(sill_index>=frontier.size()){
                    if(candidate_sills.empty()){
                        phase=Phase::Integrate;continue;
                    }
                    std::vector<std::size_t> priority(candidate_sills.size());
                    std::iota(priority.begin(),priority.end(),0);
                    std::stable_sort(priority.begin(),priority.end(),
                        [&](std::size_t a,std::size_t b){
                            return candidate_sills[a]<candidate_sills[b];
                        });
                    const auto crests=candidate_sills;
                    const auto edges=std::move(cert.spill_edges);
                    const auto exits=std::move(cert.spill_exits);
                    const auto paths=std::move(cert.spill_paths);
                    candidate_sills.clear();
                    for(const auto i:priority){
                        if(candidate_sills.size()>=64)break;
                        candidate_sills.push_back(crests[i]);
                        cert.spill_edges.push_back(edges[i]);
                        cert.spill_exits.push_back(exits[i]);
                        cert.spill_paths.push_back(paths[i]);
                        const auto& e=edges[i];
                        cert.spill_frontier.push_back({
                            (e[0]+e[3])*0.5,(e[1]+e[4])*0.5,
                            (e[2]+e[5])*0.5});
                    }
                    cert.physical_sill=!candidate_sills.empty();
                    if(cert.physical_sill)
                        cert.spill_head_m=candidate_sills.front();
                    phase=Phase::Integrate;
                    continue;
                }
                const auto [inside,outside]=frontier[sill_index];
                std::vector<DomainCell> chain{inside};
                DomainCell current=inside;
                const DomainCell seed{0,0,0};
                while(!(current.x==seed.x && current.y==seed.y &&
                        current.z==seed.z)){
                    const auto prev=predecessor.find(current);
                    if(prev==predecessor.end() || chain.size()>max_cells+1)
                        break;
                    current=prev->second;
                    chain.push_back(current);
                }
                std::reverse(chain.begin(),chain.end());
                chain.push_back(outside);
                double max_sill=-std::numeric_limits<double>::infinity();
                std::array<double,6> saddle{};
                bool unfinished=false;
                for(std::size_t k=1;k<chain.size();++k){
                    if(chain[k].y!=chain[k-1].y)continue;
                    const auto before=world(chain[k-1]);
                    const auto after=world(chain[k]);
                    const double below=before[1]-spacing;
                    double left=0,right=0,above=0;
                    if(!point_known(before[0],below,before[2],left) ||
                       !point_known(after[0],below,after[2],right) ||
                       !point_known(after[0],after[1],after[2],above)){
                        unfinished=true;break;
                    }
                    if(left<=0.16 || right>0.16 || above<=0.16)
                        continue;
                    const double div=above-right;
                    if(div<=1e-9)continue;
                    const double crest=std::clamp(
                        below+spacing*(-right/div),below,after[1])+0.10;
                    if(crest>max_sill){
                        max_sill=crest;
                        saddle={before[0],before[1],before[2],
                                after[0],after[1],after[2]};
                    }
                }
                if(unfinished){
                    pending="PENDING_SILL_SDF";return false;
                }
                if(std::isfinite(max_sill) && candidate_sills.size()<64){
                    const auto from=world(inside),to=world(outside);
                    cert.spill_edges.push_back(saddle);
                    cert.spill_exits.push_back({
                        from[0],from[1],from[2],to[0],to[1],to[2]});
                    std::vector<std::array<double,3>> path;
                    path.reserve(chain.size());
                    for(const auto& cell:chain)path.push_back(world(cell));
                    cert.spill_paths.push_back(std::move(path));
                    candidate_sills.push_back(max_sill);
                }
                ++sill_index;++work;++steps_total;
            }else if(phase==Phase::Integrate){
                const auto fraction=std::clamp(
                    upper-(bottom+spacing*(levels-1)),0.0,spacing)/spacing;
                const auto full_voxel=static_cast<Litres>(
                    std::llround(spacing*spacing*spacing*1000.0));
                Litres litres=0;
                DomainFootprint footprint;footprint.head=height();
                for(const auto& cell:visited){
                    const double v=known_cells.at(cell);
                    const double weight=std::clamp(
                        0.5+v/(spacing*1.3),0.0,1.0);
                    const double scale=(cell.y==levels-1)?fraction:1.0;
                    litres=checked_sum(litres,static_cast<Litres>(
                        std::llround(full_voxel*weight*scale)));
                    if(cell.y==layer&&v>0.16){
                        const auto p=world(cell);
                        footprint.centers_xz.emplace_back(p[0],p[2]);
                    }
                }
                cert.connected_cells=std::max(cert.connected_cells,
                                              visited.size());
                if(height()<=wet_head+spacing*0.35){
                    cert.wet_connected_cells.assign(visited.begin(),
                                                    visited.end());
                    cert.wet_survey_top_m=height();
                }
                if(litres>cert.capacity.back().litres){
                    cert.capacity.push_back({height(),litres});
                    footprint.connected_volume=litres;
                    cert.slices.push_back(std::move(footprint));
                }
                if(breached){
                    cert.open_boundary=true;
                    cert.state=cert.physical_sill?
                        "domain_spill_known":"domain_horizon_without_physical_sill";
                    if(cert.capacity.size()>=2)
                        cert.top_m=cert.capacity.back().head_m;
                    phase=Phase::Ready;ready=true;return true;
                }
                if(layer+1>=levels){
                    cert.state=cert.capacity.size()<2?
                        "domain_zero_capacity":"domain_bounded_closed";
                    if(cert.capacity.size()>=2)
                        cert.top_m=cert.capacity.back().head_m;
                    phase=Phase::Ready;ready=true;return true;
                }
                next_layer();++work;
            }else return true;
        }
        pending="PENDING_CPU_BUDGET";return false;
    }
};
} // namespace sandbox::fluids
