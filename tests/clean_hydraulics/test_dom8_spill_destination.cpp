#include "clean_hydraulics/spill_destination.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 DomainPublication dom(7);
 auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
 const CellKey source{{0,0,0},{0,0,0},0}, receiver{{2,0,0},{0,0,0},0};
 for(const auto& k:{source,receiver}){
  std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
  assert(dom.publish(k==source?1u:2u,{k},reads,get,7)==ClaimState::Accepted);
 }
 ScoutSinkDeclaration d{42,9,7,3,{{4,0,0},{0,0,0},0},true,true};
 auto probe=[&](TickPoint p,const std::vector<ScoutSinkDeclaration>& sinks){
  return spill_destination(dom,p,1,9,7,3,sinks);
 };
 const TickPoint drain{72,8,8}, storage{40,8,8}, own{8,8,8};
 assert(probe(drain,{}).kind==SpillDestination::Unknown);
 auto hit=probe(drain,{d});
 assert(hit.kind==SpillDestination::VerifiedDrain&&hit.identity==42);
 assert(probe(storage,{}).kind==SpillDestination::ConnectedStorage);
 assert(probe(own,{}).kind==SpillDestination::Unknown);
 auto overlap=d;overlap.cell=receiver;
 assert(probe(storage,{overlap}).kind==SpillDestination::Unknown);
 auto other=d;other.id=43;
 assert(probe(drain,{d,other}).kind==SpillDestination::Unknown);
 for(int mode=0;mode<5;++mode){
  auto invalid=d;
  if(mode==0)invalid.available=false;
  if(mode==1)invalid.authorized=false;
  if(mode==2)invalid.material=8;
  if(mode==3)invalid.generation=4;
  if(mode==4)invalid.revision=8;
  assert(probe(drain,{invalid}).kind==SpillDestination::Unknown);
 }
 dom.suspend(2,7);
 assert(probe(storage,{overlap}).kind==SpillDestination::Unknown);
 assert(probe(drain,{d}).kind==SpillDestination::VerifiedDrain);
 dom.suspend(1,7);
 assert(probe(drain,{d}).kind==SpillDestination::Unknown);
 std::cout<<"DOM8C DESTINATION PASS\n";
}
