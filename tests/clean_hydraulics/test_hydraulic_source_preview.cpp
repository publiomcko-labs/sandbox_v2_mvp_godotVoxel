#include "clean_hydraulics/preview_link.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do { if(!(x)){std::cerr<<"HYD PROC SOURCE FAIL line="<<__LINE__<<" "<<#x<<"\n";return 1;} }while(false)
int main(){
    auto p=preview_capacity({CellKey{{-1,0,2}},CellKey{{-1,1,2}}},32,1);
    CHECK(p&&p->maximum()==2000000);
    PreviewLink::Config c;
    c.source_only=true;c.material=3;c.source=*p;c.mouth_tiles=0;
    PreviewLink link(c);
    CHECK(link.state().conserved);
    CHECK(link.input(1,50000)==LedgerResult::Accepted);
    CHECK(link.input(1,50000)==LedgerResult::Duplicate);
    CHECK(link.input(1,50001)==LedgerResult::CommandConflict);
    CHECK(link.advance()&&link.state().source==50000&&std::abs(link.state().source_height-0.05)<1e-9);
    CHECK(link.input(2,2050000)==LedgerResult::Accepted&&link.advance());
    for(int i=0;i<10;++i)CHECK(link.advance()&&link.state().conserved);
    auto s=link.state();
    CHECK(s.source==2000000&&s.pending==100000&&s.total==2100000&&s.committed==0&&s.destination==0&&s.transit==0&&s.q_effective_ul_s==0&&s.travel_ticks==0&&link.packets().empty());
    link.freeze();
    CHECK(!link.advance()&&link.input(3,1)==LedgerResult::Invalid&&link.state().total==s.total);
    c.destination=*p;
    bool rejected=false;
    try{PreviewLink invalid(c);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    c.destination={};c.route_steps=1;rejected=false;
    try{PreviewLink invalid(c);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    std::cout<<"HYD PROC SOURCE CORE PASS\n";
}
