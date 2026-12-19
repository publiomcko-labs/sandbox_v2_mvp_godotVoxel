#include "clean_hydraulics/publication.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 const CellKey a{{0,0,0},{0,0,0},0}, b{{1,0,0},{0,0,0},0};
 FieldCell f; f.available=true; f.revision=7; f.corners.fill(2);
 const std::map<DependencyRoot,FieldCell> reads{{a.root,f},{b.root,f}};
 for(const std::size_t budget:{1u,2u,8u}){
  DomainPublication p(7); bool loaded=true, changed=false; int calls=0;
  auto get=[&](const DependencyRoot& r){++calls;auto v=f;if(r==b.root){v.available=loaded;if(changed)v.corners[0]=3;}return v;};
  loaded=false; assert(p.publish(1,{a},reads,get,7)==ClaimState::Invalid);assert(p.size()==0);
  loaded=true;assert(p.publish(1,{a},reads,get,7)==ClaimState::Accepted);
  assert(p.publish(2,{b},reads,get,7)==ClaimState::Accepted);
  const auto t=p.token(1),other=p.token(2);assert(t&&other);assert(!p.capacity(1,*other,16));
  p.suspend(1,7);loaded=false;assert(!p.capacity(1,*t,16));
  auto s=p.resume(1,get,7,budget);if(s==DependencyState::Pending)s=p.resume(1,get,7,budget);assert(s==DependencyState::Unknown);
  loaded=true;const int before=calls;assert(p.resume(1,get,7,0)==DependencyState::Pending);assert(calls==before);
  do{s=p.resume(1,get,7,budget);if(s==DependencyState::Pending)assert(!p.token(1));}while(s==DependencyState::Pending);
  assert(s==DependencyState::Ready);const auto fresh=p.token(1);assert(fresh&&p.capacity(1,*fresh,16)==1000000);assert(!p.capacity(1,*t,16));
  const int rest=calls;for(int i=0;i<100;++i)assert(p.resume(1,get,7,budget)==DependencyState::Ready);assert(calls==rest);
  p.suspend(1,7);changed=true;do{s=p.resume(1,get,7,budget);}while(s==DependencyState::Pending);assert(s==DependencyState::Changed&&!p.token(1));
  changed=false;assert(p.resume(1,get,7,budget)==DependencyState::Changed);assert(p.publish(3,{a},reads,get,7)==ClaimState::Conflict);
  assert(!p.observe(8));assert(!p.token(2));assert(!p.observe(7));assert(p.resume(1,get,8,budget)==DependencyState::Stale);
 }
 std::cout<<"DOM5D PASS\n";
}
