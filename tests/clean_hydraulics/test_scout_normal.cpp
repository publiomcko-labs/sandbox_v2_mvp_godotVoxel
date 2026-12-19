#include "clean_hydraulics/scout_normal.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2C3 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    FieldCell f;f.available=true;f.revision=7;
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
        f.corners[z*4+x*2+y]=float(y)-0.5f;
    auto n=scout_surface(f,{0.5,0.5,0.5},7);
    CHECK(n&&n->normal[0]==0&&n->normal[1]==1&&n->normal[2]==0);
    CHECK(!scout_surface(f,{0.5,0.75,0.5},7));
    CHECK(!scout_surface(f,{0,0.5,0.5},7));
    CHECK(!scout_surface(f,{0.5,0.5,0.5},8));
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
        f.corners[z*4+x*2+y]=float(y)-float(x);
    n=scout_surface(f,{0.5,0.5,0.5},7);
    CHECK(n&&std::abs(n->normal[0]+std::sqrt(0.5))<1e-12);
    CHECK(std::abs(n->normal[1]-std::sqrt(0.5))<1e-12);
    f.corners.fill(0);
    CHECK(!scout_surface(f,{0.5,0.5,0.5},7));
    f.available=false;
    CHECK(!scout_surface(f,{0.5,0.5,0.5},7));
    std::cout<<"SCOUT2C3 PASS"<<std::endl;
}
