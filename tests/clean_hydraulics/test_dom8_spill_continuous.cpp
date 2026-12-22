#include "clean_hydraulics/spill_continuous_trace.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    std::vector<std::uint8_t> bytes(6*4*2*2,127);
    Sdf16Capture capture{{0,0,0},{6,4,2},7,true,bytes};
    const Envelope bounds{{0,0,0},{4,2,0}};
    IncrementalProbe probe(capture,{8,8,8},bounds,16,false,true,true,true);
    int calls=0;
    while(probe.advance(7,true,4096,1000).result.state==DemandState::Pending)assert(++calls<100000);
    SpillLevel level(probe,7,11,true);
    auto field=[&](Root root){return capture.read(root,7);};
    calls=0;
    while(level.advance(field,7,11,true,4096)==SpillLevelState::Pending)assert(++calls<100000);
    assert(level.matches(7,11));
    const BoundaryTile tile{{8,15,8},1,1,BoundaryKind::FreeExterior};
    const SpillPosition start{8.5/16,16.5/16,8.5/16};
    const SpillPosition end{3.5,16.5/16,8.5/16};
    const SpillPosition mid{2.5,16.5/16,8.5/16};
    const ScoutSinkDeclaration first{10,1,7,11,{{1,1,0},{0,0,0},0},true,true};
    const ScoutSinkDeclaration second{20,1,7,11,{{3,1,0},{0,0,0},0},true,true};
    const auto assert_result=[](const SpillTraceResult& r,SpillTraceState s,std::uint64_t id=0){
        assert(r.state==s&&r.sink==id&&!r.authorized&&!r.certified);
    };
    for(std::size_t budget:{1u,17u,4096u}){
        DomainPublication dom(7);
        SpillTraceEpoch epoch{7,11,1,true};
        auto now=[&](){return epoch;};
        auto run=[&](SpillContinuousTrace& proof){
            SpillTraceResult r;int n=0;
            do{r=proof.advance(field,now,budget);assert(++n<100000);}while(r.state==SpillTraceState::Pending);
            return r;
        };
        // Declaration order cannot override trajectory order.
        SpillContinuousTrace ordered(level,dom,tile,epoch,1,{second,first},{start,end});
        assert_result(run(ordered),SpillTraceState::SinkCandidate,10);
        SpillContinuousTrace reversed(level,dom,tile,epoch,1,{first,second},{start,mid,end});
        assert_result(run(reversed),SpillTraceState::SinkCandidate,10);
        // No declaration, wrong material or unauthorized is not a drain.
        auto irrelevant=first;irrelevant.material=2;
        auto unauthorized=second;unauthorized.authorized=false;
        SpillContinuousTrace clear(level,dom,tile,epoch,1,{irrelevant,unauthorized},{start,mid,end});
        auto result=run(clear);assert_result(result,SpillTraceState::Clear);assert(result.clear_segments==2);
        SpillContinuousTrace rest(level,dom,tile,epoch,1,{}, {start,mid},true);
        assert_result(run(rest),SpillTraceState::RestCandidate);
        // Earlier unknown blocks the later sink; overlap does not select by ID.
        auto stale=first;stale.generation=10;
        SpillContinuousTrace unknown(level,dom,tile,epoch,1,{second,stale},{start,end});
        assert_result(run(unknown),SpillTraceState::Unknown);
        auto competing=first;competing.id=30;
        SpillContinuousTrace ambiguous(level,dom,tile,epoch,1,{second,first,competing},{start,end});
        assert_result(run(ambiguous),SpillTraceState::Inconclusive);
        // A sub-tick crossing between sampled endpoints still needs proof.
        auto thin=first;thin.cell={{1,1,0},{8,0,8},4};
        SpillContinuousTrace narrow(level,dom,tile,epoch,1,{thin},{start,end});
        assert_result(run(narrow),SpillTraceState::SinkCandidate,10);
        // The same thin declaration is inside the diagonal's broad box
        // but not on the continuous line. It cannot turn overlap into a hit.
        SpillContinuousTrace miss(level,dom,tile,epoch,1,{thin},{start,{end[0],end[1],0.9}});
        assert_result(run(miss),SpillTraceState::Clear);
        // Returning to the admitted component is neither source identity nor drain.
        SpillContinuousTrace return_path(level,dom,tile,epoch,1,{}, {start,{start[0],0.5,start[2]}});
        assert_result(run(return_path),SpillTraceState::ComponentOverlap);
        // Geometry proof applies to the entire outward envelope, not endpoints.
        SpillContinuousTrace obstructed(level,dom,tile,epoch,1,{second},{start,end});
        auto obstruction=[&](Root root){auto f=field(root);if(root[0]==2)f.corners.fill(-1.0f);return f;};
        calls=0;
        do{result=obstructed.advance(obstruction,now,budget);assert(++calls<100000);}while(result.state==SpillTraceState::Pending);
        assert_result(result,SpillTraceState::Inconclusive);
        SpillContinuousTrace missing(level,dom,tile,epoch,1,{second},{start,end});
        auto missing_field=[&](Root root){auto f=field(root);if(root[0]==2)f.available=false;return f;};
        calls=0;
        do{result=missing.advance(missing_field,now,budget);assert(++calls<100000);}while(result.state==SpillTraceState::Pending);
        assert_result(result,SpillTraceState::Unknown);
        SpillContinuousTrace mixed(level,dom,tile,epoch,1,{second},{start,end});
        auto mixed_field=[&](Root root){auto f=field(root);if(root[0]==2)f.corners.fill(0.0005f);return f;};
        calls=0;
        do{result=mixed.advance(mixed_field,now,budget);assert(++calls<100000);}while(result.state==SpillTraceState::Pending);
        assert_result(result,SpillTraceState::Inconclusive);
        // Same-epoch changed corners during revalidation fail closed.
        SpillContinuousTrace changed(level,dom,tile,epoch,1,{first},{start,end});
        std::map<Root,int> reads;
        auto changing=[&](Root root){auto f=field(root);if(++reads[root]>1)f.corners.fill(1.0f);return f;};
        calls=0;
        do{result=changed.advance(changing,now,budget);assert(++calls<100000);}while(result.state==SpillTraceState::Pending);
        assert_result(result,SpillTraceState::Unknown);
        // Epoch and declaration serial invalidate even a prior positive.
        ++epoch.declarations;assert_result(ordered.advance(field,now,0),SpillTraceState::Stale);
        SpillContinuousTrace revoked(level,dom,tile,epoch,1,{first},{start,end});
        auto revoke=[&](Root root){++epoch.generation;return field(root);};
        assert_result(revoked.advance(revoke,now,4096),SpillTraceState::Stale);--epoch.generation;
        SpillContinuousTrace unavailable(level,dom,tile,epoch,1,{first},{start,end});
        epoch.available=false;
        assert_result(unavailable.advance(field,now,0),SpillTraceState::Stale);
        epoch.available=true;
        // A published/suspended storage is not a sink. Later storage cannot
        // hide a uniquely observed earlier sink on the same segment.
        const CellKey storage{{3,1,0},{0,0,0},0};
        const std::map<DependencyRoot,FieldCell> storage_reads{{storage.root,field(storage.root)}};
        assert(dom.publish(50,{storage},storage_reads,field,7)==ClaimState::Accepted);
        assert_result(clear.advance(field,now,0),SpillTraceState::Stale);
        SpillContinuousTrace before_storage(level,dom,tile,epoch,1,{second,first},{start,end});
        assert_result(run(before_storage),SpillTraceState::SinkCandidate,10);
        SpillContinuousTrace overlap(level,dom,tile,epoch,1,{second},{start,end});
        assert_result(run(overlap),SpillTraceState::PossibleStorage);
        dom.suspend(50,7);
        SpillContinuousTrace suspended(level,dom,tile,epoch,1,{second},{start,end});
        assert_result(run(suspended),SpillTraceState::PossibleStorage);
        assert(dom.size()==1);
        // An unrelated start/invalid coordinates must never enter the proof.
        bool rejected=false;
        try{SpillContinuousTrace wrong(level,dom,tile,epoch,1,{}, {mid,end});}catch(const std::invalid_argument&){rejected=true;}
        assert(rejected);
        rejected=false;
        try{SpillContinuousTrace oversized(level,dom,tile,epoch,1,{}, {start,{100.0,start[1],start[2]}});}catch(const std::invalid_argument&){rejected=true;}
        assert(rejected);
    }
    std::cout<<"DOM8C CONTINUOUS TRACE PASS\n";
}
