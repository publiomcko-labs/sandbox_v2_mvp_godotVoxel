#include "fluids/r9g_g2d_activation_policy.hpp"
#include <cassert>
#include <iostream>
#include <vector>
int main() {
    using sandbox::rpl::R9G2dActivationPolicy;
    for(std::size_t size:std::vector<std::size_t>{0,1,49,64,127,128,512,1024}){
        for(bool g2a:{false,true})for(bool g2d:{false,true}){
            const bool expected=g2a&&g2d&&size>=128;
            assert(R9G2dActivationPolicy::enabled(g2a,g2d,size)==expected);
        }
    }
    std::cout<<"R9G_G2D_LOW_LOAD_FALLBACK_POLICY_PASS screening=128 g2a_unmodified=1\n";
}
