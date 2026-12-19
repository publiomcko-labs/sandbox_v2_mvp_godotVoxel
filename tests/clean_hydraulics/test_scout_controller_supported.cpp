#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F12 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=available;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-5.5);
        return f;
    };
    ScoutMotion m{{0.25,5.875,0.5},{0.5,-1,0}};
    for(std::size_t b:{1u,7u,4096u}){
        ScoutController c(m,10,0.5,10,20,7,1);
        auto run=[&](){
            auto s=ScoutControllerState::Running;
            for(int i=0;i<200000&&s==ScoutControllerState::Running;++i)s=c.advance(get,7,1,b);
            return s;
        };
        CHECK(run()==ScoutControllerState::ContactUnresolved);
        CHECK(c.begin_slide(get,0.5,1.5,0.1,0.25,7,1));
        CHECK(!c.confirm_slide(get,7,1));
        CHECK(run()==ScoutControllerState::SlideObserved);
        available=false;
        CHECK(!c.confirm_slide(get,7,1)&&c.motion().position==m.position);
        available=true;
        CHECK(c.confirm_slide(get,7,1));
        CHECK(c.advance(get,7,1,b)==ScoutControllerState::Supported);
        const auto p=c.motion().position;
        CHECK(p[1]>5.5&&p[1]<m.position[1]&&p[0]>m.position[0]);
        CHECK(c.continue_slide(get,0.1,7,1));
        CHECK(run()==ScoutControllerState::SlideObserved);
        CHECK(c.confirm_slide(get,7,1)&&c.steps()==2);
        CHECK(c.motion().position[0]>p[0]&&std::abs(c.motion().position[1]-p[1])<1e-12);
        CHECK(!c.continue_slide(get,0.1,8,1));
        CHECK(c.advance(get,7,1,b)==ScoutControllerState::Stale);
    }
    std::cout<<"SCOUT2F12 PASS"<<std::endl;
}
