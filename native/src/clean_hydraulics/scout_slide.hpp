#pragma once
#include "scout_motion.hpp"
namespace sandbox::clean_hydraulics {
inline double scout_dot(const std::array<double,3>& a,const std::array<double,3>& b){
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
inline std::array<double,3> scout_tangent(const std::array<double,3>& v,const std::array<double,3>& n){
    for(double x:v)if(!std::isfinite(x)||std::abs(x)>100)throw std::invalid_argument("tangent vector");
    for(double x:n)if(!std::isfinite(x)||std::abs(x)>1)throw std::invalid_argument("normal");
    if(std::abs(scout_dot(n,n)-1)>1e-9)throw std::invalid_argument("normal length");
    const double d=scout_dot(v,n);
    return {v[0]-d*n[0],v[1]-d*n[1],v[2]-d*n[2]};
}
inline std::array<double,3> scout_impact(const std::array<double,3>& v,const std::array<double,3>& n,double retention){
    auto t=scout_tangent(v,n);
    if(!std::isfinite(retention)||retention<0||retention>1||scout_dot(v,n)>=0)
        throw std::invalid_argument("impact");
    for(auto& x:t)x*=retention;
    return t;
}
// Exact constant-plane solution dv/dt = tangent(gravity) - friction*v.
// Candidate only: the resulting curved trajectory needs a separate proof.
inline ScoutMotion scout_slide(const ScoutMotion& start,const std::array<double,3>& n,double gravity,double friction,double dt){
    if(!std::isfinite(gravity)||gravity<=0||gravity>100||!std::isfinite(friction)||friction<0||friction>100||
        !std::isfinite(dt)||dt<=0||dt>1)throw std::invalid_argument("slide parameters");
    const auto v=scout_tangent(start.velocity,n);
    const auto a=scout_tangent({0,-gravity,0},n);
    if(n[1]<=0||std::abs(scout_dot(start.velocity,n))>1e-8)throw std::invalid_argument("unsupported slide");
    double k=dt,h=0.5*dt*dt,decay=1;
    if(friction>0){
        const double z=friction*dt;
        decay=std::exp(-z);
        if(z<1e-4){
            k=dt*(1-z/2+z*z/6-z*z*z/24);
            h=dt*dt*(0.5-z/6+z*z/24-z*z*z/120);
        }else{k=-std::expm1(-z)/friction;h=(dt-k)/friction;}
    }
    ScoutMotion result=start;
    for(std::size_t i=0;i<3;++i){
        result.position[i]+=v[i]*k+a[i]*h;
        result.velocity[i]=v[i]*decay+a[i]*k;
        if(!std::isfinite(result.position[i])||!std::isfinite(result.velocity[i])||std::abs(result.velocity[i])>100)
            throw std::invalid_argument("slide limit");
    }
    return result;
}
}
