#include "clean_hydraulics/ownership.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const CellKey a{{-1,0,0},{0,0,0},0}, b{{0,0,0},{0,0,0},0}, c{{1,0,0},{0,0,0},0};
    const auto kids=children(a);
    DomainOwnership d(7,16);
    assert(d.claim(1,{a},7)==ClaimState::Accepted);
    assert(d.claim(2,{b,kids[0]},7)==ClaimState::Conflict);
    assert(d.size()==1 && !d.owner_at({0,0,0},7));
    assert(d.claim(2,{b},7)==ClaimState::Accepted);
    assert(d.owner_at({-1,0,0},7)==1 && d.owner_at({0,0,0},7)==2);
    assert(!d.owner_at({0,16,0},7));
    assert(d.claim(1,{a},7)==ClaimState::Conflict);
    assert(d.claim(3,{c,c},7)==ClaimState::Conflict && d.size()==2);
    assert(d.claim(0,{c},7)==ClaimState::Invalid);
    auto invalid=c;invalid.level=5;assert(d.claim(3,{invalid},7)==ClaimState::Invalid);
    assert(!d.owner_at({0,0,0},8));assert(d.claim(3,{c},7)==ClaimState::Stale);
    DomainOwnership e(7,2);assert(e.claim(1,{kids[7]},7)==ClaimState::Accepted);
    assert(e.claim(2,{a},7)==ClaimState::Conflict);
    assert(e.claim(2,{kids[0]},7)==ClaimState::Accepted);
    assert(e.claim(3,{b},7)==ClaimState::ResourceLimit);
    assert(e.owner_at({-1,15,15},7)==1);
    std::cout<<"DOM3C PASS\n";
}
