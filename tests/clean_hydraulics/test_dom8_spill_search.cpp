#include "clean_hydraulics/spill_search.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 const SpillResult pending{}, unknown{SpillState::Inconclusive,{},0,false},
 storage{SpillState::ConnectedStorage,{},2,false};
 SpillSearch search(16,48,16,3,7,11);
 assert(search.advance(pending,true,7,11).state==SpillSearchState::Pending);
 assert(search.advance(unknown,false,7,11).state==SpillSearchState::Pending);
 assert(search.level()==16);
 assert(search.advance(storage,true,7,11).state==SpillSearchState::Pending);
 assert(search.level()==32);
 auto found=search.advance({SpillState::UpperBound,32,42,false},true,7,11);
 assert(found.state==SpillSearchState::Bounded&&found.upper_ticks==32&&found.destination==42&&!found.authorized);
 assert(search.advance(unknown,true,8,11).state==SpillSearchState::Stale);
 SpillSearch exhausted(16,48,16,2,7,11);
 assert(exhausted.advance(unknown,true,7,11).state==SpillSearchState::Pending);
 auto end=exhausted.advance(unknown,true,7,11);
 assert(end.state==SpillSearchState::Exhausted&&!end.upper_ticks&&!end.authorized);
 SpillSearch clipped(16,25,16,3,7,11);
 assert(clipped.advance(unknown,true,7,11).state==SpillSearchState::Pending);
 assert(clipped.level()==25);
 assert(clipped.advance(unknown,true,7,11).state==SpillSearchState::Exhausted);
 for(int mode=0;mode<4;++mode){
  SpillSearch invalid(16,48,16,3,7,11);
  SpillResult evidence{SpillState::UpperBound,16,42,false};
  if(mode==0)evidence.upper_ticks=15;
  if(mode==1)evidence.destination=0;
  if(mode==2)evidence.authorized=true;
  if(mode==3)evidence.state=SpillState::Inconclusive;
  assert(invalid.advance(evidence,true,7,11).state==SpillSearchState::Invalid);
 }
 SpillSearch stale(16,48,16,3,7,11);
 assert(stale.advance(unknown,true,7,12).state==SpillSearchState::Stale);
 std::cout<<"DOM8C SEARCH PASS\n";
}
