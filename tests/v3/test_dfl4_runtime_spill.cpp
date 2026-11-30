#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
#include <tuple>
#include <vector>
using namespace sandbox::fluids;
struct Terrain final:SdfAuthority {
    StaticRecipe recipe;
    std::vector<WorldPoint> carves;
    std::uint64_t revision=0;
    bool sample(WorldPoint p,std::uint64_t rev,double& sdf) override {
        if(rev!=revision)return false;
        const auto radius=std::hypot(p.x-recipe.center_x,p.z-recipe.center_z);
        sdf=(radius<recipe.radius-1.45 && p.y<recipe.head-0.08)?2.5:-2.5;
        for(const auto& c:carves)
            sdf=std::max(sdf,1.5-length(p-c));
        return true;
    }
    void carve(WorldPoint p){carves.push_back(p);++revision;}
};
static void step(FlowRuntime& flow,Terrain& terrain,int ticks=18){
    for(int i=0;i<ticks;++i){
        flow.step(50000000ULL,2,terrain,terrain.revision);
        flow.audit();
    }
}
static void brush(FlowRuntime& flow,Terrain& terrain,WorldPoint p){
    auto plan=flow.preflight(p,1.5,false,terrain.revision,terrain);
    if(!plan.allowed)
        std::cerr<<"DFL4_C_SPILL_BRUSH_REJECTED "<<plan.reason
                 <<" at "<<p.x<<","<<p.y<<","<<p.z<<"\\n";
    assert(plan.allowed);
    terrain.carve(p);
    flow.on_edit(plan,terrain.revision);
    step(flow,terrain);
}
static WorldPoint location(const Terrain& world,double radial,
                          double angle,double level,double side=0){
    const double ca=std::cos(angle),sa=std::sin(angle);
    return {world.recipe.center_x+radial*ca-side*sa,level,
            world.recipe.center_z+radial*sa+side*ca};
}
static void outlet(FlowRuntime& flow,Terrain& terrain,double angle){
    const double r=terrain.recipe.radius,h=terrain.recipe.head;
    for(int i=0;i<7;++i)
        brush(flow,terrain,location(terrain,r-1.8+0.85*i,
                                    angle,h-0.8-0.14*i));
    for(const double depth:{2.4,3.25,4.1})
        brush(flow,terrain,location(terrain,r+3,angle,h-depth));
    for(const double side:{-1.0,0.0,1.0})
        brush(flow,terrain,location(terrain,r+3,angle,h-3.3,side));
    step(flow,terrain,180);
}
static void carve_only_open_floor_retains_safe_spill_eligibility(){
    Route r;
    r.certified=true;
    r.domain_revision=7;
    r.domain_slices.push_back(DomainFootprint{});
    assert(eligible_existing_spill_owner(r));
    r.capacity_dirty=true;
    r.certificate_state="domain_unbounded_at_floor";
    assert(eligible_existing_spill_owner(r));
    // A newly opened corridor still needs an independent SDF route proof.
    // The retained C(h) is a conservative, previously certified capacity.
    r.capacity_shrink_pending=true;
    assert(!eligible_existing_spill_owner(r));
    r.capacity_shrink_pending=false;
    r.unavailable=true;
    assert(!eligible_existing_spill_owner(r));
    r.unavailable=false;
    r.certificate_state="receiver_no_floor";
    assert(!eligible_existing_spill_owner(r));
    r.certificate_state="domain_unbounded_at_floor";
    r.domain_revision=0;
    assert(!eligible_existing_spill_owner(r));
    r.domain_revision=7;
    r.domain_slices.clear();
    assert(!eligible_existing_spill_owner(r));
    std::cout<<"DFL4_C_SAFE_OLD_CAPACITY_SPILL_ADMISSION_PASS\\n";
}

int main(){
    carve_only_open_floor_retains_safe_spill_eligibility();
    Terrain terrain;
    FlowRuntime flow(terrain.recipe);
    flow.add_material({"hydro:water",1000,1});
    flow.set_domain_survey_mode(true);
    constexpr double a0=0.0,a1=0.31;
    const auto lake=terrain.recipe.reservoir_id(
        terrain.recipe.center_x,terrain.recipe.center_z);
    outlet(flow,terrain,a0);
    assert(flow.outlet_count(lake)==1 && flow.routes().at(lake).certified);
    const Id first=flow.routes().at(lake).id;
    outlet(flow,terrain,a1);
    assert(flow.outlet_count(lake)==2);
    Id second;
    for(const auto& [key,r]:flow.routes()){
        (void)key;
        if(r.source==lake && r.id!=first)second=r.id;
    }
    assert(!second.empty());
    flow.set_gate(second,false); // leave downstream reservoir mostly empty
    step(flow,terrain,400);
    const auto& source=flow.routes().at(lake);
    const auto& target=flow.routes().at(second==first?lake:
        [&]()->Id{
            for(const auto& [k,r]:flow.routes())
                if(r.id==second)return k;
            return Id{};
        }());
    assert(source.certified && target.certified);
    const auto& src=flow.core().reservoir(
        flow.core().link(first).portal.destination);
    const auto& dst=flow.core().reservoir(
        flow.core().link(second).portal.destination);
    std::cerr<<"DFL4_C_SPILL_BEFORE src_head="<<src.head()
             <<" dst_head="<<dst.head()<<" src_position=("
             <<source.receiver.x<<","<<source.receiver.y<<","
             <<source.receiver.z<<") dst_position=("
             <<target.receiver.x<<","<<target.receiver.y<<","
             <<target.receiver.z<<")\\n";
    // Keep the normal 1.5 m brush. No hidden synthetic passage or solver
    // teleport: the same SDF authority receives each committed excavation.
    const auto p=source.receiver,q=target.receiver;
    for(int i=1;i<7;++i){
        const double alpha=static_cast<double>(i)/7.0;
        brush(flow,terrain,{p.x+(q.x-p.x)*alpha,
              terrain.recipe.head-3.3,p.z+(q.z-p.z)*alpha});
    }
    step(flow,terrain,450);
    std::size_t spilled=0;
    Litres transferred=0;
    for(const auto& [key,r]:flow.routes()){
        (void)key;
        if(!r.is_spill)continue;
        ++spilled;
        const auto& link=flow.core().link(r.id);
        transferred=checked_sum(transferred,link.lifetime_delivered);
        assert(link.portal.source!=link.portal.destination);
        assert(link.endpoint_certified);
    }
    // Record physical owner intersection after CSG. Equal integer ledger
    // does not by itself prove that two basin capacities do not double-own
    // the same certified SDF cells.
    const auto cells=[&](const Route& route){
        std::set<std::tuple<int,int,int>> quantized;
        for(const auto& layer:route.domain_slices){
            const double y=layer.head-route.domain_spacing_m*0.5;
            for(const auto& [x,z]:layer.centers_xz)
                quantized.insert({static_cast<int>(std::llround(x/0.75)),
                    static_cast<int>(std::llround(y/0.75)),
                    static_cast<int>(std::llround(z/0.75))});
        }
        return quantized;
    };
    const auto c0=cells(source),c1=cells(target);
    std::size_t shared=0;
    for(const auto& cell:c0)
        if(c1.contains(cell))++shared;
    std::cerr<<"DFL4_C_SPILL_PHYSICAL_OWNERS overlap="<<shared
             <<" first="<<c0.size()<<" second="<<c1.size()
             <<" capacity0="<<src.capacity.maximum()
             <<" capacity1="<<dst.capacity.maximum()
             <<" head0="<<src.head()<<" head1="<<dst.head()
             <<"\\n";
    assert(shared==0 && "two owners cannot double-claim the same certified wet SDF cells");
    std::cout<<"DFL4_C_GAMEPLAY_SDF_SPILL_ROUTE count="<<spilled
             <<" delivered="<<transferred
             <<" owner_litres="<<src.litres
             <<" ledger="<<flow.core().ledger("hydro:water").exact()
             <<"\\n";
    assert(spilled>0 && transferred>0);
    // A second independent lake outlet creates a third finite owner in
    // the same physical VoxelTools-authoritative world. Then normal 1.5m
    // wet-carve lowers the third basin and opens a corridor from the
    // second; the resulting graph must support A--B--C (successive
    // recipients), rather than only two parallel source-lake outlets.
    outlet(flow,terrain,0.62);
    assert(flow.outlet_count(lake)==3);
    Id third;
    for(const auto& [key,r]:flow.routes()) {
        (void)key;
        if(r.source==lake && !r.is_spill &&
           r.id!=first && r.id!=second)
            third=r.id;
    }
    assert(!third.empty());
    flow.set_gate(third,false);
    step(flow,terrain,180);
    const Route* third_route=nullptr;
    for(const auto& [key,r]:flow.routes()) {
        (void)key;
        if(r.id==third)third_route=&r;
    }
    assert(third_route && third_route->certified);
    const WorldPoint c=third_route->receiver;
    for(const double side:{-1.2,0.0,1.2})
        brush(flow,terrain,{c.x,c.y-2.25,c.z+side});
    step(flow,terrain,180);
    std::cerr<<"DFL4_C_SECOND_SUCCESSOR_HEADS b="
             <<flow.core().reservoir(
                   flow.core().link(second).portal.destination).head()
             <<" c="<<flow.core().reservoir(
                   flow.core().link(third).portal.destination).head()
             <<"\\n";
    for(int i=1;i<=8;++i) {
        const auto bridge_from=target.receiver;
        const double fraction=static_cast<double>(i)/9.0;
        const WorldPoint bridge_to=c;
        brush(flow,terrain,{
            bridge_from.x+(bridge_to.x-bridge_from.x)*fraction,
            terrain.recipe.head-3.3,
            bridge_from.z+(bridge_to.z-bridge_from.z)*fraction});
    }
    step(flow,terrain,450);
    std::set<std::pair<Id,Id>> pairs;
    Litres linked_litres=0;
    for(const auto& [key,r]:flow.routes()) {
        (void)key;
        if(!r.is_spill)continue;
        const auto& link=flow.core().link(r.id);
        pairs.insert({std::min(link.portal.source,link.portal.destination),
                      std::max(link.portal.source,link.portal.destination)});
        linked_litres=checked_sum(linked_litres,link.lifetime_delivered);
        assert(link.endpoint_certified);
    }
    const Id b_owner=flow.core().link(second).portal.destination;
    const Id c_owner=flow.core().link(third).portal.destination;
    assert(pairs.contains({std::min(b_owner,c_owner),
                           std::max(b_owner,c_owner)}));
    assert(pairs.size()>=2);
    const auto third_cells=cells(*third_route);
    for(const auto& cell:third_cells)
        assert(!c0.contains(cell) && !c1.contains(cell));
    const auto& final_source=flow.routes().at(lake);
    const auto& basin=flow.core().reservoir(
        flow.core().link(final_source.id).portal.destination);
    const auto& mesh=final_source.domain_surface_triangles;
    if(basin.litres>0) {
        assert(mesh.size()>=3 && mesh.size()%3==0);
        for(std::size_t i=0;i+2<mesh.size();i+=3) {
            const auto midpoint=(mesh[i]+mesh[i+1]+mesh[i+2])*(1.0/3.0);
            double value=0;
            assert(terrain.sample({midpoint.x,basin.head()-0.04,
                                   midpoint.z},terrain.revision,value));
            assert(value>0.16 &&
                   "wet SDF triangle must not cover solid rock");
        }
    }
    std::cout<<"DFL4_C_REAL_SUCCESSIVE_SPILLS_PASS owners=3 links="
             <<pairs.size()<<" delivered="<<linked_litres
             <<" third_capacity="<<flow.core().reservoir(c_owner).capacity.maximum()
             <<" mesh_triangles="<<mesh.size()/3
             <<" ledger="<<flow.core().ledger("hydro:water").exact()
             <<"\\n";
    flow.audit();
}
