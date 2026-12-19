#include "clean_hydraulics/scout_contact_candidate.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F3 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true,solid=false;
    auto get=[&](const std::array<std::int32_t,3>&){
        FieldCell f;f.available=available;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=solid?1.0f:float(y)-0.5f;
        return f;
    };
    ScoutMotion start{{0.25,5.75,0.5},{1,0,0}};
    const std::array<double,2> b{0.1,0.11};
    auto c=scout_impact_candidate(get,start,10,0.5,b,0.3,7);
    CHECK(c&&std::abs(c->tangent.position[1]-5.5)<1e-8);
    CHECK(c->tangent.velocity[0]==0.5&&c->tangent.velocity[1]==0);
    CHECK(c->crossing.free_time>b[1]);
    CHECK(!scout_impact_candidate(get,start,10,0.5,b,0.3,8));
    CHECK(!scout_impact_candidate(get,start,10,0.5,b,0.1,7));
    available=false;
    CHECK(!scout_impact_candidate(get,start,10,0.5,b,0.3,7));
    available=true;solid=true;
    CHECK(!scout_impact_candidate(get,start,10,0.5,b,0.3,7));
    std::cout<<"SCOUT2F3 PASS"<<std::endl;
}
