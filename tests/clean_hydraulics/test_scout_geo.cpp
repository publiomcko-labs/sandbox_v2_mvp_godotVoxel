#include "clean_hydraulics/scout_geo.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    const DependencyRoot root{-1,2,3};
    std::array<std::uint8_t,16> bytes{0,128,1,128,0,0,255,127,1,0,255,255,0,64,0,192};
    ScoutGeoCapture c{root,7,true,bytes};
    const auto f=scout_geo_cell(c,root,7);
    CHECK(f.available&&f.revision==7);
    CHECK(f.corners[0]==-(1.0f/0.002f)&&f.corners[1]==-(1.0f/0.002f)&&f.corners[2]==0&&f.corners[3]==(1.0f/0.002f));
    CHECK(f.corners[4]>0&&f.corners[5]<0&&f.corners[6]>250&&f.corners[7]<-250);
    CHECK(classify(f,Box{},7).state==Geometry::Mixed);
    CHECK(!scout_geo_cell(c,root,8).available);
    CHECK(!scout_geo_cell(c,{0,2,3},7).available);
    c.available=false;CHECK(!scout_geo_cell(c,root,7).available);
    c.available=true;c.bytes=c.bytes.first(15);CHECK(!scout_geo_cell(c,root,7).available);
    std::cout<<"SCOUT_GEO PASS"<<std::endl;
}
