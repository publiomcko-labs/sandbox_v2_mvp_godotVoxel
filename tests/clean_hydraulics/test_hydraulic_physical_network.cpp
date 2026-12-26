#include "clean_hydraulics/preview_cascade.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD PHYSICAL DIRECT CORE FAIL line="<<__LINE__<<" " #x "\n";return 1;}}while(false)
static PreviewCapacity capacity(std::int64_t ceiling,std::int64_t ml){
    PreviewCapacity p;p.floor_ticks=ceiling-1;p.ceiling_ticks=ceiling;p.ml={0,ml};return p;
}
int main(){
    PreviewCascade graph(3,capacity(30,10000));
    CHECK(!graph.enable_physical_direct());
    CHECK(graph.input(1,10000)==LedgerResult::Accepted&&graph.advance());
    CHECK(graph.append_from(0,capacity(20,30000),24,3.0,1));
    CHECK(graph.append_from(0,capacity(10,60000),36,4.0,1));
    CHECK(graph.enable_physical_direct()&&!graph.enable_physical_direct());
    CHECK(graph.input(2,1)==LedgerResult::Invalid);
    CHECK(graph.input_physical(1,{10000,20000})==LedgerResult::CommandConflict);
    CHECK(graph.input_physical(2,{-1,20000})==LedgerResult::Invalid);
    CHECK(graph.input_physical(2,{1})==LedgerResult::Invalid);
    CHECK(graph.input_physical(2,{30001,0})==LedgerResult::ResourceLimit);
    CHECK(graph.state().input==10000);
    CHECK(graph.input_physical(2,{10000,20000})==LedgerResult::Accepted);
    CHECK(graph.advance()&&graph.state().transit==30000&&graph.state().pending==0);
    CHECK(graph.edges()[0].emitted==10000&&graph.edges()[1].emitted==20000);
    CHECK(graph.input_physical(2,{20000,10000})==LedgerResult::CommandConflict);
    CHECK(graph.input_physical(3,{20001,0})==LedgerResult::ResourceLimit);
    CHECK(graph.input_physical(3,{5000,0})==LedgerResult::Accepted);
    CHECK(graph.advance()&&graph.state().basins[1].stock==0&&graph.state().transit==35000);
    CHECK(graph.advance()&&graph.state().basins[1].stock==10000&&graph.state().basins[2].stock==0);
    CHECK(graph.advance()&&graph.state().basins[1].stock==15000&&graph.state().basins[2].stock==20000);
    CHECK(graph.state().conserved&&graph.state().total==45000&&graph.state().transit==0);
    CHECK(!graph.append_from(0,capacity(2,100),12,1.0,1));
    CHECK(!graph.connect(0,1,12,1.0,1));
    PreviewCascade equal(3,capacity(30,10000));
    CHECK(equal.input(1,10000)==LedgerResult::Accepted&&equal.advance());
    CHECK(equal.append_from(0,capacity(30,30000),24,3.0,1)&&!equal.enable_physical_direct());
    graph.freeze();
    CHECK(graph.input_physical(4,{1,1})==LedgerResult::Invalid&&!graph.advance());
    std::cout<<"HYD PHYSICAL DIRECT CORE PASS distinct_rates=true reservations=true delays=true conserved_ml="<<graph.state().total<<"\n";
}
