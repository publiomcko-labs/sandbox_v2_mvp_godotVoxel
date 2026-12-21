#include "clean_hydraulics/scout_planar_support.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"C5_MULTIROOT FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    int mode=0;
    std::size_t reads=0;
    auto get=[&](const std::array<std::int32_t,3>& k){
        ++reads;
        FieldCell f;f.available=!(mode==1&&k[0]==1);f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=static_cast<float>(double(k[1])+y-0.5);
        if(k[0]==1){
            if(mode==2)for(auto& v:f.corners)v+=0.125f;
            if(mode==3)f.corners[7]+=0.125f;
            if(mode==4)f.revision=8;
            if(mode==5)f.corners.fill(1);
        }
        return f;
    };
    ScoutMotion m{{0.99,0.625,0.5},{0.5,0,0}};
    const std::array<double,3> n{0,1,0};
    CHECK(!scout_planar_support(get,m,n,10,1.5,0.1,0.25,7));
    reads=0;
    CHECK(scout_planar_support_multi(get,m,n,10,1.5,0.1,0.25,7));
    CHECK(reads==2);
    for(mode=1;mode<=5;++mode){
        reads=0;
        CHECK(!scout_planar_support_multi(get,m,n,10,1.5,0.1,0.25,7));
        CHECK(reads<=8);
    }
    mode=0;
    CHECK(!scout_planar_support_multi(get,m,n,10,1.5,0.1,0.05,7));
    m.velocity={20,0,0};reads=0;
    CHECK(!scout_planar_support_multi(get,m,n,10,0,0.2,0.25,7));
    CHECK(reads==0);
    std::cout<<"C5_MULTIROOT PASS crossing unknown discontinuity curved stale edge budget"<<std::endl;
}
