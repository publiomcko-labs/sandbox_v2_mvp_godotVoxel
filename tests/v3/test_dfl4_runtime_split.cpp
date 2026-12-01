#include "fluids/dfl3_flow.hpp"
#define DFL4R_NATURAL_FIXTURE_ONLY
#include "test_dfl4r_autonomous_spill.cpp"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;

// Full DFL4-R split/rejoin uses a REAL SDF-bounded floor and spill lip,
// not the prior "air to -infinity" field. No solver waypoint or registered
// receiver is used. Brushing remains the ordinary 1.5m user operation.
static void step(FlowRuntime& flow,NaturalDepressions& terrain,int ticks){
    for(int i=0;i<ticks;++i) {
        flow.step(50000000ULL,24,terrain,terrain.revision);
        flow.audit();
    }
}
static void carve(FlowRuntime& flow,NaturalDepressions& terrain,
                  WorldPoint point) {
    const auto plan=flow.preflight(point,1.5,false,
                                   terrain.revision,terrain);
    if(!plan.allowed)
        std::cerr<<"DFL4R_SPLIT_CARVE_REJECT reason="
                 <<plan.reason<<"\n";
    assert(plan.allowed);
    terrain.carve(point);
    flow.on_edit(plan,terrain.revision);
    step(flow,terrain,10);
}
int main(){
    NaturalDepressions terrain;
    terrain.recipe.seed=20261130;
    FlowRuntime fluid(terrain.recipe);
    fluid.add_material({"hydro:water",1000,1});
    fluid.set_domain_survey_mode(true);
    const WorldPoint mouth{89.9,4.5,20.0};
    carve(fluid,terrain,mouth);
    const Id lake=terrain.recipe.reservoir_id(mouth.x,mouth.z);
    Id basin;
    int ticks=0;
    for(;ticks<2000;++ticks) {
        step(fluid,terrain,1);
        const auto it=fluid.routes().find(lake);
        if(it==fluid.routes().end()||!it->second.certified ||
           it->second.domain_slices.empty())continue;
        basin=fluid.core().link(it->second.id).portal.destination;
        const auto& owner=fluid.core().reservoir(basin);
        if(owner.litres>=45000 &&
           owner.head()<it->second.spill_head_m-0.2)break;
    }
    assert(!basin.empty() &&ticks<2000 &&
           "rock-floored B must be certified and partially filled");
    const Litres original_litres=fluid.core().reservoir(basin).litres;
    const auto original_epoch=fluid.core().topology_epoch();
    assert(original_litres>=45000);
    std::cerr<<"DFL4R_SPLIT_B_READY head="
             <<fluid.core().reservoir(basin).head()
             <<" litres="<<original_litres
             <<" epoch="<<original_epoch<<"\n";

    // Solid wall crosses the B wet contour midway between its actual
    // incoming x=96 and the separately proven rock spill lip x~100.
    // Every edit is preflighted in the authoritative SDF before mutation.
    constexpr std::array<double,7> sides={{
        -2.55,-1.70,-0.85,0.00,0.85,1.70,2.55
    }};
    std::vector<WorldPoint> built;
    for(const double side:sides) {
        if(fluid.detached_count())break;
        const auto head_m=fluid.core().reservoir(basin).head();
        // The incoming wet reach ends at x≈96; the 1.5m full-height
        // wall must be downstream of its occupied FIFO, not through it.
        // Place the dividing wall near the middle of B's measured
        // x~94.5..100.7 footprint. x=98.85 left only 0.35m of
        // downstream SDF air after a 1.5m brush: too narrow to own
        // even one partition cell. x=97.75 leaves both ~1.5m lobes,
        // while preserving >1.5m clearance from inlet x=96.
        const WorldPoint wall{97.75,head_m-0.15,20.0+side};
        const auto preview=fluid.preflight(
            wall,1.5,true,terrain.revision,terrain);
        std::cerr<<"DFL4R_SPLIT_WALL preflight at=("
                 <<wall.x<<","<<wall.y<<","<<wall.z
                 <<") allowed="<<preview.allowed
                 <<" reason="<<preview.reason
                 <<" children="<<fluid.detached_count()
                 <<" rev="<<terrain.revision<<"\n";
        if(!preview.allowed) {
            // A physically uncertified barrier stays prohibited. We do
            // not force an edit across a live FIFO; another flank may be
            // constructible and must be proved separately.
            assert(fluid.core().ledger("hydro:water").exact());
            continue;
        }
        assert(preview.has_topology_patch);
        terrain.build(wall);
        fluid.on_edit(preview,terrain.revision);
        built.push_back(wall);
        step(fluid,terrain,8);
        // A valid SDF domain is revisioned. A subsequent solid edit must
        // wait for the *new geometry to be recertified*, rather than
        // racing a dirty domain and treating a correct HOLD as a block.
        int resume=0;
        for(;resume<240;++resume) {
            const auto it=fluid.routes().find(lake);
            if(it==fluid.routes().end())break;
            if(!it->second.capacity_dirty &&
               it->second.domain_revision==terrain.revision)break;
            step(fluid,terrain,1);
        }
        if(resume>=240)
            std::cerr<<"DFL4R_SPLIT_RECERT_PENDING revision="
                     <<terrain.revision<<"\n";
    }
    std::cerr<<"DFL4R_SPLIT_RESULT built="<<built.size()
             <<" children="<<fluid.detached_count()
             <<" basin_litres="<<fluid.core().reservoir(basin).litres
             <<" epoch="<<fluid.core().topology_epoch()<<"\n";
    assert(!built.empty() &&fluid.detached_count()>0 &&
           "actual wet B must split into two conservatively owned lobes");
    const auto ledger=fluid.core().ledger("hydro:water");
    assert(ledger.exact() &&ledger.initial==
           terrain.recipe.capacity_litres(terrain.recipe.head));
    Litres child_litres=0;
    for(const auto& [id,child]:fluid.detached_basins()) {
        const auto& owner=fluid.core().reservoir(id);
        assert(owner.type==ReservoirType::Finite);
        assert(owner.litres>0 &&owner.capacity.maximum()>0);
        child_litres=checked_sum(child_litres,owner.litres);
        assert(!child.domain.slices.empty());
    }
    assert(child_litres>0);
    std::cout<<"DFL4R_SDF_SPLIT_CONSERVATIVE_PASS children="
             <<fluid.detached_count()<<" child_litres="
             <<child_litres<<" epoch="<<fluid.core().topology_epoch()
             <<"\n";
    // Remove ONLY the successfully built solids. Fresh SDF must prove
    // the rejoin; a visual seam does not imply hydraulic connectivity.
    for(auto it=built.rbegin();it!=built.rend();++it)
        carve(fluid,terrain,*it);
    step(fluid,terrain,240);
    if(fluid.detached_count())
        std::cerr<<"DFL4R_REJOIN_PENDING children="
                 <<fluid.detached_count()
                 <<" ledger="<<fluid.core().ledger("hydro:water").exact()
                 <<"\n";
    assert(fluid.detached_count()==0 &&
           "post-edit physically connected lobes must merge autonomously");
    assert(fluid.core().ledger("hydro:water").exact());
    std::cout<<"DFL4R_SDF_REJOIN_SAME_OWNER_PASS\n";
}
