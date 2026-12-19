#pragma once
#include "scout_normal.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutSupportState { Candidate, FreeBelow, Inconclusive, Unknown };
struct ScoutSupport {
    ScoutSupportState state=ScoutSupportState::Inconclusive;
    std::array<double,3> normal{};
    double distance=0;
};
// Local single-root vertical probe. Trilinear interpolation is affine in y.
// Candidate support is not a continuous support certificate.
inline ScoutSupport scout_support(const FieldCell& f,const std::array<double,3>& p,
    double reach,std::uint64_t revision){
    if(classify(f,Box{},revision).state==Geometry::Unknown)return {ScoutSupportState::Unknown};
    if(!std::isfinite(reach)||reach<=0||reach>0.25)return {};
    for(double x:p)if(!std::isfinite(x)||x<=0||x>=1)return {};
    if(p[1]-reach<=0)return {};
    double bottom=0,top=0;
    for(int z=0;z<2;++z)for(int x=0;x<2;++x){
        const double w=(x?p[0]:1-p[0])*(z?p[2]:1-p[2]);
        bottom+=w*f.corners[z*4+x*2];
        top+=w*f.corners[z*4+x*2+1];
    }
    const double slope=top-bottom;
    const double upper=bottom+slope*p[1],lower=bottom+slope*(p[1]-reach);
    if(upper>0.001&&lower>0.001)return {ScoutSupportState::FreeBelow};
    if(upper<=0.001||lower>=-0.001||slope<=0.001)return {};
    const double y=-bottom/slope;
    const auto surface=scout_surface(f,{p[0],y,p[2]},revision);
    if(!surface||surface->normal[1]<=0.001)return {};
    return {ScoutSupportState::Candidate,surface->normal,p[1]-y};
}
}
