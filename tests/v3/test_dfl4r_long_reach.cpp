#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::fluids;
// Independent known terrain: no registered recipient, navigation waypoint,
// or artificial terminal basin. The sloping rock supports the water.
struct LongSlope final:SdfAuthority {
    bool sample(WorldPoint p,std::uint64_t,double& sdf)override{
        if(p.x>45 && p.x<90 && std::abs(p.z-20)<40) {
            sdf=2.0;return true;
        }
        if(p.x>=90 && p.x<205 && std::abs(p.z-20)<4.0) {
            const double floor=4.2-0.04*(p.x-90.0);
            sdf=p.y-floor;return true;
        }
        sdf=-2.0;return true;
    }
};
int main(){
    StaticRecipe recipe;
    recipe.seed=20261130;
    FlowRuntime world(recipe);
    world.add_material({"hydro:water",1000.0,1.0});
    LongSlope terrain;
    const WorldPoint opening{92.0,4.65,20.0};
    auto edit=world.preflight(opening,6.0,false,0,terrain);
    assert(edit.allowed && edit.touches_water && edit.candidate);
    world.on_edit(edit,1);
    const auto source=recipe.reservoir_id(91,20);
    std::size_t continued=0;
    double farthest=0;
    bool first_wet=false;
    for(int i=0;i<3600;++i){
        auto frame=world.step(50000000ULL,24,terrain,1);
        world.audit();
        if(frame.admitted>0)first_wet=true;
        for(const auto& [id,r]:world.routes()){
            (void)id;
            if(r.reach_relay)++continued;
            for(const auto& p:r.points)
                farthest=std::max(farthest,p.x);
        }
        if(farthest>146.0)break;
    }
    assert(first_wet && "no causal water left the source");
    assert(farthest>137.0 &&
           "known 47m+ slope cannot terminate at a FIFO segment cap");
    std::size_t relays=0;
    for(const auto& [key,r]:world.routes()){
        (void)key;
        if(r.reach_relay)++relays;
        const auto& link=world.core().link(r.id);
        assert(link.segments.size()<=64);
        for(std::size_t i=1;i<r.points.size();++i){
            const auto a=r.points[i-1],b=r.points[i];
            const auto mid=(a+b)*0.5;
            double value=0;
            assert(terrain.sample(mid,1,value) &&value>0.16);
            if(std::abs(a.y-b.y)<0.001){
                double support=0;
                assert(terrain.sample({mid.x,mid.y-0.75,mid.z},
                       1,support));
                // The pristine source lake is a known wet *column*;
                // a horizontal inlet section inside it is supported by
                // already-owned water below, not by rock 0.75m below.
                const bool inside_owned_source=
                    mid.x<90.0 && mid.x>45.0 &&
                    std::abs(mid.z-20.0)<40.0 &&
                    mid.y<recipe.head;
                if(support>0.16 && !inside_owned_source)
                    std::cerr<<"DFL4R_UNSUPPORTED_EDGE x="<<mid.x
                             <<" y="<<mid.y<<" z="<<mid.z
                             <<" sdf="<<support
                             <<" route="<<r.id<<"\n";
                assert((support<=0.16 ||inside_owned_source) &&
                    "horizontal wet link has neither floor nor wet support");
            }
        }
    }
    assert(relays>0 && continued>0);
    assert(world.core().ledger("hydro:water").exact());
    assert(world.lake_volume(source)<recipe.capacity_litres(recipe.head));
    std::cout<<"DFL4R_LONG_GRAVITY_REACH_PASS metres="
             <<(farthest-90.0)<<" relays="<<relays
             <<" transferred="<<world.total_admitted()<<"\n";
}
