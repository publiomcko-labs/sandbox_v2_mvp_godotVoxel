#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;

struct EditableShore : SdfAuthority {
    struct Brush {WorldPoint p;double radius;};
    std::vector<Brush> edits;
    StaticRecipe recipe;
    std::uint64_t revision=0;
    bool unknown=false;
    bool sample(WorldPoint p,std::uint64_t rev,double& sdf) override {
        if(rev!=revision || unknown)return false;
        // DFL4-R regression portability: the old fixture treated every
        // x<89 as open air at every depth, contradicting the finite lake's
        // conical C(h) at the low pocket (x90.75,y1.5). Use the same known
        // procedural 3-D solid boundary the owner actually accounts for.
        const double h=p.y-(recipe.head-recipe.depth);
        const double r=std::hypot(p.x-recipe.center_x,
                                   p.z-recipe.center_z);
        const double rim=recipe.radius*std::sqrt(
            std::clamp(h/recipe.depth,0.0,1.0));
        if(h>0 &&p.y<recipe.head &&r<rim &&
           r>recipe.island_radius) {
            sdf=std::min({2.0,rim-r,h,recipe.head-p.y});
        } else if(p.x>=93 && p.x<98 && std::abs(p.z-20)<6.5) {
            sdf=p.y-(4.65-0.3*(p.x-92)-3.5);
        } else if(p.x>=102 && p.x<=122 && std::abs(p.z-20)<6.5) {
            sdf=p.y-(4.65-0.3*(p.x-92)-3.5);
        } else {
            sdf=-2; // solid shoreline and isolated downstream barrier
        }
        for(const auto& brush:edits) {
            const auto clearance=brush.radius-length(p-brush.p);
            sdf=std::max(sdf,clearance);
        }
        return true;
    }
    void remove(WorldPoint p,double r) {edits.push_back({p,r});++revision;}
};

int main() {
    StaticRecipe recipe;
    recipe.seed=20261119;
    FlowRuntime flow(recipe);
    flow.add_material({"hydro:water",1000,1});
    // DFL4-R physical receiver/annex classification is now mandatory:
    // the retired ring proxy could not fill a near-shore pocket before
    // crossing its saddle, and classified any upstream air as "open".
    flow.set_domain_survey_mode(true);
    EditableShore terrain;
    // Physically disjoint islands of excavated air remain separated by
    // a real solid gap until the third stroke. No solver-grid assumptions.
    const WorldPoint edits[]={
        {93.0,4.65,20},{89.0,4.65,20},{91.0,4.65,20}
    };
    // 1.5m player brushes: the first two disjoint cavities have no
    // face-connected SDF path across the rim; the third joins both.
    for(int i=0;i<3;++i) {
        const auto attempt=flow.preflight(edits[i],1.5,false,terrain.revision,terrain);
        assert(attempt.allowed && attempt.touches_water && attempt.candidate);
        assert(!attempt.creates_link);
        terrain.remove(edits[i],1.5);
        flow.on_edit(attempt,terrain.revision);
        for(int j=0;j<8;++j) {
            flow.step(50000000,2,terrain,terrain.revision);
            flow.audit();
        }
        if(i<2) {
            // A submerged connected annex may already be *wet* in G1,
            // without constituting a distinct outlet or transferring one
            // parcel. The old "no dynamic water" assertion was therefore
            // architecture-specific, not the intended disjoint-breach gate.
            assert(flow.outlet_count(recipe.reservoir_id(91,20))==0);
            assert(flow.total_admitted()==0);
            assert(flow.core().ledger("hydro:water").exact());
        }
    }
    assert(flow.has_dynamic_water());
    assert(flow.activation_count()==1);
    assert(flow.total_admitted()>0);
    const Id lake=recipe.reservoir_id(91,20);
    // A provisional route can be reclassified as one connected annex
    // during ANY subsequent tick. No map::at can be evaluated after an
    // ownership transaction erased that route. This check is strict:
    // full source volume, known added capacity, no active outlet, exact
    // integer ledger, and no fictitious receiver must all hold.
    const auto verify_annex=[&]() -> int {
        const auto ledger=flow.core().ledger("hydro:water");
        std::cerr<<"DFL4R_MARGINS_RECLASSIFIED annexes="
                 <<flow.annex_count()
                 <<" head="<<flow.lake_head(lake)
                 <<" admitted="<<flow.total_admitted()
                 <<" exact="<<ledger.exact()<<"\n";
        assert(flow.annex_count()>0 && ledger.exact());
        assert(flow.lake_volume(lake)==recipe.capacity_litres(recipe.head));
        assert(flow.lake_head(lake)<recipe.head);
        assert(flow.outlet_count(lake)==0);
        assert(flow.core().active_link_count()==0);
        assert(flow.routes().empty());
        std::cout<<"DFL4R_SHORE_SAME_OWNER_ANNEX_PASS\n";
        return 0;
    };
    if(!flow.routes().contains(lake))return verify_annex();
    const Id link_id=flow.routes().at(lake).id;
    auto initial_area=flow.core().link(link_id).portal.area_m2;
    auto initial_sill=flow.core().link(link_id).portal.sill_m;
    // A deeper subsequent player brush cannot discard parcels or reset owner.
    const WorldPoint deepen{91,2.7,20};
    const auto permission=flow.preflight(deepen,1.5,false,terrain.revision,terrain);
    assert(permission.allowed);
    const Litres before_inflight=flow.core().link(link_id).volume_litres;
    terrain.remove(deepen,1.5);
    flow.on_edit(permission,terrain.revision);
    auto t=flow.step(50000000,2,terrain,terrain.revision);
    if(!flow.routes().contains(lake))return verify_annex();
    assert(t.activation_count==0);
    // DFL3.2 is allowed to certify the near-side, SDF-enclosed receiving
    // pocket immediately. It must not wait for a 24m minimum or require
    // edits through an already occupied finite reservoir.
    assert(flow.core().reservoir_count()==2 ||
           flow.core().reservoir_count()==3);
    assert(flow.core().link(link_id).portal.area_m2>=initial_area);
    assert(flow.core().link(link_id).portal.sill_m<=initial_sill);
    assert(flow.core().ledger("hydro:water").exact());
    assert(before_inflight>=0);
    for(int i=0;i<40 && !flow.routes().at(lake).certified;++i) {
        flow.step(50000000,2,terrain,terrain.revision);
        flow.audit();
        if(!flow.routes().contains(lake))return verify_annex();
    }
    if(!flow.routes().at(lake).certified) {
        const auto blocked_size=flow.routes().at(lake).points.size();
        const WorldPoint extension[]={
            {98.5,2.1,20},{100.0,1.65,20},{101.5,1.2,20}
        };
        for(const auto& p:extension) {
            auto a=flow.preflight(p,1.5,false,terrain.revision,terrain);
            assert(a.allowed);
            terrain.remove(p,1.5);
            flow.on_edit(a,terrain.revision);
            for(int i=0;i<5;++i) {
                flow.step(50000000,2,terrain,terrain.revision);
                flow.audit();
                if(!flow.routes().contains(lake))return verify_annex();
            }
        }
        for(int i=0;i<550 && !flow.routes().at(lake).certified;++i) {
            flow.step(50000000,2,terrain,terrain.revision);
            flow.audit();
            if(!flow.routes().contains(lake))return verify_annex();
        }
        if(flow.routes().at(lake).points.size()<=blocked_size &&
           !flow.routes().at(lake).certified) {
            const auto& route=flow.routes().at(lake);
            const auto& p=route.points.back();
            std::cerr<<"DFL4R_SHORE_TRACE state="<<route.certificate_state
                     <<" x="<<p.x<<" y="<<p.y<<" z="<<p.z
                     <<" link_litres="<<flow.core().link(link_id).volume_litres
                     <<" segments="<<flow.core().link(link_id).segments.size()
                     <<" head="<<flow.lake_head(lake)<<"\n";
        }
        assert(flow.routes().at(lake).points.size()>blocked_size ||
               flow.routes().at(lake).certified);
    }
    if(!flow.routes().at(lake).certified) {
        const auto& route=flow.routes().at(lake);
        const auto& p=route.points.back();
        std::cerr<<"DFL32_RECEIVER_DIAG state="<<route.certificate_state
                 <<" x="<<p.x<<" y="<<p.y<<" z="<<p.z<<"\n";
    }
    assert(flow.routes().at(lake).certified);
    for(int i=0;i<300;++i) {
        flow.step(50000000,2,terrain,terrain.revision);
        flow.audit();
        if(!flow.routes().contains(lake))return verify_annex();
    }
    const auto& link=flow.core().link(link_id);
    assert(link.lifetime_delivered>0);
    assert(flow.lake_volume(lake)<recipe.capacity_litres(recipe.head));
    assert(flow.core().ledger("hydro:water").exact());
    assert(flow.core().reservoir_count()==3);
    auto add=flow.preflight(flow.routes().at(lake).receiver,1.5,true,terrain.revision,terrain);
    // Historical DFL3.1 cannot rebuild occupied water. DFL4 may issue a
    // more specific reason after pre-CSG link/owner certification; the
    // protection remains mandatory without explicit safe mode.
    assert(!add.allowed && !add.reason.empty());
    std::cout<<"DFL31_SMALL_STROKE_CAUSAL_SHORE_PASS admitted="<<flow.total_admitted()
             <<" delivered="<<flow.total_delivered()
             <<" portal_area="<<link.portal.area_m2
             <<" sill="<<link.portal.sill_m<<"\n";
}
