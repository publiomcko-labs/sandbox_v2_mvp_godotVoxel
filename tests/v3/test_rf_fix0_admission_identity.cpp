#include "fluids/rpl2_basins.hpp"
#include <iostream>
#include <iomanip>
using namespace sandbox::rpl;
// Exact constants and calls from the unmodified admission_control()
// in test_g21_r7_adaptive_emission.cpp. Report the values instead of
// pretending the original failed assertion passed.
int main(){
    Basin b;b.g21_full_storage_reserved=true;b.geometry.physical_sill=true;
    b.geometry.spill_head_m=.4;b.geometry.top_m=1.2;
    Reservoir owner;owner.id="B";owner.material="hydro:water";owner.terrain_revision=7;
    owner.capacity=Capacity({{0,0},{.4,1000},{1.2,3000}});owner.litres=2000;
    r14::SillProof p;p.accepted=true;p.sill_m=.4;p.flow_y=.54;
    p.flow_area_m2=.04;p.flow_width_m=.5;b.r14_outlets={p};
    const auto bound=g21_admission_limit(b,owner);
    const auto expected=owner.capacity.volume_at(.565);
    std::cout<<std::setprecision(17)<<"flow_top="<<g21_external_admission_top(b)
        <<" reference="<<.565<<" bound="<<bound<<" expected="<<expected
        <<" original_assert="<<(bound==expected&&bound<owner.litres)
        <<" storage="<<g21_storage_limit(b,owner)<<" mass="<<owner.litres<<'\n';
    b.geometry.physical_sill=false;b.r14_outlets.clear();b.g21_pending_external_sill_m=.4;
    std::cout<<"pending="<<g21_admission_limit(b,owner)<<" storage="<<g21_storage_limit(b,owner)<<'\n';
    b.g21_pending_external_sill_m=std::numeric_limits<double>::infinity();
    p.receiving_owner="C";b.r14_outlets={p};
    std::cout<<"named="<<g21_admission_limit(b,owner);
    b.r14_outlets.clear();std::cout<<" clear="<<g21_admission_limit(b,owner)<<'\n';
}
