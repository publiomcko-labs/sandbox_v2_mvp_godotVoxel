#include "clean_hydraulics/demand.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const Envelope e{{-8,0,-8},{7,0,7}};
    auto field=[](Root){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1.0f);return f;};
    DemandDiscovery a({-128,0,-128},e,7),b({-128,0,-128},e,7);
    for(auto* d:{&a,&b}){
        DemandState s;std::size_t peak=0,calls=0;
        do {s=d->advance(field,7,16,d==&a?256u:4096u);peak=std::max(peak,d->seen_count());assert(++calls<100000);}while(s==DemandState::Pending);
        assert(s==DemandState::LevelReached);assert(d->admitted().size()==256);assert(d->seen_count()==256);assert(peak<65536);
        assert(d->touches_envelope()&&!d->unresolved_mixed());
        std::cout<<"DOM6D3D3 peak="<<peak<<" final="<<d->seen_count()<<" calls="<<calls<<'\n';
    }
    assert(a.admitted()==b.admitted());
    while(!a.drain_one()){} assert(a.seen_count()==0&&a.admitted().empty());
    std::cout<<"DOM6D3D3 PASS\n";
}
