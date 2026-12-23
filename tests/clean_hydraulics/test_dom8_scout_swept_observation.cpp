#include "clean_hydraulics/scout_swept_observation.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do { if(!(x)){std::cerr<<"DOM8C SWEPT CORE FAIL line="<<__LINE__<<"\n";return 1;} }while(false)
int main(){
    std::vector<std::uint8_t> raw(4*4*4*2);
    const auto fill=[&](bool slope){
        for(int z=0;z<4;++z)for(int x=0;x<4;++x)for(int y=0;y<4;++y){
            const auto i=std::size_t(2*(z*16+x*4+y));
            const int v=slope?y*64-72:64;
            const auto bits=static_cast<std::uint16_t>(v);
            raw[i]=std::uint8_t(bits&255u);raw[i+1]=std::uint8_t(bits>>8);
        }
    };
    fill(false);
    Sdf16Capture f{{0,0,0},{4,4,4},7,true,raw};
    const std::array<double,3> lo{1.2,1.2,1.2},hi{1.4,1.4,1.4},end{1.3,1.3,1.3};
    auto r=scout_swept_observation(f,lo,hi,end,false,false,7,256);
    CHECK(r.continuous_clear&&r.envelope==PathState::Free&&r.operations<=256&&!r.authorized&&!r.certified);
    r=scout_swept_observation(f,lo,hi,end,false,true,7,256);
    CHECK(!r.continuous_clear&&r.envelope==PathState::Free);
    r=scout_swept_observation(f,lo,hi,end,true,false,7,256);
    CHECK(!r.continuous_clear);
    r=scout_swept_observation(f,lo,hi,end,false,false,8,256);
    CHECK(!r.continuous_clear&&r.envelope==PathState::Unknown);
    r=scout_swept_observation(f,lo,hi,end,false,false,7,1);
    CHECK(!r.continuous_clear&&r.operations==1&&r.envelope==PathState::Pending);
    r=scout_swept_observation(f,{-0.2,1.2,1.2},hi,end,false,false,7,256);
    CHECK(!r.continuous_clear&&r.envelope==PathState::Unknown);
    r=scout_swept_observation(f,lo,hi,{2.,2.,2.},false,false,7,256);
    CHECK(!r.continuous_clear&&r.envelope==PathState::Unknown);
    fill(true);
    r=scout_swept_observation(f,{1.2,0.98,1.2},{1.4,1.25,1.4},{1.3,1.20,1.3},true,false,7,256);
    CHECK(!r.continuous_clear&&r.support.state==ScoutSupportState::Candidate&&r.support.normal[1]>0.999999);
    CHECK(r.operations<=256&&!r.authorized&&!r.certified);
    std::cout<<"DOM8C SWEPT OBSERVATION CORE PASS\n";
}
