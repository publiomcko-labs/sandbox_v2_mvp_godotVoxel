#include "clean_hydraulics/spill_level.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 std::vector<std::uint8_t> bytes(2*3*2*2,127);
 Sdf16Capture capture{{0,0,0},{2,3,2},7,true,bytes};
 Envelope envelope{{0,0,0},{0,1,0}};
 IncrementalProbe probe(capture,{8,8,8},envelope,16,false,true);
 auto field=[&](Root r){return capture.read(r,7);};
 SpillLevel premature(probe,7,11,true);
 assert(premature.advance(field,7,11,true,1)==SpillLevelState::Inconclusive);
 auto run=[&](){
  IncrementalProbe::Step step;int calls=0;
  do{step=probe.advance(7,true,256,1000);assert(++calls<10000);}while(step.result.state==DemandState::Pending);
  assert(step.result.state==DemandState::LevelReached);
 };
 run();
 for(std::size_t budget:{1u,17u,4096u}){
  SpillLevel level(probe,7,11,true);
  assert(level.ceiling()==16&&!level.boundary()&&!level.mouths());
  SpillLevelState state;int calls=0;
  do{state=level.advance(field,7,11,true,budget);assert(++calls<10000);}while(state==SpillLevelState::Pending);
  assert(state==SpillLevelState::Ready&&level.boundary()&&level.mouths());
  assert(level.mouths()->size()==1);
  const auto& mouth=level.mouths()->front();
  assert(mouth.axis==1&&mouth.direction==1&&mouth.plane==16&&mouth.area_tiles==256);
  assert(!probe.export_ready());
  assert(level.advance(field,7,12,true,budget)==SpillLevelState::Stale);
  assert(!level.boundary()&&!level.mouths());
 }
 assert(probe.raise_ceiling(32,7,true));run();
 SpillLevel capped(probe,7,11,true,1);
 assert(capped.advance(field,7,11,true,1)==SpillLevelState::Inconclusive);
 SpillLevel upper(probe,7,11,true);
 SpillLevelState state;int calls=0;
 do{state=upper.advance(field,7,11,true,256);assert(++calls<10000);}while(state==SpillLevelState::Pending);
 assert(state==SpillLevelState::Ready&&upper.ceiling()==32&&upper.mouths()->empty());
 assert(!probe.export_ready());
 assert(upper.advance(field,7,11,false,1)==SpillLevelState::Stale);
 std::cout<<"DOM8C LEVEL PASS\n";
}
