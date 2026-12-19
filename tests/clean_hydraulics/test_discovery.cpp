#include "clean_hydraulics/discovery.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const Envelope e{{0,0,0},{4,3,0}};
    bool available=true;
    auto field=[&](Root p){FieldCell f;f.revision=7;f.available=available||p!=Root{1,0,0};
        // Shared vertex field: positive everywhere, except a wall at x=2, y<2.
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=(p[0]+x==2&&p[1]+y<2)?-1.f:1.f;
        return f;};
    Discovery a({0,0,0},e,7),b({0,0,0},e,7);
    assert(a.advance(field,7,100)==DiscoveryState::Complete);
    while(b.advance(field,7,1)==DiscoveryState::Pending){}
    assert(a.settled()==b.settled());assert(a.mixed()==b.mixed());
    assert(a.settled().at({4,0,0})==2);assert(a.touches_envelope());assert(!a.mixed().empty());
    Discovery c({0,0,0},e,7);available=false;
    assert(c.advance(field,7,100)==DiscoveryState::Unknown);available=true;
    assert(c.advance(field,7,100)==DiscoveryState::Complete);assert(c.settled()==a.settled());
    assert(c.advance(field,8,1)==DiscoveryState::Stale);assert(c.advance(field,7,1)==DiscoveryState::Stale);
    Discovery d({0,0,0},e,7,1);assert(d.advance(field,7,100)==DiscoveryState::ResourceLimit);assert(d.settled().empty());
    std::cout<<"DOM2A PASS\n";
}
