#include "fluids/dfl3_flow.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
struct NaturalDepressions final:SdfAuthority {
    StaticRecipe recipe;
    WorldPoint opened;
    std::uint64_t revision=0;
    std::vector<WorldPoint> wet_brushes;
    std::vector<WorldPoint> constructed;
    // Actual CSG is ordered: a later carve must remove earlier solid.
    std::vector<std::pair<WorldPoint,bool>> edits;
    void build(WorldPoint p) {
        constructed.push_back(p);
        edits.push_back({p,true});
        ++revision;
    }
    void carve(WorldPoint p) {
        if(revision==0)opened=p;
        else {
            wet_brushes.push_back(p);
            edits.push_back({p,false});
        }
        ++revision;
    }
    bool sample(WorldPoint p,std::uint64_t rev,double& sdf)override{
        if(rev!=revision)return false;
        const double x=p.x,z=p.z,y=p.y;
        const double r=std::hypot(x-recipe.center_x,
                                  z-recipe.center_z);
        const double depth=y-(recipe.head-recipe.depth);
        const double radial=recipe.radius*std::sqrt(
            std::clamp(depth/recipe.depth,0.0,1.0));
        const double lake=std::min({radial-r,depth,recipe.head-y});
        sdf=r>=recipe.island_radius?lake:-2.5;
        const double side=std::abs(z-recipe.center_z);
        auto cavity=[&](double x0,double x1,double floor,
                         double half_width){
            const double value=std::min({
                x-x0,x1-x,half_width-side,y-floor,5.5-y});
            sdf=std::max(sdf,value);
        };
        // A single opened shore supplies a naturally downward channel.
        // The floor then drops into B, before a 2.1m rock sill gives
        // access to a second depression. No receiver is pre-registered.
        if(x>=90.5 && x<=95.2)
            cavity(90.5,95.2,
                4.0-0.65*(x-90.5),1.5);
        // Volumes overlap in free air above the sill. Sharing only a
        // mathematical SDF=0 boundary at x=100 was an unintended solid
        // sheet and turned the whole run into a closed G1 annex.
        if(x>=94.5 && x<=100.7)cavity(94.5,100.7,-1.0,3.0);
        if(x>=99.9 && x<=102.0)cavity(99.9,102.0,2.1,1.5);
        if(x>=101.2 && x<=119.0)cavity(101.2,119.0,-2.0,2.5);
        if(revision>0)sdf=std::max(sdf,1.5-length(p-opened));
        // Replay post-opening brushes in order, as VoxelTool performs
        // MAX on excavations and MIN on constructions. Grouping all
        // constructions last would make a subsequent carve unable to
        // reconnect physically isolated basins (a false merge failure).
        for(const auto& [center,solid]:edits) {
            if(solid)sdf=std::min(sdf,length(p-center)-1.5);
            else sdf=std::max(sdf,1.5-length(p-center));
        }
        return true;
    }
};
#ifndef DFL4R_NATURAL_FIXTURE_ONLY
int main(){
    NaturalDepressions terrain;
    terrain.recipe.seed=20261130;
    FlowRuntime world(terrain.recipe);
    world.add_material({"hydro:water",1000,1});
    world.set_domain_survey_mode(true);
    // Offset within shore enough for 0.75m quantized SDF midpoints
    // to have >0.16m clearance through the normal 1.5m brush.
    const WorldPoint brush{89.9,4.5,20.0};
    auto plan=world.preflight(brush,1.5,false,0,terrain);
    assert(plan.allowed &&plan.touches_water &&plan.candidate);
    terrain.opened=brush;terrain.revision=1;
    world.on_edit(plan,1);
    bool recipient=false,autonomous=false;
    const auto lake_id=terrain.recipe.reservoir_id(brush.x,brush.z);
    for(int t=0;t<3400;++t){
        const auto frame=world.step(50000000ULL,24,terrain,1);
        (void)frame;
        world.audit();
        for(const auto& [id,r]:world.routes()){
            (void)id;
            if(!r.is_spill &&r.certified)recipient=true;
            if(r.is_spill &&r.autonomous)autonomous=true;
        }
        if(autonomous &&t>50)break;
    }
    const auto ledger=world.core().ledger("hydro:water");
    std::cerr<<"DFL4R_NATURAL_SPILL_TRACE recipient="<<recipient
             <<" autonomous="<<autonomous<<" routes="
             <<world.routes().size()<<" opened="<<world.activation_count()
             <<" transferred="<<world.total_delivered()
             <<" admitted="<<world.total_admitted()
             <<" annex_count="<<world.annex_count()
             <<" annex_last="<<world.annex_last_state()
             <<" probes="<<world.annex_last_probes()
             <<" ledger="<<ledger.exact()<<"\n";
    for(const auto& opening:world.opening_diagnostics())
        std::cerr<<"DFL4R_NATURAL_APERTURE checks="<<opening.checks
                 <<" failed="<<opening.failed_at
                 <<" sdf="<<opening.sdf
                 <<" mask="<<opening.open_mask
                 <<" mouth=("<<opening.mouth.x<<","
                 <<opening.mouth.y<<","<<opening.mouth.z<<")\n";
    for(const auto& [id,r]:world.routes()){
        const auto end=r.points.back();
        std::cerr<<"DFL4R_NATURAL_ROUTE "<<id
                 <<" state="<<r.certificate_state
                 <<" cert="<<r.certified
                 <<" auto="<<r.autonomous
                 <<" end=("<<end.x<<","<<end.y<<","<<end.z<<")";
        if(r.certified){
            const auto& receiver=world.core().reservoir(
                world.core().link(r.id).portal.destination);
            std::cerr<<" head="<<receiver.head()
                     <<" litres="<<receiver.litres;
        }
        std::cerr<<"\n";
    }
    assert(ledger.exact() &&world.activation_count()>0);
    assert(recipient &&"the connected low depression must form B");
    assert(autonomous &&
           "B must overflow its natural rock sill without a second edit");
    assert(world.core().reservoir(lake_id).litres<
           terrain.recipe.capacity_litres(terrain.recipe.head));
    std::cout<<"DFL4R_NATURAL_SPILL_NO_SECOND_EDIT_PASS\n";
}
#endif // DFL4R_NATURAL_FIXTURE_ONLY
