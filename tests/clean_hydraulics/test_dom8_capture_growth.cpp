#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 using G=IncrementalProbe::CaptureGrowth;
 std::vector<std::uint8_t> small(2*2*2*2,127),large(4*3*2*2,127);
 Sdf16Capture c{{0,0,0},{2,2,2},7,true,small};
 Sdf16Capture next{{-1,0,0},{4,3,2},7,true,large};
 Envelope initial{{0,0,0},{0,0,0}},wide{{-1,0,0},{1,1,0}};
 auto run=[](IncrementalProbe& p){
  IncrementalProbe::Step s;int calls=0;
  do{s=p.advance(7,true,256,1000);assert(++calls<10000);}while(s.result.state==DemandState::Pending);
  assert(s.result.state==DemandState::LevelReached);return s.result;
 };
 IncrementalProbe p(c,{0,0,0},initial,16,false,true,true);
 assert(run(p).capacity_ml==1000000);
 assert(!p.expand_envelope(wide,7,true));
 assert(!p.begin_capture_growth(c));
 auto wrong=next;wrong.revision=8;assert(!p.begin_capture_growth(wrong));
 assert(p.begin_capture_growth(next));
 assert(!p.seal_level(7,true));assert(!p.expand_envelope(wide,7,true));
 assert(p.advance_capture_growth(7,true,1,1000)==G::Pending);
 G g;int calls=0;
 do{g=p.advance_capture_growth(7,true,1,1000);assert(++calls<100);}while(g==G::Pending);
 assert(g==G::Ready);
 assert(p.expand_envelope(wide,7,true));assert(run(p).capacity_ml==3000000);
 assert(p.raise_ceiling(32,7,true));assert(run(p).capacity_ml==6000000);
 IncrementalProbe direct(next,{0,0,0},wide,32);run(direct);
 std::vector<CellKey> ac,bc;std::map<DependencyRoot,FieldCell> ar,br;
 assert(p.seal_level(7,true));assert(p.publication_data(ac,ar,7,4096));
 assert(direct.publication_data(bc,br,7,4096));assert(ac==bc&&ar.size()==br.size());
 for(const auto& [r,f]:ar)assert(br.at(r).corners==f.corners);
 for(int mode=0;mode<3;++mode){
  IncrementalProbe q(c,{0,0,0},initial,16,false,true,true);run(q);
  auto modified=large;if(mode==0)modified[6]^=1;
  auto candidate=next;candidate.bytes=modified;
  assert(q.begin_capture_growth(candidate));
  auto state=q.advance_capture_growth(mode==1?8:7,mode!=2,4096,2000);
  assert(state==(mode==1?G::Stale:G::Changed));
  assert(!q.seal_level(7,true));assert(!q.publication_data(ac,ar,7,4096));
 }
 std::cout<<"DOM8B CAPTURE GROWTH PASS\n";
}
