#include "clean_hydraulics/spill_shell_witness.hpp"
#include "clean_hydraulics/scout_geo_lease.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    std::vector<std::uint8_t> bytes(6*4*2*2,127);
    const Sdf16Capture cap{{0,0,0},{6,4,2},7,true,bytes};
    auto field=[&](Root r){return cap.read(r,7);};
    const Envelope env{{0,0,0},{4,2,0}};
    const TickPoint seed{8,8,8},target{56,8,8};
    const SpillTraceEpoch epoch{7,11,1,true};
    const ScoutSinkDeclaration earlier{71,1,7,11,{{1,0,0},{0,0,0},0},true,true};
    const ScoutSinkDeclaration later{72,1,7,11,{{3,0,0},{0,0,0},0},true,true};
    for(std::size_t budget:{1u,17u,4096u}){
        IncrementalProbe probe(cap,seed,env,16,false,true,true,true);
        auto complete=[&](){
            IncrementalProbe::Step step;int calls=0;
            do{step=probe.advance(7,true,budget,1000);assert(++calls<1000000);}while(step.result.state==DemandState::Pending);
            assert(step.result.state==DemandState::LevelReached);
        };
        complete();
        SpillLevel level(probe,7,11,true);int calls=0;
        while(level.advance(field,7,11,true,budget)==SpillLevelState::Pending)assert(++calls<100000);
        assert(level.matches(7,11));
        const auto* discovery=probe.observation_discovery(7,true);assert(discovery);
        DomainPublication dom(7);SpillTraceEpoch current=epoch;
        auto live=[&](){return current;};
        auto run=[&](SpillContinuousTrace& p){
            SpillTraceResult r;int n=0;
            do{r=p.advance(field,live,budget);assert(++n<100000);}while(r.state==SpillTraceState::Pending);
            assert(!r.authorized&&!r.certified);return r;
        };
        // The later target is in the same admitted component but is not
        // automatically source identity. Earlier declared sink wins.
        SpillContinuousTrace inside(level,dom,*discovery,target,epoch,1,{later,earlier});
        auto r=run(inside);
        assert(r.state==SpillTraceState::SinkCandidate&&r.sink==71&&r.connectivity_upper_ticks==16);
        auto self=earlier;self.cell={{0,0,0},{0,0,0},0};
        SpillContinuousTrace origin_overlap(level,dom,*discovery,target,epoch,1,{later,self});
        r=run(origin_overlap);assert(r.state==SpillTraceState::Unknown&&!r.connectivity_upper_ticks);
        auto unclear=earlier;unclear.available=false;
        SpillContinuousTrace unknown(level,dom,*discovery,target,epoch,1,{later,unclear});
        r=run(unknown);assert(r.state==SpillTraceState::Unknown&&!r.connectivity_upper_ticks);
        SpillContinuousTrace no_sink(level,dom,*discovery,target,epoch,1,{});
        r=run(no_sink);assert(r.state==SpillTraceState::Clear&&!r.connectivity_upper_ticks);
        // Separate continuous seed-to-mouth and external proposals; height
        // includes the actual verified path above the completed source level.
        const BoundaryTile tile{{8,15,8},1,1,BoundaryKind::FreeExterior};
        const SpillPosition start{8.5/16,16.5/16,8.5/16},end{1.5,16.5/16,8.5/16};
        const ScoutSinkDeclaration outside{73,1,7,11,{{1,1,0},{0,0,0},0},true,true};
        auto linked=SpillContinuousTrace::linked(level,dom,*discovery,tile,epoch,1,{outside},{start,end},0.027);
        r=run(*linked);assert(r.state==SpillTraceState::SinkCandidate&&r.sink==73&&r.connectivity_upper_ticks==17);
        // Stable but contradictory live source root bytes are not the
        // original retained proof, even before dependency revalidation.
        SpillContinuousTrace contradiction(level,dom,*discovery,target,epoch,1,{earlier});
        auto incompatible=[&](Root root){auto f=field(root);f.corners[0]+=1.0f;return f;};
        calls=0;
        do{r=contradiction.advance(incompatible,live,budget);assert(++calls<100000);}while(r.state==SpillTraceState::Pending);
        assert(r.state==SpillTraceState::Unknown&&!r.connectivity_upper_ticks);
        // A disconnected source snapshot in the same epoch and ceiling is
        // not interchangeable, even when its geometry happens to match.
        IncrementalProbe other(cap,seed,env,16,false,true,true,true);
        calls=0;while(other.advance(7,true,budget,1000).result.state==DemandState::Pending)assert(++calls<1000000);
        bool rejected=false;
        try{SpillContinuousTrace bad(level,dom,*other.observation_discovery(7,true),target,epoch,1,{earlier});}
        catch(const std::invalid_argument&){rejected=true;}assert(rejected);
        // Keep native positive witnesses separate from the existing
        // generation/byte proof and explicitly retire retained GEO reads.
        ScoutGeoLease lease(101,7,11);std::set<Root> registered;
        auto capture=[&](Root root){return ScoutGeoCapture{root,7,true,std::span<const std::uint8_t>(bytes.data(),16),11};};
        auto gen=[](){return uint64_t(11);};
        auto retain=[&](uint64_t id,Root root,uint64_t g){assert(id==101&&g==11);return registered.insert(root).second;};
        assert(lease.read(capture,gen,retain,{0,0,0}).available&&registered.size()==1);
        lease.retire();assert(!lease.read(capture,gen,retain,{1,0,0}).available);
        assert(lease.drain([](auto,const auto&){return false;},budget)==0&&!lease.drained());
        assert(lease.drain([&](auto id,const auto& root){return id==101&&registered.erase(root)==1;},budget)==1&&lease.drained()&&registered.empty());

        // Continuous globally consistent field for a solid side/bottom basin:
        // interpolation corners agree on all shared native faces.
        const Envelope basin{{0,0,0},{4,4,4}};
        const TickPoint basin_seed{40,40,40};
        const auto sample=[](int x,int y,int z){
            return std::min({float(x)-1.5f,3.5f-float(x),float(y)-1.5f,float(z)-1.5f,3.5f-float(z)});
        };
        auto bowl=[&](Root root){
            FieldCell f;f.available=true;f.revision=7;
            for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
                f.corners[z*4+x*2+y]=sample(root[0]+x,root[1]+y,root[2]+z);
            return f;
        };
        const ScoutSinkDeclaration external{74,1,7,11,{{5,2,2},{0,0,0},0},true,true};
        auto shellrun=[&](SpillShellWitness& s,auto&& f){
            SpillShellResult z;int n=0;
            do{z=s.advance(f,live,budget);assert(++n<100000);}while(z.state==SpillShellState::Pending);
            assert(!z.authorized);return z;
        };
        SpillShellWitness shell(basin,basin_seed,48,epoch,1,{external},true);
        const auto lower=shellrun(shell,bowl);assert(lower.state==SpillShellState::Excluded&&lower.lower_ticks==48);
        SpillShellWitness no_registry(basin,basin_seed,48,epoch,1,{},false);
        assert(!shellrun(no_registry,bowl).lower_ticks);
        auto inner=external;inner.cell={{2,2,2},{0,0,0},0};
        SpillShellWitness interior_sink(basin,basin_seed,48,epoch,1,{inner},true);
        assert(!shellrun(interior_sink,bowl).lower_ticks);
        SpillShellWitness open(basin,basin_seed,48,epoch,1,{external},true);
        auto breach=[&](Root root){auto f=bowl(root);if(root==Root{0,2,2})f.corners.fill(1);return f;};
        assert(!shellrun(open,breach).lower_ticks);
        SpillShellWitness missing(basin,basin_seed,48,epoch,1,{external},true);
        auto unavailable=[&](Root root){auto f=bowl(root);if(root==Root{0,2,2})f.available=false;return f;};
        assert(!shellrun(missing,unavailable).lower_ticks);
        // Same shell can prove a bounded natural storage witness via the
        // established IncrementalProbe capacity + SolidShellProof path.
        std::vector<std::uint8_t> basin_bytes(6*6*6*2);
        for(int z=0;z<6;++z)for(int x=0;x<6;++x)for(int y=0;y<6;++y){
            const auto value=static_cast<int16_t>(std::lround(sample(x,y,z)*32767.0/500.0));
            const auto raw=static_cast<uint16_t>(value);const auto i=2u*size_t(z*36+x*6+y);
            basin_bytes[i]=static_cast<uint8_t>(raw&255u);basin_bytes[i+1]=static_cast<uint8_t>(raw>>8);
        }
        const Sdf16Capture basin_cap{{0,0,0},{6,6,6},7,true,basin_bytes};
        IncrementalProbe natural(basin_cap,basin_seed,basin,48,true);
        IncrementalProbe::Step step;calls=0;
        do{step=natural.advance(7,true,budget,1000);assert(++calls<1000000);}while(step.result.state==DemandState::Pending);
        assert(step.result.state==DemandState::LevelReached&&step.result.solid_shell_proven&&
            !step.result.boundary_at_level&&step.result.capacity_ml>0);
        // Same continuous finite-rim counterexample: the old bounded COPY
        // still refuses >4096 leaves. The cooperative borrowed scan must
        // complete all tiles before exposing any result, with unchanged
        // discovery, tile and per-step limits.
        const auto rim_sample=[&](int x,int y,int z){
            return std::max(sample(x,y,z),float(y)-3.5f);
        };
        std::vector<std::uint8_t> rim_bytes(7*7*6*2);
        for(int z=0;z<6;++z)for(int x=0;x<7;++x)for(int y=0;y<7;++y){
            const auto value=static_cast<int16_t>(std::lround(rim_sample(x,y,z)*32767.0/500.0));
            const auto raw=static_cast<uint16_t>(value);const auto i=2u*size_t(z*49+x*7+y);
            rim_bytes[i]=static_cast<uint8_t>(raw&255u);rim_bytes[i+1]=static_cast<uint8_t>(raw>>8);
        }
        const Sdf16Capture rim_cap{{0,0,0},{7,7,6},7,true,rim_bytes};
        auto rim_field=[&](Root root){return rim_cap.read(root,7);};
        const Envelope rim_bounds{{0,0,0},{5,4,4}};
        const TickPoint rim_target{88,72,40};
        ScoutSinkDeclaration rim_drain{75,1,7,11,{{5,4,2},{0,0,0},0},true,true};
        SpillShellWitness rim_lower(basin,basin_seed,48,epoch,1,{rim_drain},true);
        const auto rim_excluded=shellrun(rim_lower,rim_field);
        assert(rim_excluded.state==SpillShellState::Excluded&&rim_excluded.lower_ticks==48);
        IncrementalProbe rim(rim_cap,basin_seed,rim_bounds,48,false,true,true,true);
        auto rim_complete=[&](){
            IncrementalProbe::Step x;int n=0;
            do{x=rim.advance(7,true,budget,1000);assert(++n<1000000);}while(x.result.state==DemandState::Pending);
            assert(x.result.state==DemandState::LevelReached);
        };
        rim_complete();
        assert(!rim.observation_discovery(7,true)->observed_member(rim_target,7));
        assert(rim.raise_ceiling(80,7,true));rim_complete();
        assert(rim.observation_discovery(7,true)->observed_member(rim_target,7));
        SpillLevel rim_level(rim,7,11,true);calls=0;
        auto rim_state=SpillLevelState::Pending;
        do{rim_state=rim_level.advance(rim_field,7,11,true,budget);assert(++calls<1000000);}while(rim_state==SpillLevelState::Pending);
        assert(rim.observation_discovery(7,true)->admitted().size()>4096);
        assert(rim_state==SpillLevelState::Ready&&rim_level.boundary()&&rim_level.mouths());
        SpillLevel legacy_copy(rim,7,11,true,4096);
        assert(legacy_copy.advance(rim_field,7,11,true,budget)==SpillLevelState::Inconclusive);
        // Offline differential against the established independent vector
        // scanner (not the bounded runtime-copy entry point).
        std::vector<CellKey> reference_cells;
        for(const auto& item:rim.observation_discovery(7,true)->admitted())reference_cells.push_back(item.second);
        BoundaryScan reference(std::move(reference_cells),rim_bounds,7);
        while(reference.advance(rim_field,7,4096)==BoundaryState::Pending){}
        assert(reference.result()&&*reference.result()==*rim_level.boundary()->result());
        MouthScan reference_mouths(reference);
        while(reference_mouths.advance(7,4096)==BoundaryState::Pending){}
        assert(reference_mouths.result()&&*reference_mouths.result()==*rim_level.mouths());
        SpillContinuousTrace rim_route(rim_level,dom,*rim.observation_discovery(7,true),rim_target,epoch,1,{rim_drain});
        SpillTraceResult rim_upper;calls=0;
        do{rim_upper=rim_route.advance(rim_field,live,budget);assert(++calls<1000000);}while(rim_upper.state==SpillTraceState::Pending);
        assert(rim_upper.state==SpillTraceState::SinkCandidate&&rim_upper.sink==75&&rim_upper.connectivity_upper_ticks==80);
        SpillConnectivityReducer same_geometry(epoch);
        const auto bracket=same_geometry.observe(epoch,rim_upper,rim_excluded);
        assert(bracket.consistent&&bracket.lower_ticks==48&&bracket.upper_ticks==80&&!bracket.authorized);
        std::cout<<"DOM8C FINITE RIM PASS budget="<<budget<<" leaves="<<rim.observation_discovery(7,true)->admitted().size()
                 <<" tiles="<<rim_level.boundary()->result()->size()<<" mouths="<<rim_level.mouths()->size()<<" lower=48 upper=80\n";
        // Borrowed result cannot outlive its exact completed observation.
        assert(rim.drain(1,1000)==false);
        assert(!rim_level.matches(7,11)&&!rim_level.boundary()&&!rim_level.mouths());
        assert(rim_level.advance(rim_field,7,11,true,budget)==SpillLevelState::Stale);
        // Lower witness and connectivity upper must be compatible; never
        // tighten by a failed search or accept a contradictory interval.
        SpillConnectivityReducer reducer(epoch);
        SpillTraceResult upper{SpillTraceState::SinkCandidate,74,1,false,false,64};
        auto bounds=reducer.observe(epoch,upper,lower);
        assert(bounds.consistent&&bounds.lower_ticks==48&&bounds.upper_ticks==64&&!bounds.authorized);
        upper.connectivity_upper_ticks=56;bounds=reducer.observe(epoch,upper,{});
        assert(bounds.upper_ticks==56&&bounds.lower_ticks==48);
        bounds=reducer.observe(epoch,{},{SpillShellState::Inconclusive,{},false});assert(bounds.lower_ticks==48&&bounds.upper_ticks==56);
        ++current.declarations;bounds=reducer.observe(current,upper,lower);assert(!bounds.consistent&&!bounds.upper_ticks&&!bounds.lower_ticks);
        assert(shell.advance(bowl,live,0).state==SpillShellState::Stale);
        // Retained level progression, no source change or absence proof.
        const auto old=discovery->observed_chain(target,7);
        assert(probe.raise_ceiling(32,7,true));assert(!probe.observation_discovery(7,true));complete();
        SpillLevel next(probe,7,11,true);calls=0;
        while(next.advance(field,7,11,true,budget)==SpillLevelState::Pending)assert(++calls<100000);
        assert(next.ceiling()==32&&probe.observation_discovery(7,true)->observed_chain(target,7)==old);
    }
    std::cout<<"DOM8C CLOSURE CORE PASS\n";
}
