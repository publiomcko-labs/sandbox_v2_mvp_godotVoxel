#include "clean_hydraulics/boundary.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const Envelope e{{0,0,0},{1,0,0}};const CellKey a{{0,0,0},{0,0,0},0},b{{1,0,0},{0,0,0},0};
    bool available=true;auto provider=[&](const Root&){FieldCell f;f.available=available;f.revision=7;f.corners.fill(1);return f;};
    BoundaryScan one({a},e,7),slow({a},e,7);assert(one.advance(provider,7,4096)==BoundaryState::Complete);
    while(slow.advance(provider,7,1)==BoundaryState::Pending){}assert(slow.result()&&*slow.result()==*one.result());
    assert(one.result()->size()==1536);std::size_t free=0;for(const auto& t:*one.result())if(t.kind==BoundaryKind::FreeExterior)++free;assert(free==256);
    BoundaryScan pair({a,b},e,7);assert(pair.advance(provider,7,4096)==BoundaryState::Complete);assert(pair.result()->size()==2560);
    auto kids=children(b);std::vector<CellKey> mixed{a};mixed.insert(mixed.end(),kids.begin(),kids.end());BoundaryScan adaptive(mixed,e,7);assert(adaptive.advance(provider,7,10000)==BoundaryState::Complete);assert(adaptive.result()->size()==2560);
    available=false;BoundaryScan wait({a},e,7);assert(wait.advance(provider,7,4096)==BoundaryState::Unknown);assert(!wait.result());available=true;assert(wait.advance(provider,7,4096)==BoundaryState::Complete);assert(*wait.result()==*one.result());
    assert(wait.advance(provider,8,1)==BoundaryState::Stale);assert(!wait.result());assert(wait.advance(provider,7,1)==BoundaryState::Stale);
    BoundaryScan limited({a},e,7,1);assert(limited.advance(provider,7,4096)==BoundaryState::ResourceLimit);assert(!limited.result());
    auto wall=[](const Root&){FieldCell f;f.available=true;f.revision=7;for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)f.corners[z*4+x*2+y]=x?-1.0f:0.01f;return f;};
    BoundaryScan transition({a},e,7);assert(transition.advance(wall,7,4096)==BoundaryState::Complete);std::size_t unresolved=0;for(const auto& t:*transition.result())if(t.kind==BoundaryKind::Mixed)++unresolved;assert(unresolved==256);
    std::cout<<"DOM4A PASS\n";
}
