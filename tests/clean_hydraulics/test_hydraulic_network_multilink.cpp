#include "clean_hydraulics/implicit_basin_view.hpp"
#include "clean_hydraulics/preview_cascade.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
using namespace sandbox::clean_hydraulics::implicit_geometry;
using implicit_view::WaterModel;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD NETWORK MULTILINK CORE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
static constexpr double wells[5][6]={{0,-8,12,.5,.5,0},{-12,-8,8,1,.5,0},{12,-8,8,1,.625,0},{0,6,11.25,.5,.75,12},{0,18,10,1,.75,0}};
static std::optional<WaterModel> model(int id,int ceiling){
    std::vector<std::uint8_t> bytes;
    for(int z=-35;z<=40;++z)for(int x=-40;x<=40;++x)for(int y=-3;y<=20;++y){
        double h=1e10;
        for(const auto& w:wells)h=std::min(h,w[2]+w[3]*std::max(0.0,std::abs(x-w[0])-w[5])+w[4]*std::abs(z-w[1]));
        const auto raw=std::uint16_t(std::lround(64*(y-h)));
        bytes.push_back(std::uint8_t(raw&255));bytes.push_back(std::uint8_t(raw>>8));
    }
    Sdf16Capture f{{-40,-3,-35},{81,24,76},7,true,bytes};
    const auto& w=wells[id];
    ImplicitBasin basin(f,3,Point{w[0],w[2]+.25,w[1]},ceiling);
    for(int i=0;i<30000&&basin.state()==ImplicitBasin::State::Pending;++i)basin.advance(7,3,true,256,2000);
    if(basin.state()!=ImplicitBasin::State::Ready||!basin.profile())return {};
    return WaterModel(basin,*basin.profile());
}
static PreviewCapacity cap(const WaterModel& m){
    const auto& p=m.profile();PreviewCapacity c;c.floor_ticks=p.floor_ticks;c.ceiling_ticks=p.ceiling_ticks;c.ml=p.ml;return c;
}
static bool fill(PreviewCascade& graph,std::uint64_t command){
    if(graph.input(command,graph.state().remaining)!=LedgerResult::Accepted)return false;
    for(int i=0;i<10000&&!graph.state().full;++i)if(!graph.advance())return false;
    return graph.state().full&&graph.state().conserved;
}
int main(){
    const auto a=model(0,231),b=model(1,215),c=model(2,227),d=model(3,215);
    CHECK(a&&b&&c&&d);
    CHECK(!a->overlaps(*b)&&!a->overlaps(*c)&&!a->overlaps(*d)&&!b->overlaps(*c)&&!b->overlaps(*d)&&!c->overlaps(*d));
    const auto bd=model(3,227),bcd=model(3,231);
    CHECK(bd&&bcd&&!bd->overlaps(*a)&&!bd->overlaps(*c)&&!bcd->overlaps(*a));
    auto joined=bd->coalesce(*b,*d,216);
    CHECK(joined);
    auto last=bcd->coalesce(*c,*joined,228);
    CHECK(last);
    PreviewCascade graph(2,cap(*a));
    CHECK(fill(graph,1)&&graph.append_from(0,cap(*b),120,5.,10000000)&&graph.append_from(0,cap(*c),120,5.,10000000)&&fill(graph,2));
    CHECK(graph.append_from(1,cap(*d),120,5.,10000000)&&graph.connect(2,3,120,5.,10000000)&&fill(graph,3));
    const auto before=graph.state();const auto old=graph.edges();
    CHECK(old.size()==4&&old[2].arrived>0&&old[3].arrived>0);
    CHECK(!graph.merge_pair(1,3,cap(*bcd))&&graph.state().total==before.total);
    CHECK(graph.merge_pair(1,3,cap(*joined)));
    CHECK(graph.state().total==before.total&&graph.state().conserved&&graph.edges().size()==3&&graph.edges()[2].owner==old[3].owner&&graph.edges()[2].from==2&&graph.edges()[2].to==1&&graph.edges()[2].arrived==old[3].arrived);
    CHECK(fill(graph,4));
    const auto mid=graph.state();const auto mid_edges=graph.edges();
    CHECK(mid.total>before.total&&mid_edges[0].arrived>old[0].arrived&&mid_edges[1].arrived>old[1].arrived&&mid_edges[2].arrived>old[3].arrived);
    CHECK(graph.merge_pair(2,1,cap(*last)));
    CHECK(graph.state().total==mid.total&&graph.state().conserved&&graph.source_identity()==1&&graph.source_group()==1&&graph.edges().size()==2);
    CHECK(graph.edges()[0].owner==old[0].owner&&graph.edges()[1].owner==old[1].owner&&graph.edges()[0].to==1&&graph.edges()[1].to==1&&graph.edges()[0].arrived==mid_edges[0].arrived&&graph.edges()[1].arrived==mid_edges[1].arrived);
    const auto abcd=model(3,239),e=model(4,239);
    CHECK(abcd&&e&&!abcd->overlaps(*e));
    auto union_all=abcd->coalesce(*a,*last,232);
    CHECK(union_all);
    const auto not_full=graph.state();
    CHECK(!graph.merge_pair(0,1,cap(*union_all))&&graph.state().total==not_full.total&&graph.merge_history().size()==2);
    CHECK(fill(graph,5)&&graph.state().total>mid.total&&graph.edges()[0].arrived>mid_edges[0].arrived&&graph.edges()[1].arrived>mid_edges[1].arrived);
    CHECK(graph.state().total==graph.state().input&&graph.merge_history().size()==2&&graph.state().basins[0].stock==before.basins[0].stock);
    const auto pre=graph.state();
    const auto parallel=graph.edges();
    CHECK(!graph.merge_pair(0,1,cap(*last))&&graph.state().total==pre.total&&graph.edges().size()==2);
    CHECK(graph.merge_pair(0,1,cap(*union_all)));
    const auto merged=graph.state();
    CHECK(merged.conserved&&merged.total==pre.total&&merged.input==pre.input&&merged.basins.size()==1&&graph.edges().empty()&&graph.source_identity()==1&&graph.source_group()==7);
    const auto& retired=graph.merge_history().back().retired_links;
    CHECK(retired.size()==2&&graph.merge_history().size()==3);
    for(std::size_t i=0;i<retired.size();++i){
        CHECK(retired[i].id==parallel[i].owner&&retired[i].from_group==1&&retired[i].to_group==6&&retired[i].emitted==parallel[i].emitted&&retired[i].arrived==parallel[i].arrived&&retired[i].delay==parallel[i].delay&&retired[i].quota==parallel[i].quota&&retired[i].length==parallel[i].length);
    }
    CHECK(fill(graph,6)&&graph.state().total>pre.total);
    const auto refill=graph.state();
    CHECK(graph.append_from(0,cap(*e),120,5.,10000000)&&fill(graph,7));
    CHECK(graph.edges().size()==1&&graph.edges()[0].owner>parallel[1].owner&&graph.edges()[0].arrived==graph.state().basins[1].stock&&graph.state().total==refill.total+graph.state().basins[1].stock&&graph.source_group()==7&&graph.state().total==graph.state().input);
    std::cout<<"HYD NETWORK MULTILINK CORE PASS retired=2 merges=3 source_group="<<graph.source_group()<<" final_ml="<<graph.state().total<<" new_link="<<graph.edges()[0].owner<<"\n";
}
