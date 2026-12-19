#include "clean_hydraulics/scout_controller.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F1 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true,solid=false;
    auto get=[&](const std::array<std::int32_t,3>&){
        FieldCell f;f.available=available;f.revision=7;f.corners.fill(solid?-1.0f:1.0f);return f;
    };
    ScoutMotion start{{0.513,20.017,0.503},{2,0,0}},reference{};
    auto run=[&](ScoutController& c,std::size_t b){
        for(int i=0;i<200000;++i){auto s=c.advance(get,7,1,b);if(s!=ScoutControllerState::Running)return s;}
        return ScoutControllerState::Running;
    };
    for(std::size_t b:{1u,7u,4096u}){
        ScoutController c(start,9.81,0.25,2,20,7,1);
        CHECK(c.advance(get,7,1,0)==ScoutControllerState::Running&&c.steps()==0);
        CHECK(run(c,b)==ScoutControllerState::ResourceLimit);
        CHECK(c.steps()==8&&c.charged_length()==2);
        if(b==1)reference=c.motion();else CHECK(c.motion().position==reference.position&&c.motion().velocity==reference.velocity);
        CHECK(c.advance(get,7,2,b)==ScoutControllerState::Stale);
    }
    ScoutController limited(start,9.81,0.25,10,1,7,1);
    CHECK(run(limited,7)==ScoutControllerState::ResourceLimit&&limited.steps()==1);
    available=false;
    ScoutController u(start,9.81,0.25,2,20,7,1);
    CHECK(run(u,7)==ScoutControllerState::PendingUnknown&&u.steps()==0);
    CHECK(u.motion().position==start.position);
    available=true;solid=true;
    ScoutController w(start,9.81,0.25,2,20,7,1);
    CHECK(run(w,7)==ScoutControllerState::ContactUnresolved&&w.steps()==0);
    CHECK(w.motion().position==start.position&&w.motion().velocity==start.velocity);
    std::cout<<"SCOUT2F1 PASS"<<std::endl;
}
