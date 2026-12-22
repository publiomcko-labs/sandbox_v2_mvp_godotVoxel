#include "clean_hydraulics/demand.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
// Abstract root graph: deliberately discontinuous provider isolates the
// traversal invariant. Not a continuous SDF or a physical spill certificate.
int main(){
 const Envelope e{{0,0,0},{4,2,1}};
 const TickPoint seed{8,8,8};
 for(bool alternate:{false,true}){
  auto field=[&](Root r){
   FieldCell f;f.available=true;f.revision=9;
   const bool high=(r[2]==0&&((r[0]==0||r[0]==4)||r[1]==2));
   const bool low=alternate&&r[2]==1&&r[1]==1;
   f.corners.fill(high||low?1.0f:-1.0f);return f;
  };
  for(std::size_t budget:{1u,256u,4096u}){
   DemandDiscovery progressive(seed,e,9);
   auto run=[&](DemandDiscovery& d,int level){
    DemandState s;int calls=0;
    do{s=d.advance(field,9,level,budget);assert(++calls<1000000);}while(s==DemandState::Pending);
    assert(s==DemandState::LevelReached);
   };
   for(int level:{16,32,48}){
    run(progressive,level);
    DemandDiscovery direct(seed,e,9);run(direct,level);
    assert(progressive.admitted()==direct.admitted());
    const bool reached=progressive.admitted().count(TickPoint{64,0,0})!=0;
    assert(reached==(level>= (alternate?32:48)));
    for(const auto& [p,k]:progressive.admitted()){
     assert(p[1]+edge(k)<=level);
     assert(classify(field(k.root),box_of(k),9).state==Geometry::Free);
    }
   }
   assert(progressive.advance(field,10,48,budget)==DemandState::Stale);
  }
 }
 std::cout<<"DOM8C REACHABILITY PASS\n";
}
