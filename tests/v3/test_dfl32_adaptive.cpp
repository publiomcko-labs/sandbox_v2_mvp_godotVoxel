#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;

// Independent geometric world: solid rim and actual overlapping 1.5m player
// excavation spheres. No path points, expected solver nodes or portal angles.
struct CarvedTerrain final : SdfAuthority {
    struct Brush {WorldPoint center;double radius;};
    StaticRecipe recipe;
    std::vector<Brush> brushes;
    std::uint64_t revision=0;
    bool unknown=false;
    bool sample(WorldPoint p,std::uint64_t rev,double& sdf) override {
        if(unknown || rev!=revision)return false;
        const double radial=std::hypot(p.x-recipe.center_x,p.z-recipe.center_z);
        sdf=(radial<recipe.radius-1.45 && p.y<recipe.head-0.08)?2.5:-2.5;
        for(const auto& b:brushes)
            sdf=std::max(sdf,b.radius-length(p-b.center));
        return true;
    }
    void dig(WorldPoint p,double radius=1.5) {
        brushes.push_back({p,radius});++revision;
    }
};
static void edit(FlowRuntime& fluid,CarvedTerrain& world,WorldPoint p) {
    const auto pre=fluid.preflight(p,1.5,false,world.revision,world);
    assert(pre.allowed);
    world.dig(p);
    fluid.on_edit(pre,world.revision);
    for(int i=0;i<8;++i) {
        fluid.step(50000000,2,world,world.revision);
        fluid.audit();
    }
}
static void test_closed_barrier() {
    CarvedTerrain world;
    FlowRuntime fluid(world.recipe);
    fluid.add_material({"hydro:water",1000,1});
    const WorldPoint p{world.recipe.center_x+world.recipe.radius+1.5,
                       world.recipe.head-0.7,world.recipe.center_z};
    edit(fluid,world,p);
    assert(!fluid.has_dynamic_water());
    assert(fluid.total_admitted()==0);
    std::cout<<"DFL32_SOLID_BARRIER_PASS\n";
}
static void test_short_opening(double angle) {
    CarvedTerrain world;
    FlowRuntime fluid(world.recipe);
    fluid.add_material({"hydro:water",1000,1});
    const WorldPoint dir{std::cos(angle),0,std::sin(angle)};
    const WorldPoint center{world.recipe.center_x,0,world.recipe.center_z};
    for(int i=0;i<6;++i) {
        const double r=world.recipe.radius-1.8+i*0.85;
        edit(fluid,world,{center.x+dir.x*r,world.recipe.head-0.75,
                          center.z+dir.z*r});
    }
    for(int i=0;i<64;++i) {
        fluid.step(50000000,2,world,world.revision);
        fluid.audit();
    }
    if(!fluid.has_dynamic_water())
        std::cerr<<"DFL32_ANGLE_DIAGNOSTIC angle="<<angle
                 <<" revision="<<world.revision<<"\n";
    assert(fluid.has_dynamic_water());
    assert(fluid.total_admitted()>0);
    assert(fluid.activation_count()==1);
    const auto lake=world.recipe.reservoir_id(center.x,center.z);
    const auto& route=fluid.routes().at(lake);
    assert(route.points.size()>=2);
    assert(route.visual_points.size()==route.points.size());
    assert(route.half_widths.size()+1==route.points.size());
    assert(fluid.core().ledger("hydro:water").exact());
    std::cout<<"DFL32_SHORT_ANGLE_PASS angle="<<angle
             <<" admitted="<<fluid.total_admitted()<<"\n";
}
int main() {
    test_closed_barrier();
    for(double angle:{0.0,0.75,1.57,2.36})test_short_opening(angle);
}
