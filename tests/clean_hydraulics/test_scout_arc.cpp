#include "clean_hydraulics/scout_arc.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    const TickPoint anchor{-24,24,8};
    const std::array<double,3> v{2,4,-1},a{0,-16,0};
    const auto e=ballistic_envelope(anchor,v,a,0.5);
    for(int n=0;n<=1000;++n){
        const double t=0.5*double(n)/1000;
        for(std::size_t i=0;i<3;++i){
            const double p=double(anchor[i])+16*(v[i]*t+0.5*a[i]*t*t);
            assert(p>=double(e.lo[i])&&p<=double(e.hi[i]));
        }
    }
    // Endpoints share a height, but the arc reaches a higher voxel.
    auto get=[](const std::array<std::int32_t,3>& k){
        FieldCell f;f.available=true;f.revision=1;f.corners.fill(k[1]==2?-1.0f:1.0f);return f;
    };
    const auto arc=ballistic_envelope({8,28,8},{0,4,0},{0,-16,0},0.5);
    ScoutEnvelopeProof proof(arc.lo,arc.hi,1);
    assert(proof.advance(get,1,4096)==PathState::Blocked);
    SegmentProof chord({8,28,8},{8,28,8},1);
    assert(chord.advance(get,1,4096)==PathState::Free);
    bool rejected=false;
    try{(void)ballistic_envelope(anchor,{100,0,0},{0,0,0},1);}catch(const std::invalid_argument&){rejected=true;}
    assert(rejected);
    const auto small=ballistic_envelope(anchor,{100,0,0},{0,0,0},0.01);
    assert(small.hi[0]-small.lo[0]<=64);
    std::cout<<"SCOUT1C PASS\n";
}
