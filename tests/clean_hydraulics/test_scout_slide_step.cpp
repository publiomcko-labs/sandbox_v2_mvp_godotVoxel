#include "clean_hydraulics/scout_slide_step.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2D2 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool wall=false,available=true;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=available;f.revision=7;
        f.corners.fill(wall&&k[0]>=1?-1.0f:1.0f);return f;
    };
    ScoutMotion start{{0.25,2.5,0.5},{2,0,0}};
    const std::array<double,3> up{0,1,0};
    auto run=[&](ScoutSlideStep& p,std::size_t b){
        for(int i=0;i<200000;++i){auto s=p.advance(get,7,b);if(s!=PathState::Pending)return s;}
        return PathState::Pending;
    };
    for(std::size_t b:{1u,7u,4096u}){
        ScoutSlideStep p(start,up,9.81,0.5,1,7);
        CHECK(!p.result());
        CHECK(run(p,b)==PathState::Free&&p.result());
        CHECK(p.result()->position==scout_slide(start,up,9.81,0.5,1).position);
        CHECK(p.advance(get,8,b)==PathState::Stale&&!p.result());
    }
    wall=true;
    ScoutSlideStep w(start,up,9.81,0.5,1,7);
    CHECK(run(w,7)==PathState::Inconclusive&&!w.result());
    available=false;
    ScoutSlideStep u(start,up,9.81,0.5,1,7);
    CHECK(run(u,7)==PathState::Unknown&&!u.result());
    available=true;
    CHECK(run(u,7)==PathState::Unknown&&!u.result());
    std::cout<<"SCOUT2D2 PASS"<<std::endl;
}
