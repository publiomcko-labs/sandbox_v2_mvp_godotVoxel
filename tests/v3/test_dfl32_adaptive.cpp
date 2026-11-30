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
    if(!pre.allowed) {
        std::cerr<<"DFL32_PREFLIGHT_FAIL p="<<p.x<<","<<p.y<<","<<p.z
                 <<" reason="<<pre.reason<<" revision="<<world.revision
                 <<" active="<<fluid.has_dynamic_water()<<"\n";
        for(const auto& [owner,route]:fluid.routes())
            std::cerr<<"DFL32_ROUTE owner="<<owner<<" certified="<<route.certified
                     <<" receiver="<<route.receiver.x<<","<<route.receiver.y
                     <<","<<route.receiver.z<<" state="<<route.certificate_state<<"\n";
    }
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

static void test_curved_descending_route() {
    CarvedTerrain world;
    FlowRuntime flow(world.recipe);
    flow.add_material({"hydro:water",1000,1});
    const double r=world.recipe.radius,x=world.recipe.center_x,z=world.recipe.center_z,h=world.recipe.head;
    // Downstream construction, before opening: no route through the rim.
    for(int j=5;j>=0;--j) {
        edit(flow,world,{x+r+2.4,h-1.6-j*0.25,z+j*0.80});
    }
    assert(!flow.has_dynamic_water());
    for(int i=0;i<7;++i)
        edit(flow,world,{x+r-1.8+i*0.75,h-0.70-i*0.12,z});
    for(int i=0;i<130;++i) {
        flow.step(50000000,2,world,world.revision);
        flow.audit();
    }
    assert(flow.has_dynamic_water() && flow.total_admitted()>0);
    const auto& route=flow.routes().begin()->second;
    double max_turn=0;
    for(const auto& p:route.points)
        max_turn=std::max(max_turn,std::abs(p.z-z));
    if(max_turn<1.5)
        std::cerr<<"DFL32_CURVE_DIAG state="<<route.certificate_state
                 <<" end="<<route.points.back().x<<","
                 <<route.points.back().y<<","
                 <<route.points.back().z<<"\n";
    assert(max_turn>=1.5);
    assert(flow.core().ledger("hydro:water").exact());
    std::cout<<"DFL32_BEND_PASS turn="<<max_turn<<"\n";
}
static void test_vertical_pit() {
    CarvedTerrain world;
    FlowRuntime flow(world.recipe);
    flow.add_material({"hydro:water",1000,1});
    const double r=world.recipe.radius,x=world.recipe.center_x,z=world.recipe.center_z,h=world.recipe.head;
    for(double depth:{5.0,4.0,3.0,2.0})
        edit(flow,world,{x+r+2.2,h-depth,z});
    assert(!flow.has_dynamic_water());
    for(int i=0;i<7;++i)
        edit(flow,world,{x+r-1.8+i*0.73,h-0.75-i*0.10,z});
    for(int i=0;i<130;++i) {
        flow.step(50000000,2,world,world.revision);
        flow.audit();
    }
    assert(flow.has_dynamic_water() && flow.total_admitted()>0);
    double min_y=h;
    for(const auto& p:flow.routes().begin()->second.points)
        min_y=std::min(min_y,p.y);
    if(min_y>h-2.0)
        std::cerr<<"DFL32_PIT_DIAG min_y="<<min_y<<"\n";
    assert(min_y<=h-2.0);
    assert(flow.core().ledger("hydro:water").exact());
    std::cout<<"DFL32_VERTICAL_DROP_PASS drop="<<(h-min_y)<<"\n";
}
// DFL4-A: a second independent exit cannot be suppressed by a first wet
// link. All 1.5m radial brush coordinates preexist any route solution.
static void test_multiple_independent_shores() {
    CarvedTerrain world;
    FlowRuntime flow(world.recipe);
    flow.add_material({"hydro:water",1000,1});
    const auto center=WorldPoint{world.recipe.center_x,0,world.recipe.center_z};
    const auto lake=world.recipe.reservoir_id(center.x,center.z);
    const auto shore=[&](double a) {
        for(int i=0;i<7;++i) {
            const double r=world.recipe.radius-1.8+i*0.82;
            edit(flow,world,{
                center.x+std::cos(a)*r,
                world.recipe.head-0.75-i*0.12,
                center.z+std::sin(a)*r});
        }
        for(int i=0;i<25;++i) {
            flow.step(50000000,2,world,world.revision);
            flow.audit();
        }
    };
    shore(0.0);
    assert(flow.outlet_count(lake)==1);
    const auto previous=flow.total_admitted();
    shore(1.57);
    for(int i=0;i<100;++i) {
        flow.step(50000000,2,world,world.revision);
        flow.audit();
    }
    assert(flow.outlet_count(lake)>=2);
    assert(flow.total_admitted()>previous);
    const auto before=flow.core().ledger("hydro:water");
    assert(before.exact());
    int outlets=0;
    Id selected;
    for(const auto& [key,route]:flow.routes()) {
        (void)key;
        if(route.source!=lake)continue;
        ++outlets;
        if(selected.empty())selected=route.id;
    }
    assert(outlets>=2);
    assert(flow.set_gate(selected,false));
    assert(!flow.core().link(selected).portal.open);
    assert(flow.set_gate(lake,false));
    for(const auto& [key,route]:flow.routes()) {
        (void)key;
        if(route.source==lake)assert(!flow.core().link(route.id).portal.open);
    }
    assert(flow.set_gate(lake,true));
    for(const auto& [key,route]:flow.routes()) {
        (void)key;
        if(route.source==lake)assert(flow.core().link(route.id).portal.open);
    }
    flow.audit();
    std::cout<<"DFL4_A_TWO_SHORES_PASS outlets="<<outlets
             <<" admitted="<<flow.total_admitted()<<"\\n";
}

int main() {
    test_closed_barrier();
    for(double angle:{0.0,0.75,1.57,2.36})test_short_opening(angle);
    test_curved_descending_route();
    test_vertical_pit();
    test_multiple_independent_shores();
}
