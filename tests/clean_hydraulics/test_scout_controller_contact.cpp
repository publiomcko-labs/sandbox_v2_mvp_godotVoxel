#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F2 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto get=[](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=true;f.revision=7;
        f.corners.fill(k[0]>=1?-1.0f:1.0f);return f;
    };
    ScoutMotion start{{0.5,5.5,0.5},{2,0,0}};
    std::array<double,2> reference{};
    for(std::size_t b:{1u,7u,4096u}){
        ScoutController c(start,9.81,1,10,20,7,1);
        auto state=ScoutControllerState::Running;
        for(int i=0;i<200000&&state==ScoutControllerState::Running;++i){
            CHECK(!c.contact_interval());
            state=c.advance(get,7,1,b);
        }
        CHECK(state==ScoutControllerState::ContactUnresolved);
        CHECK(c.steps()==0&&c.charged_length()==0);
        CHECK(c.motion().position==start.position&&c.motion().velocity==start.velocity);
        CHECK(c.contact_interval());
        const auto x=*c.contact_interval();
        CHECK(x[0]>0&&x[1]>x[0]&&x[1]-x[0]<0.001);
        if(b==1)reference=x;else CHECK(x==reference);
        CHECK(c.advance(get,8,1,b)==ScoutControllerState::Stale&&!c.contact_interval());
    }
    std::cout<<"SCOUT2F2 PASS"<<std::endl;
}
