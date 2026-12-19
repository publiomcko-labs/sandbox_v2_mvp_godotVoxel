#include "clean_hydraulics/capacity.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    CapacityCurve c({{{0,-2,0},{0,0,0},0},{{0,1,0},{0,0,0},0}},7);
    assert(c.inverse(0).height==-32);
    assert(c.inverse(1000000).height==-16);
    assert(c.inverse(1000001).height==17);
    for(std::int64_t v=0;v<=2000000;v+=997){auto r=c.inverse(v);assert(r.state==InverseState::Fit&&r.capacity_ml>=v&&r.excess_ml==0);if(v)assert(c.millilitres(r.height-1)<v);}
    auto r=c.inverse(2000000);assert(r.height==32);
    r=c.inverse(std::numeric_limits<std::int64_t>::max());assert(r.state==InverseState::Excess&&r.capacity_ml==2000000&&r.excess_ml==std::numeric_limits<std::int64_t>::max()-2000000);
    CapacityCurve empty({},7);assert(empty.inverse(1).state==InverseState::Empty&&empty.inverse(1).excess_ml==1);assert(empty.inverse(0).state==InverseState::Empty);
    CapacityCurve tiny({{{0,0,0},{0,0,0},4}},7);assert(tiny.inverse(244).height==1);assert(tiny.inverse(245).state==InverseState::Excess);
    CapacityCurve extreme({{{0,std::numeric_limits<std::int32_t>::min(),0},{0,0,0},0},{{0,std::numeric_limits<std::int32_t>::max(),0},{0,0,0},0}},7);assert(extreme.inverse(1000001).height==std::int64_t(std::numeric_limits<std::int32_t>::max())*16+1);
    bool rejected=false;try{(void)c.inverse(-1);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
    std::cout<<"DOM3B PASS\n";
}
