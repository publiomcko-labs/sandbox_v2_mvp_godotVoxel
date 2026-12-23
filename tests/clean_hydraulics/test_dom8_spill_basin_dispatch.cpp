#include "clean_hydraulics/spill_independent_basin.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string_view>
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
    auto live=[&](){return epoch;};
    for(std::size_t budget:{1u,64u,256u}){
        SpillIndependentBasin basin(cap,seed,env,48,epoch);
        int calls=0,reads=0;
        SpillBasinState state=SpillBasinState::Pending;
        do{
            int per_slice=0;
            state=basin.advance([&](Root r){++per_slice;++reads;return field(r);},live,budget,1);
            assert(per_slice<=1);
            assert(++calls<1000000);
        }while(state==SpillBasinState::Pending);
        assert(state==SpillBasinState::LocalStorage&&!basin.shell_rejected());
        assert(basin.capacity_ml()==4266601&&basin.local_member(seed,epoch));
        assert(reads>1);
        std::cout<<"DOM8C BASIN DISPATCH budget="<<budget<<" calls="<<calls<<" live_reads="<<reads<<" capacity_ml="<<basin.capacity_ml()<<"\n";
    }
    // Open geometry cannot become ownership merely because discovery is
    // batched. The exact same negative must hold for both slice sizes.
    const std::vector<std::uint8_t> free_bytes(6*6*6*2,127);
    const Sdf16Capture open{{0,0,0},{6,6,6},7,true,free_bytes};
    for(std::size_t budget:{1u,64u}){
        SpillIndependentBasin basin(open,seed,env,48,epoch);
        int calls=0,reads=0;
        SpillBasinState state=SpillBasinState::Pending;
        do{
            assert(std::string_view(basin.phase())=="SHELL_PREFLIGHT");
            state=basin.advance([&](Root r){++reads;return open.read(r,7);},live,budget,1);
            assert(++calls<1000000);
        }while(state==SpillBasinState::Pending);
        assert(state==SpillBasinState::Inconclusive&&!basin.capacity_ml());
        assert(basin.shell_rejected()&&!reads);
        assert(!basin.local_member(seed,epoch));
        std::cout<<"DOM8C BASIN DISPATCH OPEN budget="<<budget<<" calls="<<calls<<"\n";
    }
    // A missing immutable shell root is UNKNOWN, never a positive
    // witness or a trusted open-shell rejection.
    const Sdf16Capture missing{{1,1,1},{6,6,6},7,true,bytes};
    SpillIndependentBasin absent(missing,seed,env,48,epoch);
    assert(absent.advance(field,live,64,1)==SpillBasinState::Unknown);
    assert(!absent.shell_rejected()&&!absent.capacity_ml());
    SpillIndependentBasin contradictory(cap,seed,env,48,epoch);
    int calls=0;
    while(contradictory.advance([&](Root r){auto f=field(r);f.corners[0]+=1.0f;return f;},live,64,1)==SpillBasinState::Pending)
        assert(++calls<1000000);
    assert(contradictory.state()==SpillBasinState::Unknown&&!contradictory.capacity_ml());
    SpillIndependentBasin stale(cap,seed,env,48,epoch);
    auto changed=epoch;
    calls=0;
    bool read=false;
    while(!read){
        assert(stale.advance([&](Root r){read=true;return field(r);},[&](){return changed;},64,1)==SpillBasinState::Pending);
        assert(++calls<1000000);
    }
    ++changed.generation;
    assert(stale.advance(field,[&](){return changed;},64,1)==SpillBasinState::Stale);
    assert(!stale.capacity_ml());
    std::cout<<"DOM8C BASIN DISPATCH CORE PASS\n";
}
