#include "clean_hydraulics/spill_candidates.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 std::vector<std::uint8_t> bytes(2*3*2*2,127);
 Sdf16Capture capture{{0,0,0},{2,3,2},7,true,bytes};
 Envelope envelope{{0,0,0},{0,1,0}};
 IncrementalProbe probe(capture,{8,8,8},envelope,16,false,true);
 auto field=[&](Root r){return capture.read(r,7);};
 IncrementalProbe::Step step;int calls=0;
 do{step=probe.advance(7,true,256,1000);assert(++calls<10000);}while(step.result.state==DemandState::Pending);
 assert(step.result.state==DemandState::LevelReached);
 SpillLevel level(probe,7,11,true);
 SpillLevelState state;calls=0;
 do{state=level.advance(field,7,11,true,256);assert(++calls<10000);}while(state==SpillLevelState::Pending);
 assert(state==SpillLevelState::Ready);
 int proposals=0,resolutions=0;
 auto propose=[&](const BoundaryTile&,std::int64_t)->std::optional<std::vector<TickPoint>>{
  ++proposals;return {};
 };
 auto resolve=[&](TickPoint,std::uint64_t r,std::uint64_t g){
  ++resolutions;return SpillEndpoint{SpillDestination::VerifiedDrain,42,r,g};
 };
 for(std::size_t limit:{1u,262144u}){
  SpillCandidates candidates(level,7,11,1,limit);
  SpillResult result;calls=0;
  do{result=candidates.advance(field,propose,resolve,7,11,17);assert(++calls<10000);}while(result.state==SpillState::Pending);
  assert(candidates.exhausted()&&result.state==SpillState::Inconclusive&&!result.upper_ticks&&!result.authorized);
  assert(proposals==0&&resolutions==0);
  assert(candidates.advance(field,propose,resolve,7,12,17).state==SpillState::Stale);
 }
 assert(!probe.export_ready());
 std::cout<<"DOM8C CANDIDATES PASS\n";
}
