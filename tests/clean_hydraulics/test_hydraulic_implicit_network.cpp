#include "clean_hydraulics/preview_cascade.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"NETWORK FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static PreviewCapacity cap(std::int64_t ceiling,std::int64_t ml){
    PreviewCapacity p;p.floor_ticks=ceiling-1;p.ceiling_ticks=ceiling;p.ml={0,ml};return p;
}
static bool drain(PreviewCascade& graph){
    for(int i=0;i<500&&!graph.state().full;++i)if(!graph.advance()||!graph.state().conserved)return false;
    return graph.state().full;
}
int main(){
    PreviewCascade graph(2,cap(50,1000));
    REQUIRE(graph.input(1,1000)==LedgerResult::Accepted&&drain(graph));
    REQUIRE(graph.append_from(0,cap(40,2000),24,2.0,100));
    REQUIRE(graph.append_from(0,cap(30,3000),36,3.0,200));
    REQUIRE(!graph.serial());
    REQUIRE(!graph.append_from(1,cap(20,1),12,1.0,100));
    REQUIRE(graph.input(2,5000)==LedgerResult::Accepted);
    REQUIRE(graph.input(2,5000)==LedgerResult::Duplicate);
    REQUIRE(graph.input(3,1)==LedgerResult::ResourceLimit);
    REQUIRE(graph.advance()&&graph.edges()[0].emitted>0&&graph.edges()[1].emitted>0);
    REQUIRE(!graph.append_from(0,cap(20,1),12,1.0,100));
    REQUIRE(drain(graph)&&graph.state().total==6000);
    REQUIRE(graph.append_from(1,cap(10,4000),24,2.0,100));
    REQUIRE(graph.connect(2,3,12,1.0,100));
    REQUIRE(!graph.connect(2,3,12,1.0,100));
    REQUIRE(!graph.connect(3,0,12,1.0,100));
    REQUIRE(!graph.connect(0,0,12,1.0,100));
    REQUIRE(graph.input(3,4000)==LedgerResult::Accepted);
    REQUIRE(drain(graph));
    REQUIRE(graph.edges()[2].arrived>0&&graph.edges()[3].arrived>0);
    REQUIRE(graph.edges()[2].arrived+graph.edges()[3].arrived==4000&&graph.state().total==10000);
    PreviewCascade tree(2,cap(50,1000));
    REQUIRE(tree.input(1,1000)==LedgerResult::Accepted&&drain(tree));
    REQUIRE(tree.append_from(0,cap(20,500),12,1.0,100));
    REQUIRE(tree.append_from(0,cap(30,600),12,1.0,100));
    REQUIRE(tree.input(2,1100)==LedgerResult::Accepted&&drain(tree));
    REQUIRE(tree.append_from(1,cap(20,500),12,1.0,100));
    REQUIRE(tree.input(3,500)==LedgerResult::Accepted&&drain(tree));
    PreviewCapacity joined;joined.floor_ticks=19;joined.ceiling_ticks=25;joined.ml={0,1000,1100,1200,1300,1400,1500};
    REQUIRE(tree.merge_pair(1,3,joined));
    REQUIRE(tree.state().conserved&&tree.state().total==2600&&tree.state().basins[2].stock==600);
    REQUIRE(tree.edges().size()==2&&tree.source_identity()==1&&tree.merge_history().size()==1);
    REQUIRE(tree.input(4,500)==LedgerResult::Accepted&&drain(tree)&&tree.state().total==3100);
    REQUIRE(tree.append_from(2,cap(10,200),12,1.0,100));
    REQUIRE(tree.input(5,200)==LedgerResult::Accepted&&drain(tree)&&tree.state().total==3300);
    std::cout<<"HYD NETWORK CORE PASS split=true convergence=true merge=true conserved_ml="<<graph.state().total<<"\n";
    return 0;
}
