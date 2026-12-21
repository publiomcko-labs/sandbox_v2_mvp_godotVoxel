#pragma once
#include "scout_first_impact.hpp"
#include "scout_slide.hpp"
namespace sandbox::clean_hydraulics {
struct ScoutContactApproach {
    ScoutMotion incoming,tangent;
    double time,clearance;
    ScoutCrossing crossing;
};
// Local affine cell only. Caller must prove the ballistic prefix to lo.
// This is a clearance-shell response, not exact zero-surface impact.
// No spatial jump: incoming and tangent share the same time and position.
inline std::optional<ScoutContactApproach> scout_contact_approach(
    const FieldCell& f,const ScoutMotion& local,double gravity,double retention,
    double lo,double hi,std::uint64_t revision){
    const auto hit=scout_first_impact(f,local,gravity,lo,hi,revision);
    if(!hit)return std::nullopt;
    try{
        const double c=f.corners[0];
        const std::array<double,3> g{double(f.corners[2])-c,double(f.corners[1])-c,double(f.corners[4])-c};
        const double norm=scout_norm(g);
        if(!std::isfinite(norm)||norm<=0.001||g[1]<=0.001)return std::nullopt;
        const auto value=[&](double t){
            const auto m=t==0?local:scout_ballistic(local,gravity,t);
            return c+scout_dot(g,m.position);
        };
        // Stay above the geometry classifier tolerance; never extrapolate
        // backward beyond the already certified prefix.
        constexpr double shell=0.002;
        if(value(lo)<shell||value(hit->free_time)>=shell)return std::nullopt;
        double a=lo,b=hit->free_time;
        for(int i=0;i<32;++i){
            const double mid=(a+b)*0.5;
            if(value(mid)>=shell)a=mid;else b=mid;
        }
        if(a<=0)return std::nullopt;
        const auto incoming=scout_ballistic(local,gravity,a);
        const double clearance=value(a)/norm;
        if(!std::isfinite(clearance)||clearance<=0||clearance>0.01||value(a)<shell)return std::nullopt;
        ScoutMotion tangent=incoming;
        tangent.velocity=scout_impact(incoming.velocity,hit->surface.normal,retention);
        return ScoutContactApproach{incoming,tangent,a,clearance,*hit};
    }catch(const std::invalid_argument&){return std::nullopt;}
}
}
