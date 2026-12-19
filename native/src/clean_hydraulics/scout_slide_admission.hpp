#pragma once
#include "scout_contact_candidate.hpp"
#include "scout_support_world.hpp"
#include "scout_slide_step.hpp"
namespace sandbox::clean_hydraulics {
// Admit a tangent proposal at the already certified position, never at
// the estimated zero crossing. No displacement or first-impact claim.
template<class Provider> std::optional<ScoutMotion> scout_slide_admission(
    Provider&& get,const ScoutMotion& certified,const ScoutImpactCandidate& impact,
    double reach,std::uint64_t revision){
    const auto support=scout_support_world(get,certified.position,reach,revision);
    if(support.state!=ScoutSupportState::Candidate)return std::nullopt;
    const auto& n=impact.crossing.surface.normal;
    for(double x:n)if(!std::isfinite(x))return std::nullopt;
    if(std::abs(scout_dot(n,n)-1)>1e-9||scout_dot(n,support.normal)<0.999999)return std::nullopt;
    // Only a stationary normal component is admissible here. Removing
    // inward momentum before first-impact certification is not allowed.
    for(double x:certified.velocity)if(!std::isfinite(x)||std::abs(x)>100)return std::nullopt;
    if(std::abs(scout_dot(certified.velocity,support.normal))>1e-8)return std::nullopt;
    return certified;
}
}
