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
int main(){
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
    flow.audit();
}
