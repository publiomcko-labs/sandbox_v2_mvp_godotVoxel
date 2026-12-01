#include "fluids/dfl3_flow.hpp"
#define DFL4R_NATURAL_FIXTURE_ONLY
#include "test_dfl4r_autonomous_spill.cpp"
#include <cassert>
#include <iostream>
using namespace sandbox::fluids;
int main(){
    NaturalDepressions terrain;
    terrain.recipe.seed=20261130;
    FlowRuntime flow(terrain.recipe);
    flow.add_material({"hydro:water",1000,1});
    flow.set_domain_survey_mode(true);
    const WorldPoint brush{89.9,4.5,20};
    const auto plan=flow.preflight(brush,1.5,false,0,terrain);
    assert(plan.allowed &&plan.touches_water &&plan.candidate);
    terrain.carve(brush);
    flow.on_edit(plan,terrain.revision);
    const Id source=terrain.recipe.reservoir_id(brush.x,brush.z);
    Id basin;
    for(int t=0;t<1900;++t){
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
        auto it=flow.routes().find(source);
        if(it!=flow.routes().end() &&it->second.certified &&
           !it->second.domain_slices.empty()){
            basin=flow.core().link(it->second.id).portal.destination;
            break;
        }
    }
    assert(!basin.empty());
    // The geometric basin exists already. Model scarce initial
    // available water by draining the source ONCE, as an explicitly
    // accounted boundary condition, before spill head is reached.
    // No second terrain edit, portal registration or artificial C.
    // The engine intentionally exports read-only Core to gameplay.
    // This test owns a non-const FlowRuntime and applies one explicit
    // ledger-accounted external scarcity condition via existing Core API.
    auto& core=const_cast<Core&>(flow.core());
    const Litres before=core.reservoir(source).litres;
    assert(before>1000);
    core.drain(source,before-1000);
    core.audit();
    Litres received=0;
    for(int t=0;t<1800;++t){
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
        received=core.reservoir(basin).litres;
        for(const auto& [key,route]:flow.routes()) {
            (void)key;
            assert(!route.autonomous &&
                "insufficient B water cannot cross higher rock sill");
        }
    }
    const auto& root=flow.routes().at(source);
    assert(received>0 &&
           "pre-existing wet FIFO must finish its causal delivery");
    assert(core.reservoir(basin).head()<root.spill_head_m);
    const auto ledger=core.ledger("hydro:water");
    assert(ledger.exact() && ledger.drained==before-1000);
    assert(flow.activation_count()==1);
    std::cout<<"DFL4R_SCARCE_B_NO_AUTONOMOUS_SPILL_PASS received="
             <<received<<" head="<<core.reservoir(basin).head()
             <<" sill="<<root.spill_head_m
             <<" ledger="<<ledger.exact()<<"\n";
}
