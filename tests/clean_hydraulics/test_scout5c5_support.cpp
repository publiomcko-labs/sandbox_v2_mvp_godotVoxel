#include "clean_hydraulics/scout_transition.hpp"
#include "clean_hydraulics/scout_step.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    auto floor=[](const std::array<std::int32_t,3>& r){
        FieldCell f;f.available=true;f.revision=7;
        for(int i=0;i<8;++i)f.corners[i]=static_cast<float>(r[1])+static_cast<float>(i%2)-0.5f;
        return f;
    };
    auto free=[](const std::array<std::int32_t,3>&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    auto unknown=[](const std::array<std::int32_t,3>&){return FieldCell{};};
    ScoutMotion rest{{0.5,0.625,0.5},{0,0,0}};
    const auto support=scout_support_world(floor,rest.position,0.25,7);
    assert(support.state==ScoutSupportState::Candidate);
    assert(scout_transition(rest,support,9.81,0.01,0.01).state==ScoutTransition::RestCandidate);
    std::cout<<"V3_REST PASS\n";
    ScoutMotion incoming=rest;incoming.velocity={0,-1,0};
    ScoutStep blocked(incoming,9.81,0.25,7);
    PathState state=PathState::Pending;
    for(int i=0;i<100000&&state==PathState::Pending;++i)state=blocked.advance(floor,7,16);
    assert(state==PathState::Blocked||state==PathState::Inconclusive);
    assert(!blocked.result());
    assert(blocked.initial().position==incoming.position);
    std::cout<<"V5_BLOCK PASS\n";
    ScoutMotion moving=rest;moving.velocity={1,0,0};
    assert(scout_transition(moving,support,9.81,0.01,0.01).state==ScoutTransition::SlideCandidate);
    const auto missing=scout_support_world(unknown,moving.position,0.25,7);
    assert(scout_transition(moving,missing,9.81,0.01,0.01).state==ScoutTransition::PendingUnknown);
    const auto detached=scout_support_world(free,moving.position,0.25,7);
    const auto transition=scout_transition(moving,detached,9.81,0.01,0.01);
    assert(transition.state==ScoutTransition::BallisticCandidate);
    assert(transition.motion.position==moving.position&&transition.motion.velocity==moving.velocity);
    ScoutStep resumed(transition.motion,9.81,0.25,7);
    state=PathState::Pending;
    for(int i=0;i<100000&&state==PathState::Pending;++i)state=resumed.advance(free,7,16);
    assert(state==PathState::Free&&resumed.result());
    assert(resumed.result()->position[1]<moving.position[1]&&resumed.result()->velocity[1]<0);
    assert(resumed.result()->position[0]>moving.position[0]);
    std::cout<<"V6_RESUME PASS\nC5_SUPPORT_MATRIX PASS\n";
}
