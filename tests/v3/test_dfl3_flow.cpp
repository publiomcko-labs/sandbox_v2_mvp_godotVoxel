#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
struct Terrain : SdfAuthority {
    bool available=true;
    struct Carve {WorldPoint center;double radius;};
    std::vector<Carve> carves;
    void dig(WorldPoint center,double radius=1.5) {
        carves.push_back({center,radius});
    }
    bool sample(WorldPoint p,std::uint64_t,double& sdf) override {
        if(!available)return false;
        // A bounded, pre-carved lake exit and descending narrow trench.
        if(p.x<90 && p.x>45 && std::abs(p.z-20)<40) {
            sdf=1;
        } else if(p.x>=90 && p.x<=122 && std::abs(p.z-20)<6.5) {
            const double foot=4.65-0.3*(p.x-92);
            sdf=p.y-(foot-3.5);
        } else sdf=-2;
        for(const auto& brush:carves)
            sdf=std::max(sdf,brush.radius-length(p-brush.center));
        return true;
    }
};
int main() {
    StaticRecipe recipe; recipe.seed=20261119;
    FlowRuntime flow(recipe);
    flow.add_material({"hydro:water",1000,1});
    Terrain terrain;
    const WorldPoint edit{92.0,4.65,20.0};
    // DFL4-R supersedes the old blanket rejection of monotone source
    // excavation. The brush is allowed, but this read-only preflight
    // must neither debit mass nor synthesize a shoreline link.
    auto inside=flow.preflight({70.0,5.0,20},5.0,false,0,terrain);
    assert(inside.touches_water && inside.allowed &&
           !inside.candidate && !inside.has_topology_patch);
    assert(flow.core().reservoir_count()==0);
    assert(flow.total_admitted()==0);
    auto intent=flow.preflight(edit,6.0,false,0,terrain);
    assert(intent.touches_water && intent.allowed && intent.candidate && !intent.creates_link);
    const auto id=intent.breach.lake_id;
    flow.on_edit(intent,1);
    assert(!flow.has_dynamic_water()); // authorized before post-edit certification
    assert(flow.core().reservoir_count()==0);
    auto first=flow.step(50000000,1,terrain,1);
    assert(first.activation_count==1);
    assert(flow.core().reservoir_count()==2); // finite lake + unknown fixed-head endpoint
    assert(flow.core().active_link_count()==1);
    auto frame=first;
    assert(frame.admitted>0 && frame.delivered==0 && frame.in_flight>0);
    flow.audit();
    const auto l=flow.routes().at(id).id;
    assert(!flow.core().link(l).endpoint_certified);
    // The revisioned aperture is now a certified multi-cell path.
    // Its causal segments are created before downstream discovery.
    assert(flow.core().link(l).segments.size()>=1);
    // Even if acquisition becomes unknown, the first wet segment advances;
    // no fabricated destination or mass loss is permitted.
    terrain.available=false;
    for(int i=0;i<10;++i) {
        frame=flow.step(50000000,1,terrain,1);
        assert(frame.delivered==0);
        flow.audit();
    }
    assert(flow.routes().at(id).unavailable);
    terrain.available=true;
    // DFL4-R discovers no dry future path: each next edge waits until the
    // preceding edge owns water. This 30m fixture consequently needs a
    // longer physical travel horizon, without relaxing certification,
    // downstream delivery, edit-to-first-transfer or the exact ledger.
    for(int i=0;i<550 && !flow.routes().at(id).certified;++i) {
        frame=flow.step(50000000,1,terrain,1);
        flow.audit();
    }
    if(!flow.routes().at(id).certified) {
        const auto& route=flow.routes().at(id);
        const auto& end=route.points.back();
        std::cerr<<"DFL31_TRACE cannot_certify reason="<<route.certificate_state
                 <<" x="<<end.x<<" y="<<end.y<<" z="<<end.z
                 <<" blocked="<<route.blocked_revision
                 <<" probes="<<route.discovery_probes
                 <<" revision="<<route.revision<<"\n";
    }
    assert(flow.routes().at(id).certified);
    assert(flow.core().link(l).endpoint_certified);
    const auto bottom=flow.routes().at(id).receiver;
    const auto& receiving=flow.core().reservoir(flow.core().link(l).portal.destination);
    const auto lowest=receiving.capacity.points.front().head_m;
    double lower_sdf=0;
    assert(terrain.sample({bottom.x,lowest,bottom.z},1,lower_sdf));
    assert(lower_sdf>0.1); // receiving surface cannot start within terrain solid

    // Geometric termination, not a minimum distance or a solver-expected
    // coordinate: the downstream radius must be solid at receiving level.
    double closed_ahead=0;
    assert(terrain.sample({bottom.x+7.0,lowest+1.0,bottom.z},1,closed_ahead));
    assert(closed_ahead<=0.1);
    auto overlapping_add=flow.preflight(bottom,2.0,true,1,terrain);
    assert(overlapping_add.touches_water && !overlapping_add.allowed);
    auto overlapping_remove=flow.preflight(bottom,2.0,false,1,terrain);
    // DFL4-B: only removal is provably monotone in geometric capacity.
    // Adding occupied solid remains blocked until displacement is certified.
    assert(overlapping_remove.touches_water &&
           overlapping_remove.allowed && overlapping_remove.carving);
    auto far_solid=flow.preflight({170.0,30.0,20.0},1.0,true,1,terrain);
    assert(far_solid.allowed && !far_solid.touches_water);

    assert(flow.core().link(l).segments.size()>=4);
    assert(flow.core().ledger("hydro:water").exact());
    // The path now contains ~20 causal segments; allow every FIFO delay to elapse.
    for(int i=0;i<200;++i) {
        frame=flow.step(50000000,0,terrain,1);
        flow.audit();
    }
    assert(flow.core().link(l).lifetime_delivered>0);
    assert(flow.lake_head(id)<recipe.head);
    assert(flow.lake_volume(id)<recipe.capacity_litres(recipe.head));
    assert(flow.core().ledger("hydro:water").exact());
    // A second edit outside the already wet geometry cannot reinitialize
    // the same reservoir, so its initial litres remain uniquely owned.
    auto after=flow.preflight({99,3,20},4.0,false,1,terrain);
    assert(after.allowed);
    flow.on_edit(after,2);
    assert(flow.core().reservoir_count()==3);
    // Remove actual solid in a previously certified wet pocket. An
    // idempotent/monotone carve must NOT destroy the receiving owner, debit
    // a phantom reservoir or decrease its certified C(h).
    const auto receiver_id=flow.core().link(l).portal.destination;
    const auto capacity_before=flow.core().reservoir(receiver_id).capacity.maximum();
    const auto ledger_before=flow.core().ledger("hydro:water");
    auto wet_carve=flow.preflight(bottom,2.0,false,2,terrain);
    assert(wet_carve.allowed && wet_carve.carving);
    terrain.dig({bottom.x,bottom.y-1.5,bottom.z},2.0);
    flow.on_edit(wet_carve,3);
    for(int tick=0;tick<60;++tick) {
        flow.step(50000000,2,terrain,3);
        flow.audit();
    }
    assert(flow.core().reservoir(receiver_id).capacity.maximum()>=capacity_before);
    const auto ledger_after=flow.core().ledger("hydro:water");
    assert(ledger_after.initial==ledger_before.initial);
    assert(ledger_after.exact());
    std::cout<<"DFL4_B_WET_CARVE_LEDGER_PASS capacity_l="<<
        flow.core().reservoir(receiver_id).capacity.maximum()<<"\\n";
    std::cout<<"DFL3_INCREMENTAL_CAUSAL_SOURCE_RECEIVER_PASS admitted="<<flow.total_admitted()
             <<" delivered="<<flow.total_delivered()<<"\n";
}
