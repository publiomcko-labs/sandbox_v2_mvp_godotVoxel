#include "clean_hydraulics/scout_planar_support.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2F11 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    bool available=true,curved=false;
    auto get=[&](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=available;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-0.5);
        if(curved)f.corners[7]+=0.125f;
        return f;
    };
    ScoutMotion m{{0.25,0.625,0.5},{0.5,0,0}};
    const std::array<double,3> n{0,1,0};
    CHECK(scout_planar_support(get,m,n,10,1.5,0.1,0.25,7));
    CHECK(!scout_planar_support(get,m,n,10,1.5,0.1,0.25,8));
    CHECK(!scout_planar_support(get,m,n,10,1.5,0.1,0.05,7));
    m.position[0]=0.99;
    CHECK(!scout_planar_support(get,m,n,10,1.5,0.1,0.25,7));
    m.position[0]=0.25;curved=true;
    CHECK(!scout_planar_support(get,m,n,10,1.5,0.1,0.25,7));
    curved=false;available=false;
    CHECK(!scout_planar_support(get,m,n,10,1.5,0.1,0.25,7));
    std::cout<<"SCOUT2F11 PASS"<<std::endl;
}
