#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 using A=IncrementalProbe::AutoState;
 std::vector<std::uint8_t> bytes(4*3*2*2,127);
 Sdf16Capture c{{-1,0,0},{4,3,2},7,true,bytes};
 Envelope initial{{0,0,0},{0,0,0}}, allowed{{-1,0,0},{1,1,0}};
 IncrementalProbe p(c,{0,0,0},initial,16,false,true,true);
 auto run=[&](IncrementalProbe& q){
  IncrementalProbe::AutoStep s;int calls=0;
  do{s=q.advance_auto(allowed,7,true,256,1000);assert(s.work.operations<=256);assert(++calls<10000);}while(s.state==A::Pending);
  return s;
 };
 auto a=run(p);assert(a.state==A::Limit&&a.work.result.capacity_ml==3000000);
 assert(!p.raise_ceiling(32,7,true)); // upper frontier was above current level
 assert(p.expand_envelope(allowed,7,true)); // explicit vertical expansion
 auto b=run(p);assert(b.state==A::Limit&&b.work.result.capacity_ml==3000000);
 assert(p.raise_ceiling(32,7,true));
 auto d=run(p);assert(d.state==A::Limit&&d.work.result.capacity_ml==6000000);
 assert(p.advance_auto(allowed,8,true,256,1000).state==A::Failed);
 // A solid surrounding field has no accessible frontier at the seed.
 std::vector<std::uint8_t> solid(4*3*2*2,255);
 Sdf16Capture blocked{{-1,0,0},{4,3,2},7,true,solid};
 IncrementalProbe q(blocked,{0,0,0},initial,16,false,true,true);
 auto n=run(q);assert(n.state==A::NoFrontier&&n.work.result.capacity_ml==0);
 assert(!q.seal_level(7,true));
 std::cout<<"DOM8B AUTO PASS\n";
}
