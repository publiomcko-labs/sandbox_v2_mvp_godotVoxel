#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 std::vector<std::uint8_t> bytes(2*3*2*2,127);
 Sdf16Capture c{{0,0,0},{2,3,2},7,true,bytes};
 Envelope e{{0,0,0},{0,1,0}};
 auto run=[](IncrementalProbe& p,std::size_t budget){
  IncrementalProbe::Step s;int calls=0;
  do{s=p.advance(7,true,budget,1000);assert(s.operations<=budget);assert(++calls<10000);}while(s.result.state==DemandState::Pending);
  assert(s.result.state==DemandState::LevelReached);return s.result;
 };
 for(std::size_t budget:{1u,256u,4096u}){
  IncrementalProbe p(c,{0,0,0},e,16,false,true);
  assert(!p.raise_ceiling(32,7,true));
  auto a=run(p,budget);assert(a.capacity_ml==1000000);
  std::vector<CellKey> cells;std::map<DependencyRoot,FieldCell> reads;
  assert(!p.publication_data(cells,reads,7,4096));
  IncrementalProbe::Export early(p);assert(early.advance(7,1)==DependencyState::Stale);
  assert(!p.raise_ceiling(16,7,true));assert(!p.raise_ceiling(33,7,true));
  assert(!p.raise_ceiling(32,8,true));assert(!p.raise_ceiling(32,7,false));
  assert(p.raise_ceiling(32,7,true));
  auto b=run(p,budget);assert(b.capacity_ml==2000000);
  IncrementalProbe direct(c,{0,0,0},e,32);
  auto d=run(direct,budget);assert(d.capacity_ml==b.capacity_ml&&d.leaves==b.leaves);
  assert(!p.publication_data(cells,reads,7,4096));
  assert(p.seal_level(7,true));assert(!p.raise_ceiling(33,7,true));
  assert(p.publication_data(cells,reads,7,4096));
  std::vector<CellKey> expected;std::map<DependencyRoot,FieldCell> proof;
  assert(direct.publication_data(expected,proof,7,4096));assert(cells==expected);
  assert(early.advance(7,1)==DependencyState::Stale);
  assert(p.advance(8,true,budget,1000).result.state==DemandState::Stale);
  assert(!p.publication_data(cells,reads,7,4096));
 }
 std::cout<<"DOM8A PASS\n";
}
