#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
using namespace sandbox::rpl;

int main(){
    sandbox::fluids::StaticRecipe recipe;
    recipe.seed=12;
    ReservoirSystem world(recipe,{"hydro:water",1000,1},
                          {"hydro:lava",3000,15},128);
    auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        double floor=0;
        if(rev==8)floor=-0.40; // normal terrain excavation
        else if(rev==9)floor=-0.10; // subsequent normal solid addition
        else if(rev!=7)return std::nullopt;
        if(std::hypot(p.x,p.z)>3.1)return -1.0;
        return p.y-floor;
    };
    Opening inlet;
    inlet.id="edit:test_shore";inlet.source=world.primary_id();
    inlet.terrain_revision=7;
    inlet.throat={0,0.85,0};inlet.exit={0,0.85,0};
    inlet.outward={0,-1,0};inlet.sill_m=0.25;
    inlet.area_m2=0.09;inlet.max_lps=20;
    inlet.target_parcel_litres=3;inlet.wet_connection_certified=true;
    world.core().add_opening(inlet);
    const auto initial=world.step(0.05,7,sdf);
    assert(initial.ledger_exact);
    world.core().close_opening(inlet.id);
    bool formed=false;
    for(int i=0;i<160;++i){
        const auto q=world.step(0.05,7,sdf);
        assert(q.ledger_exact);
        if(!world.basins().empty()){formed=true;break;}
    }
    assert(formed && world.basins().size()==1);
    const Id id=world.basins().begin()->first;
    const Litres initial_litres=world.core().reservoir(id).litres;
    const auto initial_capacity=world.core().reservoir(id).capacity.maximum();
    const double initial_head=world.core().reservoir(id).head();
    const double initial_top=world.basins().at(id).geometry.top_m;
    assert(initial_litres>0);
    assert(world.core().parcels().empty());
    const auto rev7=world.remapped_basins();
    // Only a real revisioned known-free SDF expansion authorizes new space.
    world.on_edit({0,0.2,0},1.5,false,8,sdf);
    for(int t=0;t<80;++t){
        const auto q=world.step(0.05,8,sdf);
        assert(q.ledger_exact);
        if(world.remapped_basins()>rev7)break;
    }
    assert(world.remapped_basins()>rev7);
    assert(world.basins().size()==1);
    assert(world.core().reservoir(id).litres==initial_litres);
    assert(world.core().reservoir(id).terrain_revision==8);
    const Litres expanded_capacity=world.core().reservoir(id).capacity.maximum();
    const double expanded_head=world.core().reservoir(id).head();
    assert(world.basins().at(id).geometry.top_m>=initial_top-0.01);
    if(expanded_capacity<=initial_capacity){
        std::cerr<<"R14_EDIT_CAPACITY_DEBUG before="<<initial_capacity
                 <<" after="<<expanded_capacity
                 <<" bed="<<world.basins().at(id).r14_bed_m
                 <<" state="<<world.basins().at(id).r14_status
                 <<" headBefore="<<initial_head
                 <<" headAfter="<<expanded_head
                 <<" remaps="<<world.remapped_basins()<<"\\n";
    }
    assert(expanded_capacity>initial_capacity);
    assert(expanded_head<initial_head);
    const auto rev8=world.remapped_basins();
    // Known physical solid addition reduces capacity without losing a litre.
    world.on_edit({0,0.2,0},1.5,true,9,sdf);
    for(int t=0;t<80;++t){
        const auto q=world.step(0.05,9,sdf);
        assert(q.ledger_exact);
        if(world.remapped_basins()>rev8)break;
    }
    assert(world.remapped_basins()>rev8);
    assert(world.core().reservoir(id).litres==initial_litres);
    assert(world.core().reservoir(id).terrain_revision==9);
    assert(world.core().reservoir(id).capacity.maximum()<expanded_capacity);
    assert(world.core().reservoir(id).head()>expanded_head);
    assert(world.core().audit("hydro:water").exact());
    std::cout<<"RPL3_EDIT_CAPACITY_REMAP_PASS initial="
             <<initial_capacity<<" expanded="<<expanded_capacity
             <<" restored="<<world.core().reservoir(id).capacity.maximum()
             <<" litres="<<initial_litres<<"\n";
}
