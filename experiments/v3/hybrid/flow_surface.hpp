#pragma once
#include "coupler.hpp"
#include <map>
#include <vector>
#include <cmath>

namespace sandbox::hydraulic::experiment {
// Presentation geometry only. A face is permitted strictly on a certified
// cross-tile hydraulic interface whose two LOCAL owners are actually wet,
// resident, of the same material and of different surface heights. Never
// draw across an unknown or merely diagonally adjacent terrain column.
// The two-triangle curtain masks the vertical opening during a real flow;
// it neither owns, creates nor transfers liquid volume.
using FlowFaces=std::map<std::size_t,std::vector<core::Vec3>>;
inline FlowFaces boundary_flow_faces(const Coupler& model,std::size_t budget=48){
    FlowFaces out;std::size_t count=0;
    for(const auto &p:model.interfaces()){
        if(count>=budget)break;
        if(p.a.kind!=1||p.b.kind!=1||p.a.tile==p.b.tile)continue;
        const auto ia=model.tiles().find(p.a.tile),ib=model.tiles().find(p.b.tile);
        if(ia==model.tiles().end()||ib==model.tiles().end()||
            !ia->second.resident||!ib->second.resident||
            !ia->second.local||!ib->second.local)continue;
        const auto &a=ia->second.local->columns().at(p.a.index);
        const auto &b=ib->second.local->columns().at(p.b.index);
        if(!a.litres||!b.litres||a.type!=b.type||a.falling()||b.falling())continue;
        const double ha=a.head(),hb=b.head();
        const double top=std::min(std::max(ha,hb),p.soffit);
        const double bottom=std::max(std::min(ha,hb),p.sill);
        if(!std::isfinite(top)||!std::isfinite(bottom)||
            top-bottom<0.12||top-bottom>4.0)continue;
        const int ax=ia->first.x+a.x,az=ia->first.z+a.z;
        const int bx=ib->first.x+b.x,bz=ib->first.z+b.z;
        core::Vec3 v0,v1,v2,v3;
        if(std::abs(ax-bx)==1&&az==bz&&ia->first.x!=ib->first.x&&ia->first.z==ib->first.z) {
            const int x=std::max(ax,bx);
            v0={double(x),bottom,double(az)};
            v1={double(x),top,double(az)};
            v2={double(x),top,double(az+1)};
            v3={double(x),bottom,double(az+1)};
        }else if(std::abs(az-bz)==1&&ax==bx&&ia->first.z!=ib->first.z&&ia->first.x==ib->first.x) {
            const int z=std::max(az,bz);
            v0={double(ax),bottom,double(z)};
            v1={double(ax),top,double(z)};
            v2={double(ax+1),top,double(z)};
            v3={double(ax+1),bottom,double(z)};
        }else continue;
        auto &v=out[a.type];
        v.insert(v.end(),{v0,v1,v2,v0,v2,v3});
        ++count;
    }
    return out;
}
} // namespace sandbox::hydraulic::experiment
