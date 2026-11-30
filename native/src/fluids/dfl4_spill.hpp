#pragma once
// DFL4-C: event-only local SDF proof of finite-basin spill geometry.
// Search cells never own water, persist or run per tick.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <tuple>
#include <vector>
namespace sandbox::fluids {
struct SpillPoint {double x=0,y=0,z=0;};
struct SpillProof {
    std::vector<SpillPoint> path;
    double sill_m=0;
    std::size_t probes=0;
    bool unknown=false;
    std::string state="unproven";
    bool certified() const {
        return state=="certified" && !unknown && path.size()>=2;
    }
};
template<class Sampler>
SpillProof certify_spill_corridor(SpillPoint a,SpillPoint b,
        double source_head,Sampler&& sample,std::size_t budget=1000) {
    SpillProof out;
    constexpr double step=0.75,clearance=0.16;
    const double distance=std::hypot(a.x-b.x,a.z-b.z);
    if(!std::isfinite(distance)||!std::isfinite(source_head)||
       distance>16 || distance<1.5 || budget<64 || budget>4096) {
        out.state="outside_local_budget";return out;
    }
    a.y=std::min(a.y,source_head-0.75);
    b.y=std::min(b.y,source_head-0.75);
    struct Cell {
        int x,y,z;
        bool operator<(const Cell& v)const{
            return std::tie(x,y,z)<std::tie(v.x,v.y,v.z);
        }
        bool operator==(const Cell& v)const{
            return x==v.x&&y==v.y&&z==v.z;
        }
    };
    const auto quant=[](SpillPoint p)->Cell{
        return {static_cast<int>(std::llround(p.x/step)),
                static_cast<int>(std::llround(p.y/step)),
                static_cast<int>(std::llround(p.z/step))};
    };
    const auto world=[](Cell c)->SpillPoint{
        return {c.x*step,c.y*step,c.z*step};
    };
    const Cell start=quant(a),target=quant(b);
    const double minx=std::min(a.x,b.x)-4,maxx=std::max(a.x,b.x)+4;
    const double minz=std::min(a.z,b.z)-4,maxz=std::max(a.z,b.z)+4;
    const double bottom=std::min(a.y,b.y)-3;
    const auto bounded=[&](SpillPoint p) {
        return p.x>=minx && p.x<=maxx && p.z>=minz && p.z<=maxz &&
               p.y>=bottom && p.y<=source_head-0.12;
    };
    const auto air=[&](SpillPoint p) {
        double value=0;
        ++out.probes;
        if(!sample(p.x,p.y,p.z,value)) {
            out.unknown=true;return false;
        }
        return value>clearance;
    };
    if(!bounded(world(start)) || !bounded(world(target)) ||
       !air(world(start)) || !air(world(target))) {
        out.state=out.unknown?"unknown":"endpoint_solid";return out;
    }
    const auto heuristic=[&](Cell c) {
        const auto p=world(c),q=world(target);
        return std::sqrt((p.x-q.x)*(p.x-q.x)+
                         (p.y-q.y)*(p.y-q.y)+
                         (p.z-q.z)*(p.z-q.z));
    };
    struct Pending{double priority,cost;Cell cell;std::size_t sequence;};
    struct Least {
        bool operator()(const Pending& a,const Pending& b)const{
            return a.priority==b.priority ?
                a.sequence>b.sequence:a.priority>b.priority;
        }
    };
    std::priority_queue<Pending,std::vector<Pending>,Least> open;
    std::map<Cell,double> best;
    std::map<Cell,Cell> parent;
    std::set<Cell> visited;
    std::size_t serial=0;
    best[start]=0;
    open.push({heuristic(start),0,start,serial++});
    const std::array<Cell,6> adj={Cell{1,0,0},Cell{-1,0,0},
        Cell{0,0,1},Cell{0,0,-1},Cell{0,1,0},Cell{0,-1,0}};
    bool found=false;
    while(!open.empty() && visited.size()<budget){
        auto now=open.top();open.pop();
        if(visited.contains(now.cell))continue;
        visited.insert(now.cell);
        if(now.cell==target){found=true;break;}
        const auto p=world(now.cell);
        for(const auto& d:adj){
            Cell next{now.cell.x+d.x,now.cell.y+d.y,now.cell.z+d.z};
            if(visited.contains(next))continue;
            const auto q=world(next);
            if(!bounded(q)||!air(q))continue;
            if(!air({(p.x+q.x)*0.5,(p.y+q.y)*0.5,(p.z+q.z)*0.5}))
                continue;
            const double cost=now.cost+step+
                0.05*std::max(0.0,q.y-p.y);
            auto it=best.find(next);
            if(it!=best.end() && it->second<=cost)continue;
            best[next]=cost;parent[next]=now.cell;
            open.push({cost+heuristic(next),cost,next,serial++});
        }
    }
    if(!found){
        out.state=out.unknown?"unknown":
            (visited.size()>=budget?"search_budget":"solid_barrier");
        return out;
    }
    Cell c=target;
    for(std::size_t i=0;i<65;++i){
        out.path.push_back(world(c));
        if(c==start)break;
        const auto it=parent.find(c);
        if(it==parent.end()){out.path.clear();out.state="broken_path";return out;}
        c=it->second;
    }
    if(out.path.empty() || !(c==start)){
        out.path.clear();out.state="too_many_segments";return out;
    }
    std::reverse(out.path.begin(),out.path.end());
    double highest=-1.0e9;
    for(const auto& p:out.path)highest=std::max(highest,p.y);
    out.sill_m=highest+0.10;
    if(out.sill_m>=source_head-0.06){
        out.path.clear();out.state="source_below_sill";return out;
    }
    // The 6-face search is a TOPOLOGICAL certificate, not the water
    // surface's render polyline. Drawing its X/Z stair steps causes
    // disconnected terraces at every grid turn. Collapse only shortcuts
    // whose complete straight segment is independently shown to be air
    // by the SAME Voxel Tools SDF. The first and last points and the
    // original maximum (conservative spill sill) never change.
    constexpr double max_shortcut_m=3.0*step;
    constexpr double shortcut_probe_m=step/6.0;
    const auto safe_diagonal=[&](SpillPoint p,SpillPoint q) {
        const double dx=q.x-p.x,dy=q.y-p.y,dz=q.z-p.z;
        const double distance=std::sqrt(dx*dx+dy*dy+dz*dz);
        if(distance>max_shortcut_m+1e-9)return false;
        const auto samples=std::max(2,static_cast<int>(
            std::ceil(distance/shortcut_probe_m)));
        for(int i=1;i<samples;++i){
            const double fraction=static_cast<double>(i)/samples;
            const SpillPoint test{p.x+dx*fraction,
                p.y+dy*fraction,p.z+dz*fraction};
            if(!bounded(test))return false;
            double value=0;
            ++out.probes;
            // Unknown on an OPTIONAL shortcut rejects that shortcut,
            // not the already certified, face-connected original path.
            if(!sample(test.x,test.y,test.z,value) ||
               value<=clearance)return false;
        }
        return true;
    };
    std::vector<SpillPoint> smoothed;
    smoothed.reserve(out.path.size());
    for(std::size_t i=0;i<out.path.size();) {
        smoothed.push_back(out.path[i]);
        if(i+1==out.path.size())break;
        std::size_t next=i+1;
        for(std::size_t j=i+2;j<out.path.size();++j) {
            const auto& start_point=out.path[i];
            const auto& end_point=out.path[j];
            const double dx=end_point.x-start_point.x,
                dy=end_point.y-start_point.y,
                dz=end_point.z-start_point.z;
            if(dx*dx+dy*dy+dz*dz>
               max_shortcut_m*max_shortcut_m+1e-9)
                continue;
            if(safe_diagonal(start_point,end_point))next=j;
        }
        i=next;
    }
    if(smoothed.size()>=2 && smoothed.size()<=out.path.size())
        out.path.swap(smoothed);
    out.state="certified";
    return out;
}
} // namespace sandbox::fluids
