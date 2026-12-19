#include "clean_hydraulics/scout_receiver.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT3A2 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    for(int x=1;x<=2;++x){
        CellKey k{{x,0,0},{0,0,0},0};
        std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
        CHECK(dom.publish(static_cast<std::uint64_t>(x+1),{k},reads,get,7)==ClaimState::Accepted);
    }
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{12};};
    ScoutMotion a{{0.5,0.5,0.5},{}},b{{3.5,0.5,0.5},{}};
    CHECK(scout_receiver(dom,{a,b},1,7,level).state==ScoutReceiverState::None);
    auto hit=scout_receiver_segment(dom,a,b,1,7,level);
    CHECK(hit.state==ScoutReceiverState::Candidate&&hit.owner==2);
    hit=scout_receiver_segment(dom,b,a,1,7,level);
    CHECK(hit.state==ScoutReceiverState::Candidate&&hit.owner==3);
    dom.suspend(2,7);
    CHECK(scout_receiver_segment(dom,a,b,1,7,level).state==ScoutReceiverState::PendingUnknown);
    CHECK(scout_receiver_segment(dom,a,b,1,8,level).state==ScoutReceiverState::Stale);
    std::cout<<"SCOUT3A2 PASS"<<std::endl;
}
