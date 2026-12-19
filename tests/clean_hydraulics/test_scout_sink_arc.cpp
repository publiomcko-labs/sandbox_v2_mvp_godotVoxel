#include "clean_hydraulics/scout_sink_arc.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutMotion m{{0.5,0.5,0.5},{4,0,0}};
    ScoutSinkDeclaration d;d.id=42;d.material=9;d.revision=7;d.generation=3;
    d.authorized=true;d.available=true;d.cell.root={1,0,0};
    std::vector<ScoutSinkDeclaration> ds{d};
    auto probe=[&](double lo,double hi){return scout_sink_arc(m,1,lo,hi,9,7,3,ds);};
    CHECK(probe(0,0.1).kind==ScoutEncounter::Clear);
    CHECK(probe(0,0.5).kind==ScoutEncounter::Sink);
    CHECK(probe(0.5,1).kind==ScoutEncounter::Clear);
    ds[0].available=false;
    CHECK(probe(0,0.5).kind==ScoutEncounter::Unknown);
    ds[0].available=true;ds[0].material=10;
    CHECK(probe(0,0.5).kind==ScoutEncounter::Clear);
    std::cout<<"SCOUT_SINK_ARC PASS"<<std::endl;
}
