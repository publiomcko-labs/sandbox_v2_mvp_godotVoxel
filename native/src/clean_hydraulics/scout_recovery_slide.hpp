#pragma once
#include "scout_controller.hpp"
namespace sandbox::clean_hydraulics {
// Diagnostic recovery from the controller's certified prefix.
// Does not commit to the controller or claim continuous support.
template<class Provider> std::optional<ScoutSlideStep> scout_recovery_slide(
    Provider&& get,const ScoutController& controller,double gravity,double retention,
    double friction,double dt,double reach,std::uint64_t revision){
    const auto bracket=controller.contact_interval();
    const auto hit=controller.first_impact();
    const auto response=controller.impact_response(retention);
    if(!bracket||!hit||!response||(*bracket)[0]<=0)return std::nullopt;
    try{
        auto m=scout_ballistic(controller.motion(),gravity,(*bracket)[0]);
        const auto support=scout_support_world(get,m.position,reach,revision);
        if(support.state!=ScoutSupportState::Candidate||
           scout_dot(support.normal,hit->surface.normal)<0.999999)return std::nullopt;
        m.velocity=scout_tangent(response->velocity,support.normal);
        return ScoutSlideStep(m,support.normal,gravity,friction,dt,revision);
    }catch(const std::invalid_argument&){return std::nullopt;}
}
}
