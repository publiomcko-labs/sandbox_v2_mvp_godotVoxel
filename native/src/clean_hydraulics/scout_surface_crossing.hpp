#pragma once
#include "scout_normal.hpp"
namespace sandbox::clean_hydraulics {
struct ScoutCrossing { double free_time,solid_time; ScoutSurface surface; };
// Local native-cell coordinates. Witness a sign-changing crossing within
// one cell. This is not a proof that no earlier crossing occurred.
inline std::optional<ScoutCrossing> scout_crossing(const FieldCell& f,
    const ScoutMotion& start,double gravity,double lo,double hi,std::uint64_t revision){
    if(classify(f,Box{},revision).state==Geometry::Unknown||
        !std::isfinite(lo)||!std::isfinite(hi)||lo<0||hi<=lo||hi>1||
        !std::isfinite(gravity)||gravity<=0||gravity>100)return std::nullopt;
    for(std::size_t i=0;i<3;++i){
        if(!std::isfinite(start.position[i])||!std::isfinite(start.velocity[i])||
            std::abs(start.velocity[i])>100)return std::nullopt;
        const double a=i==1?-gravity:0;
        const auto p=[&](double t){return start.position[i]+start.velocity[i]*t+0.5*a*t*t;};
        double mn=std::min(p(lo),p(hi)),mx=std::max(p(lo),p(hi));
        if(a!=0){const double t=-start.velocity[i]/a;if(t>lo&&t<hi){mn=std::min(mn,p(t));mx=std::max(mx,p(t));}}
        if(mn<=1e-9||mx>=1-1e-9)return std::nullopt;
    }
    const auto point=[&](double t){
        auto p=start.position;
        for(std::size_t i=0;i<3;++i)p[i]+=start.velocity[i]*t;
        p[1]-=0.5*gravity*t*t;return p;
    };
    const auto value=[&](double t){
        const auto p=point(t);double sum=0;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            sum+=double(f.corners[z*4+x*2+y])*(x?p[0]:1-p[0])*(y?p[1]:1-p[1])*(z?p[2]:1-p[2]);
        return sum;
    };
    if(value(lo)<=0.001||value(hi)>=-0.001)return std::nullopt;
    for(int i=0;i<32;++i){
        const double mid=(lo+hi)*0.5;
        if(value(mid)>0)lo=mid;else hi=mid;
    }
    const double t=(lo+hi)*0.5;
    const auto surface=scout_surface(f,point(t),revision);
    if(!surface)return std::nullopt;
    double approach=0;
    for(std::size_t i=0;i<3;++i)approach+=surface->normal[i]*(start.velocity[i]-(i==1?gravity*t:0));
    if(approach>=-0.001)return std::nullopt;
    return ScoutCrossing{lo,hi,*surface};
}
}
