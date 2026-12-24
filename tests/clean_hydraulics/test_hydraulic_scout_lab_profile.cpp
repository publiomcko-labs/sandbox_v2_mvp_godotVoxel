#include "clean_hydraulics/incremental_probe.hpp"
#include "clean_hydraulics/preview_link.hpp"
#include "clean_hydraulics/spill_level.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do { if(!(x)){std::cerr<<"HYD LAB PROFILE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;} }while(false)
int main(){
    // 20 mixed roots; a flat SDF zero at 2.5 ticks forces one connected
    // FREE tick layer below ceiling 4, requiring 5120 unit leaves.
    std::vector<std::uint8_t> bytes(6*2*5*2);
    for(std::size_t i=0;i<bytes.size();i+=4){
        bytes[i]=216;bytes[i+1]=255; // -40
        bytes[i+2]=216;bytes[i+3]=0;
    }
    const Sdf16Capture capture{{0,0,0},{6,2,5},7,true,bytes};
    const Envelope envelope{{0,0,0},{4,0,3}};
    IncrementalProbe p(capture,{8,3,8},envelope,4,false,true,true,true);
    std::vector<CellKey> cells;std::int64_t ceiling=0;
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,PreviewCapacity::max_cells));
    IncrementalProbe::Step step;
    int calls=0;
    do {
        step=p.advance(7,true,4096,2000);
        CHECK(++calls<3000);
    }while(step.result.state==DemandState::Pending);
    CHECK(step.result.state==DemandState::LevelReached);
    std::cout<<"HYD LAB PROFILE DISCOVERY leaves="<<step.result.leaves<<" capacity="<<step.result.capacity_ml<<" calls="<<calls<<"\n";
    CHECK(step.result.leaves==5120);
    Envelope old_env;
    CHECK(!p.observation_cells(cells,old_env,ceiling,7,true,4096));
    CHECK(!p.observation_cells(cells,old_env,ceiling,7,true,65536));
    CHECK(!p.preview_profile_cells(cells,ceiling,8,true,65536));
    CHECK(!p.preview_profile_cells(cells,ceiling,7,false,65536));
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,4096));
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,65537));
    CHECK(p.preview_profile_cells(cells,ceiling,7,true,PreviewCapacity::max_cells));
    CHECK(cells.size()==5120&&ceiling==4&&!p.export_ready());
    auto profile=preview_capacity(cells,ceiling,7);
    CHECK(profile&&profile->cells.size()==5120*4&&profile->maximum()==1250000);
    CHECK(profile->maximum()==step.result.capacity_ml);
    PreviewLink::Config c;c.source_only=true;c.material=3;c.source=*profile;c.mouth_tiles=0;
    PreviewLink link(c);
    CHECK(link.input(1,1300000)==LedgerResult::Accepted&&link.advance());
    CHECK(link.state().conserved&&link.state().source==1250000&&link.state().pending==50000&&link.state().transit==0&&link.state().destination==0);
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,4096)&&cells.size()==5120);
    cells.push_back(cells.front());
    CHECK(!preview_capacity(cells,ceiling,7));
    p.advance(8,true,1,1000);
    CHECK(!p.preview_profile_cells(cells,ceiling,7,true,65536));
    while(!p.drain(4096,1000)){}
    // A fully FREE root straddles the chosen real-rim height. Diagnostic
    // clipping must admit the entire volume below that height, not defer
    // the coarse root and invent a lateral boundary inside the water.
    std::vector<std::uint8_t> free_bytes(3*2*2*2,0);
    for(std::size_t i=0;i<free_bytes.size();i+=2)free_bytes[i]=127;
    const Sdf16Capture free_capture{{0,0,0},{3,2,2},7,true,free_bytes};
    IncrementalProbe clipped(free_capture,{8,1,8},{{0,0,0},{1,0,0}},6,false,true,true,true,true);
    calls=0;
    do {
        step=clipped.advance(7,true,4096,2000);
        CHECK(++calls<3000);
    }while(step.result.state==DemandState::Pending);
    CHECK(step.result.state==DemandState::LevelReached&&step.result.capacity_ml==750000);
    CHECK(clipped.preview_profile_cells(cells,ceiling,7,true,PreviewCapacity::max_cells));
    CHECK(ceiling==6);
    for(const auto& cell:cells)CHECK(global_lo(cell)[1]+edge(cell)<=6);
    auto clipped_profile=preview_capacity(cells,ceiling,7);
    CHECK(clipped_profile&&clipped_profile->maximum()==750000);
    CHECK(!clipped.raise_ceiling(7,7,true)&&!clipped.seal_level(7,true)&&!clipped.export_ready());
    {
        SpillLevel level(clipped,7,1,true);
        auto provider=[&](const Root& root){return free_capture.read(root,7);};
        auto state=SpillLevelState::Pending;
        calls=0;
        while(state==SpillLevelState::Pending){
            state=level.advance(provider,7,1,true,256);
            CHECK(++calls<3000);
        }
        CHECK(state==SpillLevelState::Ready);
        CHECK(level.contains_source({8,5,8})&&!level.contains_source({8,6,8}));
    }
    while(!clipped.drain(4096,1000)){}
    std::cout<<"HYD LAB CLIPPED DOM CORE PASS capacity_ml=750000\n";
    std::cout<<"HYD LAB PROFILE CORE PASS leaves=5120 capacity_ml=1250000\n";
}
