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
    double lo,double hi,std::uint64_t revision,unsigned faces=0){
    auto hit=scout_first_impact(f,local,gravity,lo,hi,revision);
    // Caller has authenticated identical affine extensions across stationary faces.
    if(!hit&&faces&&lo==0&&hi>0&&hi<=1&&classify(f,Box{},revision).state!=Geometry::Unknown){
        const double c=f.corners[0];
        const std::array<double,3> g{double(f.corners[2])-c,double(f.corners[1])-c,double(f.corners[4])-c};
        bool valid=g[1]>0.001;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)valid=valid&&double(f.corners[z*4+x*2+y])==c+x*g[0]+y*g[1]+z*g[2];
        const auto end=scout_ballistic(local,gravity,hi);
        for(unsigned i=0;i<3;++i){
            if(faces&(1u<<i))valid=valid&&i!=1&&local.position[i]==0&&local.velocity[i]==0;
            else valid=valid&&local.position[i]>0&&local.position[i]<1&&end.position[i]>0&&end.position[i]<1;
        }
        if(local.velocity[1]>0&&local.velocity[1]<gravity*hi)valid=valid&&local.position[1]+local.velocity[1]*local.velocity[1]/(2*gravity)<1;
        const auto value=[&](double t){return c+scout_dot(g,t==0?local.position:scout_ballistic(local,gravity,t).position);};
        if(valid&&scout_dot(g,local.velocity)<-0.001&&value(0)>0.002&&value(hi)<-0.001){
            double a=0,b=hi;
            for(int i=0;i<32;++i){const double mid=(a+b)*0.5;if(value(mid)>0)a=mid;else b=mid;}
            auto n=g;const double norm=scout_norm(n);for(auto& v:n)v/=norm;
            hit=ScoutCrossing{a,b,ScoutSurface{value(a),n}};
        }
    }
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
