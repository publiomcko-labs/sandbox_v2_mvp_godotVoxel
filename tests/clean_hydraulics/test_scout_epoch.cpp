#include "clean_hydraulics/scout_epoch.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutEpoch e(7);CHECK(e.matches(7,1));
    CHECK(e.notify(ScoutEvent::Stock,7)&&e.matches(7,2)&&!e.matches(7,1));
    CHECK(e.notify(ScoutEvent::Availability,7)&&e.matches(7,3));
    CHECK(e.notify(ScoutEvent::Topology,7)&&e.matches(7,4));
    CHECK(e.notify(ScoutEvent::Mod,7)&&e.matches(7,5));
    CHECK(!e.notify(ScoutEvent::Stock,8)&&e.matches(7,5));
    CHECK(e.notify(ScoutEvent::Terrain,8)&&e.matches(8,6));
    CHECK(e.notify(ScoutEvent::Terrain,8)&&e.matches(8,6));
    CHECK(!e.notify(ScoutEvent::Terrain,7)&&e.matches(8,6));
    CHECK(!e.notify(static_cast<ScoutEvent>(99),8)&&e.matches(8,6));
    CHECK(!e.matches(8,0));
    std::cout<<"SCOUT_EPOCH PASS"<<std::endl;
}
