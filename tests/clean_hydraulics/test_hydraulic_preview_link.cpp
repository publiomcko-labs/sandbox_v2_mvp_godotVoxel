#include "clean_hydraulics/preview_link.hpp"
#include <iostream>
#include <cstdlib>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do { if(!(x)){std::cerr<<"HYD LINK FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;} }while(false)
int main(){
    auto src=preview_capacity({CellKey{{0,0,0}},CellKey{{0,1,0}}},32,1);
    auto dst=preview_capacity({CellKey{{2,-2,0}}},-16,1);
    CHECK(src&&dst&&src->maximum()==2000000&&dst->maximum()==1000000);
    CHECK(src->height(500000)==0.5&&src->height(1500000)==1.5);
    CHECK(!preview_capacity({CellKey{{0,0,0}},CellKey{{0,0,0}}},16,1));
    PreviewLink::Config c;
    c.material=1;c.source=*src;c.destination=*dst;c.section_tiles=5;c.route_steps=120;
    c.length_m=4.0;c.head_mm=250;
    PreviewLink link(c);
    CHECK(link.input(1,1000000)==LedgerResult::Accepted);
    CHECK(link.input(1,1000000)==LedgerResult::Duplicate);
    CHECK(link.input(1,1000001)==LedgerResult::CommandConflict);
    CHECK(link.advance()&&link.state().source==1000000&&link.state().transit==0);
    CHECK(link.input(2,2100000)==LedgerResult::Accepted&&link.advance());
    const auto first=link.state();
    CHECK(first.source==2000000&&first.transit>0&&first.destination==0&&first.travel_ticks==10&&first.conserved);
    CHECK(first.q_effective_ul_s==std::min(first.q_weir_ul_s,first.q_channel_ul_s));
    for(unsigned i=0;i<9;++i)CHECK(link.advance()&&link.state().destination==0);
    CHECK(link.advance()&&link.state().destination==first.transit);
    for(int i=0;i<2000&&link.state().destination<1000000;++i){
        CHECK(link.advance()&&link.state().conserved);
        CHECK(link.state().committed<=dst->maximum());
    }
    const auto s=link.state();
    CHECK(s.source==src->maximum()&&s.destination==dst->maximum()&&s.transit==0&&s.pending==100000&&s.total==3100000);
    CHECK(link.advance()&&link.state().q_effective_ul_s==0);
    PreviewLink stale(c);
    CHECK(stale.input(1,2100000)==LedgerResult::Accepted&&stale.advance()&&stale.state().transit>0);
    const auto before=stale.state();
    stale.freeze();
    CHECK(!stale.advance()&&stale.input(2,1)==LedgerResult::Invalid&&stale.state().total==before.total&&stale.state().transit==before.transit);
    c.destination=*preview_capacity({CellKey{{2,3,0}}},64,1);
    PreviewLink uphill(c);
    CHECK(uphill.input(1,2100000)==LedgerResult::Accepted&&uphill.advance()&&uphill.state().pending==100000&&uphill.state().transit==0);
    std::cout<<"HYD LINK CORE PASS\n";
}
