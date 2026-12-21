#include "clean_hydraulics/scout_scheduler.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
static ScoutRequest request(std::uint64_t mouth){
    ScoutRequest r; r.source=1; r.mouth=mouth; r.material=1; r.revision=7; r.generation=3; r.outward={0,-1,0}; r.speed=1; return r;
}
int main(){
    ScoutScheduler q(7);
    for(std::uint64_t i=1;i<=256;++i) if(q.submit(request(i))!=ScoutSubmit::Accepted)return 1;
    if(q.size()!=256||q.submit(request(257))!=ScoutSubmit::Limit||q.submit(request(1))!=ScoutSubmit::Duplicate)return 2;
    std::cout<<"C3_PENDING_LIMIT PASS 256\n";
    for(std::uint64_t i=1;i<=16;++i){
        auto r=q.activate(); if(!r||r->mouth!=i)return 3;
        if(q.submit(request(256+i))!=ScoutSubmit::Accepted)return 4;
    }
    if(q.active()!=16||q.size()!=272||q.activate()||q.submit(request(273))!=ScoutSubmit::Limit)return 5;
    std::cout<<"C3_ACTIVE_LIMIT PASS 16 total=272\n";
    for(std::uint64_t i=1;i<=16;++i)if(!q.finish(request(i)))return 6;
    for(std::uint64_t i=17;i<=272;++i){
        auto r=q.activate();if(!r||r->mouth!=i||!q.finish(*r))return 7;
    }
    if(q.size()||q.active()||q.activate())return 8;
    std::cout<<"C3_FIFO_DRAIN PASS 272\n";
    for(std::uint64_t i=1;i<=256;++i)if(q.submit(request(i))!=ScoutSubmit::Accepted)return 9;
    if(!q.activate())return 10;
    q.observe(8);
    if(q.size()||q.active()||q.submit(request(1))!=ScoutSubmit::Invalid||q.finish(request(1)))return 11;
    auto fresh=request(1);fresh.revision=8;fresh.generation=4;
    if(q.submit(fresh)!=ScoutSubmit::Accepted||q.finish(request(1))||!q.finish(fresh)||q.size())return 12;
    std::cout<<"C3_REVISION PASS\nC3_SATURATION_MATRIX PASS\n";
}
