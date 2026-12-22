#include "clean_hydraulics/spill_route_destination.hpp"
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
 std::uint64_t generation=11;
 int retained=0,released=0;
 std::vector<std::uint8_t> root_bytes(16,127);
 auto current=[&](){return generation;};
 auto capture_root=[&](const DependencyRoot& root){return ScoutGeoCapture{root,7,true,root_bytes,generation};};
 auto retain=[&](std::uint64_t owner,const DependencyRoot&,std::uint64_t gen){
  assert(owner==42&&gen==11);++retained;return true;
 };
 auto release=[&](std::uint64_t owner,const DependencyRoot&){assert(owner==42);++released;return true;};
 SpillSource source(upper,42,7,11);
 assert(source.valid(7,11,true));
 assert(source.contains({0,0,0})&&source.contains({15,31,15}));
 assert(!source.contains({16,8,8})&&!source.contains({8,32,8}));
 DomainPublication dom(7);
 const CellKey receiver{{2,0,0},{0,0,0},0};
 auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
 std::map<DependencyRoot,FieldCell> reads{{receiver.root,get(receiver.root)}};
 assert(dom.publish(2,{receiver},reads,get,7)==ClaimState::Accepted);
 ScoutSinkDeclaration sink{42,9,7,11,{{4,0,0},{0,0,0},0},true,true};
 auto resolve=[&](TickPoint p,const std::vector<ScoutSinkDeclaration>& sinks){
  return spill_observed_destination(dom,source,p,9,7,generation,true,sinks);
 };
 auto own=sink;own.cell={{0,0,0},{0,0,0},0};
 assert(resolve({8,8,8},{own}).kind==SpillDestination::Unknown);
 assert(resolve({40,8,8},{}).kind==SpillDestination::ConnectedStorage);
 assert(resolve({72,8,8},{}).kind==SpillDestination::Unknown);
 assert(resolve({72,8,8},{sink}).kind==SpillDestination::VerifiedDrain);
 auto overlap=sink;overlap.cell=receiver;
 assert(resolve({40,8,8},{overlap}).kind==SpillDestination::Unknown);
 auto other=sink;other.id=43;
 assert(resolve({72,8,8},{sink,other}).kind==SpillDestination::Unknown);
 auto route=[&](const std::vector<TickPoint>& points,const std::vector<ScoutSinkDeclaration>& sinks){
  return spill_observed_route_destination(dom,source,points,9,7,generation,true,sinks);
 };
 const std::vector<TickPoint> clear{{16,8,8},{17,8,8},{17,8,24},{72,8,24},{72,8,8}};
 assert(route(clear,{sink}).kind==SpillDestination::VerifiedDrain);
 assert(route({{16,8,8},{17,8,8},{72,8,8}},{sink}).kind==SpillDestination::Unknown);
 assert(route({{16,8,8},{-1,8,8},{-1,8,24},{72,8,24},{72,8,8}},{sink}).kind==SpillDestination::Unknown);
 auto earlier=sink;earlier.id=44;earlier.cell={{1,0,1},{0,0,0},0};
 assert(route(clear,{sink,earlier}).kind==SpillDestination::Unknown);
 auto stale=earlier;stale.generation=12;
 assert(route(clear,{sink,stale}).kind==SpillDestination::Unknown);
 assert(route(clear,{}).kind==SpillDestination::Unknown);
 dom.suspend(2,7);
 assert(route({{16,8,8},{17,8,8},{72,8,8}},{sink}).kind==SpillDestination::Unknown);
 assert(resolve({40,8,8},{overlap}).kind==SpillDestination::Unknown);
 assert(resolve({72,8,8},{sink}).kind==SpillDestination::VerifiedDrain);
 assert(source.read(capture_root,current,retain,{0,0,0},7,true).available);
 assert(source.read(capture_root,current,retain,{0,0,0},7,true).available);
 assert(source.read(capture_root,current,retain,{0,1,0},7,true).available);
 assert(retained==2&&source.drain(release,1)==0);
 generation=12;
 assert(resolve({72,8,8},{sink}).kind==SpillDestination::Unknown);
 assert(!source.read(capture_root,current,retain,{0,0,0},7,true).available);
 generation=11;
 assert(!source.valid(7,11,true));
 assert(source.drain(release,1)==1&&!source.drained());
 assert(source.drain(release,1)==1&&source.drained()&&released==2);
 bool rejected=false;
 try{SpillSource invalid(upper,43,7,12);(void)invalid;}catch(const std::invalid_argument&){rejected=true;}
 assert(rejected);
 assert(upper.advance(field,7,11,false,1)==SpillLevelState::Stale);
 std::cout<<"DOM8C ROUTE DESTINATION PASS\n";
}
