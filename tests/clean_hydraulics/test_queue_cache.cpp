#include "clean_hydraulics/demand.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 for(int mode=0;mode<4;++mode){
  Envelope e{{-1,0,-1},{1,0,1}};
  auto field=[&](Root r){FieldCell f;f.available=!(mode==3&&r[0]==1);f.revision=7;f.corners.fill(1.f);
   if(mode==1&&r[0]==0)for(int i=0;i<8;++i)f.corners[i]=i%2?1.f:-0.4f;
   if(mode==2&&r[2]==0)f.corners.fill(-1.f);
   return f;};
  for(std::size_t budget:{1u,256u,2048u,4096u}){
   DemandDiscovery a({-16,0,-16},e,7,65536,nullptr,true,false,false),b({-16,0,-16},e,7,65536,nullptr,true,true,false);
   for(int ceiling:{8,16}){
    auto run=[&](DemandDiscovery& d){DemandState s;do{s=d.advance(field,7,ceiling,budget);}while(s==DemandState::Pending);return s;};
    assert(run(a)==run(b));assert(a.admitted()==b.admitted());assert(a.pending()==b.pending());assert(a.seen_count()==b.seen_count());assert(a.touches_envelope()==b.touches_envelope());assert(a.unresolved_mixed()==b.unresolved_mixed());
    assert(a.counters().root_requests==b.counters().root_requests);assert(a.counters().queue_pops==b.counters().queue_pops);assert(a.counters().classifications==b.counters().classifications);assert(b.counters().face_tiles==a.counters().face_tiles);assert(b.counters().queue_cache_hits+b.counters().queue_tree_checks==b.counters().queue_pops);
   }
   if(mode==0){assert(b.counters().queue_cache_hits>0);assert(b.counters().queue_tree_checks<a.counters().queue_tree_checks);if(budget==2048)std::cout<<"queue_tree_checks before="<<a.counters().queue_tree_checks<<" after="<<b.counters().queue_tree_checks<<'\n';}
  }
 }
 std::cout<<"DOM6D3F3A PASS\n";
}
