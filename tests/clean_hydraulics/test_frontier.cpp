#include "clean_hydraulics/frontier.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const auto none=[](FaceKey,std::uint64_t){return false;};
    const auto all=[](FaceKey,std::uint64_t r){return r==7;};
    const Envelope e{{0,0,0},{0,1,0}};
    bool available=true;
    auto field=[&](Root){FieldCell f;f.available=available;f.revision=7;f.corners.fill(1);return f;};
    Discovery d({0,1,0},e,7);
    assert(inspect_frontier(d,7,none).kind==DomainKind::Pending);
    available=false;assert(d.advance(field,7,10)==DiscoveryState::Unknown);
    assert(inspect_frontier(d,7,all).kind==DomainKind::Unknown);
    available=true;assert(d.advance(field,7,10)==DiscoveryState::Complete);
    auto a=inspect_frontier(d,7,none);assert(a.kind==DomainKind::Inconclusive);assert(a.descending_faces==1);
    assert(a.faces[static_cast<std::size_t>(FaceKind::SearchLimit)]==10);
    auto b=inspect_frontier(d,7,all);assert(b.kind==DomainKind::OutletCandidate);assert(b.descending_faces==2);
    assert(inspect_frontier(d,8,all).kind==DomainKind::Stale);
    auto one=[](FaceKey f,std::uint64_t){return f.axis==1&&f.direction==-1;};
    assert(inspect_frontier(d,7,one).kind==DomainKind::Inconclusive);
    auto mixed=[](Root p){FieldCell f;f.available=true;f.revision=7;for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)f.corners[z*4+x*2+y]=(p[1]+y==0)?-1.f:1.f;return f;};
    Discovery m({0,1,0},e,7);assert(m.advance(mixed,7,10)==DiscoveryState::Complete);
    auto c=inspect_frontier(m,7,all);assert(c.kind==DomainKind::Inconclusive);assert(c.faces[static_cast<std::size_t>(FaceKind::Mixed)]==1);assert(c.descending_faces==0);
    Discovery limited({0,1,0},e,7,1);assert(limited.advance(field,7,10)==DiscoveryState::ResourceLimit);assert(inspect_frontier(limited,7,all).kind==DomainKind::ResourceLimit);
    auto solid=[](Root){FieldCell f;f.available=true;f.revision=7;f.corners.fill(-1);return f;};
    Discovery s({0,1,0},e,7);assert(s.advance(solid,7,10)==DiscoveryState::Complete);assert(inspect_frontier(s,7,all).kind==DomainKind::NoFreeSeed);
    std::cout<<"DOM2B PASS\n";
}
