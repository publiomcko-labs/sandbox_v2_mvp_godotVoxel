#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
struct World final:SdfAuthority {
    StaticRecipe recipe;
    WorldPoint edited{};
    bool carved=false;
    std::uint64_t revision=0;
    bool sample(WorldPoint p,std::uint64_t rev,double& sdf)override {
        if(rev!=revision)return false;
        const double dx=p.x-recipe.center_x;
        const double dz=p.z-recipe.center_z;
        const double delta=p.y-(recipe.head-recipe.depth);
        const double range=recipe.radius*recipe.radius*
            std::clamp(delta/recipe.depth,0.0,1.0);
        const bool pristine=delta>0&&delta<=recipe.depth &&
            dx*dx+dz*dz<=range &&
            dx*dx+dz*dz>=recipe.island_radius*recipe.island_radius;
        sdf=pristine?2.0:-2.0;
        if(carved)sdf=std::max(sdf,1.5-length(p-edited));
        return true;
    }
    void carve(WorldPoint p){edited=p;carved=true;++revision;}
};
int main(){
    World terrain;
    terrain.recipe.seed=20261130;
    FlowRuntime flow(terrain.recipe);
    flow.add_material({"hydro:water",1000.0,1.0});
    flow.set_domain_survey_mode(true);
    const WorldPoint brush{87.5,4.0,20.0};
    const auto plan=flow.preflight(brush,1.5,false,0,terrain);
    assert(plan.allowed && plan.touches_water);
    assert(!plan.candidate && "submerged carved annex is not an outlet");
    terrain.carve(brush);
    flow.on_edit(plan,1);
    for(int t=0;t<120;++t) {
        flow.step(50000000ULL,24,terrain,1);
        flow.audit();
    }
    const Id lake=terrain.recipe.reservoir_id(brush.x,brush.z);
    const auto& owner=flow.core().reservoir(lake);
    const Litres initial=terrain.recipe.capacity_litres(
        terrain.recipe.head);
    assert(flow.annex_count()==1);
    assert(owner.litres==initial && "monotone edit cannot inject water");
    assert(owner.capacity.maximum()>initial &&
           "closed connected air must enlarge the original owner");
    assert(owner.head()<terrain.recipe.head &&
           "the same initial volume spreads over increased capacity");
    assert(flow.routes().empty() &&
           "a same-owner submerged annex cannot leave an active link");
    assert(flow.core().ledger("hydro:water").exact());
    assert(flow.core().active_link_count()==0);
    for(int t=0;t<5;++t) {
        auto frame=flow.step(50000000ULL,24,terrain,1);
        flow.audit();
        assert(frame.completed_ticks<=1);
        assert(frame.active_links==0);
    }
    std::cout<<"DFL4R_DIRECT_ANNEX_PASS new_capacity="
             <<owner.capacity.maximum()<<" original="<<initial<<"\n";
}
