#include "fluids/dfl4r_surface.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
int main() {
    auto air=[](SurfacePoint,double& value){value=2.0;return true;};
    const auto a=sample_water_surface_tile(0.0,0.0,2.0,0.75,air);
    const auto b=sample_water_surface_tile(0.75,0.0,2.0,0.75,air);
    assert(a.state==SurfaceTileState::Clipped &&a.probes==5);
    assert(b.state==SurfaceTileState::Clipped);
    assert(a.triangles.size()==6 &&b.triangles.size()==6);
    bool edge_a=false,edge_b=false;
    for(auto p:a.triangles)if(std::abs(p.x-0.375)<1e-9)edge_a=true;
    for(auto p:b.triangles)if(std::abs(p.x-0.375)<1e-9)edge_b=true;
    assert(edge_a &&edge_b &&"adjacent known tiles cannot have seams");
    // The original lake owns its pixels; annex triangles inside that
    // footprint MUST NOT be translucent overlays. A new exterior tile
    // crosses the exact physical rim with sub-tile deterministic clipping.
    const auto hidden=clip_annex_to_exterior(
        a.triangles,0.0,0.0,2.0);
    assert(hidden.empty());
    const auto exterior=clip_annex_to_exterior(
        b.triangles,-2.0,0.0,2.0);
    assert(exterior.size()%3==0 && !exterior.empty());
    for(const auto& p:exterior)
        assert(std::hypot(p.x+2.0,p.z)>=1.98-1e-6);
    const auto far=clip_annex_to_exterior(
        b.triangles,-100.0,0.0,2.0);
    assert(far.size()==b.triangles.size());
    auto bank=[](SurfacePoint p,double& value) {
        value=p.x+0.2;return true;
    };
    const auto clip=sample_water_surface_tile(0,0,2,0.75,bank);
    assert(clip.state==SurfaceTileState::Clipped);
    assert(!clip.triangles.empty());
    for(auto p:clip.triangles){
        assert(p.x+0.2>=0.16-1e-9);
        assert(std::abs(p.y-2.025)<1e-9);
    }
    for(std::size_t i=0;i<clip.triangles.size();i+=3){
        const auto p=clip.triangles[i],q=clip.triangles[i+1],
                   r=clip.triangles[i+2];
        const double up=(q.z-p.z)*(r.x-p.x)-
                        (q.x-p.x)*(r.z-p.z);
        assert(up>0 &&"water must have up-facing triangles");
    }
    // SDF internal rock prominence: all four coarse corners and the
    // tile centre are air, but a mid-triangle point is SOLID. The
    // refined mesh cannot paint that rock or invent unseen water.
    auto spike=[](SurfacePoint p,double& value) {
        // Narrow rock feature: 0.18/0.18 lies between the five
        // coarse sampling sites; all coarse probes remain in air.
        value=std::hypot(p.x-0.18,p.z-0.18)-0.08;
        return true;
    };
    const auto coarse=sample_water_surface_tile(0,0,2,0.75,spike);
    assert(!coarse.triangles.empty());
    const auto refined=sample_water_surface_tile_refined(
        0,0,2,0.75,spike);
    assert(refined.state==SurfaceTileState::Clipped);
    assert(refined.probes>coarse.probes);
    assert(refined.triangles.size()%3==0 &&
           refined.triangles.size()>=6);
    for(std::size_t i=0;i+2<refined.triangles.size();i+=3) {
        const auto p0=refined.triangles[i],
                   p1=refined.triangles[i+1],
                   p2=refined.triangles[i+2];
        const std::array<SurfacePoint,4> check={{
            {(p0.x+p1.x+p2.x)/3.0,2-0.04,(p0.z+p1.z+p2.z)/3.0},
            {(p0.x+p1.x)*0.5,2-0.04,(p0.z+p1.z)*0.5},
            {(p1.x+p2.x)*0.5,2-0.04,(p1.z+p2.z)*0.5},
            {(p2.x+p0.x)*0.5,2-0.04,(p2.z+p0.z)*0.5}
        }};
        for(const auto& p:check){
            double v=0;
            assert(spike(p,v)&&v>=0.158);
        }
    }
    const auto refined_neighbor=sample_water_surface_tile_refined(
        0.75,0,2,0.75,air);
    assert(refined_neighbor.state==SurfaceTileState::Clipped);
    const auto refined_pending=sample_water_surface_tile_refined(
        0,0,2,0.75,[](SurfacePoint p,double& value){
            if(p.x>0.18)return false;
            value=2.0;return true;
        });
    assert(refined_pending.state==SurfaceTileState::Unknown);
    assert(refined_pending.triangles.empty());
    auto unknown=[](SurfacePoint p,double& value) {
        if(p.x>0.2)return false;
        value=2;return true;
    };
    const auto pending=sample_water_surface_tile(0,0,2,0.75,unknown);
    assert(pending.state==SurfaceTileState::Unknown);
    assert(pending.triangles.empty());
    auto rock=[](SurfacePoint,double& value){value=-2;return true;};
    const auto blocked=sample_water_surface_tile(0,0,2,0.75,rock);
    assert(blocked.state==SurfaceTileState::Solid);
    assert(blocked.triangles.empty());
    std::cout<<"DFL4R_SURFACE_SDF_CLIP_PASS samples="<<clip.probes
             <<" vertices="<<clip.triangles.size()<<"\n";
}
