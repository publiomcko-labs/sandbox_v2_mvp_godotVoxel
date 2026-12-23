#include "clean_hydraulics/spill_continuous_trace.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;

// Arbitration contract: these envelopes are nominations, NOT a synthetic
// claim that the uniform field contains a certified basin.
int main(){
    const std::vector<std::uint8_t> bytes(6*4*2*2,127);
    const Sdf16Capture cap{{0,0,0},{6,4,2},7,true,bytes};
    const Envelope bounds{{0,0,0},{4,2,0}};
    const TickPoint seed{8,8,8};
    const SpillTraceEpoch epoch{7,11,1,true};
    auto field=[&](Root r){return cap.read(r,7);};
    const BoundaryTile tile{{8,15,8},1,1,BoundaryKind::FreeExterior};
    const SpillPosition start{8.5/16,16.5/16,8.5/16},end{3.5,16.5/16,8.5/16};
    const ScoutSinkDeclaration earlier{10,1,7,11,{{1,1,0},{0,0,0},0},true,true};
    const ScoutSinkDeclaration later{20,1,7,11,{{3,1,0},{0,0,0},0},true,true};
    const Envelope early_storage{{1,1,0},{1,1,0}},late_storage{{3,1,0},{3,1,0}};
    for(std::size_t budget:{1u,17u,4096u}){
        IncrementalProbe probe(cap,seed,bounds,16,false,true,true,true);
        int calls=0;
        while(probe.advance(7,true,budget,1000).result.state==DemandState::Pending)
            assert(++calls<1000000);
        SpillLevel level(probe,7,11,true);
        calls=0;
        while(level.advance(field,7,11,true,budget)==SpillLevelState::Pending)
            assert(++calls<1000000);
        assert(level.matches(7,11));
        const auto* retained=probe.observation_discovery(7,true);assert(retained);
        DomainPublication dom(7);auto current=epoch;
        auto live=[&](){return current;};
        auto run=[&](SpillContinuousTrace& p){
            SpillTraceResult r;int n=0;
            do{r=p.advance(field,live,budget);assert(++n<1000000);}
            while(r.state==SpillTraceState::Pending);
            assert(!r.authorized&&!r.certified);return r;
        };
        // Nominations may be supplied in reverse order. An earlier possible
        // basin blocks a later sink; no connectivity upper survives.
        auto blocked=SpillContinuousTrace::linked(level,dom,*retained,tile,epoch,1,{later},{start,end},0.027);
        assert(blocked->nominate_natural_storage(late_storage,epoch));
        assert(blocked->nominate_natural_storage(early_storage,epoch));
        auto r=run(*blocked);
        assert(r.state==SpillTraceState::PossibleStorage&&!r.sink&&!r.connectivity_upper_ticks);
        assert(!blocked->nominate_natural_storage(early_storage,epoch));

        // A later possible basin must not hide the earlier unique sink.
        auto first=SpillContinuousTrace::linked(level,dom,*retained,tile,epoch,1,{later,earlier},{start,end},0.027);
        assert(first->nominate_natural_storage(late_storage,epoch));
        r=run(*first);
        assert(r.state==SpillTraceState::SinkCandidate&&r.sink==10&&r.connectivity_upper_ticks==17);

        auto stale=SpillContinuousTrace::linked(level,dom,*retained,tile,epoch,1,{later},{start,end},0.027);
        auto wrong=epoch;++wrong.declarations;
        assert(!stale->nominate_natural_storage(early_storage,wrong));
        assert(stale->nominate_natural_storage(early_storage,epoch));
        current=wrong;r=stale->advance(field,live,budget);
        assert(r.state==SpillTraceState::Stale&&!r.connectivity_upper_ticks);
        current=epoch;
    }
    std::cout<<"DOM8C BASIN ROUTE CORE PASS\n";
}
