#include "clean_hydraulics/scout_surface_crossing.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2C4 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    FieldCell f;f.available=true;f.revision=7;
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
        f.corners[z*4+x*2+y]=float(y)-0.5f;
    ScoutMotion s{{0.5,0.75,0.5},{0,0,0}};
    auto hit=scout_crossing(f,s,10,0,0.3,7);
    const double t=std::sqrt(0.05);
    CHECK(hit&&hit->free_time<=t+1e-12&&hit->solid_time>=t-1e-12);
    CHECK(hit->solid_time-hit->free_time<1e-9);
    CHECK(hit->surface.normal[1]==1);
    CHECK(!scout_crossing(f,s,10,0,0.1,7));
    CHECK(!scout_crossing(f,s,10,0,0.5,7));
    CHECK(!scout_crossing(f,s,10,0,0.3,8));
    s.velocity[0]=3;
    CHECK(!scout_crossing(f,s,10,0,0.3,7));
    f.available=false;
    CHECK(!scout_crossing(f,s,10,0,0.3,7));
    std::cout<<"SCOUT2C4 PASS"<<std::endl;
}
