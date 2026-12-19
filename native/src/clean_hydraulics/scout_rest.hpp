#pragma once
#include "scout_transition.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutRestState { Exploring, DormantCandidate, PendingUnknown, Stale, Unresolved };
// A stationary observation may suspend exploration, but cannot certify a pit.
// No periodic provider calls while dormant. Owner must deliver invalidations.
class ScoutRest {
    std::uint64_t revision_,generation_;
    ScoutRestState state_=ScoutRestState::Exploring;
public:
    ScoutRest(std::uint64_t revision,std::uint64_t generation):revision_(revision),generation_(generation){
        if(!generation)throw std::invalid_argument("rest generation");
    }
    ScoutRestState observe(std::uint64_t revision,std::uint64_t generation,bool available){
        if(revision!=revision_||generation!=generation_||state_==ScoutRestState::Stale)
            return state_=ScoutRestState::Stale;
        if(!available&&state_!=ScoutRestState::Unresolved)return state_=ScoutRestState::PendingUnknown;
        return state_;
    }
    template<class Provider> ScoutRestState advance(Provider&& get,const ScoutMotion& motion,
        double reach,double gravity,double speed,double acceleration,
        std::uint64_t revision,std::uint64_t generation){
        if(observe(revision,generation,true)!=ScoutRestState::Exploring)return state_;
        const auto support=scout_support_world(get,motion.position,reach,revision);
        const auto t=scout_transition(motion,support,gravity,speed,acceleration);
        if(t.state==ScoutTransition::PendingUnknown)return state_=ScoutRestState::PendingUnknown;
        if(t.state==ScoutTransition::Unresolved)return state_=ScoutRestState::Unresolved;
        if(t.state==ScoutTransition::RestCandidate)return state_=ScoutRestState::DormantCandidate;
        return state_;
    }
    ScoutRestState state()const{return state_;}
};
}
