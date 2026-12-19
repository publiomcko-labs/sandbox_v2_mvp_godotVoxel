#include "clean_hydraulics/scout_support_world.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2D4 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    double floor_y=0.9;bool missing=false,mismatch=false;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=!(missing&&k[1]==0);f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-floor_y+(mismatch&&k[1]==0?0.1:0));
        return f;
    };
    const std::array<double,3> p{0.5,1.0625,0.5};
    auto s=scout_support_world(get,p,0.25,7);
    CHECK(s.state==ScoutSupportState::Candidate&&std::abs(s.distance-0.1625)<1e-7);
    CHECK(s.normal[1]>0.999);
    floor_y=1.025;
    s=scout_support_world(get,p,0.25,7);
    CHECK(s.state==ScoutSupportState::Candidate&&std::abs(s.distance-0.0375)<1e-7);
    floor_y=0.5;
    CHECK(scout_support_world(get,p,0.25,7).state==ScoutSupportState::FreeBelow);
    mismatch=true;
    CHECK(scout_support_world(get,p,0.25,7).state==ScoutSupportState::Inconclusive);
    mismatch=false;missing=true;
    CHECK(scout_support_world(get,p,0.25,7).state==ScoutSupportState::Unknown);
    missing=false;floor_y=1;
    CHECK(scout_support_world(get,p,0.25,7).state==ScoutSupportState::Inconclusive);
    std::cout<<"SCOUT2D4 PASS"<<std::endl;
}
