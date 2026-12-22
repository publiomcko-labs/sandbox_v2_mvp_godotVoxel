#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 std::vector<std::uint8_t> bytes(4*3*2*2,127);
 Sdf16Capture c{{-1,0,0},{4,3,2},7,true,bytes};
 Envelope initial{{0,0,0},{0,0,0}}, wide{{-1,0,0},{1,1,0}};
 auto run=[](IncrementalProbe& p){
  IncrementalProbe::Step s;int calls=0;
  do{s=p.advance(7,true,256,1000);assert(s.operations<=256);assert(++calls<10000);}while(s.result.state==DemandState::Pending);
  assert(s.result.state==DemandState::LevelReached);return s.result;
 };
 IncrementalProbe p(c,{0,0,0},initial,16,false,true,true);
 assert(!p.expand_envelope(wide,7,true));
 auto a=run(p);assert(a.capacity_ml==1000000&&a.boundary_at_level);
 assert(!p.expand_envelope(initial,7,true));
 assert(!p.expand_envelope(wide,8,true));
 assert(!p.expand_envelope(wide,7,false));
 assert(!p.expand_envelope(Envelope{{-2,0,0},{1,1,0}},7,true));
 assert(!p.expand_envelope(Envelope{{-1,0,0},{-1,1,0}},7,true));
 assert(p.expand_envelope(wide,7,true));
 assert(!p.expand_envelope(wide,7,true));
 auto b=run(p);assert(b.capacity_ml==3000000);
 assert(p.raise_ceiling(32,7,true));
 auto d=run(p);assert(d.capacity_ml==6000000);
 IncrementalProbe direct(c,{0,0,0},wide,32);
 auto expected=run(direct);assert(expected.capacity_ml==d.capacity_ml&&expected.leaves==d.leaves);
 std::vector<CellKey> ac,bc;std::map<DependencyRoot,FieldCell> ar,br;
 assert(!p.publication_data(ac,ar,7,4096));
 assert(p.seal_level(7,true));assert(p.publication_data(ac,ar,7,4096));
 assert(direct.publication_data(bc,br,7,4096));assert(ac==bc&&ar.size()==br.size());
 for(const auto& [r,f]:ar)assert(br.at(r).corners==f.corners);
 assert(p.advance(8,true,1,1000).result.state==DemandState::Stale);
 assert(!p.publication_data(ac,ar,7,4096));
 IncrementalProbe stale(c,{0,0,0},initial,16,false,true,true);
 run(stale);assert(stale.expand_envelope(wide,7,true));
 assert(stale.advance(8,true,1,1000).result.state==DemandState::Stale);
 assert(!stale.seal_level(7,true));
 DemandDiscovery limited({0,0,0},initial,7,8,nullptr,true,true,true,true);
 auto provider=[&](const Root& r){return c.read(r,7);};
 assert(limited.advance(provider,7,16,4096)==DemandState::ResourceLimit);
 assert(limited.seen_count()<=limited.seen_limit());
 assert(!limited.expand_envelope(wide,7));
 int drains=0;while(!limited.drain_one())assert(++drains<100);
 assert(limited.seen_count()==0);
 std::cout<<"DOM8B EXPANSION PASS\n";
}
