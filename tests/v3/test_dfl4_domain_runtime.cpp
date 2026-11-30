#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;
struct IndependentTerrain final : SdfAuthority {
    struct Brush {WorldPoint center;double radius;};
    StaticRecipe recipe;
    std::vector<Brush> brushes;
    std::uint64_t revision=0;
    bool sample(WorldPoint p,std::uint64_t rev,double& value) override {
        if(rev!=revision)return false;
        const auto r=std::hypot(p.x-recipe.center_x,p.z-recipe.center_z);
        value=(r<recipe.radius-1.45 && p.y<recipe.head-0.08)?2.5:-2.5;
        for(const auto& b:brushes)
            value=std::max(value,b.radius-length(p-b.center));
        return true;
    }
    void carve(WorldPoint p) {brushes.push_back({p,1.5});++revision;}
};
static void stroke(FlowRuntime& fluid,IndependentTerrain& terrain,
                   WorldPoint p) {
    const auto plan=fluid.preflight(p,1.5,false,terrain.revision,terrain);
    assert(plan.allowed);
    terrain.carve(p);
    fluid.on_edit(plan,terrain.revision);
    for(int i=0;i<8;++i) {
        fluid.step(50000000,2,terrain,terrain.revision);
        fluid.audit();
    }
}
int main() {
    IndependentTerrain terrain;
    FlowRuntime fluid(terrain.recipe);
    fluid.add_material({"hydro:water",1000,1});
    fluid.set_domain_survey_mode(true);
    const double x=terrain.recipe.center_x;
    const double z=terrain.recipe.center_z;
    const double r=terrain.recipe.radius;
    const double h=terrain.recipe.head;
    for(int i=0;i<7;++i) {
        stroke(fluid,terrain,{x+r-1.8+i*0.85,h-0.8-i*0.14,z});
    }
    for(double depth:{2.4,3.25,4.1})stroke(fluid,terrain,{x+r+3,h-depth,z});
    for(double side:{-1.0,1.0})
        stroke(fluid,terrain,{x+r+3,h-3.3,z+side});
    for(int i=0;i<200;++i) {
        fluid.step(50000000,2,terrain,terrain.revision);
        fluid.audit();
    }
    const auto lake=terrain.recipe.reservoir_id(x,z);
    assert(fluid.outlet_count(lake)==1);
    const auto& route=fluid.routes().at(lake);
    if(!route.certified)
        std::cerr<<"DFL4_C_DOMAIN_DIAGNOSTIC state="<<
            route.certificate_state<<" end=("<<route.points.back().x<<
            ","<<route.points.back().y<<","<<route.points.back().z<<
            ") probes="<<route.discovery_probes<<"\\n";
    assert(route.certified);
    assert(!route.domain_slices.empty());
    const auto& receiver=fluid.core().reservoir(
        fluid.core().link(route.id).portal.destination);
    assert(receiver.capacity.maximum()>0);
    const auto previous=receiver.capacity.maximum();
    auto wet=fluid.preflight(route.receiver,1.5,false,
                             terrain.revision,terrain);
    assert(wet.allowed && wet.carving);
    stroke(fluid,terrain,route.receiver);
    for(int i=0;i<100;++i) {
        fluid.step(50000000,2,terrain,terrain.revision);
        fluid.audit();
    }
    const auto& revised=fluid.core().reservoir(
        fluid.core().link(route.id).portal.destination);
    assert(revised.capacity.maximum()>=previous);
    assert(fluid.core().ledger("hydro:water").exact());
    std::cout<<"DFL4_C_REAL_WET_DOMAIN_PASS volume="<<
        revised.capacity.maximum()<<" slices="<<
        fluid.routes().at(lake).domain_slices.size()<<"\\n";
}
