#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F10 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto get=[](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    ScoutMotion m{{0.25,5.875,0.5},{0.5,-1,0}};
    auto run=[&](ScoutController& c,std::size_t b){
        auto s=ScoutControllerState::Running;
        for(int i=0;i<200000&&s==ScoutControllerState::Running;++i)s=c.advance(get,7,1,b);
        return s;
    };
    for(std::size_t b:{1u,7u,4096u}){
        ScoutController c(m,10,0.5,10,20,7,1);
        CHECK(run(c,b)==ScoutControllerState::ContactUnresolved);
        CHECK(c.begin_slide(get,0.5,1.5,0.1,0.25,7,1));
        CHECK(!c.observed_slide()&&c.steps()==1&&c.charged_length()>0.5);
        CHECK(run(c,b)==ScoutControllerState::SlideObserved&&c.observed_slide());
        CHECK(c.motion().position==m.position);
        CHECK(!c.begin_slide(get,0.5,1.5,0.1,0.25,7,1));
        CHECK(c.advance(get,8,1,b)==ScoutControllerState::Stale&&!c.observed_slide());
    }
    ScoutController limited(m,10,0.5,0.5,20,7,1);
    CHECK(run(limited,7)==ScoutControllerState::ContactUnresolved);
    CHECK(!limited.begin_slide(get,0.5,1.5,0.1,0.25,7,1)&&limited.steps()==0);
    std::cout<<"SCOUT2F10 PASS"<<std::endl;
}
