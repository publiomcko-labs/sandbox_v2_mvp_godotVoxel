#include "fluids/g20_reservoir_certificate.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
static void curved_mouth_birth(){
    // A narrow L-shaped channel. Incoming edge points +X into the
    // downstream sidewall; the already certified path turns +Z at crest.
    auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        const double incoming=std::min({p.x+1.0,0.13-p.x,0.16-std::abs(p.z)});
        const double outgoing=std::min({0.16-std::abs(p.x),p.z+0.16,1.0-p.z});
        return std::min(p.y,std::max(incoming,outgoing));
    };
    G20PhysicalPath path;
    path.saddle={-.375,0.,0.,0.,0.,0.};
    path.path={{{-.375,0.,0.}},{{0.,0.,0.}},{{0.,0.,.375}},{{0.,0.,.75}}};
    Opening original;
    original.throat={-.375,.14,0};original.exit={0,.14,0};
    original.outward={1,0,0};original.area_m2=.0192;
    assert(Core::minimum_birth_geometry(original,7,sdf)==GeometryState::Solid);
    RevisionCache cache(7);cache.next_frame(1800);
    auto corrected=g20_emittable_mouth(path,.14,.24,.0192,7,sdf,cache);
    assert(corrected&&corrected->redirected&&corrected->area<=original.area_m2);
    assert(corrected->edge[0]==0.&&corrected->edge[3]==0.&&corrected->edge[5]>0.);
    Opening recovered=original;
    recovered.throat={corrected->edge[0],.14,corrected->edge[2]};
    recovered.exit={corrected->edge[3],.14,corrected->edge[5]};
    recovered.outward={0,0,1};recovered.area_m2=corrected->area;
    assert(Core::minimum_birth_geometry(recovered,7,sdf)==GeometryState::Free);
    // Unknown or rock at the actual downstream turn cannot authorize it.
    auto unknown=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(p.z>.02)return std::nullopt;
        return sdf(p,rev);
    };
    RevisionCache missing(7);missing.next_frame(1800);
    assert(!g20_emittable_mouth(path,.14,.24,.0192,7,unknown,missing));
    auto solid=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(p.z>.02)return -0.1;
        return sdf(p,rev);
    };
    RevisionCache wall(7);wall.next_frame(1800);
    assert(!g20_emittable_mouth(path,.14,.24,.0192,7,solid,wall));
    std::cout<<"G204_CURVED_MOUTH_BIRTH_PASS area="<<corrected->area<<"\n";
}
int main(){
    curved_mouth_birth();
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
