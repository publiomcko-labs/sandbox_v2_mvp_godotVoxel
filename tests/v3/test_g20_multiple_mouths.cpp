#include "fluids/g20_reservoir_certificate.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
int main(){
    auto two_lips=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        const double radius=std::hypot(p.x,p.z);
        const double rim=std::abs(p.z)<0.6?0.065:0.35;
        const double floor=radius<0.9?0.0:radius<1.8?rim:-0.35;
        return p.y-floor;
    };
    G20RuntimeCertificate progress;progress.allow_local_partition=false;
    RevisionCache cache(7);
    SurveyResult result;
    for(int i=0;i<3500;++i){
        cache.next_frame(1800);
        result=progress.tracked({0,0.025,0},nullptr,7,two_lips,cache);
        if(result.certified())break;
    }
    if(!result.certified()){
        std::cerr<<"G20_MULTIPLE_OUTLET_DIAG state="<<result.status
            <<" paths="<<progress.geometry.open_paths.size()
            <<" mouth_index="<<progress.spill.mouth_index
            <<" complete="<<progress.geometry.open_paths_complete<<"\n";
    }
    assert(result.certified()&&result.domain.physical_sill);
    assert(progress.geometry.open_paths_complete);
    assert(result.domain.spill_edges.size()>=2);
    assert(result.candidates.size()==result.domain.spill_edges.size());
    bool west=false,east=false;
    for(const auto& proof:result.candidates){
        assert(proof.accepted&&proof.flow_area_m2>0&&proof.flow_width_m>0);
        assert(std::abs(proof.sill_m-0.065)<0.015);
        west=west||proof.exit_x<0;east=east||proof.exit_x>0;
    }
    assert(west&&east);
    std::cout<<"G20_3_MULTIPLE_PHYSICAL_MOUTHS_PASS mouths="<<result.candidates.size()
        <<" sill="<<result.domain.spill_head_m<<" queries="<<cache.queries()<<"\n";
}
