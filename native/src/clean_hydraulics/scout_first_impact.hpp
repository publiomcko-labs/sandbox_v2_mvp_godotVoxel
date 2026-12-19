#pragma once
#include "scout_surface_crossing.hpp"
namespace sandbox::clean_hydraulics {
// Restricted exact affine field: reject mixed trilinear terms.
// A strictly decreasing field along the entire local arc proves uniqueness.
// Caller must independently certify any prefix before lo.
inline std::optional<ScoutCrossing> scout_first_impact(const FieldCell& f,
    const ScoutMotion& local,double gravity,double lo,double hi,std::uint64_t revision){
    const auto hit=scout_crossing(f,local,gravity,lo,hi,revision);
    if(!hit)return std::nullopt;
    const double c=f.corners[0];
    const std::array<double,3> g{double(f.corners[2])-c,double(f.corners[1])-c,double(f.corners[4])-c};
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
        if(double(f.corners[z*4+x*2+y])!=c+x*g[0]+y*g[1]+z*g[2])return std::nullopt;
    }
    const double d=g[0]*local.velocity[0]+g[1]*local.velocity[1]+g[2]*local.velocity[2];
    if(std::max(d-g[1]*gravity*lo,d-g[1]*gravity*hi)>=-0.001)return std::nullopt;
    return hit;
}
}
