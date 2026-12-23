#include "clean_hydraulics/scout_capsule_certificate.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"HYD LAB CONTACT CORE FAIL line="<<__LINE__<<"\n";return 1;}}while(false)
int main(){
    // Owner's exact retained SDF16 bytes for the root of rejected step 159.
    // Positions are the console's rounded values, not a solver receipt.
    const DependencyRoot root{13,11,-23};
    const std::array<std::uint8_t,16> bytes{216,255,25,0,228,255,37,0,193,255,1,0,199,255,8,0};
    const auto get=[&](const DependencyRoot& r){
        if(r!=root)return FieldCell{};
        return Sdf16Capture{root,{2,2,2},1,true,bytes}.read(root,1);
    };
    const CapsulePoint start{13.39549,11.92189,-22.11873},end{13.39549,11.92188,-22.11873};
    const CapsulePolynomial p(get(root));
    auto n=p.gradient({start[0]-root[0],start[1]-root[1],start[2]-root[2]});
    const double magnitude=cap_norm(n);
    CHECK(magnitude>0);
    for(auto& v:n)v/=magnitude;
    const auto rejected=scout_physical_sweep(get,start,end,1,256);
    CHECK(rejected.physical==CapsuleState::Limit&&rejected.operations==256);
    CHECK(scout_physical_sweep(get,start,start,1,256).physical==CapsuleState::Free);
    // Counterfactual: an additional 20 mm of actual collision-proxy
    // clearance avoids the reproduced local guard limit. The real engine
    // must still demonstrate this; no translated receipt is authorized.
    auto lifted_start=start,lifted_end=end,penetrating=start;
    for(std::size_t axis=0;axis<3;++axis){
        lifted_start[axis]+=0.020*n[axis];
        lifted_end[axis]+=0.020*n[axis];
        penetrating[axis]-=0.020*n[axis];
    }
    const auto lifted=scout_physical_sweep(get,lifted_start,lifted_end,1,256);
    CHECK(lifted.physical==CapsuleState::Free);
    CHECK(scout_physical_sweep(get,start,penetrating,1,256).physical==CapsuleState::Blocked);
    CHECK(scout_physical_sweep(get,lifted_start,lifted_end,1,1).physical==CapsuleState::Limit);
    CHECK(scout_physical_sweep(get,lifted_start,lifted_end,2,256).physical==CapsuleState::Inconclusive);
    std::cout<<"HYD LAB CONTACT CORE PASS original_ops="<<rejected.operations<<" lifted_ops="<<lifted.operations<<"\n";
}
