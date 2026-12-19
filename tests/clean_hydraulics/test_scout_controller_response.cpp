#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F8 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto get=[](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    ScoutMotion m{{0.25,5.875,0.5},{0.5,-1,0}};
    ScoutController c(m,10,0.5,10,20,7,1);
    CHECK(!c.impact_response(0.5));
    auto state=ScoutControllerState::Running;
    for(int i=0;i<200000&&state==ScoutControllerState::Running;++i)state=c.advance(get,7,1,7);
    CHECK(state==ScoutControllerState::ContactUnresolved);
    auto response=c.impact_response(0.5);
    CHECK(response&&std::abs(response->position[1]-5.5)<1e-8);
    CHECK(response->velocity[0]==0.25&&response->velocity[1]==0);
    CHECK(c.motion().position==m.position&&c.motion().velocity==m.velocity);
    CHECK(!c.impact_response(1.1));
    CHECK(c.advance(get,8,1,7)==ScoutControllerState::Stale&&!c.impact_response(0.5));
    std::cout<<"SCOUT2F8 PASS"<<std::endl;
}
