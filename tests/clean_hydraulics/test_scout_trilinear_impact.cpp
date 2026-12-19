#include "clean_hydraulics/scout_trilinear_impact.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F6 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    FieldCell f;f.available=true;f.revision=7;
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
        f.corners[z*4+x*2+y]=(float(y)-0.5f)*(1.0f+0.5f*float(x));
    ScoutMotion m{{0.5,0.75,0.5},{0,-0.5,0}};
    CHECK(!scout_first_impact(f,m,10,0,0.25,7));
    auto h=scout_trilinear_impact(f,m,10,0,0.25,7);
    const double t=(-0.5+std::sqrt(5.25))/10;
    CHECK(h&&h->free_time<=t+1e-12&&h->solid_time>=t-1e-12);
    CHECK(!scout_trilinear_impact(f,m,10,0,0.25,8));
    m.velocity[1]=0.5;
    CHECK(scout_crossing(f,m,10,0,0.3,7));
    CHECK(!scout_trilinear_impact(f,m,10,0,0.3,7));
    m.velocity[1]=-0.5;
    f.available=false;
    CHECK(!scout_trilinear_impact(f,m,10,0,0.25,7));
    std::cout<<"SCOUT2F6 PASS"<<std::endl;
}
