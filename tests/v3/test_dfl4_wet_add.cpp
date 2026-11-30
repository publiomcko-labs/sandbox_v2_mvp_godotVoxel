#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;
struct Terrain final:SdfAuthority {
    struct Sphere {WorldPoint p;double radius;};
    StaticRecipe recipe;
    std::vector<Sphere> carved,solid;
    std::uint64_t rev=0;
    bool sample(WorldPoint p,std::uint64_t at,double& value) override {
        if(at!=rev)return false;
        const double r=std::hypot(p.x-recipe.center_x,
                                  p.z-recipe.center_z);
        value=(r<recipe.radius-1.45 &&
               p.y<recipe.head-0.08)?2.5:-2.5;
        for(const auto& b:carved)
            value=std::max(value,b.radius-length(p-b.p));
        for(const auto& b:solid)
            value=std::min(value,length(p-b.p)-b.radius);
        return true;
    }
    void edit(WorldPoint p,bool add) {
        (add?solid:carved).push_back({p,1.5});
        ++rev;
    }
};
static void advance(FlowRuntime& fluid,Terrain& t,int n=8) {
    for(int i=0;i<n;++i) {
        fluid.step(50000000,2,t,t.rev);
        fluid.audit();
    }
}
static void carve(FlowRuntime& flow,Terrain& t,WorldPoint p) {
    const auto pre=flow.preflight(p,1.5,false,t.rev,t);
    assert(pre.allowed);
    t.edit(p,false);
    flow.on_edit(pre,t.rev);
    advance(flow,t);
}
int main() {
    Terrain t;
    FlowRuntime flow(t.recipe);
    flow.add_material({"hydro:water",1000,1});
    flow.set_domain_survey_mode(true);
    const double x=t.recipe.center_x,z=t.recipe.center_z;
    const double r=t.recipe.radius,h=t.recipe.head;
    for(int i=0;i<7;++i)
        carve(flow,t,{x+r-1.8+i*0.85,h-0.8-i*0.14,z});
    for(double depth:{2.4,3.25,4.1})
        carve(flow,t,{x+r+3.0,h-depth,z});
    for(double side:{-1.0,1.0})
        carve(flow,t,{x+r+3.0,h-3.3,z+side});
    const Id lake=t.recipe.reservoir_id(x,z);
    advance(flow,t,200);
    assert(flow.routes().at(lake).certified);
    const Id receiver=flow.core().link(flow.routes().at(lake).id)
        .portal.destination;
    const auto original_capacity=flow.core().reservoir(receiver)
        .capacity.maximum();
    int filled_ticks=0;
    while(flow.core().reservoir(receiver).litres<
          original_capacity/2 && filled_ticks<600) {
        advance(flow,t,1);
        ++filled_ticks;
    }
    const auto& basin=flow.core().reservoir(receiver);
    assert(basin.litres>0);
    const WorldPoint inlet=flow.routes().at(lake).points.back();
    const auto blocked=flow.preflight(inlet,1.5,true,t.rev,t);
    assert(!blocked.allowed && !blocked.has_topology_patch);
    const auto ledger_before=flow.core().ledger("hydro:water");
    assert(ledger_before.exact());
    const WorldPoint wall{x+r+3.0,basin.head()-0.20,z+2.30};
    auto planned=flow.preflight(wall,1.5,true,t.rev,t);
    if(!planned.allowed)std::cerr<<"DFL4_B_ADD_DIAGNOSTIC reason="
         <<planned.reason<<" water_head="<<basin.head()
         <<" wall=("<<wall.x<<","<<wall.y<<","<<wall.z<<")\n";
    assert(planned.allowed && planned.has_topology_patch);
    const auto epoch=flow.core().topology_epoch();
    t.edit(wall,true);
    flow.on_edit(planned,t.rev);
    assert(flow.core().topology_epoch()==epoch+1);
    advance(flow,t,85);
    const auto& new_owner=flow.core().reservoir(receiver);
    assert(new_owner.litres<=new_owner.capacity.maximum());
    assert(new_owner.capacity.maximum()<=original_capacity);
    assert(flow.core().ledger("hydro:water").initial==
           ledger_before.initial);
    assert(flow.core().ledger("hydro:water").exact());
    std::cout<<"DFL4_B_WET_ADD_CONSERVATIVE_PASS capacity_before="
             <<original_capacity<<" capacity_after="
             <<new_owner.capacity.maximum()<<" owner_litres="
             <<new_owner.litres<<" epoch="<<flow.core().topology_epoch()
             <<"\n";
}
