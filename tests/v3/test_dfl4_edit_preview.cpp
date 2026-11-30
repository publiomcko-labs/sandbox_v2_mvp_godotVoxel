#include "fluids/dfl4_edit_preview.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
int main() {
    const auto known=[](double x,double y,double z,double& value) {
        value=std::min({3.5-std::hypot(x,z),y,5.0-y});
        return true;
    };
    const auto none=[](double,double,double){return false;};
    auto base=survey_local_domain(0,0,0.15,4.65,0.75,9,2048,
                                  known,none);
    assert(base.certified());
    VirtualPostEditSdf addition(known,VirtualBrush{2.4,2.0,0.0,1.5,true});
    auto after=survey_local_domain(0,0,0.15,4.65,0.75,9,2048,
                                   addition,none);
    assert(after.certified() && !after.open_boundary);
    assert(after.capacity.back().litres<base.capacity.back().litres);
    const auto fit=classify_capacity_displacement(10000,after);
    assert(fit.fits_without_transfer() && fit.required_relocation==0);
    const auto over=classify_capacity_displacement(
        base.capacity.back().litres,after);
    assert(!over.fits_without_transfer());
    assert(over.required_relocation==
           base.capacity.back().litres-after.capacity.back().litres);
    VirtualPostEditSdf carving(known,VirtualBrush{2.4,2.0,0.0,1.5,false});
    auto wider=survey_local_domain(0,0,0.15,4.65,0.75,9,2048,
                                   carving,none);
    assert(wider.certified());
    assert(wider.capacity.back().litres>=base.capacity.back().litres);
    const auto partly_unknown=[](double x,double y,double z,double& value) {
        if(x>0.75 && y<2.0 && z>0.5)return false;
        value=std::min({3.5-std::hypot(x,z),y,5.0-y});
        return true;
    };
    VirtualPostEditSdf uncertain(
        partly_unknown,VirtualBrush{2.4,2.0,0.0,1.5,true});
    auto unknown=survey_local_domain(0,0,0.15,4.65,0.75,9,2048,
                                     uncertain,none);
    assert(!unknown.certified() && unknown.unknown);
    assert(!classify_capacity_displacement(5000,unknown).known);
    std::cout<<"DFL4_B_VIRTUAL_CSG_MONOTONE_AND_SAFE_CAPACITY_PASS before="
             <<base.capacity.back().litres
             <<" after_add="<<after.capacity.back().litres
             <<" after_remove="<<wider.capacity.back().litres<<"\\n";
}
