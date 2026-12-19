#pragma once
#include "scout_support_world.hpp"
#include "scout_slide.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutTransition { SlideCandidate, BallisticCandidate, RestCandidate, PendingUnknown, Unresolved };
struct ScoutTransitionResult {
    ScoutTransition state=ScoutTransition::Unresolved;
    ScoutMotion motion{};
};
// No teleportation, no mass authority, no implicit terminal sink.
// FreeBelow certifies only the configured local probe.
inline ScoutTransitionResult scout_transition(const ScoutMotion& motion,const ScoutSupport& support,
    double gravity,double rest_speed,double rest_acceleration){
    if(!std::isfinite(gravity)||gravity<=0||gravity>100||
       !std::isfinite(rest_speed)||rest_speed<0||rest_speed>0.1||
       !std::isfinite(rest_acceleration)||rest_acceleration<0||rest_acceleration>0.1)return {};
    for(double x:motion.position)if(!std::isfinite(x))return {};
    for(double x:motion.velocity)if(!std::isfinite(x)||std::abs(x)>100)return {};
    if(support.state==ScoutSupportState::Unknown)return {ScoutTransition::PendingUnknown,motion};
    if(support.state==ScoutSupportState::FreeBelow)return {ScoutTransition::BallisticCandidate,motion};
    if(support.state!=ScoutSupportState::Candidate||
       !std::isfinite(support.distance)||support.distance<=0||support.distance>0.25)return {};
    const auto& n=support.normal;
    for(double x:n)if(!std::isfinite(x)||std::abs(x)>1)return {};
    if(n[1]<=0.001||std::abs(scout_dot(n,n)-1)>1e-9)return {};
    // Do not remove normal velocity without a separately proven impact.
    if(std::abs(scout_dot(motion.velocity,n))>1e-8)return {};
    const auto a=scout_tangent({0,-gravity,0},n);
    if(scout_norm(motion.velocity)<=rest_speed&&scout_norm(a)<=rest_acceleration)
        return {ScoutTransition::RestCandidate,motion};
    return {ScoutTransition::SlideCandidate,motion};
}
}
