#include "clean_hydraulics/snapshot_probe.hpp"
#include "clean_hydraulics/publication.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    // DOM7C2 run 20261219_143134_609, actual terrain capture.
    constexpr std::uint64_t rev=4;
    std::array<std::uint8_t,16> bytes{0x1e,0,0x41,0,0x39,0,0x49,0,0x20,0,0x3e,0,0x3d,0,0x49,0};
    Sdf16Capture capture{{79,2,48},{2,2,2},rev,true,bytes};
    const Envelope envelope{{79,2,48},{79,2,48}};
    RecordingField recorder(rev);
    DemandDiscovery discovery({1272,40,776},envelope,rev);
    auto get=[&](const DependencyRoot& root){return capture.read(root,rev);};
    auto recorded=[&](const Root& root){return recorder.read(root,get);};
    auto state=discovery.advance(recorded,rev,48,4096);
    assert(state==DemandState::LevelReached);
    std::vector<CellKey> cells;
    for(const auto& item:discovery.admitted())cells.push_back(item.second);
    assert(cells.size()==1&&recorder.reads()&&recorder.reads()->size()==1);
    const std::map<DependencyRoot,FieldCell> reads(recorder.reads()->begin(),recorder.reads()->end());
    DomainPublication p(rev);
    assert(p.publish(1,cells,reads,get,rev)==ClaimState::Accepted);
    const auto t=p.token(1);assert(t&&p.capacity(1,*t,48)==1000000);
    assert(p.publish(2,cells,reads,get,rev)==ClaimState::Conflict&&p.size()==1);
    p.suspend(1,rev);capture.available=false;
    assert(!p.capacity(1,*t,48));
    assert(p.resume(1,get,rev,1)==DependencyState::Unknown);
    capture.available=true;
    assert(p.publish(2,cells,reads,get,rev)==ClaimState::Conflict);
    assert(p.resume(1,get,rev,1)==DependencyState::Ready);
    const auto fresh=p.token(1);assert(fresh&&p.capacity(1,*fresh,48)==1000000);
    assert(!p.capacity(1,*t,48));
    p.suspend(1,rev);bytes[0]=0;
    assert(p.resume(1,get,rev,1)==DependencyState::Changed&&!p.token(1));
    assert(!p.observe(5)&&!p.observe(4));
    assert(p.publish(3,cells,reads,get,5)==ClaimState::Stale);
    std::cout<<"DOM7C2B PASS\n";
}
