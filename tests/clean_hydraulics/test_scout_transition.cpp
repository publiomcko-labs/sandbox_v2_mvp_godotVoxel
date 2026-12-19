#include "clean_hydraulics/scout_transition.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2E1 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutMotion m{{0.5,1.125,0.5},{2,0,0}};
    ScoutSupport s{ScoutSupportState::FreeBelow};
    auto r=scout_transition(m,s,9.81,0.01,0.01);
    CHECK(r.state==ScoutTransition::BallisticCandidate);
    CHECK(r.motion.position==m.position&&r.motion.velocity==m.velocity);
    ScoutStep step(r.motion,9.81,0.25,7);
    auto get=[](const std::array<std::int32_t,3>&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    CHECK(step.advance(get,7,4096)==PathState::Free&&step.result());
    CHECK(step.result()->position[1]<m.position[1]);
    s={ScoutSupportState::Candidate,{0,1,0},0.125};
    CHECK(scout_transition(m,s,9.81,0.01,0.01).state==ScoutTransition::SlideCandidate);
    m.velocity={0,0,0};
    CHECK(scout_transition(m,s,9.81,0.01,0.01).state==ScoutTransition::RestCandidate);
    const double q=std::sqrt(0.5);
    s.normal={-q,q,0};
    CHECK(scout_transition(m,s,9.81,0.01,0.01).state==ScoutTransition::SlideCandidate);
    m.velocity={0,-1,0};
    CHECK(scout_transition(m,s,9.81,0.01,0.01).state==ScoutTransition::Unresolved);
    s.state=ScoutSupportState::Unknown;
    CHECK(scout_transition(m,s,9.81,0.01,0.01).state==ScoutTransition::PendingUnknown);
    s.state=ScoutSupportState::Inconclusive;
    CHECK(scout_transition(m,s,9.81,0.01,0.01).state==ScoutTransition::Unresolved);
    std::cout<<"SCOUT2E1 PASS"<<std::endl;
}
