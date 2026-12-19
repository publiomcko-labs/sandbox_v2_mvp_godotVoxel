#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 std::vector<std::uint8_t> bytes(3*2*2*2,127);
 Sdf16Capture c{{0,0,0},{3,2,2},7,true,bytes}; Envelope e{{0,0,0},{1,0,0}};
 for(std::size_t budget: {1u,256u,4096u}){
 IncrementalProbe p(c,{0,0,0},e,16); IncrementalProbe::Step s; std::size_t calls=0;
 do {s=p.advance(7,true,budget,1000);assert(s.operations<=budget);if(s.result.state==DemandState::Pending)assert(s.result.capacity_ml==0);assert(++calls<10000);}while(s.result.state==DemandState::Pending);
 assert(s.result.state==DemandState::LevelReached&&s.result.capacity_ml==2000000&&s.result.leaves==2&&s.result.reads==2);
 assert(p.advance(7,false,budget,1000).result.capacity_ml==0);assert(p.advance(7,true,budget,1000).result.state==DemandState::Unknown);
 }
 IncrementalProbe p(c,{0,0,0},e,16);p.advance(7,true,1,1000);assert(p.advance(8,true,1,1000).result.state==DemandState::Stale);
 IncrementalProbe d(c,{0,0,0},e,16);for(int i=0;i<20 && d.seen_count()<2;++i)d.advance(7,true,256,1000);assert(d.seen_count()>1);assert(!d.drain(1,1000));std::size_t drains=0;while(!d.drain(256,1000))assert(++drains<10000);assert(d.seen_count()==0);assert(d.advance(7,true,256,1000).result.capacity_ml==0);
 std::cout<<"DOM6D3D1 PASS\n";
}
