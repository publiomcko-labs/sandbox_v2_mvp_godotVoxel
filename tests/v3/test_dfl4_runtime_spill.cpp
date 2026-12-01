#include "fluids/dfl3_flow.hpp"
#define DFL4R_NATURAL_FIXTURE_ONLY
#include "test_dfl4r_autonomous_spill.cpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
#include <tuple>
#include <vector>
using namespace sandbox::fluids;

// Independent overlapping-ownership check for autonomous *physical*
// spill outlets. Legacy bottomless-air/three artificial receivers are not
// valid DFL4-R physics and cannot be used to waive this no-overlap gate.
static std::set<std::tuple<int,int,int>> physical_cells(const Route& r){
    std::set<std::tuple<int,int,int>> out;
    for(const auto& layer:r.domain_slices){
        const auto y=layer.head-r.domain_spacing_m*0.5;
        for(const auto& [x,z]:layer.centers_xz)
            out.emplace(static_cast<int>(std::llround(x/0.75)),
                        static_cast<int>(std::llround(y/0.75)),
                        static_cast<int>(std::llround(z/0.75)));
    }
    return out;
}
int main(){
    NaturalDepressions terrain;
    terrain.recipe.seed=20261130;
    FlowRuntime flow(terrain.recipe);
    flow.add_material({"hydro:water",1000,1});
    flow.set_domain_survey_mode(true);
    const WorldPoint opening{89.9,4.5,20.0};
    const auto plan=flow.preflight(opening,1.5,false,0,terrain);
    assert(plan.allowed &&plan.candidate);
    terrain.carve(opening);
    flow.on_edit(plan,terrain.revision);
    const Id source=terrain.recipe.reservoir_id(opening.x,opening.z);
    int ticks=0;
    std::size_t autonomous=0,physical_receivers=0;
    Litres in_c=0;
    std::set<Id> wet_autonomous;
    for(;ticks<6400;++ticks){
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
        autonomous=0;physical_receivers=0;in_c=0;
        for(const auto& [key,route]:flow.routes()){
            (void)key;
            if(route.autonomous){
                ++autonomous;
                const auto& link=flow.core().link(route.id);
                if(link.volume_litres>0)wet_autonomous.insert(route.id);
            }
            if(route.certified &&!route.reach_relay &&
               !route.domain_slices.empty()){
                ++physical_receivers;
                if(route.autonomous){
                    const Id dest=flow.core().link(route.id).portal.destination;
                    in_c=std::max(in_c,flow.core().reservoir(dest).litres);
                }
            }
        }
        if(autonomous>=2 &&wet_autonomous.size()>=2 &&
           physical_receivers>=2 &&in_c>=1000)break;
    }
    assert(ticks<6400);
    assert(flow.activation_count()==1);
    assert(autonomous>=2 &&wet_autonomous.size()>=2 &&
           "two distinct spill openings require real concurrent FIFO mass");
    assert(physical_receivers>=2 &&in_c>=1000 &&
           "B and C must own physical non-fictitious water capacity");
    std::vector<const Route*> owners;
    for(const auto& [key,route]:flow.routes()){
        (void)key;
        if(route.certified &&!route.reach_relay &&
           !route.domain_slices.empty()){
            const auto& link=flow.core().link(route.id);
            const auto& receiver=flow.core().reservoir(link.portal.destination);
            assert(receiver.type==ReservoirType::Finite);
            assert(receiver.litres>=0 &&
                   receiver.litres<=receiver.capacity.maximum());
            owners.push_back(&route);
        }
    }
    std::size_t shared=0;
    std::size_t sample_count=0;
    for(std::size_t i=0;i<owners.size();++i) {
        const auto a=physical_cells(*owners[i]);
        sample_count+=a.size();
        for(std::size_t j=i+1;j<owners.size();++j){
            const auto b=physical_cells(*owners[j]);
            for(const auto& cell:a)if(b.contains(cell))++shared;
        }
    }
    std::cerr<<"DFL4R_SPILL_OWNERS_TRACE ticks="<<ticks
             <<" physical="<<physical_receivers
             <<" autonomous="<<autonomous
             <<" flowing="<<wet_autonomous.size()
             <<" overlap="<<shared
             <<" samples="<<sample_count
             <<" C_litres="<<in_c<<"\n";
    assert(shared==0 &&
           "B and C may not double-own the same measured SDF cells");
    const auto ledger=flow.core().ledger("hydro:water");
    assert(ledger.exact() &&
           ledger.initial==terrain.recipe.capacity_litres(terrain.recipe.head));
    assert(flow.core().reservoir(source).litres<ledger.initial);
    std::cout<<"DFL4R_MULTI_SPILL_DISJOINT_B_C_PASS owners="
             <<physical_receivers<<" concurrent="<<wet_autonomous.size()
             <<" overlap="<<shared<<" litres_c="<<in_c<<"\n";
}
