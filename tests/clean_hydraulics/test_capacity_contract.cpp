#include "clean_hydraulics/capacity_bounds.hpp"
#include "clean_hydraulics/ownership.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const CellKey a{{0,-1,0},{0,0,0},0}, b{{0,0,0},{0,0,0},0}, c{{1,0,0},{0,0,0},0};
    const Envelope e{{0,-1,0},{1,0,0}};
    CapacityBounds bounds(e,{a,b},{c},9); CapacityCurve curve({a,b},9);
    DomainOwnership owners(9);assert(owners.claim(1,{a,b},9)==ClaimState::Accepted);
    assert(owners.claim(2,{children(b)[0]},9)==ClaimState::Conflict);
    assert(owners.claim(2,{c},9)==ClaimState::Accepted);
    for(int h=-20;h<=20;++h){
        const auto v=bounds.at(h);const auto next=bounds.at(h+1);
        assert(v.lower_ml==curve.millilitres(h));assert(v.lower_ml<=v.upper_ml);
        assert(v.lower_ml<=next.lower_ml&&v.upper_ml<=next.upper_ml);
        const auto inv=curve.inverse(v.lower_ml);assert(inv.state==InverseState::Fit);assert(inv.capacity_ml>=v.lower_ml);
        if(inv.height>-16)assert(curve.millilitres(inv.height-1)<v.lower_ml);
    }
    assert(bounds.at(16).lower_ml==2000000);assert(bounds.at(16).upper_ml==3000000);
    CapacityBounds unknown(e,{}, {},9);assert(unknown.at(16).upper_ml==4000000);assert(unknown.at(16).lower_ml==0);
    const CellKey tiny{{0,0,0},{0,0,0},4};
    CapacityBounds partial({{0,0,0},{0,0,0}},{tiny},{},9);
    assert(partial.at(1).lower_ml==244);assert(partial.at(1).upper_ml==62500);
    std::vector<CellKey> solid;for(int x=0;x<16;++x)for(int y=0;y<16;++y)for(int z=0;z<16;++z)if(x||y||z)solid.push_back({{0,0,0},{x,y,z},4});
    CapacityBounds exact({{0,0,0},{0,0,0}},{tiny},solid,9);assert(exact.at(16).lower_ml==244);assert(exact.at(16).upper_ml==245);
    bool rejected=false;try{CapacityBounds bad(e,{b},{children(b)[0]},9);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
    rejected=false;try{CapacityBounds bad(e,{{{2,0,0},{0,0,0},0}},{},9);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
    rejected=false;try{CapacityBounds bad({{-2147483647,-2147483647,-2147483647},{2147483647,2147483647,2147483647}},{},{},9);}catch(const std::overflow_error&){rejected=true;}assert(rejected);
    assert(!owners.valid(10));assert(!owners.owner_at({0,0,0},9));
    std::cout<<"DOM3D PASS\n";
}
