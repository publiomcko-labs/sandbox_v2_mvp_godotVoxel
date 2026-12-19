#include "clean_hydraulics/scout_support.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2D3 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    FieldCell f;f.available=true;f.revision=7;
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
        f.corners[z*4+x*2+y]=float(y)-0.5f;
    auto s=scout_support(f,{0.5,0.625,0.5},0.25,7);
    CHECK(s.state==ScoutSupportState::Candidate&&s.normal[1]==1&&s.distance==0.125);
    CHECK(scout_support(f,{0.5,0.875,0.5},0.25,7).state==ScoutSupportState::FreeBelow);
    CHECK(scout_support(f,{0.5,0.375,0.5},0.25,7).state==ScoutSupportState::Inconclusive);
    CHECK(scout_support(f,{0.5,0.125,0.5},0.25,7).state==ScoutSupportState::Inconclusive);
    CHECK(scout_support(f,{0.5,0.625,0.5},0.25,8).state==ScoutSupportState::Unknown);
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
        f.corners[z*4+x*2+y]=float(y)-float(x);
    s=scout_support(f,{0.5,0.625,0.5},0.25,7);
    CHECK(s.state==ScoutSupportState::Candidate);
    CHECK(std::abs(s.normal[0]+std::sqrt(0.5))<1e-12);
    f.available=false;
    CHECK(scout_support(f,{0.5,0.625,0.5},0.25,7).state==ScoutSupportState::Unknown);
    std::cout<<"SCOUT2D3 PASS"<<std::endl;
}
