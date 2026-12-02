#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
using namespace sandbox::rpl;

int main() {
    sandbox::fluids::StaticRecipe recipe;
    recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},
                          {"hydro:lava",3000,15},128);
    auto sealed=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        if(std::hypot(p.x,p.z)>3.1)return -1.0;
        return p.y;
    };
    Opening inlet;
    inlet.id="cold:focal";inlet.source=model.primary_id();
    inlet.terrain_revision=7;inlet.throat={0,0.85,0};
    inlet.exit={0,0.85,0};inlet.outward={0,-1,0};
    inlet.sill_m=0.25;inlet.area_m2=0.09;
    inlet.max_lps=20;inlet.target_parcel_litres=3;
    inlet.wet_connection_certified=true;
    model.core().add_opening(inlet);
    model.step(0.05,7,sealed);
    model.core().close_opening(inlet.id);
    bool formed=false;
    for(int t=0;t<160;++t){
        const auto q=model.step(0.05,7,sealed);
        assert(q.ledger_exact);
        if(!model.basins().empty()){formed=true;break;}
    }
    assert(formed && model.basins().size()==1);
    const Id cold=model.basins().begin()->first;
    assert(model.basins().begin()->second.outlets.empty());
    assert(model.core().reservoir(cold).litres>0);
    assert(model.core().parcels().empty());
    const Litres initial=model.core().reservoir(cold).litres;
    const double waterline=model.core().reservoir(cold).head();
    std::size_t samples=0;
    auto counted=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        ++samples;return sealed(p,rev);
    };
    for(int t=0;t<300;++t){
        const auto q=model.step(0.05,7,counted);
        assert(q.ledger_exact);
        assert(q.motion.reservoir_ticks==0);
        assert(q.surveyed==0 && q.absorbed==0 && q.formed==0);
        assert(q.motion.emission.parcels_spawned==0);
        assert(model.basins().size()==1 && model.core().parcels().empty());
        assert(model.core().reservoir(cold).litres==initial);
        assert(model.core().reservoir(cold).head()==waterline);
    }
    // 15 s of simulated rest: zero terrain probes or periodic surveys.
    assert(samples==0);
    std::cout<<"RPL3_COLD_REST_PASS ticks=300 per_owner_ticks=0 sdf=0"
             <<" surveys=0 litres="<<initial<<"\n";
}
