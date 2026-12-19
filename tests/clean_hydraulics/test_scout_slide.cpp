#include "clean_hydraulics/scout_slide.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"SCOUT2D1 FAIL line="<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    const std::array<double,3> up{0,1,0};
    const auto v=scout_impact({2,-4,0},up,0.5);
    CHECK(v[0]==1&&v[1]==0&&v[2]==0);
    ScoutMotion s{{0,0,0},v};
    const auto flat=scout_slide(s,up,10,2,1);
    CHECK(std::abs(flat.velocity[0]-std::exp(-2.0))<1e-12);
    CHECK(std::abs(flat.position[0]-(1-std::exp(-2.0))/2)<1e-12);
    const double q=std::sqrt(0.5);
    const std::array<double,3> slope{-q,q,0};
    ScoutMotion rest{};
    const auto fall=scout_slide(rest,slope,10,0,1);
    CHECK(std::abs(fall.velocity[0]+5)<1e-12&&std::abs(fall.velocity[1]+5)<1e-12);
    CHECK(std::abs(scout_dot(fall.velocity,slope))<1e-12);
    const auto full=scout_slide(rest,slope,10,1.5,1);
    const auto half=scout_slide(scout_slide(rest,slope,10,1.5,0.5),slope,10,1.5,0.5);
    for(std::size_t i=0;i<3;++i){
        CHECK(std::abs(full.position[i]-half.position[i])<1e-12);
        CHECK(std::abs(full.velocity[i]-half.velocity[i])<1e-12);
    }
    bool rejected=false;
    try{(void)scout_slide(rest,{0,-1,0},10,0,1);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    std::cout<<"SCOUT2D1 PASS"<<std::endl;
}
