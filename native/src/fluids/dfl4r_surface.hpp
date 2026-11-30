#pragma once
// DFL4-R: finite wet surface from a known SDF cross-section.
// Neither tiles nor triangles own water. Unknown is not air.
// Adjacent tiles share an exact geometric edge: no 10% inter-tile gap.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>
namespace sandbox::fluids {
struct SurfacePoint {double x=0,y=0,z=0;};
enum class SurfaceTileState {Unknown,Solid,Clipped};
struct SurfaceTile {
    SurfaceTileState state=SurfaceTileState::Unknown;
    std::vector<SurfacePoint> triangles;
    std::size_t probes=0;
};
template<class Sample>
SurfaceTile sample_water_surface_tile(double x,double z,double head,
                                       double spacing,Sample&& sample) {
    SurfaceTile out;
    if(!std::isfinite(head)||!std::isfinite(spacing)||
       spacing<0.35||spacing>1.5)return out;
    constexpr double air=0.16;
    const double h=head-0.04;
    const double half=spacing*0.5;
    const SurfacePoint centre{x,h,z};
    double midpoint=0;
    ++out.probes;
    if(!sample(centre,midpoint))return out;
    if(midpoint<=air) {
        out.state=SurfaceTileState::Solid;
        return out;
    }
    // The rim must be sampled on the exact shared grid corners, not
    // 0.45*spacing. No vertex is emitted outside the known positive SDF.
    const std::array<SurfacePoint,4> positions={{
        {x-half,h,z-half},{x+half,h,z-half},
        {x+half,h,z+half},{x-half,h,z+half}
    }};
    struct Vertex {SurfacePoint p;double sdf;};
    std::array<Vertex,4> corners;
    for(std::size_t i=0;i<4;++i) {
        corners[i].p=positions[i];
        ++out.probes;
        if(!sample(positions[i],corners[i].sdf))return out;
    }
    std::vector<SurfacePoint> ring;
    for(std::size_t i=0;i<4;++i) {
        const auto& a=corners[i];
        const auto& b=corners[(i+1)%4];
        const bool inside_a=a.sdf>air;
        const bool inside_b=b.sdf>air;
        if(inside_a)ring.push_back(a.p);
        if(inside_a!=inside_b) {
            const double denominator=b.sdf-a.sdf;
            if(std::abs(denominator)<1e-12)continue;
            const double t=std::clamp((air-a.sdf)/denominator,0.0,1.0);
            ring.push_back({
                a.p.x+(b.p.x-a.p.x)*t,
                h,
                a.p.z+(b.p.z-a.p.z)*t
            });
        }
    }
    out.state=SurfaceTileState::Clipped;
    // Fan winding is UP in Godot Y-up (the xz clockwise ring otherwise
    // produces downward normals and can disappear with back-face culling).
    if(ring.size()>=3)for(std::size_t i=1;i+1<ring.size();++i) {
        SurfacePoint a=ring[0],b=ring[i+1],c=ring[i];
        a.y=b.y=c.y=head+0.025;
        out.triangles.push_back(a);
        out.triangles.push_back(b);
        out.triangles.push_back(c);
    }
    return out;
}
} // namespace sandbox::fluids
