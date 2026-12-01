#include "fluids/dfl3_flow.hpp"
#define DFL4R_NATURAL_FIXTURE_ONLY
#include "test_dfl4r_autonomous_spill.cpp"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;

// The historical cylinder has no floor. It is a negative proof that an
// open vertical air column cannot be certified as a finite reservoir.
struct Bottomless final:SdfAuthority {
    struct Sphere{WorldPoint p;double radius;};
    StaticRecipe recipe;
    std::vector<Sphere> carved;
    std::uint64_t revision=0;
    bool sample(WorldPoint p,std::uint64_t at,double& value)override {
        if(at!=revision)return false;
        const double r=std::hypot(p.x-recipe.center_x,
                                  p.z-recipe.center_z);
        value=(r<recipe.radius-1.45 &&
               p.y<recipe.head-0.08)?2.5:-2.5;
        for(const auto& brush:carved)
            value=std::max(value,brush.radius-length(p-brush.p));
        return true;
    }
    void carve(WorldPoint p){carved.push_back({p,1.5});++revision;}
};
template<class Terrain>
void excavate(FlowRuntime& flow,Terrain& terrain,WorldPoint p){
    const auto plan=flow.preflight(p,1.5,false,terrain.revision,terrain);
    assert(plan.allowed);
    terrain.carve(p);
    flow.on_edit(plan,terrain.revision);
    for(int i=0;i<8;++i){
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
    }
}
int main(){
    {
        Bottomless terrain;
        FlowRuntime flow(terrain.recipe);
        flow.add_material({"hydro:water",1000,1});
        flow.set_domain_survey_mode(true);
        const auto x=terrain.recipe.center_x;
        const auto z=terrain.recipe.center_z;
        const auto r=terrain.recipe.radius;
        const auto h=terrain.recipe.head;
        for(int i=0;i<7;++i)
            excavate(flow,terrain,{x+r-1.8+i*0.85,h-0.8-i*0.14,z});
        for(const double depth:{2.4,3.25,4.1})
            excavate(flow,terrain,{x+r+3.0,h-depth,z});
        for(const double side:{-1.0,1.0})
            excavate(flow,terrain,{x+r+3.0,h-3.3,z+side});
        for(int i=0;i<200;++i){
            flow.step(50000000ULL,24,terrain,terrain.revision);
            flow.audit();
        }
        const auto source=terrain.recipe.reservoir_id(x,z);
        bool certified=false;
        for(const auto& [id,route]:flow.routes()){
            (void)id;
            if(route.source==source && route.certified &&
               !route.reach_relay)certified=true;
        }
        assert(!certified &&
               "bottomless air cylinder cannot own a finite depression");
        assert(flow.core().ledger("hydro:water").exact());
        std::cout<<"DFL4R_NO_BOTTOM_NO_FICTITIOUS_RECEIVER_PASS\n";
    }
    // Positive independent receiver: one user-size opening, naturally
    // bounded rock floor and measured spill crest, no registered destination.
    NaturalDepressions terrain;
    terrain.recipe.seed=20261130;
    FlowRuntime flow(terrain.recipe);
    flow.add_material({"hydro:water",1000,1});
    flow.set_domain_survey_mode(true);
    const WorldPoint opening{89.9,4.5,20.0};
    excavate(flow,terrain,opening);
    const auto source=terrain.recipe.reservoir_id(opening.x,opening.z);
    bool certified=false;
    for(int t=0;t<2200;++t){
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
        if(flow.routes().contains(source) &&
           flow.routes().at(source).certified &&
           !flow.routes().at(source).domain_slices.empty()) {
            certified=true;break;
        }
    }
    assert(certified &&
           "rock-floored natural receiving basin must be certified");
    const auto& route=flow.routes().at(source);
    const Id receiver=flow.core().link(route.id).portal.destination;
    assert(receiver!=source);
    const Litres original_capacity=
        flow.core().reservoir(receiver).capacity.maximum();
    // Ownership and first arrival are distinct causal events. The
    // finite receiver is created at zero litres; wait for a real FIFO
    // delivery, not for a synthetic time-based "full basin" assertion.
    int delivery_ticks=0;
    for(;delivery_ticks<1800 &&
         flow.core().reservoir(receiver).litres==0;++delivery_ticks){
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
    }
    // Building into a just-created basin at 27L/near its bottom can
    // sever its entire wet cross-section. Require a measured positive
    // working depth, rather than turning a full-link barrier into an
    // unsafe "partial" construction.
    const auto working_volume=std::max<Litres>(
        5000,original_capacity/4);
    int fill_ticks=0;
    while(flow.core().reservoir(receiver).litres<working_volume &&
          fill_ticks<2400){
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
        ++fill_ticks;
    }
    const auto previous=flow.core().ledger("hydro:water");
    std::cerr<<"DFL4R_REAL_B_ARRIVAL ticks="<<delivery_ticks
             <<" fill_ticks="<<fill_ticks
             <<" litres="<<flow.core().reservoir(receiver).litres
             <<" min_work_litres="<<working_volume
             <<" fifo="<<flow.core().link(route.id).volume_litres<<"\n";
    assert(previous.exact() &&
           flow.core().reservoir(receiver).litres>=working_volume &&
           "wet construction requires measured basin depth, not empty B");
    // An occupied incoming FIFO cannot be retired by building on its tip.
    const auto inlet=flow.preflight(route.receiver,1.5,true,
                                   terrain.revision,terrain);
    assert(!inlet.allowed && !inlet.has_topology_patch);

    const auto head=flow.core().reservoir(receiver).head();
    // Fixed physical points well inside the sampled rock-rimmed B basin,
    // independent of any solver waypoint. Select only a SDF-certified
    // safe solid placement; rejected placements change nothing.
    const std::array<WorldPoint,10> candidate_walls={{
        // Real lateral B bowl, away from the incoming tip (96,-0.75,21.75)
        // and natural right-hand spill. None may sever an occupied FIFO.
        {96.5,head-0.20,18.0},
        {97.5,head-0.20,17.8},
        {98.5,head-0.20,18.0},
        {95.5,head-0.20,18.5},
        {99.0,head-0.20,18.6},
        {97.5,head-0.20,22.7},
        {95.3,head-0.20,22.5},
        {98.8,head-0.20,22.1},
        {98.2,head-0.20,22.6},
        {97.8,head-0.20,22.8}
    }};
    std::optional<WorldPoint> selected;
    Preflight planned;
    for(const auto& wall:candidate_walls){
        auto trial=flow.preflight(wall,1.5,true,
                                  terrain.revision,terrain);
        if(trial.allowed && trial.has_topology_patch){
            selected=wall;
            planned=std::move(trial);
            break;
        }
        std::cerr<<"DFL4R_ADD_WALL_PROBE x="<<wall.x
                 <<" y="<<wall.y<<" z="<<wall.z
                 <<" allowed="<<trial.allowed
                 <<" reason="<<trial.reason<<"\n";
    }
    assert(selected &&
           "no physical SDF-safe wet construction within B");
    const auto epoch=flow.core().topology_epoch();
    terrain.build(*selected);
    flow.on_edit(planned,terrain.revision);
    assert(flow.core().topology_epoch()==epoch+1);
    for(int i=0;i<85;++i){
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
    }
    const auto& after=flow.core().reservoir(receiver);
    assert(after.litres<=after.capacity.maximum());
    assert(after.capacity.maximum()<=original_capacity);
    const auto ledger=flow.core().ledger("hydro:water");
    assert(ledger.initial==previous.initial &&ledger.exact());
    std::cout<<"DFL4R_REAL_B_WET_ADD_CONSERVATIVE_PASS capacity_before="
             <<original_capacity<<" capacity_after="
             <<after.capacity.maximum()<<" owner_litres="
             <<after.litres<<"\n";
}
