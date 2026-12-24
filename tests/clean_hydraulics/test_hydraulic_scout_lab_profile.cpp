#include "clean_hydraulics/incremental_probe.hpp"
#include "clean_hydraulics/preview_link.hpp"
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
    std::cout<<"HYD LAB PROFILE CORE PASS leaves=5120 capacity_ml=1250000\n";
}
