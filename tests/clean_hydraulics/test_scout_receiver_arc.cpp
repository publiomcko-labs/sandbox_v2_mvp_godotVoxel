#include "clean_hydraulics/scout_receiver_arc.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT3A3 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    CellKey k{{1,1,0},{0,0,0},0};
    std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
    CHECK(dom.publish(2,{k},reads,get,7)==ClaimState::Accepted);
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{32};};
    ScoutMotion a{{0.5,0.5,0.5},{2,4,0}};
    const auto b=scout_ballistic(a,8,1);
    CHECK(scout_receiver_segment(dom,a,b,1,7,level).state==ScoutReceiverState::None);
    const auto hit=scout_receiver_arc(dom,a,8,1,1,7,level);
    CHECK(hit.state==ScoutReceiverState::Candidate&&hit.owner==2);
    dom.suspend(2,7);
    CHECK(scout_receiver_arc(dom,a,8,1,1,7,level).state==ScoutReceiverState::PendingUnknown);
    CHECK(scout_receiver_arc(dom,a,8,1,1,8,level).state==ScoutReceiverState::Stale);
    std::cout<<"SCOUT3A3 PASS"<<std::endl;
}
