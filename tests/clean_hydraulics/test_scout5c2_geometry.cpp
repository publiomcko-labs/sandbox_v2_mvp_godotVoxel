#include "clean_hydraulics/mouth.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const Envelope e{{-2,-2,-2},{2,2,2}};
    const CellKey a{{0,0,0},{0,0,0},0}, b{{1,0,0},{0,0,0},0};
    auto provider=[](const Root& r){
        FieldCell f;f.available=true;f.revision=7;
        for(int i=0;i<8;++i)f.corners[i]=r[1]<0?-1.0f:r[2]>0?(i%2?1.0f:-1.0f):1.0f;
        return f;
    };
    auto kids=children(b);std::vector<CellKey> cells{a};cells.insert(cells.end(),kids.begin(),kids.end());
    BoundaryScan scalar(cells,e,7),batch(cells,e,7);
    while(scalar.advance(provider,7,1)==BoundaryState::Pending){}
    while(batch.advance(provider,7,4)==BoundaryState::Pending){}
    assert(scalar.result()&&batch.result()&&*scalar.result()==*batch.result());
    std::size_t solid=0,mixed=0,free=0;
    for(const auto& t:*batch.result()){
        auto q=t.inside;q[t.axis]+=t.direction;Root r{};Box box;
        for(int i=0;i<3;++i){auto x=q[i]/16-(q[i]%16<0?1:0);r[i]=static_cast<int>(x);box.lo[i]=static_cast<int>(q[i]-x*16);box.hi[i]=box.lo[i]+1;}
        const auto g=classify(provider(r),box,7).state;
        const auto expected=g==Geometry::Free?BoundaryKind::FreeExterior:g==Geometry::Solid?BoundaryKind::Solid:BoundaryKind::Mixed;
        assert(t.kind==expected);
        solid+=t.kind==BoundaryKind::Solid;mixed+=t.kind==BoundaryKind::Mixed;free+=t.kind==BoundaryKind::FreeExterior;
    }
    assert(solid&&mixed&&free);
    MouthScan m1(scalar),m2(batch);
    while(m1.advance(7,1)==BoundaryState::Pending){}
    while(m2.advance(7,4)==BoundaryState::Pending){}
    assert(m1.result()&&m2.result()&&*m1.result()==*m2.result());
    std::size_t area=0;for(const auto& m:*m2.result())area+=m.area_tiles;assert(area==free);
    std::cout<<"C2_EQ PASS solid="<<solid<<" mixed="<<mixed<<" free="<<free<<" mouths="<<m2.result()->size()<<"\n";
    BoundaryScan wait(cells,e,7);auto unknown=[](const Root&){return FieldCell{};};
    assert(wait.advance(unknown,7,4096)==BoundaryState::Unknown);assert(!wait.result());
    while(wait.advance(provider,7,4)==BoundaryState::Pending){}
    assert(wait.result()&&*wait.result()==*batch.result());
    assert(wait.advance(provider,8,4)==BoundaryState::Stale&&!wait.result());
    assert(m2.advance(8,4)==BoundaryState::Stale&&!m2.result());
    std::cout<<"C2_INVALIDATION PASS\n";
}
