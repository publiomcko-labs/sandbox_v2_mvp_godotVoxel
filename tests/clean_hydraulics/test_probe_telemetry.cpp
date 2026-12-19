#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 std::vector<std::uint8_t> bytes(17*2*17*2,127);
 Sdf16Capture c{{0,0,0},{17,2,17},7,true,bytes};
 IncrementalProbe p(c,{0,0,0},{{0,0,0},{15,0,15}},16);
 IncrementalProbe::Step s; std::size_t ops=0;
 do{s=p.advance(7,true,2048,1000);ops+=s.operations;}while(s.result.state==DemandState::Pending);
 assert(s.result.state==DemandState::LevelReached&&s.result.capacity_ml==256000000);
 auto d=p.counters(); assert(d.face_tiles+d.queue_pops+p.capacity_ops()+1==ops);
 assert(p.sdf_reads()==s.result.reads&&p.sdf_reads()<=d.root_requests);
 auto peak=p.allocation().peak;assert(peak>=p.allocation().live&&peak<128u*1024u*1024u);
 auto reads=p.sdf_reads();auto before=p.allocation().live;
 while(!p.drain(4096,1000)){} assert(p.allocation().live<before);
 for(int i=0;i<120;++i){assert(p.drain(4096,1000));assert(p.sdf_reads()==reads);}
 std::cout<<"DOM6D3E2A PASS peak_bytes="<<peak<<" retained_bytes="<<p.allocation().live<<" face_tiles="<<d.face_tiles<<" queue_pops="<<d.queue_pops<<" classifications="<<d.classifications<<" sdf_reads="<<reads<<" unique_roots="<<s.result.reads<<" capacity_ops="<<p.capacity_ops()<<"\n";
}
