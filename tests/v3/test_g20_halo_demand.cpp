#include "fluids/g20_halo_demand.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
int main(){
    HaloDemandCollector h({0,0,0});
    h.observe({1,2,3},false);
    assert(h.demands.empty());
    h.observe({-40,0,0},false);
    h.observe({-41,0,0},true);
    assert(h.demands.size()==1&&h.demands.begin()->second.missing);
    assert(h.missing_samples==1);
    assert(HaloDemandCollector::center(HaloDemandCollector::key({-1,0,0})).x==-16);
    Parcel p;p.position_m={31,0,0};p.velocity_mps={20,0,0};
    p.half_axes_m={1,1,1};h.predict(p);
    assert(h.demands.size()==2);
    for(int i=0;i<100;++i)h.observe({100.+32*i,0,0},false,true,8);
    assert(h.demands.size()==HaloDemandCollector::max_cells&&h.deferred>0);
    h.observe({-200,0,0},true);
    assert(h.demands.contains(HaloDemandCollector::key({-200,0,0})));
    assert(h.demands.size()==HaloDemandCollector::max_cells);
    HaloDemandCollector idle({0,0,0});
    assert(idle.demands.empty()&&idle.missing_samples==0);
    std::cout<<"G20_HALO_DEMAND_PASS bounded=64 missing_priority=1 cold=0\n";
}
