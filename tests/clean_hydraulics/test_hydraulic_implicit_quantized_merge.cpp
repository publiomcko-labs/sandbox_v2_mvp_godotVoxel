#include "clean_hydraulics/implicit_basin_view.hpp"
#include "clean_hydraulics/preview_cascade.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using namespace sandbox::clean_hydraulics::implicit_geometry;
using implicit_view::WaterModel;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD QUANTIZED MERGE CORE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
static std::optional<WaterModel> make_model(Point seed,int ceiling,double ridge_extra=0.0){
    std::vector<std::uint8_t> bytes;
    for(int z=-5;z<=5;++z)for(int x=-6;x<=6;++x)for(int y=-6;y<=3;++y){
        const int dx=std::min(std::abs(x-2),std::abs(x+2));
        // Exactly -2 m at the saddle: full old level is -33/16.
        const auto raw=std::uint16_t(std::lround(64*(y+4.0-0.5*(dx*dx+z*z)-(x==0?ridge_extra:0.0))));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    Sdf16Capture f{{-6,-6,-5},{13,10,11},7,true,bytes};
    ImplicitBasin basin(f,3,seed,ceiling);
    for(int i=0;i<20000&&basin.state()==ImplicitBasin::State::Pending;++i)basin.advance(7,3,true,128,2000);
    if(basin.state()!=ImplicitBasin::State::Ready||!basin.profile())return {};
    return WaterModel(basin,*basin.profile());
}
static PreviewCapacity capacity(const WaterModel& m){
    const auto& p=m.profile();PreviewCapacity c;c.floor_ticks=p.floor_ticks;c.ceiling_ticks=p.ceiling_ticks;c.ml=p.ml;return c;
}
static bool fill(PreviewCascade& chain,std::uint64_t cmd,std::int64_t ml){
    if(chain.input(cmd,ml)!=LedgerResult::Accepted)return false;
    for(int i=0;i<200&&!chain.state().full;++i)if(!chain.advance())return false;
    return chain.state().full&&chain.state().conserved;
}
int main(){
    const Point left{-2,-3.8,0},right{2,-3.8,0};
    const auto a=make_model(left,-33),b=make_model(right,-33),at=make_model(right,-32),above=make_model(right,-24);
    CHECK(a&&b&&at&&above&&!a->overlaps(*b));
    // At precisely the crest a positive portal has not opened.
    CHECK(!at->coalesce(*a,*b,-32));
    // A higher true portal cannot be mistaken for the nominal saddle.
    const auto high_a=make_model(left,-33,0.125),high_b=make_model(right,-33,0.125),high=make_model(right,-24,0.125);
    CHECK(high_a&&high_b&&high&&!high->coalesce(*high_a,*high_b,-32));
    auto joined=above->coalesce(*a,*b,-32);
    CHECK(joined);
    const auto new_cap=capacity(*joined);
    const auto old=a->profile().ml.back()+b->profile().ml.back();
    CHECK(new_cap.ml[std::size_t(-33-new_cap.floor_ticks)]==old);
    CHECK(new_cap.height(old)==-33.0/16.0);
    PreviewCascade chain(2,capacity(*a));
    CHECK(fill(chain,1,a->profile().ml.back())&&chain.append(capacity(*b),120,5.,10000000));
    CHECK(fill(chain,2,b->profile().ml.back()));
    const auto before=chain.state();
    CHECK(before.total==old&&chain.merge_tail(new_cap));
    const auto after=chain.state();
    CHECK(after.total==old&&after.input==old&&after.conserved&&after.basins.size()==1&&chain.source_identity()==1&&chain.source_group()==3&&chain.edges().empty());
    CHECK(fill(chain,3,after.remaining)&&chain.state().total==new_cap.maximum());
    std::cout<<"HYD QUANTIZED MERGE CORE PASS old_ml="<<old<<" final_ml="<<chain.state().total<<" source_identity="<<chain.source_identity()<<" source_group="<<chain.source_group()<<"\n";
}
