#pragma once
#include "scout_subdivision.hpp"
namespace sandbox::clean_hydraulics {
struct ScoutMotion {
    std::array<double,3> position{},velocity{};
};
inline double scout_norm(const std::array<double,3>& v){
    return std::hypot(v[0],v[1],v[2]);
}
// Bound arc length by |v|t + |a|t²/2. Stable positive quadratic root.
inline double scout_step_duration(const std::array<double,3>& velocity,double gravity,double step){
    const double speed=scout_norm(velocity);
    if(!std::isfinite(speed)||speed>100||!std::isfinite(gravity)||gravity<=0||gravity>100
        ||!std::isfinite(step)||step<0.0625||step>1)throw std::invalid_argument("motion parameters");
    return std::min(1.0,2*step/(speed+std::sqrt(speed*speed+2*gravity*step)));
}
inline ScoutMotion scout_ballistic(const ScoutMotion& start,double gravity,double dt){
    if(!std::isfinite(gravity)||gravity<=0||gravity>100||!std::isfinite(dt)||dt<=0||dt>1)
        throw std::invalid_argument("motion interval");
    ScoutMotion result=start;
    for(std::size_t i=0;i<3;++i){
        if(!std::isfinite(start.position[i])||!std::isfinite(start.velocity[i])||std::abs(start.velocity[i])>100)
            throw std::invalid_argument("motion input");
        const double a=i==1?-gravity:0;
        result.position[i]+=start.velocity[i]*dt+0.5*a*dt*dt;
        result.velocity[i]+=a*dt;
        if(!std::isfinite(result.position[i])||std::abs(result.velocity[i])>100)
            throw std::invalid_argument("motion limit");
    }
    return result;
}
}
