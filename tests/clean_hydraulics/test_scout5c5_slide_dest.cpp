#include "clean_hydraulics/scout_destination_slide.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_SLIDE_DEST FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    CellKey k{{1,20,0},{0,0,0},0};
    std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
    CHECK(dom.publish(2,{k},reads,get,7)==ClaimState::Accepted);
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{336};};
    const ScoutMotion m{{0.875,20.5,0.5},{0.5,0,0}};
    const std::array<double,3> normal{0,1,0};
    std::vector<ScoutSinkDeclaration> sinks;
    auto probe=[&](double lo,double hi){return scout_destination_slide_interval(dom,m,normal,10,0,lo,hi,1,9,7,1,sinks,level);};
    CHECK(probe(0,0.5).kind==ScoutEncounter::Ambiguous);
    CHECK(probe(0,0.05).kind==ScoutEncounter::Clear);
    ScoutArbitration a(0.5,7,1);
    auto state=ScoutArbitrationState::Pending;
    int calls=0;
    while(state==ScoutArbitrationState::Pending&&calls<1000){state=a.advance(probe,7,1,1);++calls;}
    CHECK(state==ScoutArbitrationState::Candidate&&a.result().id==2&&a.result().kind==ScoutEncounter::Receiver);
    CHECK(calls>1);
    dom.suspend(2,7);
    ScoutArbitration b(0.5,7,1);state=ScoutArbitrationState::Pending;
    for(int i=0;i<1000&&state==ScoutArbitrationState::Pending;++i)state=b.advance(probe,7,1,1);
    CHECK(state==ScoutArbitrationState::Waiting&&b.result().id==0);
    CHECK(probe(0,0).kind==ScoutEncounter::Unknown);
    std::cout<<"C5_SLIDE_DEST PASS bounded subdivision receiver unavailable invalid interval"<<std::endl;
}
