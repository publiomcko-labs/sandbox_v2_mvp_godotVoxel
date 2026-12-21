#include "clean_hydraulics/scout_destination_slide.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_SLIDE_SINK FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    CellKey k{{1,20,0},{0,0,0},0};
    std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
    CHECK(dom.publish(2,{k},reads,get,7)==ClaimState::Accepted);
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{336};};
    const ScoutMotion m{{0.875,20.5,0.5},{0.5,0,0}};
    const std::array<double,3> normal{0,1,0};
    ScoutSinkDeclaration d;d.id=3;d.material=9;d.revision=7;d.generation=1;
    d.cell={{0,20,0},{14,8,8},4};d.authorized=true;d.available=true;
    std::vector<ScoutSinkDeclaration> sinks{d};
    auto probe=[&](double lo,double hi){return scout_destination_slide_interval(dom,m,normal,10,0,lo,hi,1,9,7,1,sinks,level);};
    auto run=[&](){
        ScoutArbitration a(0.5,7,1);auto state=ScoutArbitrationState::Pending;
        for(int i=0;i<1000&&state==ScoutArbitrationState::Pending;++i)state=a.advance(probe,7,1,1);
        return std::make_pair(state,a.result());
    };
    auto hit=run();CHECK(hit.first==ScoutArbitrationState::Candidate&&hit.second.kind==ScoutEncounter::Sink&&hit.second.id==3);
    sinks[0].available=false;hit=run();CHECK(hit.first==ScoutArbitrationState::Waiting&&hit.second.id==0);
    sinks[0]=d;sinks[0].revision=6;hit=run();CHECK(hit.first==ScoutArbitrationState::Waiting&&hit.second.id==0);
    sinks[0]=d;sinks[0].authorized=false;hit=run();CHECK(hit.first==ScoutArbitrationState::Candidate&&hit.second.id==2);
    sinks[0]=d;sinks[0].material=10;hit=run();CHECK(hit.first==ScoutArbitrationState::Candidate&&hit.second.id==2);
    sinks[0]=d;sinks[0].cell=k;hit=run();CHECK(hit.first==ScoutArbitrationState::Unresolved&&hit.second.id==0);
    sinks={d,d};sinks[1].id=4;hit=run();CHECK(hit.first==ScoutArbitrationState::Unresolved&&hit.second.id==0);
    std::cout<<"C5_SLIDE_SINK PASS ordering unavailable stale unauthorized material overlap multiple"<<std::endl;
}
