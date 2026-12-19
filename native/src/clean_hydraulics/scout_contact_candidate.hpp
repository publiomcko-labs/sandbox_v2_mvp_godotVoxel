#pragma once
#include "scout_surface_crossing.hpp"
#include "scout_slide.hpp"
namespace sandbox::clean_hydraulics {
struct ScoutImpactCandidate {
    ScoutCrossing crossing;
    ScoutMotion tangent;
};
// The bracket lower endpoint must originate from a certified prefix.
// The witness can be later than the first uncertified interval; it is
// diagnostic only and must not authorize a position commit.
template<class Provider> std::optional<ScoutImpactCandidate> scout_impact_candidate(
    Provider&& get,const ScoutMotion& start,double gravity,double retention,
    const std::array<double,2>& bracket,double duration,std::uint64_t revision){
    if(!std::isfinite(bracket[0])||!std::isfinite(bracket[1])||
       bracket[0]<0||bracket[1]<=bracket[0]||bracket[1]>duration||
       !std::isfinite(duration)||duration>1||!std::isfinite(retention)||retention<0||retention>1)return std::nullopt;
    try{
        const auto end=scout_ballistic(start,gravity,duration);
        std::array<std::int32_t,3> root{};
        ScoutMotion local=start;
        for(std::size_t i=0;i<3;++i){
            const double k=std::floor(end.position[i]);
            if(k<double(std::numeric_limits<std::int32_t>::min())||k>double(std::numeric_limits<std::int32_t>::max()))return std::nullopt;
            root[i]=static_cast<std::int32_t>(k);local.position[i]-=k;
        }
        const auto f=get(root);
        const auto hit=scout_crossing(f,local,gravity,bracket[0],duration,revision);
        if(!hit||hit->surface.normal[1]<=0.001)return std::nullopt;
        auto m=scout_ballistic(start,gravity,(hit->free_time+hit->solid_time)*0.5);
        m.velocity=scout_impact(m.velocity,hit->surface.normal,retention);
        return ScoutImpactCandidate{*hit,m};
    }catch(const std::invalid_argument&){return std::nullopt;}
}
}
