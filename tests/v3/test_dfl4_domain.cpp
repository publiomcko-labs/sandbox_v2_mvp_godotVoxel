#include "fluids/dfl4_domain.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;

int main() {
    const auto cylinder=[](double radius) {
        return [radius](double x,double y,double z,double& sdf)->bool {
            sdf=std::min({radius-std::hypot(x,z),y,5.0-y});
            return true;
        };
    };
    const auto none=[](double,double,double){return false;};
    auto first=survey_local_domain(0.0,0.0,0.15,4.65,0.75,9,2048,
                                   cylinder(2.5),none);
    assert(first.certified() && !first.open_boundary && !first.unknown);
    assert(first.capacity.front().litres==0);
    assert(first.capacity.back().litres>0 && first.slices.size()>2);
    auto widened=survey_local_domain(0.0,0.0,0.15,4.65,0.75,9,2048,
                                     cylinder(3.5),none);
    assert(widened.certified());
    assert(widened.capacity.back().litres>first.capacity.back().litres);
    auto unknown=survey_local_domain(0.0,0.0,0.15,4.65,0.75,9,2048,
        [](double x,double y,double z,double& value) {
            if(x>=0.75 && y<1.0 && std::abs(z)<1.0)return false;
            value=std::min({2.5-std::hypot(x,z),y,5.0-y});
            return true;
        },none);
    assert(!unknown.certified() && unknown.unknown);
    auto open=survey_local_domain(0.0,0.0,0.15,4.65,0.75,9,2048,
        [](double,double,double,double& value){value=2.0;return true;},
        none);
    assert(!open.certified() && open.open_boundary);
    std::cout<<"DFL4_C_LOCAL_SDF_DOMAIN_PASS volume="<<
        first.capacity.back().litres<<" widened="<<
        widened.capacity.back().litres<<"\\n";
}
