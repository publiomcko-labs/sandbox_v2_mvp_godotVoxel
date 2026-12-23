#include "clean_hydraulics/scout_capsule_certificate.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"DOM8C SKIN PROXY CORE FAIL line="<<__LINE__<<"\n";return 1;}}while(false)
int main(){
    // Real owner SDF16 bytes at the first stall. This offset is a
    // counterfactual controller focal, not a new actual motion receipt.
    const DependencyRoot r{-1,19,18};
    const std::array<std::uint8_t,16> bytes{207,255,16,0,224,255,32,0,207,255,16,0,224,255,32,0};
    const auto get=[&](const DependencyRoot& root){if(root!=r)return FieldCell{};return Sdf16Capture{root,{2,2,2},0,true,bytes}.read(root,0);};
    const CapsulePoint start{-0.46875,19.657848358154297,18.53125};
    const CapsulePoint old_end{-0.46875,19.64490509033203,18.53125};
    const CapsulePoint n{0.24604181945323944,0.9692592024803162,0};
    auto proxy_end=old_end;proxy_end[1]+=0.005/n[1];
    CHECK(scout_physical_sweep(get,start,old_end,0,256).physical!=CapsuleState::Free);
    CHECK(scout_physical_sweep(get,start,proxy_end,0,256).physical==CapsuleState::Free);
    const auto c=scout_capsule_certificate(get,start,proxy_end,true,false,n,0,256);
    // The proxy may contact prior to actual support. Never infer support
    // or route eligibility solely from the wider collision shape.
    CHECK(c.capsule==CapsuleState::Free&&!c.eligible&&c.contact==CapsuleContact::Unresolved);
    const CapsulePoint blocked{-0.45841115713119507,19.6416015625,18.53125};
    CHECK(scout_physical_sweep(get,old_end,blocked,0,256).physical==CapsuleState::Blocked);
    CHECK(scout_physical_sweep(get,start,proxy_end,0,1).physical==CapsuleState::Limit);
    std::cout<<"DOM8C SKIN PROXY CORE PASS\n";
}
