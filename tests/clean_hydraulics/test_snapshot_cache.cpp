#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 std::vector<std::uint8_t> bytes(2*2*2*2,0);
 for(int i=0;i<8;++i){bytes[2*i]=127;bytes[2*i+1]=(i%2==0)?0:255;}
 Sdf16Capture c{{0,0,0},{2,2,2},7,true,bytes}; Envelope e{{0,0,0},{0,0,0}};
 DemandDiscovery reference({0,0,0},e,7); RecordingField rec(7); std::size_t reads=0;
 auto provider=[&](const Root& r){return rec.read(r,[&](const Root& q){++reads;return c.read(q,7);});};
 DemandState state; do{state=reference.advance(provider,7,16,4096);}while(state==DemandState::Pending);
 assert(state==DemandState::LevelReached&&reads>1);
 std::vector<CellKey> cells;for(const auto& item:reference.admitted())cells.push_back(item.second);
 const auto capacity=CapacityCurve(cells,7).millilitres(16);assert(capacity>0);
 for(std::size_t budget:{1u,256u,4096u}){
 IncrementalProbe p(c,{0,0,0},e,16); IncrementalProbe::Step s;
 do{s=p.advance(7,true,budget,1000);}while(s.result.state==DemandState::Pending);
 assert(s.result.state==state&&s.result.capacity_ml==capacity&&s.result.leaves==cells.size()&&s.result.mixed==reference.unresolved_mixed()&&s.result.boundary==reference.touches_envelope());
 assert(p.sdf_reads()==1&&p.counters().root_requests==reads);
 assert(p.advance(7,false,budget,1000).result.state==DemandState::Unknown);
 assert(p.advance(7,true,budget,1000).result.capacity_ml==0);
 }
 IncrementalProbe stale(c,{0,0,0},e,16);stale.advance(7,true,1,1000);auto n=stale.sdf_reads();assert(stale.advance(8,true,4096,1000).result.state==DemandState::Stale&&stale.sdf_reads()==n);
 IncrementalProbe immutable(c,{0,0,0},e,16);std::fill(bytes.begin(),bytes.end(),static_cast<uint8_t>(0));IncrementalProbe::Step s;do{s=immutable.advance(7,true,4096,1000);}while(s.result.state==DemandState::Pending);assert(s.result.capacity_ml==capacity);
 IncrementalProbe fresh(c,{0,0,0},e,16);do{s=fresh.advance(7,true,4096,1000);}while(s.result.state==DemandState::Pending);assert(s.result.capacity_ml==0);
 std::cout<<"DOM6D3F1 PASS baseline_reads="<<reads<<" cached_reads=1 capacity_ml="<<capacity<<"\n";
}

