#include "clean_hydraulics/scout_recovery_slide.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F9 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=available;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    ScoutMotion m{{0.25,5.875,0.5},{0.5,-1,0}};
    ScoutController c(m,10,0.5,10,20,7,1);
    auto state=ScoutControllerState::Running;
    for(int i=0;i<200000&&state==ScoutControllerState::Running;++i)state=c.advance(get,7,1,7);
    CHECK(state==ScoutControllerState::ContactUnresolved&&c.first_impact());
    auto slide=scout_recovery_slide(get,c,10,0.5,1.5,0.1,0.25,7);
    CHECK(slide&&!slide->result());
    PathState s=PathState::Pending;
    for(int i=0;i<200000&&s==PathState::Pending;++i)s=slide->advance(get,7,7);
    CHECK(s==PathState::Free&&slide->result());
    CHECK(slide->result()->position[1]>5.5);
    CHECK(c.motion().position==m.position);
    available=false;
    CHECK(!scout_recovery_slide(get,c,10,0.5,1.5,0.1,0.25,7));
    CHECK(c.advance(get,8,1,7)==ScoutControllerState::Stale);
    CHECK(!scout_recovery_slide(get,c,10,0.5,1.5,0.1,0.25,8));
    std::cout<<"SCOUT2F9 PASS"<<std::endl;
}
