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
       spacing<0.15||spacing>1.5)return out;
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
// R6: bounded SDF-refined tile. A coarse corner-only clipped fan can
// bridge a narrow internal solid spike while all four corners stay in air.
// A 4x4 revision-local partition samples every new centre/corner and
// validates interior+edge midpoints before publishing triangles. This is
// *only* geometry and is computed on edits/head change; no cell stores
// water or advances mass. UNKNOWN invalidates the ENTIRE tile, never
// paints unseen air.
template<class Sample>
SurfaceTile sample_water_surface_tile_refined(
        double x,double z,double head,double spacing,Sample&& sample) {
    SurfaceTile result;
    if(!std::isfinite(head)||!std::isfinite(spacing)||
       spacing<0.35||spacing>1.5)return result;
    constexpr int parts=4;
    constexpr double air=0.16;
    constexpr double min_clearance=0.158;
    const double unit=spacing/parts;
    result.state=SurfaceTileState::Solid;
    auto checked=[&](SurfacePoint p,double& v) {
        ++result.probes;
        return sample(p,v);
    };
    for(int dz=0;dz<parts;++dz) {
        for(int dx=0;dx<parts;++dx) {
            const double sub_x=x-spacing*0.5+(dx+0.5)*unit;
            const double sub_z=z-spacing*0.5+(dz+0.5)*unit;
            auto one=sample_water_surface_tile(
                sub_x,sub_z,head,unit,checked);
            if(one.state==SurfaceTileState::Unknown){
                result.state=SurfaceTileState::Unknown;
                result.triangles.clear();
                return result;
            }
            for(std::size_t i=0;i+2<one.triangles.size();i+=3){
                const auto a=one.triangles[i];
                const auto b=one.triangles[i+1];
                const auto c=one.triangles[i+2];
                const std::array<SurfacePoint,4> probes={{
                    {(a.x+b.x+c.x)/3.0,head-0.04,(a.z+b.z+c.z)/3.0},
                    {(a.x+b.x)*0.5,head-0.04,(a.z+b.z)*0.5},
                    {(b.x+c.x)*0.5,head-0.04,(b.z+c.z)*0.5},
                    {(c.x+a.x)*0.5,head-0.04,(c.z+a.z)*0.5}
                }};
                bool safe=true;
                for(const auto& probe:probes){
                    double sdf=0;
                    if(!checked(probe,sdf)){
                        result.state=SurfaceTileState::Unknown;
                        result.triangles.clear();
                        return result;
                    }
                    if(sdf<min_clearance){safe=false;break;}
                }
                if(!safe)continue;
                result.triangles.insert(result.triangles.end(),{a,b,c});
            }
        }
    }
    if(!result.triangles.empty())
        result.state=SurfaceTileState::Clipped;
    return result;
}
// Geometry-only removal of duplicate source-lake pixels. DFL1 already
// draws the original radial surface at the SAME owner head. The annex must
// draw only the newly SDF-certified exterior, using the same material.
// This uses the circle's signed horizontal distance locally on each small
// <=0.75m surface triangle; shared edge coordinates are deterministic.
inline std::vector<SurfacePoint> clip_annex_to_exterior(
        const std::vector<SurfacePoint>& triangles,
        double lake_x,double lake_z,double source_radius) {
    std::vector<SurfacePoint> out;
    if(source_radius<=0.0 || !std::isfinite(source_radius))return out;
    const auto distance=[&](SurfacePoint p) {
        return std::hypot(p.x-lake_x,p.z-lake_z)-source_radius;
    };
    constexpr double overlap_m=0.02; // tolerance for 4m DFL1 tessellation
    for(std::size_t start=0;start+2<triangles.size();start+=3){
        std::vector<SurfacePoint> polygon{
            triangles[start],triangles[start+1],triangles[start+2]};
        std::vector<SurfacePoint> clipped;
        const std::size_t count=polygon.size();
        for(std::size_t k=0;k<count;++k){
            const auto a=polygon[k],b=polygon[(k+1)%count];
            const auto da=distance(a)+overlap_m;
            const auto db=distance(b)+overlap_m;
            const bool inside_a=da>=0,inside_b=db>=0;
            if(inside_a)clipped.push_back(a);
            if(inside_a!=inside_b){
                const double t=std::clamp(da/(da-db),0.0,1.0);
                clipped.push_back({a.x+(b.x-a.x)*t,
                                   a.y+(b.y-a.y)*t,
                                   a.z+(b.z-a.z)*t});
            }
        }
        for(std::size_t k=1;k+1<clipped.size();++k)
            out.insert(out.end(),{
                clipped[0],clipped[k],clipped[k+1]});
    }
    return out;
}
} // namespace sandbox::fluids
