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
    // All wall spheres must span the SAME physical floor-to-head layer.
    // Following the rising B head placed the central sphere >0.6m higher
    // than its end neighbours, leaving an SDF-confirmed underpass along
    // the bottom of B and preventing two connected components.
    const double wall_y=fluid.core().reservoir(basin).head()-0.15;
    for(const double side:sides) {
        if(fluid.detached_count())break;
        // The incoming wet reach ends at x≈96; the 1.5m full-height
        // wall must be downstream of its occupied FIFO, not through it.
        // Place the dividing wall near the middle of B's measured
        // x~94.5..100.7 footprint. x=98.85 left only 0.35m of
        // downstream SDF air after a 1.5m brush: too narrow to own
        // even one partition cell. x=97.75 leaves both ~1.5m lobes,
        // while preserving >1.5m clearance from inlet x=96.
        const WorldPoint wall{97.75,wall_y,20.0+side};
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
    // Independent proof from the ORIGINAL old wet footprint after all
    // solid CSG events: a genuine split has >=2 connected post-CSG
    // components, not a declaration by the editing transaction.
    if(!fluid.routes().empty()) {
        const auto route=fluid.routes().at(lake);
        const auto partition=partition_old_wet_footprint(
            route.domain_slices,route.receiver.x,route.receiver.z,
            route.certificate_bottom_m,route.domain_spacing_m,
            fluid.core().reservoir(basin).head(),8192,
            [&](double x,double y,double z,double& value) {
                return terrain.sample({x,y,z},terrain.revision,value);
            });
        std::cerr<<"DFL4R_SPLIT_SDF_AUDIT state="<<partition.state
                 <<" components="<<partition.components.size()
                 <<" wet_old_cells="<<partition.old_wet_cells
                 <<" sdf_probes="<<partition.sdf_probes<<"\n";
        for(const double y:{-0.75,-0.25,0.25,0.75,1.5}) {
            double solid=0;
            const bool known=terrain.sample({97.75,y,20.0},
                terrain.revision,solid);
            std::cerr<<"DFL4R_SPLIT_WALL_SDF y="<<y
                     <<" known="<<known<<" sdf="<<solid<<"\n";
        }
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
    // SDF CSG MIN then MAX of exactly the same 1.5m sphere is NOT a
    // geometric inverse: beyond the sculpted radius, positive distances
    // were truncated by construction. A +0.10m air slit survives the
    // player-visible undo, but the certified wet aperture requires
    // >0.16m positive clearance on endpoints and midpoint samples.
    // First require safe NON-merge for this actual pinched SDF throat.
    double pinched=0;
    assert(terrain.sample({96.375,-0.425,20.0},
                          terrain.revision,pinched));
    assert(pinched>0.0 &&pinched<0.16 &&
           "same-radius inverse CSG leaves an SDF-constricted throat");
    assert(fluid.detached_count()>0 &&
           "no autonomous merge through a physically uncertified slit");
    assert(fluid.core().ledger("hydro:water").exact());

    // Explicit ordinary gameplay: two more remove-only 1.5m strokes
    // physically widen BOTH remaining near-wall constrictions, one on
    // each side. They are fixed terrain edits, NEVER solver waypoints,
    // extra water, or a concession in the connectivity assertion.
    const std::array<WorldPoint,2> reopen_throat={{
        {96.8,wall_y,20.0},{98.6,wall_y,20.0}
    }};
    for(const auto& edit:reopen_throat) {
        if(fluid.detached_count()==0)break;
        carve(fluid,terrain,edit);
    }
    step(fluid,terrain,240);
    for(const auto& p:std::array<WorldPoint,2>{{
        {96.375,-0.425,20.0},{99.0,-0.425,20.0}}}) {
        double clearance=0;
        assert(terrain.sample(p,terrain.revision,clearance));
        assert(clearance>0.16 &&
               "positive SDF clearance MUST exist before wet merge");
    }
    if(fluid.detached_count())
        std::cerr<<"DFL4R_REJOIN_PENDING children="
                 <<fluid.detached_count()
                 <<" reason="<<fluid.merge_last_state()
                 <<" revision="<<terrain.revision
                 <<" ledger="<<fluid.core().ledger("hydro:water").exact()
                 <<"\n";
    assert(fluid.detached_count()==0 &&
           "post-edit physically connected lobes must merge autonomously");
    assert(fluid.core().ledger("hydro:water").exact());
    std::cout<<"DFL4R_SDF_REJOIN_SAME_OWNER_PASS\n";
}
