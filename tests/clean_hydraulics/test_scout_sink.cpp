#include "clean_hydraulics/scout_sink.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT3B FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutMotion p{{0.5,-0.5,0.5},{}};
    CHECK(scout_sink(p,9,7,3,{}).state==ScoutSinkState::None);
    ScoutSinkDeclaration d{42,9,7,3,{{0,-1,0},{0,0,0},0},true,true};
    CHECK(scout_sink(p,9,7,3,{d}).id==42);
    CHECK(scout_sink(p,8,7,3,{d}).state==ScoutSinkState::None);
    CHECK(scout_sink(p,9,8,3,{d}).state==ScoutSinkState::Stale);
    CHECK(scout_sink(p,9,7,4,{d}).state==ScoutSinkState::Stale);
    auto other=d;other.id=43;
    CHECK(scout_sink(p,9,7,3,{d,other}).state==ScoutSinkState::Unresolved);
    d.available=false;
    CHECK(scout_sink(p,9,7,3,{d}).state==ScoutSinkState::PendingUnknown);
    d.authorized=false;
    CHECK(scout_sink(p,9,7,3,{d}).state==ScoutSinkState::None);
    d.authorized=true;d.available=true;p.position[1]=0;
    CHECK(scout_sink(p,9,7,3,{d}).state==ScoutSinkState::None);
    std::cout<<"SCOUT3B PASS"<<std::endl;
}
