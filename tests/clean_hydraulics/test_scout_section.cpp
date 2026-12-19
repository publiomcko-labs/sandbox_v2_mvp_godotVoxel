#include "clean_hydraulics/scout_section.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT3C FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto get=[](const std::array<std::int32_t,3>&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    const TickPoint p{8,8,8};
    auto s=scout_section(get,p,0,2,7);
    CHECK(s.state==ScoutSectionState::Certified&&s.tiles==25);
    for(int axis=0;axis<3;++axis)CHECK(scout_section(get,p,axis,2,7).tiles==25);
    auto wall=[&](const std::array<std::int32_t,3>& k){auto f=get(k);if(k[1]==1)f.corners.fill(-1);return f;};
    s=scout_section(wall,{8,15,8},0,2,7);
    CHECK(s.state==ScoutSectionState::Certified&&s.tiles==15);
    CHECK(scout_section(wall,{8,16,8},0,2,7).state==ScoutSectionState::Unresolved);
    CHECK(scout_section(get,p,0,2,8).state==ScoutSectionState::PendingUnknown);
    CHECK(scout_section(get,p,3,2,7).state==ScoutSectionState::Unresolved);
    auto disconnected=[&](const std::array<std::int32_t,3>& k){auto f=get(k);if(k[1]==1)f.corners.fill(-1);return f;};
    s=scout_section(disconnected,{8,15,8},0,16,7);
    CHECK(s.state==ScoutSectionState::Certified&&s.tiles==561);
    std::cout<<"SCOUT3C PASS"<<std::endl;
}
