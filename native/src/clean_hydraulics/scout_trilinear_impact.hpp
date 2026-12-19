#pragma once
#include "scout_first_impact.hpp"
namespace sandbox::clean_hydraulics {
// Each partial derivative is bilinear in the other two coordinates.
// Its four corner differences bound it throughout the root.
inline std::optional<ScoutCrossing> scout_trilinear_impact(const FieldCell& f,
    const ScoutMotion& local,double gravity,double lo,double hi,std::uint64_t revision){
    const auto hit=scout_crossing(f,local,gravity,lo,hi,revision);
    if(!hit)return std::nullopt;
    double upper=0;
    constexpr std::array<int,3> stride{2,1,4};
    for(std::size_t axis=0;axis<3;++axis){
        double mn=std::numeric_limits<double>::infinity(),mx=-mn;
        for(int j=0;j<8;++j){
            if((j&stride[axis])!=0)continue;
            const double d=double(f.corners[j+stride[axis]])-double(f.corners[j]);
            mn=std::min(mn,d);mx=std::max(mx,d);
        }
        const double v0=local.velocity[axis]-(axis==1?gravity*lo:0);
        const double v1=local.velocity[axis]-(axis==1?gravity*hi:0);
        upper+=std::max({mn*v0,mn*v1,mx*v0,mx*v1});
    }
    if(!std::isfinite(upper)||upper>=-0.001)return std::nullopt;
    return hit;
}
}
