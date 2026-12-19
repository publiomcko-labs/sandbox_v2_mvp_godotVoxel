#pragma once
#include "scout_path.hpp"
namespace sandbox::clean_hydraulics {
struct ScoutEnvelope { TickPoint lo{},hi{}; };
// Local displacement relative to an exact tick anchor. Bound the quadratic
// using endpoint and stationary-point extrema over t in [0,dt], with
// outward numerical padding for bounded double arithmetic.
inline ScoutEnvelope ballistic_envelope(const TickPoint& anchor,
    const std::array<double,3>& velocity,const std::array<double,3>& acceleration,
    double dt,double margin=0){
    if(!std::isfinite(dt)||dt<=0||dt>1||!std::isfinite(margin)||margin<0||margin>1)
        throw std::invalid_argument("arc parameters");
    ScoutEnvelope result;
    constexpr auto min=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+1;
    constexpr auto max=std::int64_t(std::numeric_limits<std::int32_t>::max())*16+15;
    for(std::size_t i=0;i<3;++i){
        if(anchor[i]<min||anchor[i]>max||!std::isfinite(velocity[i])||std::abs(velocity[i])>100
            ||!std::isfinite(acceleration[i])||std::abs(acceleration[i])>100)
            throw std::invalid_argument("arc range");
        const double linear=velocity[i]*dt, quadratic=0.5*acceleration[i]*dt*dt;
        double low=std::min(0.0,linear+quadratic), high=std::max(0.0,linear+quadratic);
        // A stationary point is interior iff velocity changes sign.
        const double end_velocity=velocity[i]+acceleration[i]*dt;
        if((velocity[i]>0&&end_velocity<0)||(velocity[i]<0&&end_velocity>0)){
            const double t=-velocity[i]/acceleration[i];
            const double extremum=0.5*velocity[i]*t;
            low=std::min(low,extremum);high=std::max(high,extremum);
        }
        const double lo=low-margin-1e-9;
        const double hi=high+margin+1e-9;
        result.lo[i]=anchor[i]+static_cast<std::int64_t>(std::floor(lo*16));
        result.hi[i]=anchor[i]+static_cast<std::int64_t>(std::ceil(hi*16));
        if(result.lo[i]<min||result.hi[i]>max||result.hi[i]-result.lo[i]>64)
            throw std::invalid_argument("arc requires subdivision");
    }
    return result;
}
}
