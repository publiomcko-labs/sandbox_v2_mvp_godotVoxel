#include "clean_hydraulics/incremental_probe.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    std::vector<std::uint8_t> bytes(4*3*2*2,127);
    const Sdf16Capture capture{{-1,0,0},{4,3,2},7,true,bytes};
    const Envelope envelope{{-1,0,0},{1,1,0}};
    IncrementalProbe p(capture,{8,8,8},envelope,16,false,true,true,true);
    const auto* initial=p.preview_discovery(7,true);
    assert(initial&&initial->admitted().empty());
    assert(!p.preview_discovery(8,true)&&!p.preview_discovery(7,false));
    std::size_t last=0,changes=0;
    IncrementalProbe::Step step;
    int calls=0;
    do {
        step=p.advance(7,true,1,1000);
        assert(++calls<100000&&step.operations<=1);
        const auto* d=p.preview_discovery(7,true);
        assert(d&&d->admitted().size()>=last);
        if(d->admitted().size()!=last)++changes;
        last=d->admitted().size();
        for(const auto& entry:d->admitted()){
            const auto& k=entry.second;
            assert(edge(k)==16);
            assert(k.root[1]==0);
        }
        if(step.result.state==DemandState::Pending){
            assert(!p.observation_discovery(7,true));
            assert(!p.export_ready());
        }
    }while(step.result.state==DemandState::Pending);
    assert(step.result.state==DemandState::LevelReached);
    assert(last==3&&changes>=2&&step.result.capacity_ml==3000000);
    assert(!p.export_ready());
    assert(!p.preview_discovery(8,true));
    p.advance(8,true,1,1000);
    assert(!p.preview_discovery(7,true));
    while(!p.drain(1,1000)){}
    assert(!p.preview_discovery(7,true));
    std::cout<<"HYD LAB CELLS CORE PASS\n";
}
