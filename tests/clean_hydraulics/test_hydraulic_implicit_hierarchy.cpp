#include "clean_hydraulics/implicit_basin_view.hpp"
#include "clean_hydraulics/preview_cascade.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using namespace sandbox::clean_hydraulics::implicit_geometry;
using implicit_view::WaterModel;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD HIERARCHY CORE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
static std::optional<WaterModel> model(Point seed,int ceiling){
    std::vector<std::uint8_t> bytes;
    for(int z=-8;z<=8;++z)for(int x=-14;x<=10;++x)for(int y=-5;y<=8;++y){
        // Shallow upstream can connect without a 20cm downhill fall.
        const double left=2.45+(x<-8?.5:.04)*(x+8)*(x+8);
        const double middle=-1.9+.5*(x+2)*(x+2),right=-1.9+.5*(x-2)*(x-2);
        const auto raw=std::uint16_t(std::lround(64*(y-std::min({left,middle,right})-.5*z*z)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    Sdf16Capture f{{-14,-5,-8},{25,14,17},7,true,bytes};
    ImplicitBasin b(f,3,seed,ceiling);
    for(int i=0;i<50000&&b.state()==ImplicitBasin::State::Pending;++i)b.advance(7,3,true,256,2000);
    if(b.state()!=ImplicitBasin::State::Ready||!b.profile())return {};
    return WaterModel(b,*b.profile());
}
static PreviewCapacity cap(const WaterModel& m){
    const auto& p=m.profile();PreviewCapacity c;c.floor_ticks=p.floor_ticks;c.ceiling_ticks=p.ceiling_ticks;c.ml=p.ml;return c;
}
static bool fill(PreviewCascade& chain,std::uint64_t cmd,std::int64_t ml){
    if(chain.input(cmd,ml)!=LedgerResult::Accepted)return false;
    for(int i=0;i<200&&!chain.state().full;++i)if(!chain.advance())return false;
    return chain.state().full&&chain.state().conserved;
}
int main(){
    const auto a=model({-8,2.5,0},41),b=model({-2,-1.75,0},1),c=model({2,-1.75,0},1);
    const auto bounded=model({2,-1.75,0},41),overshot=model({2,-1.75,0},60);
    CHECK(a&&b&&c&&bounded&&overshot);
    CHECK(a->covers(-8,0)&&!a->covers(-2,0)&&b->covers(-2,0)&&c->covers(2,0));
    CHECK(!a->overlaps(*bounded)&&a->overlaps(*overshot));
    CHECK(bounded->covers(-4.5,0)&&!bounded->covers(-6.5,0)&&a->covers(-6.5,0));
    CHECK(!b->overlaps(*c)&&!a->overlaps(*b)&&!a->overlaps(*c));
    auto bc=bounded->coalesce(*b,*c,2);CHECK(bc&&!bc->overlaps(*a));
    const auto ca=cap(*a),cb=cap(*b),cc=cap(*c),cbc=cap(*bc);
    PreviewCascade chain(2,ca);
    CHECK(fill(chain,1,ca.maximum())&&chain.append(cb,12,1.,10000000));
    CHECK(fill(chain,2,cb.maximum())&&chain.append(cc,12,1.,10000000)&&fill(chain,3,cc.maximum()));
    const auto old=chain.state();
    // Explicitly forbid skipping the intermediate cap, even if the shape
    // could otherwise form a larger component in one search.
    CHECK(!chain.merge_tail(cap(*overshot))&&chain.state().total==old.total&&chain.merge_history().empty());
    CHECK(chain.merge_tail(cbc));
    const auto first=chain.state();
    CHECK(first.basins.size()==2&&first.basins[0].group==1&&first.basins[1].group==4&&chain.source_identity()==1&&chain.source_group()==1);
    CHECK(first.total==old.total&&first.input==old.input&&first.basins[0].stock==ca.maximum()&&first.basins[1].stock==cb.maximum()+cc.maximum());
    CHECK(chain.merge_history().size()==1&&chain.merge_history()[0].left==2&&chain.merge_history()[0].right==3&&chain.edges().size()==1);
    CHECK(fill(chain,4,first.remaining));
    CHECK(chain.state().basins[1].height==41.0/16.0);
    auto abc=overshot->coalesce(*a,*bc,42);CHECK(abc);
    const auto cabc=cap(*abc);
    const auto upper=chain.state();
    CHECK(chain.merge_tail(cabc));
    const auto second=chain.state();
    CHECK(second.basins.size()==1&&second.basins[0].group==5&&chain.edges().empty()&&chain.source_identity()==1&&chain.source_group()==5);
    CHECK(second.total==upper.total&&second.input==upper.input&&second.basins[0].height==41.0/16.0&&chain.merge_history().size()==2);
    CHECK(chain.merge_history()[1].left==1&&chain.merge_history()[1].right==4&&chain.merge_history()[1].group==5);
    CHECK(chain.input(4,first.remaining)==LedgerResult::Duplicate);
    CHECK(fill(chain,5,second.remaining)&&chain.state().total==cabc.maximum());
    CHECK(abc->covers(-8,0)&&abc->covers(-2,0)&&abc->covers(2,0)&&!abc->covers(100,0));
    std::cout<<"HYD HIERARCHY CORE PASS merges=2 source_identity=1 source_group=5 final_ml="<<chain.state().total<<"\n";
}
