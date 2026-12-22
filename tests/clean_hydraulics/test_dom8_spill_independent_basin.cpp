#include "clean_hydraulics/spill_independent_basin.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
using namespace sandbox::clean_hydraulics;

int main(){
    // Same continuous, quantized terrain as the qualified natural-basin
    // positive fixture. Both witnesses read independently retained bytes.
    const Envelope env{{0,0,0},{4,4,4}};
    const TickPoint seed{40,40,40};
    const auto sample=[](int x,int y,int z){
        return std::min({float(x)-1.5f,3.5f-float(x),
                         float(y)-1.5f,float(z)-1.5f,3.5f-float(z)});
    };
    std::vector<std::uint8_t> bytes(6*6*6*2);
    for(int z=0;z<6;++z)for(int x=0;x<6;++x)for(int y=0;y<6;++y){
        const auto raw=static_cast<std::uint16_t>(
            static_cast<std::int16_t>(std::lround(sample(x,y,z)*32767.0/500.0)));
        const auto k=2u*std::size_t(z*36+x*6+y);
        bytes[k]=static_cast<std::uint8_t>(raw&255u);
        bytes[k+1]=static_cast<std::uint8_t>(raw>>8);
    }
    const Sdf16Capture cap{{0,0,0},{6,6,6},7,true,bytes};
    auto field=[&](Root root){return cap.read(root,7);};
    const SpillTraceEpoch epoch{7,11,1,true};
    for(std::size_t budget:{1u,17u,4096u}){
        auto live=[&](){return epoch;};
        SpillIndependentBasin independent(cap,seed,env,48,epoch);
        SpillBasinState state=SpillBasinState::Pending;
        int calls=0;
        do{
            state=independent.advance(field,live,budget);
            assert(++calls<1000000);
        }while(state==SpillBasinState::Pending);
        assert(state==SpillBasinState::LocalStorage);
        assert(independent.capacity_ml()>0);
        assert(independent.local_member(seed,epoch));
        assert(!independent.local_member({120,40,40},epoch));

        // Independent positive basin plus existing admitted connectivity:
        // only their intersection is reported as local membership.
        IncrementalProbe source_probe(cap,seed,env,48,false,true,true,true);
        IncrementalProbe::Step step;calls=0;
        do{
            step=source_probe.advance(7,true,budget,1000);
            assert(++calls<1000000);
        }while(step.result.state==DemandState::Pending);
        assert(step.result.state==DemandState::LevelReached);
        SpillLevel level(source_probe,7,11,true);
        calls=0;
        while(level.advance(field,7,11,true,budget)==SpillLevelState::Pending)
            assert(++calls<1000000);
        assert(level.matches(7,11));
        assert(spill_local_source_member(level,independent,seed,seed,epoch));
        assert(!spill_local_source_member(level,independent,seed,{120,40,40},epoch));

        const std::vector<const SpillIndependentBasin*> basins{&independent};
        const std::vector<SpillPosition> through{{6,2.5,2.5},{3,2.5,2.5},{7,2.5,2.5}};
        const auto hit=spill_natural_before_destination(through,basins,nullptr,epoch);
        assert(hit.state==SpillNaturalOrder::PossibleIntermediateStorage);
        assert(hit.segment==0&&hit.capacity_ml==independent.capacity_ml());
        assert(!hit.authorized);
        assert(spill_natural_before_destination(through,basins,&independent,epoch).state==
               SpillNaturalOrder::Unknown);
        const std::vector<SpillPosition> remote{{8,8,8},{7,8,8}};
        assert(spill_natural_before_destination(remote,basins,nullptr,epoch).state==
               SpillNaturalOrder::Unknown);

        // Live field contradiction fails closed, without retaining capacity.
        SpillIndependentBasin changed(cap,seed,env,48,epoch);
        auto contradictory=[&](Root r){auto f=field(r);f.corners[0]+=1.0f;return f;};
        calls=0;
        do{
            state=changed.advance(contradictory,live,budget);
            assert(++calls<1000000);
        }while(state==SpillBasinState::Pending);
        assert(state==SpillBasinState::Unknown&&!changed.capacity_ml());
        assert(!changed.local_member(seed,epoch));

        SpillIndependentBasin stale(cap,seed,env,48,epoch);
        auto next=epoch;++next.generation;
        assert(stale.advance(field,[&](){return next;},budget)==SpillBasinState::Stale);
        assert(!independent.local_member(seed,next));
        assert(spill_natural_before_destination(through,basins,nullptr,next).state==
               SpillNaturalOrder::Unknown);
        assert(!spill_local_source_member(level,independent,seed,seed,next));

        // No owner, drain authority or hydraulic height may be inferred.
        std::cout<<"DOM8C INDEPENDENT BASIN POSITIVE budget="<<budget
                 <<" capacity_ml="<<independent.capacity_ml()<<"\n";
    }
    // Revision zero is the real initial terrain epoch, not missing identity.
    const Sdf16Capture initial{{0,0,0},{6,6,6},0,true,bytes};
    const SpillTraceEpoch initial_epoch{0,11,1,true};
    SpillIndependentBasin initial_basin(initial,seed,env,48,initial_epoch);
    auto initial_field=[&](Root root){return initial.read(root,0);};
    auto initial_live=[&](){return initial_epoch;};
    int initial_calls=0;
    while(initial_basin.advance(initial_field,initial_live,17)==SpillBasinState::Pending)
        assert(++initial_calls<1000000);
    assert(initial_basin.state()==SpillBasinState::LocalStorage);
    assert(initial_basin.local_member(seed,initial_epoch));
    auto unavailable=initial_epoch;unavailable.available=false;
    assert(initial_basin.advance(initial_field,[&](){return unavailable;},17)==SpillBasinState::Stale);
    assert(!initial_basin.retained(initial_epoch));
    assert(initial_basin.capacity_ml()==0);
    std::cout<<"DOM8C INDEPENDENT BASIN FOCAL PASS\n";
}
