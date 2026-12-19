#include "clean_hydraulics/publication.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 DomainPublication p(7); CellKey a{{0,0,0},{0,0,0},0},b{{1,0,0},{0,0,0},0};
 FieldCell f;f.available=true;f.revision=7;f.corners.fill(2);
 std::map<DependencyRoot,FieldCell> reads{{a.root,f},{b.root,f}};
 int calls=0;bool loaded=true;auto get=[&](const DependencyRoot&){++calls;auto v=f;v.available=loaded;return v;};
 assert(p.publish(1,{a},reads,get,7)==ClaimState::Accepted);auto t=p.token(1);assert(t&&p.capacity(1,*t,16)==1000000);
 assert(p.publish(2,{b,a},reads,get,7)==ClaimState::Conflict);assert(p.size()==1&&!p.token(2));
 assert(p.publish(2,{b},reads,get,7)==ClaimState::Accepted);
 int before=calls;for(int i=0;i<100;++i){assert(p.resume(1,get,7,1)==DependencyState::Ready);assert(p.capacity(1,*t,16)==1000000);}assert(calls==before);
 p.suspend(1,7);assert(!p.token(1)&&!p.capacity(1,*t,16));assert(p.publish(3,{a},reads,get,7)==ClaimState::Conflict);
 loaded=false;assert(p.resume(1,get,7,2)==DependencyState::Unknown);loaded=true;
 assert(p.resume(1,get,7,1)==DependencyState::Pending);assert(!p.token(1));assert(p.resume(1,get,7,1)==DependencyState::Ready);assert(p.token(1)&&!p.capacity(1,*t,16));
 assert(!p.observe(8));assert(!p.token(1)&&!p.token(2));assert(p.publish(3,{a},reads,get,8)==ClaimState::Stale);
 std::cout<<"DOM5C PASS\n";
}
