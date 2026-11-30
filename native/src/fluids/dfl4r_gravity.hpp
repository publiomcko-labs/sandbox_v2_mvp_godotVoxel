#pragma once
// DFL4-R: event-local SDF gravity proposal. The probe owns no liquid.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace sandbox::fluids {
struct GravityPoint { double x=0, y=0, z=0; };
enum class GravityMode { Fall, Supported, Pond, Unknown, Blocked };
struct GravityProposal {
    GravityMode mode=GravityMode::Blocked;
    GravityPoint next;
    double width_m=0, area_m2=0;
    std::size_t probes=0;
};
// Sample returns false on UNKNOWN, never on known solid. Occupied excludes
// already wet interiors. No endpoint targets, radial bias or scored air paths.
template<class Sample, class Occupied>
GravityProposal propose_gravity_front(GravityPoint p,GravityPoint previous,
        double source_head,Sample&& sample,Occupied&& occupied,
        double step=0.75) {
    GravityProposal out;
    out.next=p;
    if(!std::isfinite(source_head)||!std::isfinite(step)||
       step<0.35||step>1.5)return out;
    constexpr double clearance=0.16;
    bool unknown=false;
    auto free=[&](GravityPoint q)->bool {
        double sdf=0;
        ++out.probes;
        if(!sample(q,sdf)) {unknown=true;return false;}
        return sdf>clearance;
    };
    if(!free(p)) {
        out.mode=unknown?GravityMode::Unknown:GravityMode::Blocked;
        return out;
    }
    // Vertical fall has strict priority; horizontal flight is forbidden.
    const GravityPoint below{p.x,p.y-step,p.z};
    if(free(below) && free({p.x,p.y-step*0.5,p.z})) {
        out.mode=GravityMode::Fall;
        out.next=below;
        out.width_m=0.35;
        out.area_m2=0.12;
        return out;
    }
    if(unknown) {out.mode=GravityMode::Unknown;return out;}
    if(source_head<=p.y+clearance) {
        out.mode=GravityMode::Pond;return out;
    }
    constexpr std::array<std::array<int,2>,4> sides={{
        {{1,0}},{{0,1}},{{-1,0}},{{0,-1}}
    }};
    double best=-1e30;
    bool found=false;
    for(const auto& dir:sides) {
        GravityPoint q{p.x+step*dir[0],p.y,p.z+step*dir[1]};
        if(occupied(q)||q.y>=source_head-clearance)continue;
        const GravityPoint mid{(p.x+q.x)*0.5,p.y,(p.z+q.z)*0.5};
        if(!free(mid)||!free(q))continue;
        const GravityPoint support{q.x,q.y-step,q.z};
        if(free(support)) {
            // Drop across an open lip only if the diagonal is air.
            const GravityPoint drop{q.x,q.y-step,q.z};
            const GravityPoint diagonal{
                (p.x+drop.x)*0.5,(p.y+drop.y)*0.5,
                (p.z+drop.z)*0.5};
            if(!free(diagonal)||occupied(drop))continue;
            out.mode=GravityMode::Fall;
            out.next=drop;
            out.width_m=0.35;
            out.area_m2=0.12;
            return out;
        }
        if(unknown)continue;
        // A horizontal segment needs support throughout its footprint,
        // not merely at the destination. For an unsupported midpoint
        // propose the physically connected diagonal fall instead.
        const GravityPoint middle_support{
            mid.x,mid.y-step,mid.z};
        if(free(middle_support)) {
            const GravityPoint diagonal{
                (p.x+middle_support.x)*0.5,
                (p.y+middle_support.y)*0.5,
                (p.z+middle_support.z)*0.5};
            if(!occupied(middle_support) && free(diagonal)) {
                out.mode=GravityMode::Fall;
                out.next=middle_support;
                out.width_m=0.35;
                out.area_m2=0.12;
                return out;
            }
            continue;
        }
        if(unknown)continue;
        const double dx=p.x-previous.x,dz=p.z-previous.z;
        const double score=dx*dir[0]+dz*dir[1];
        if(score>best) {
            best=score;found=true;
            out.next=q;
        }
    }
    if(unknown) {out.mode=GravityMode::Unknown;return out;}
    if(!found) {out.mode=GravityMode::Pond;return out;}
    // The bounded, geometry-supported approximation uses live head depth.
    out.mode=GravityMode::Supported;
    out.width_m=0.75;
    out.area_m2=out.width_m*std::clamp(source_head-out.next.y,0.08,0.35);
    return out;
}
} // namespace sandbox::fluids
