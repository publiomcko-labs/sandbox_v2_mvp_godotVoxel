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
 const Envelope e{{0,0,0},{3,3,3}};
 const CellKey a{{1,1,1},{0,0,0},0};
 auto free=[](Root){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
 BoundaryScan boundary({a},e,7);
 assert(boundary.advance(free,7,4096)==BoundaryState::Complete);
 const BoundaryTile target{{31,20,20},0,1,BoundaryKind::FreeExterior};
 const std::vector<TickPoint> route{{32,20,20},{33,20,20},{40,30,20},{48,18,20}};
 for(std::size_t budget:{1u,17u,4096u}){
  SpillCandidates candidates(boundary,32,7,11,1,262144);
  auto proposal=[&](const BoundaryTile& tile,std::int64_t h)->std::optional<std::vector<TickPoint>>{
   assert(h==32);if(tile==target)return route;return {};
  };
  auto destination=[&](TickPoint p,std::uint64_t rev,std::uint64_t gen){
   assert(p==route.back());return SpillEndpoint{SpillDestination::VerifiedDrain,42,rev,gen};
  };
  SpillResult result;calls=0;
  do{result=candidates.advance(free,proposal,destination,7,11,budget);assert(++calls<10000);}while(result.state==SpillState::Pending);
  assert(result.state==SpillState::UpperBound&&result.upper_ticks==32&&result.destination==42&&!result.authorized);
  auto unknown=[](TickPoint,std::uint64_t rev,std::uint64_t gen){return SpillEndpoint{SpillDestination::Unknown,0,rev,gen};};
  assert(candidates.advance(free,proposal,unknown,7,11,budget).state==SpillState::Pending);
 }
 SpillCandidates async(boundary,32,7,11,1,262144);
 int polls=0;
 auto asynchronous=[&](const BoundaryTile& tile,std::int64_t h)->SpillProposal{
  assert(h==32);
  if(tile!=target)return {SpillProposalState::Rejected,{}};
  if(++polls<4)return {};
  return {SpillProposalState::Ready,route};
 };
 auto destination=[&](const std::vector<TickPoint>& p,std::uint64_t rev,std::uint64_t gen){
  assert(p==route);return SpillEndpoint{SpillDestination::VerifiedDrain,42,rev,gen};
 };
 SpillResult result;calls=0;
 do{result=async.advance(free,asynchronous,destination,7,11,17);assert(++calls<10000);}while(result.state==SpillState::Pending);
 assert(polls==4&&result.state==SpillState::UpperBound&&result.upper_ticks==32);
 int route_checks=0;
 auto rejected_route=[&](const std::vector<TickPoint>& p,std::uint64_t rev,std::uint64_t gen){
  assert(p==route);++route_checks;return SpillEndpoint{SpillDestination::Unknown,0,rev,gen};
 };
 assert(async.advance(free,asynchronous,rejected_route,7,11,17).state==SpillState::Pending);
 assert(route_checks==1);
 SpillCandidates timeout(boundary,32,7,11,1,262144);
 int pending=0;
 std::optional<BoundaryTile> first;
 auto never=[&](const BoundaryTile& tile,std::int64_t)->SpillProposal{
  if(!first)first=tile;
  assert(tile==*first);++pending;return {};
 };
 calls=0;
 do{result=timeout.advance(free,never,destination,7,11,17);assert(++calls<30000);}while(result.state==SpillState::Pending);
 assert(pending==20000&&timeout.exhausted()&&result.state==SpillState::Inconclusive&&!result.upper_ticks);
 std::cout<<"DOM8C CANDIDATES PASS\n";
}
