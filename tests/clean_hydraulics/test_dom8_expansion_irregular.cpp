#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 // Continuous sloped floor, raised central ridge and asymmetric side walls.
 // Signed SDF16 samples in native ZXY order, negative coordinates included.
 std::vector<std::uint8_t> bytes;
 for(int z=0;z<3;++z)for(int x=0;x<4;++x)for(int y=0;y<4;++y){
  const int floor=(x==2?80:0)+z*12;
  const int raw=std::min(y*100-floor-20,std::min(x*100-15,(3-x)*100-15));
  const auto v=static_cast<std::uint16_t>(raw);
  bytes.push_back(static_cast<std::uint8_t>(v&255u));bytes.push_back(static_cast<std::uint8_t>(v>>8));
 }
 Sdf16Capture c{{-1,0,-1},{4,4,3},7,true,bytes};
 Envelope e{{-1,0,-1},{1,2,0}};
 const TickPoint seed{0,12,-8};
 auto run=[](IncrementalProbe& p,std::size_t budget){
  IncrementalProbe::Step s;int calls=0;
  do{s=p.advance(7,true,budget,1000);assert(++calls<100000);}while(s.result.state==DemandState::Pending);
  assert(s.result.state==DemandState::LevelReached);return s.result;
 };
 Envelope initial{{0,0,-1},{0,0,-1}};
 IncrementalProbe p(c,seed,initial,16,false,true,true);
 auto a=run(p,256);assert(a.capacity_ml>0&&a.mixed);
 assert(p.expand_envelope(e,7,true));
 auto expanded=run(p,256);assert(expanded.capacity_ml>=a.capacity_ml);
 IncrementalProbe direct16(c,seed,e,16);
 auto d16=run(direct16,4096);assert(expanded.capacity_ml==d16.capacity_ml&&expanded.leaves==d16.leaves);
 a=expanded;
 for(int h:{24,32,48}){
  assert(p.raise_ceiling(h,7,true));
  auto b=run(p,256);assert(b.capacity_ml>=a.capacity_ml);
  IncrementalProbe direct(c,seed,e,h);
  auto d=run(direct,4096);
  assert(b.capacity_ml==d.capacity_ml&&b.leaves==d.leaves&&b.mixed==d.mixed&&b.boundary_at_level==d.boundary_at_level);
  a=b;
 }
 assert(p.seal_level(7,true));
 IncrementalProbe direct(c,seed,e,48);run(direct,4096);
 std::vector<CellKey> a_cells,b_cells;std::map<DependencyRoot,FieldCell> a_reads,b_reads;
 assert(p.publication_data(a_cells,a_reads,7,4096));assert(direct.publication_data(b_cells,b_reads,7,4096));
 assert(a_cells==b_cells);assert(a_reads.size()==b_reads.size());
 for(const auto& [r,f]:a_reads){assert(b_reads.at(r).corners==f.corners);}
 std::cout<<"DOM8B IRREGULAR PASS capacity_ml="<<a.capacity_ml<<" leaves="<<a.leaves<<"\n";
}
