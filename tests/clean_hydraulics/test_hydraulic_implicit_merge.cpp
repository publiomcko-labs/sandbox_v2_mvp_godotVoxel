#include "clean_hydraulics/implicit_basin_view.hpp"
#include "clean_hydraulics/preview_cascade.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using namespace sandbox::clean_hydraulics::implicit_geometry;
using implicit_view::WaterModel;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD MERGE CORE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
struct Field {
    DependencyRoot origin{-6,-4,-5},size{13,9,11};
    std::vector<std::uint8_t> bytes;
    explicit Field(bool barrier=false){
        for(int z=-5;z<=5;++z)for(int x=-6;x<=6;++x)for(int y=-4;y<=4;++y){
            const int dx=std::min(std::abs(x-2),std::abs(x+2));
            const auto raw=std::uint16_t(std::lround(64.0*(y+1.9-0.5*(dx*dx+z*z)-(barrier&&x==0?3.0:0.0))));
            bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
        }
    }
    Sdf16Capture capture()const{return {origin,size,7,true,bytes};}
};
static std::optional<WaterModel> model(const Field& f,Point seed,int ceiling){
    ImplicitBasin b(f.capture(),3,seed,ceiling);
    for(int i=0;i<20000&&b.state()==ImplicitBasin::State::Pending;++i)b.advance(7,3,true,128,2000);
    if(b.state()!=ImplicitBasin::State::Ready||!b.profile())return {};
    return WaterModel(b,*b.profile());
}
static PreviewCapacity cap(const WaterModel& m){
    const auto& p=m.profile();PreviewCapacity c;c.floor_ticks=p.floor_ticks;c.ceiling_ticks=p.ceiling_ticks;c.ml=p.ml;return c;
}
int main(){
    Field f;
    const auto a=model(f,Point{-2,-1.75,0},1),b=model(f,Point{2,-1.75,0},1);
    const auto disconnected=model(f,Point{2,-1.75,0},1);
    const auto expanded=model(f,Point{2,-1.75,0},12);
    CHECK(a&&b&&disconnected&&expanded);
    CHECK(!a->overlaps(*b)&&!disconnected->coalesce(*a,*b,2));
    CHECK(!expanded->coalesce(*a,*b,3)&&!expanded->coalesce(*a,*a,2));
    Field blocked(true);
    const auto left=model(blocked,Point{-2,-1.75,0},1),right=model(blocked,Point{2,-1.75,0},1);
    const auto wrong=model(blocked,Point{2,-1.75,0},12);
    CHECK(left&&right&&wrong&&!wrong->coalesce(*left,*right,2));
    auto joined=expanded->coalesce(*a,*b,2);
    CHECK(joined);
    const auto old=a->profile().ml.back()+b->profile().ml.back();
    const auto merged=cap(*joined);CHECK(merged.valid()&&merged.maximum()>old);
    CHECK(merged.ml[std::size_t(1-merged.floor_ticks)]==old);
    CHECK(std::abs(merged.height(old)-1.0/16)<1e-9);
    auto section=joined->water(merged.height(old));CHECK(section&&!section->empty());
    PreviewCapacity parent;parent.floor_ticks=15;parent.ceiling_ticks=16;parent.ml={0,10000};
    PreviewCascade chain(3,parent);
    CHECK(chain.input(1,10000)==LedgerResult::Accepted&&chain.advance());
    CHECK(chain.append(cap(*a),12,1.,10000000));
    CHECK(chain.input(2,a->profile().ml.back())==LedgerResult::Accepted);
    for(int i=0;i<100&&!chain.state().full;++i)CHECK(chain.advance());
    CHECK(chain.state().full&&chain.append(cap(*b),12,1.,10000000));
    CHECK(chain.input(3,b->profile().ml.back())==LedgerResult::Accepted);
    CHECK(!chain.merge_tail(merged));
    for(int i=0;i<100&&!chain.state().full;++i)CHECK(chain.advance());
    const auto before=chain.state();CHECK(before.full&&before.total==old+10000);
    CHECK(chain.merge_tail(merged));
    auto after=chain.state();CHECK(after.conserved&&after.total==before.total&&after.input==before.input&&after.basins.size()==2&&chain.edges().size()==1&&after.basins[1].stock==old&&!after.full);
    CHECK(chain.input(3,b->profile().ml.back())==LedgerResult::Duplicate);
    CHECK(chain.input(4,after.remaining)==LedgerResult::Accepted);
    for(int i=0;i<100&&!chain.state().full;++i)CHECK(chain.advance());
    CHECK(chain.state().full&&chain.state().conserved&&chain.state().input==merged.maximum()+10000);
    std::cout<<"HYD MERGE CORE PASS old_ml="<<old<<" joined_ml="<<merged.maximum()<<" conserved_ml="<<chain.state().total<<"\n";
}
