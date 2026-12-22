#include "clean_hydraulics/demand.hpp"
#include "clean_hydraulics/boundary.hpp"
#include "clean_hydraulics/spill_component.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
// Abstract discontinuous root graph: isolates connectivity, not real SDF.
int main(){
 const Envelope e{{0,0,0},{4,2,1}};
 const TickPoint seed{8,8,8};
 for(bool alternate:{false,true}){
  auto field=[&](Root r){
   FieldCell f;f.available=true;f.revision=9;
   const bool high=r[2]==0&&((r[0]==0||r[0]==4)||r[1]==2);
   const bool low=alternate&&r[2]==1&&r[1]==1;
   f.corners.fill(high||low?1.0f:-1.0f);return f;
  };
  for(std::size_t budget:{1u,256u,4096u}){
   DemandDiscovery d(seed,e,9,65536,nullptr,true,true,true,false,true);
   assert(!d.observed_member(seed,9));
   assert(!d.observed_ceiling(9));
   for(int level:{16,32,48}){
    DemandState state;int calls=0;
    do{state=d.advance(field,9,level,budget);assert(++calls<1000000);}while(state==DemandState::Pending);
    assert(state==DemandState::LevelReached);
    const bool reached=d.admitted().count(TickPoint{64,0,0})!=0;
    assert(reached==(level>=(alternate?32:48)));
    assert(d.observed_member(seed,9));
    assert(d.observed_member(TickPoint{72,8,8},9)==reached);
    assert(!d.observed_member(TickPoint{72,8,8},10));
    assert(!d.observed_member(TickPoint{80,8,8},9));
    ScoutMotion point{};point.position={4.5,0.5,0.5};
    ScoutSinkDeclaration sink{};sink.id=42;sink.material=1;sink.revision=9;sink.generation=3;sink.cell=CellKey{{4,0,0},{0,0,0},0};sink.authorized=true;sink.available=true;
    assert(scout_sink(point,1,9,3,{sink}).state==ScoutSinkState::Candidate);
    assert(scout_sink(point,1,9,3,{}).state==ScoutSinkState::None);
    const TickPoint target{72,8,8};
    const auto observed=observe_component_drain(d,target,1,9,3,{sink});
    assert(observed.reachable==reached&&!observed.authorized);
    assert(observed.connectivity_ceiling.has_value()==reached);
    if(reached)assert(*observed.connectivity_ceiling==level);
    assert(observed.destination==(reached?42u:0u));
    assert(!observe_component_drain(d,target,1,9,3,{}).reachable);
    assert(!observe_component_drain(d,target,1,10,3,{sink}).reachable);
    assert(!observe_component_drain(d,target,1,9,4,{sink}).reachable);
    const auto chain=d.observed_chain(target,9);
    assert(!chain.empty()==reached);
    assert(d.observed_chain(target,9,1).empty());
    for(std::size_t n=1;n<chain.size();++n)
     assert(face_connection(chain[n-1],field(chain[n-1].root),chain[n],field(chain[n].root),9)==PathState::Free);
    DomainPublication clear(9);
    assert(observe_component_witness(clear,d,target,1,9,3,{sink}).reachable==reached);
    if(reached){
     const auto middle=chain[chain.size()/2];
     std::map<DependencyRoot,FieldCell> middle_reads{{middle.root,field(middle.root)}};
     assert(clear.publish(3,{middle},middle_reads,field,9)==ClaimState::Accepted);
     assert(!observe_component_witness(clear,d,target,1,9,3,{sink}).reachable);
     DomainPublication empty(9);
     auto early=sink;early.id=99;early.cell=middle;
     assert(!observe_component_witness(empty,d,target,1,9,3,{sink,early}).reachable);
    }
    DomainPublication dom(9);
    assert(observe_unowned_component_drain(dom,d,target,1,9,3,{sink}).reachable==reached);
    const auto receiver=sink.cell;
    std::map<DependencyRoot,FieldCell> reads{{receiver.root,field(receiver.root)}};
    assert(dom.publish(2,{receiver},reads,field,9)==ClaimState::Accepted);
    assert(!observe_unowned_component_drain(dom,d,target,1,9,3,{sink}).reachable);
    dom.suspend(2,9);
    assert(!observe_unowned_component_drain(dom,d,target,1,9,3,{sink}).reachable);
    auto competing=sink;competing.id=43;
    assert(!observe_component_drain(d,target,1,9,3,{sink,competing}).reachable);
    sink.available=false;
    assert(!observe_component_drain(d,target,1,9,3,{sink}).reachable);
    assert(scout_sink(point,1,9,3,{sink}).state==ScoutSinkState::PendingUnknown);
    sink.available=true;
    assert(scout_sink(point,1,9,4,{sink}).state==ScoutSinkState::Stale);
    std::vector<CellKey> cells;
    for(const auto& entry:d.admitted())cells.push_back(entry.second);
    BoundaryScan boundary(cells,e,9);
    BoundaryState bs;calls=0;
    do{bs=boundary.advance(field,9,budget);assert(++calls<1000000);}while(bs==BoundaryState::Pending);
    assert(bs==BoundaryState::Complete);
    if(reached){
     for(const auto& tile:*boundary.result()){
      if(tile.kind!=BoundaryKind::FreeExterior)continue;
      auto q=tile.inside;q[tile.axis]+=tile.direction;
      assert(!(q[0]>=64&&q[0]<80&&q[1]>=0&&q[1]<16&&q[2]>=0&&q[2]<16));
     }
    }
   }
   assert(d.advance(field,10,48,budget)==DemandState::Stale);
   assert(!d.observed_member(seed,9));
  }
 }
 std::cout<<"DOM8C COMPONENT CAUSAL PASS\n";
}
