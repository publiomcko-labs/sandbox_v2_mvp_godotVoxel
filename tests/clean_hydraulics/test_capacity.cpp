#include "clean_hydraulics/capacity.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const CellKey a{{0,-1,0},{0,0,0},0},b{{0,0,0},{0,0,0},0},c{{1,0,0},{0,0,0},0};
    CapacityCurve curve({a,b,c},7);assert(curve.revision()==7);
    assert(curve.millilitres(-16)==0);assert(curve.millilitres(-8)==500000);
    assert(curve.millilitres(0)==1000000);assert(curve.millilitres(8)==2000000);assert(curve.millilitres(16)==3000000);
    assert(curve.millilitres(std::numeric_limits<std::int64_t>::min())==0);
    assert(curve.millilitres(std::numeric_limits<std::int64_t>::max())==3000000);
    for(int h=-20;h<20;++h)assert(curve.millilitres(h)<=curve.millilitres(h+1));
    auto kids=children(b);CapacityCurve split(std::vector<CellKey>(kids.begin(),kids.end()),7),whole({b},7);
    for(int h=-1;h<=17;++h)assert(split.cubic_ticks(h)==whole.cubic_ticks(h));
    CapacityCurve tiny({{{0,0,0},{0,0,0},4},{{0,0,0},{1,0,0},4},{{0,0,0},{2,0,0},4}},7);
    assert(tiny.millilitres(1)==732); // floor(3*1000000/4096)
    CapacityCurve empty({},7);assert(empty.millilitres(100)==0);
    for(const auto& invalid:std::vector<std::vector<CellKey>>{{b,b},{b,kids[0]},{kids[0],b}}){bool rejected=false;try{CapacityCurve bad(invalid,7);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);}
    std::cout<<"DOM3A PASS\n";
}
