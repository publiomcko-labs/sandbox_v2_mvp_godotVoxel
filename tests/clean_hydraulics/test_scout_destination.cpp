#include "clean_hydraulics/scout_destination.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    CellKey k{{1,0,0},{0,0,0},0};
    std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
    CHECK(dom.publish(2,{k},reads,get,7)==ClaimState::Accepted);
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{16};};
    ScoutMotion m{{0.5,0.75,0.5},{3,0,0}};
    ScoutSinkDeclaration d;d.id=42;d.material=9;d.revision=7;d.generation=3;
    d.authorized=true;d.available=true;d.cell.root={2,0,0};
    std::vector<ScoutSinkDeclaration> ds{d};
    auto probe=[&](double lo,double hi){return scout_destination_interval(dom,m,1,lo,hi,1,9,7,3,ds,level);};
    CHECK(probe(0,1).kind==ScoutEncounter::Ambiguous);
    for(std::size_t budget:{1u,7u,4096u}){
        ScoutArbitration a(1,7,3);
        for(int i=0;i<1000&&a.advance(probe,7,3,budget)==ScoutArbitrationState::Pending;++i){}
        CHECK(a.result().kind==ScoutEncounter::Receiver&&a.result().id==2);
    }
    dom.suspend(2,7);
    CHECK(probe(0,1).kind==ScoutEncounter::Unknown);
    std::cout<<"SCOUT_DESTINATION PASS"<<std::endl;
}
