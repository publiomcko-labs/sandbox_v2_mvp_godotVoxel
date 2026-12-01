#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
// All positions and supports are authoritative SDF, not a target path.
struct DelayedSlope final:SdfAuthority {
    bool missing=true;
    bool sample(WorldPoint p,std::uint64_t revision,double& sdf)override {
        assert(revision==1);
        if(missing && p.x>=100.0 && p.x<=114.0 &&
           std::abs(p.z-20)<4.0)return false;
        if(p.x>45 && p.x<90 && std::abs(p.z-20)<40) {
            sdf=2.0;return true;
        }
        if(p.x>=90 &&p.x<205 && std::abs(p.z-20)<4.0) {
            sdf=p.y-(4.2-0.04*(p.x-90.0));return true;
        }
        sdf=-2;return true;
    }
};
int main() {
    StaticRecipe recipe;
    recipe.seed=20261130;
    FlowRuntime flow(recipe);
    flow.add_material({"hydro:water",1000,1});
    DelayedSlope terrain;
    // Only initial shoreline edit; no target, receiver or later edit.
    const auto pre=flow.preflight({92,4.65,20},6.0,false,0,terrain);
    assert(pre.allowed && pre.touches_water && pre.candidate);
    flow.on_edit(pre,1);
    bool pending=false;
    double before=0.0;
    for(int t=0;t<2400 && !pending;++t){
        flow.step(50000000ULL,24,terrain,1);
        flow.audit();
        for(const auto& [id,route]:flow.routes()) {
            (void)id;
            for(const auto& p:route.points)before=std::max(before,p.x);
            if(route.certificate_state=="gravity_sdf_unknown")
                pending=true;
        }
    }
    assert(pending &&"SDF-UNKNOWN must defer at physical frontier");
    assert(before<101.0 &&
           "no geometry may be admitted beyond unavailable SDF");
    const auto old_ledger=flow.core().ledger("hydro:water");
    assert(old_ledger.exact() &&flow.total_admitted()>0);
    // Residency returns at the SAME terrain revision. No new player edit,
    // no dry branch precredit or resetting the original source.
    terrain.missing=false;
    double far=before;
    bool advanced=false;
    for(int t=0;t<2600;++t){
        flow.step(50000000ULL,24,terrain,1);
        flow.audit();
        for(const auto& [id,route]:flow.routes()) {
            (void)id;
            for(const auto& p:route.points)far=std::max(far,p.x);
        }
        if(far>108.0){advanced=true;break;}
    }
    assert(advanced &&"deferred causal front must resume after known SDF");
    const auto after=flow.core().ledger("hydro:water");
    assert(after.exact() &&after.initial==old_ledger.initial);
    assert(flow.activation_count()==1);
    std::cout<<"DFL4R_UNKNOWN_NO_EDIT_RESUME_PASS frontier_before="
             <<before<<" frontier_after="<<far
             <<" mass="<<after.initial<<"\n";
}
