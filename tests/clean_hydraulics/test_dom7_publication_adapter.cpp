#include "clean_hydraulics/snapshot_probe.hpp"
#include "clean_hydraulics/publication.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    constexpr std::uint64_t rev=15;
    std::array<std::uint8_t,24> bytes{};
    for(std::size_t i=0;i<bytes.size();i+=2){bytes[i]=255;bytes[i+1]=127;}
    Sdf16Capture capture{{-2,-2,30},{3,2,2},rev,true,bytes};
    const Envelope envelope{{-2,-2,30},{-1,-2,30}};
    RecordingField recorder(rev);
    DemandDiscovery discovery({-24,-24,488},envelope,rev);
    auto get=[&](const DependencyRoot& root){return capture.read(root,rev);};
    auto recorded=[&](const Root& root){return recorder.read(root,get);};
    DemandState state=DemandState::Pending;
    for(int i=0;i<10000&&state==DemandState::Pending;++i)
        state=discovery.advance(recorded,rev,-16,256);
    assert(state==DemandState::LevelReached);
    std::vector<CellKey> cells;
    for(const auto& item:discovery.admitted())cells.push_back(item.second);
    assert(cells.size()==2&&recorder.reads()&&recorder.reads()->size()==2);
    const std::map<DependencyRoot,FieldCell> reads(recorder.reads()->begin(),recorder.reads()->end());
    DomainPublication registry(rev);
    assert(registry.publish(1,cells,reads,get,rev)==ClaimState::Accepted);
    const auto token=registry.token(1);assert(token);
    assert(registry.capacity(1,*token,-16)==2000000);
    assert(registry.publish(2,cells,reads,get,rev)==ClaimState::Conflict&&registry.size()==1);
    registry.suspend(1,rev);capture.available=false;
    assert(!registry.capacity(1,*token,-16));
    assert(registry.resume(1,get,rev,1)==DependencyState::Unknown);
    capture.available=true;
    assert(registry.publish(2,cells,reads,get,rev)==ClaimState::Conflict);
    auto resumed=registry.resume(1,get,rev,1);
    assert(resumed==DependencyState::Pending&&!registry.token(1));
    assert(registry.resume(1,get,rev,1)==DependencyState::Ready);
    const auto fresh=registry.token(1);assert(fresh&&registry.capacity(1,*fresh,-16)==2000000);
    assert(!registry.capacity(1,*token,-16));
    registry.suspend(1,rev);bytes[0]=254;
    assert(registry.resume(1,get,rev,2)==DependencyState::Changed);
    assert(!registry.token(1));
    assert(!registry.observe(rev+1)&&!registry.observe(rev));
    assert(registry.publish(3,cells,reads,get,rev+1)==ClaimState::Stale);
    std::cout<<"DOM7C1 PASS\n";
}
