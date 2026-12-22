#include "clean_hydraulics/spill_cut_witness.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    // A continuously sampled field: an irregular isolated pocket and an
    // unrelated opening on the external rectangular shell. No fabricated
    // discontinuities between trilinear root corners.
    const Envelope env{{0,0,0},{8,6,6}};
    const TickPoint seed{40,40,40};
    const auto sample=[](int x,int y,int z){
        const bool pocket=x>=2&&x<=3&&y>=2&&y<=3&&z>=2&&z<=3;
        const bool remote=x>=7&&y>=2&&y<=3&&z>=2&&z<=3;
        return pocket||remote?2.0f:-2.0f;
    };
    auto field=[&](Root r){
        FieldCell f;f.available=true;f.revision=7;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            f.corners[z*4+x*2+y]=sample(r[0]+x,r[1]+y,r[2]+z);
        return f;
    };
    const SpillTraceEpoch initial{7,11,1,true};
    const ScoutSinkDeclaration outside{71,1,7,11,{{7,2,2},{0,0,0},0},true,true};
    for(std::size_t budget:{1u,17u,4096u}){
        auto now=initial;
        auto live=[&]{return now;};
        auto run=[&](auto& witness,auto&& get){
            SpillShellResult result;int calls=0;
            do{result=witness.advance(get,live,budget);assert(++calls<100000);}while(result.state==SpillShellState::Pending);
            assert(!result.authorized);return result;
        };
        SpillShellWitness rectangular(env,seed,64,initial,1,{outside},true);
        assert(!run(rectangular,field).lower_ticks);
        SpillCutWitness irregular(env,seed,64,initial,1,{outside},true);
        auto result=run(irregular,field);
        assert(result.state==SpillShellState::Excluded&&result.lower_ticks==64);
        assert(irregular.membership(seed,now)==SpillCutWitness::Membership::Potential);
        assert(irregular.membership({120,40,40},now)==SpillCutWitness::Membership::ExcludedBelowLevel);
        assert(irregular.membership({120,64,40},now)==SpillCutWitness::Membership::Unknown);
        // A declaration in a reachable mixed root is enough to block
        // exclusion; uncertain geometry is NOT traversed as certified FREE.
        auto inner=outside;inner.cell={{3,2,2},{0,0,0},0};
        SpillCutWitness competing(env,seed,64,initial,1,{outside,inner},true);
        assert(!run(competing,field).lower_ticks);
        SpillCutWitness incomplete(env,seed,64,initial,1,{},false);
        assert(!run(incomplete,field).lower_ticks);
        SpillCutWitness bounded(env,seed,64,initial,1,{outside},true,1);
        assert(!run(bounded,field).lower_ticks);
        // A continuous open channel through the potential graph must not
        // certify absence of a lower route to the same declaration.
        auto open=[&](Root r){
            auto f=field(r);
            for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
                if(r[0]+x>=2&&r[1]+y>=2&&r[1]+y<=3&&r[2]+z>=2&&r[2]+z<=3)
                    f.corners[z*4+x*2+y]=2;
            return f;
        };
        SpillCutWitness breach(env,seed,64,initial,1,{outside},true);
        assert(!run(breach,open).lower_ticks);
        SpillCutWitness missing(env,seed,64,initial,1,{outside},true);
        auto unavailable=[&](Root r){auto f=field(r);if(r==Root{1,1,1})f.available=false;return f;};
        assert(run(missing,unavailable).state==SpillShellState::Unknown);
        SpillCutWitness changed(env,seed,64,initial,1,{outside},true);
        std::map<Root,int> reads;
        auto contradictory=[&](Root r){auto f=field(r);if(++reads[r]>1)f.corners[0]+=0.5f;return f;};
        assert(run(changed,contradictory).state==SpillShellState::Unknown);
        // Exact generation-only invalidation, including during a read.
        SpillCutWitness generation(env,seed,64,initial,1,{outside},true);
        auto revoke=[&](Root r){++now.generation;return field(r);};
        assert(run(generation,revoke).state==SpillShellState::Stale);
        now=initial;
        ++now.generation;assert(irregular.membership(seed,now)==SpillCutWitness::Membership::Unknown);
        assert(irregular.advance(field,live,0).state==SpillShellState::Stale);
        now=initial;
        SpillCutWitness closed(env,seed,64,initial,1,{outside},true);
        int forbidden=0;now.available=false;
        auto count=[&](Root r){++forbidden;return field(r);};
        assert(closed.advance(count,live,budget).state==SpillShellState::Stale&&forbidden==0);
    }
    std::cout<<"DOM8C IRREGULAR LOWER CUT PASS\n";
}
