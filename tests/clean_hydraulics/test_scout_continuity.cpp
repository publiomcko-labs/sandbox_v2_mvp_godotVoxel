#include "clean_hydraulics/scout_step.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2C1 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    auto free=[](const std::array<std::int32_t,3>&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    ScoutMotion start{{-0.513,20.017,0.503},{2,0,0}};
    ScoutMotion reference{};
    for(std::size_t b:{1u,7u,4096u}){
        auto m=start;double elapsed=0;
        for(int n=0;n<20;++n){
            ScoutStep s(m,9.81,0.25,7);
            PathState state=PathState::Pending;
            for(int i=0;i<10000&&state==PathState::Pending;++i)state=s.advance(free,7,b);
            CHECK(state==PathState::Free&&s.result());
            m=*s.result();elapsed+=s.duration();
        }
        const auto expected=scout_ballistic(start,9.81,elapsed);
        for(std::size_t i=0;i<3;++i){
            CHECK(std::abs(m.position[i]-expected.position[i])<1e-10);
            CHECK(std::abs(m.velocity[i]-expected.velocity[i])<1e-10);
        }
        if(b==1)reference=m;
        else CHECK(m.position==reference.position&&m.velocity==reference.velocity);
    }
    std::cout<<"SCOUT2C1 PASS"<<std::endl;
}
