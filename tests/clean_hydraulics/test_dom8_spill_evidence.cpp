#include "clean_hydraulics/spill_evidence.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 const Envelope e{{0,0,0},{3,3,3}};
 const CellKey a{{1,1,1},{0,0,0},0};
 auto free=[](Root){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
 BoundaryScan boundary({a},e,7);
 assert(boundary.advance(free,7,4096)==BoundaryState::Complete);
 const BoundaryTile tile{{31,20,20},0,1,BoundaryKind::FreeExterior};
 const std::vector<TickPoint> points{{32,20,20},{33,20,20},{40,30,20},{48,18,20}};
 SpillEndpoint endpoint{SpillDestination::VerifiedDrain,2,7,11};
 auto resolve=[&](TickPoint p,std::uint64_t rev,std::uint64_t gen){
  assert(p==points.back()&&rev==7&&gen==11);return endpoint;
 };
 for(std::size_t budget:{1u,17u,4096u}){
  SpillEvidence proof(boundary,tile,points,11,1,32);
  SpillResult result;int calls=0;
  do{result=proof.advance(free,resolve,7,11,budget);assert(++calls<10000);}while(result.state==SpillState::Pending);
  assert(result.state==SpillState::UpperBound&&result.upper_ticks==32&&result.destination==2&&!result.authorized);
  endpoint.kind=SpillDestination::ConnectedStorage;
  result=proof.advance(free,resolve,7,11,budget);
  assert(result.state==SpillState::ConnectedStorage&&!result.upper_ticks&&!result.authorized);
  endpoint.kind=SpillDestination::Unknown;
  assert(proof.advance(free,resolve,7,11,budget).state==SpillState::Inconclusive);
  endpoint.kind=SpillDestination::VerifiedDrain;endpoint.identity=1;
  assert(proof.advance(free,resolve,7,11,budget).state==SpillState::Inconclusive);
  endpoint.identity=2;endpoint.generation=12;
  assert(proof.advance(free,resolve,7,11,budget).state==SpillState::Stale);
  endpoint.generation=11;
  assert(proof.advance(free,resolve,7,11,budget).state==SpillState::Stale);
 }
 for(int mode=0;mode<3;++mode){
  SpillEvidence proof(boundary,tile,points,11,1,32);
  auto defect=[&](Root r){auto f=free(r);if(mode==0)f.corners.fill(-1);if(mode==1)f.available=false;if(mode==2)f.corners.fill(0);return f;};
  SpillResult result;int calls=0;
  do{result=proof.advance(defect,resolve,7,11,4096);assert(++calls<10000);}while(result.state==SpillState::Pending);
  assert(result.state==SpillState::Inconclusive&&!result.upper_ticks&&!result.authorized);
 }
 bool rejected=false;
 try{SpillEvidence invalid(boundary,tile,points,11,1,29);(void)invalid;}catch(const std::invalid_argument&){rejected=true;}
 assert(rejected);
 SpillEvidence stale(boundary,tile,points,11,1,32);
 assert(stale.advance(free,resolve,8,11,1).state==SpillState::Stale);
 SpillEvidence generation(boundary,tile,points,11,1,32);
 assert(generation.advance(free,resolve,7,12,1).state==SpillState::Stale);
 std::cout<<"DOM8C EVIDENCE PASS\n";
}
