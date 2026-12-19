#include "clean_hydraulics/snapshot_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    std::array<std::uint8_t,16> bytes{};for(std::size_t i=0;i<bytes.size();i+=2){bytes[i]=255;bytes[i+1]=127;}
    Sdf16Capture capture{{0,0,0},{2,2,2},7,true,bytes};
    const Envelope e{{0,0,0},{0,0,0}};
    auto p=probe_snapshot(capture,{0,0,0},e,7,16,4096);
    assert(p.state==DemandState::LevelReached&&p.capacity_ml==1000000&&p.leaves==1&&p.reads==1&&p.boundary);
    p=probe_snapshot(capture,{0,0,0},e,7,16,1);assert(p.state==DemandState::Pending&&p.capacity_ml==0);
    p=probe_snapshot(capture,{0,0,0},e,8,16,4096);assert(p.state==DemandState::Unknown&&p.capacity_ml==0);
    capture.available=false;p=probe_snapshot(capture,{0,0,0},e,7,16,4096);assert(p.state==DemandState::Unknown);
    std::cout<<"DOM6B1 PASS\n";
}
