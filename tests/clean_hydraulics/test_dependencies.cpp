#include "clean_hydraulics/dependencies.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 DomainLifecycle life(7); Dependencies d(7,2); FieldCell f; f.available=true; f.revision=7; f.corners.fill(2);
 DependencyRoot a{0,0,0},b{1,0,0}; assert(d.record(a,f)); assert(d.record(a,f)); assert(d.record(b,f)); assert(d.size()==2); assert(d.seal());
 bool loaded=true,changed=false; int calls=0;
 auto get=[&](const DependencyRoot& r){++calls;auto v=f;if(r==b){v.available=loaded;if(changed)v.corners[0]=3;}return v;};
 assert(d.advance(get,life,7,1)==DependencyState::Pending); assert(calls==1);
 assert(d.advance(get,life,7,1)==DependencyState::Ready); assert(life.certify(life.token()));auto token=life.token();
 for(int i=0;i<100;++i)assert(d.advance(get,life,7,1)==DependencyState::Ready);
 assert(calls==2&&life.usable(token));
 loaded=false;d.invalidate(life,7);assert(!life.usable(token));assert(d.advance(get,life,7,2)==DependencyState::Unknown);
 loaded=true;assert(d.advance(get,life,7,2)==DependencyState::Ready);assert(life.certify(life.token()));assert(!life.usable(token));
 d.invalidate(life,7);changed=true;assert(d.advance(get,life,7,2)==DependencyState::Changed);assert(!life.usable(life.token()));
 assert(d.advance(get,life,8,2)==DependencyState::Stale);
 Dependencies cap(7,1);assert(cap.record(a,f));assert(!cap.record(b,f));assert(!cap.seal());
 Dependencies mismatch(7);assert(mismatch.record(a,f));f.corners[0]=4;assert(!mismatch.record(a,f));assert(!mismatch.seal());
 std::cout<<"DOM5B PASS\n";
}
