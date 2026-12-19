#include "clean_hydraulics/scout_receiver_slide.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT3A4 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    CellKey k{{1,0,0},{0,0,0},0};
    std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
    CHECK(dom.publish(2,{k},reads,get,7)==ClaimState::Accepted);
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{16};};
    ScoutMotion a{{0.5,0.5,0.5},{4,0,0}};
    const std::array<double,3> n{0,1,0};
    const auto b=scout_slide(a,n,10,1,1);
    CHECK(scout_receiver(dom,{a,b},1,7,level).state==ScoutReceiverState::None);
    CHECK(scout_receiver_slide(dom,a,n,10,1,1,1,7,level).owner==2);
    dom.suspend(2,7);
    CHECK(scout_receiver_slide(dom,a,n,10,1,1,1,7,level).state==ScoutReceiverState::PendingUnknown);
    CHECK(scout_receiver_slide(dom,a,n,10,1,1,1,8,level).state==ScoutReceiverState::Stale);
    std::cout<<"SCOUT3A4 PASS"<<std::endl;
}
