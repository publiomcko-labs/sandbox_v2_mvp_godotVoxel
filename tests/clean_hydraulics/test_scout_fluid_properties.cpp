#include "clean_hydraulics/fluid_properties.hpp"
#include <limits>
#include <initializer_list>
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    const FluidProperties a{1000,0.001},b{850,0.2},c{100000,100000};
    CHECK(a.valid()&&b.valid()&&c.valid());
    CHECK(!FluidProperties{}.valid());
    for(double v:{0.0,-1.0,100001.0,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
        const FluidProperties bad_density{v,1},bad_viscosity{1,v};
        CHECK(!bad_density.valid()&&!bad_viscosity.valid());
    }
    std::cout<<"SCOUT_FLUID_PROPERTIES PASS"<<std::endl;
}
