#include "clean_hydraulics/scout_slide_admission.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F4 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true;double floor_y=0.5;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=available;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-floor_y);
        return f;
    };
    ScoutMotion m{{0.25,0.625,0.5},{1,0,0}};
    ScoutImpactCandidate c{{0.1,0.100001,{0,{0,1,0}}},{{0.9,0.5,0.5},{0.5,0,0}}};
    auto s=scout_slide_admission(get,m,c,0.25,7);
    CHECK(s&&s->position==m.position&&s->velocity==m.velocity);
    m.velocity[1]=-1;
    CHECK(!scout_slide_admission(get,m,c,0.25,7));
    m.velocity[1]=0;c.crossing.surface.normal={1,0,0};
    CHECK(!scout_slide_admission(get,m,c,0.25,7));
    c.crossing.surface.normal={0,1,0};
    CHECK(!scout_slide_admission(get,m,c,0.25,8));
    available=false;
    CHECK(!scout_slide_admission(get,m,c,0.25,7));
    available=true;floor_y=0.1;
    CHECK(!scout_slide_admission(get,m,c,0.25,7));
    std::cout<<"SCOUT2F4 PASS"<<std::endl;
}
