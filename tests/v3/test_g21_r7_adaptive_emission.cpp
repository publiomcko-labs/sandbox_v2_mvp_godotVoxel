#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static void run(bool blocked,bool unknown){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        Basin b;b.id="B";b.anchor={0,0,0};b.bottom_m=0;b.revision=7;b.spacing_m=.375;
        b.g20.initialized=true;b.g20.refined=true;b.geometry.state="r14_spill_bounded";
        auto& g=b.geometry;g.bottom_m=0;g.top_m=1.2;g.spill_head_m=.4;
        g.physical_sill=true;g.capacity={{0,0},{.4,1000},{1.2,3000}};
        for(double y:{.4,.8,1.2}){
            sandbox::fluids::DomainFootprint slice;slice.head=y;
            slice.centers_xz={{0,0},{.375,0}};g.slices.push_back(slice);
        }
        index_certified_basin(b);b.g21_full_storage_reserved=true;
        Reservoir owner;owner.id=b.id;owner.material="hydro:water";owner.terrain_revision=7;
        owner.capacity=Capacity({{0,0},{.4,1000},{1.2,3000}});owner.litres=2500;
        w.core_.add_reservoir(owner);w.basins_.emplace(b.id,b);
        auto& live=w.basins_.at("B");
        Opening o;o.id="B:mouth";o.source="B";o.kind=OpeningKind::Overflow;
        o.terrain_revision=7;o.sill_m=.4;o.throat={.20,.70,0};o.exit={.30,.70,0};
        o.outward={1,0,0};o.area_m2=.04;o.weir_width_m=.5;o.wet_connection_certified=true;
        std::vector<std::array<double,3>> path;
        for(int i=0;i<=14;++i)path.push_back({.30+.05*i,.70,0});
        w.g21_set_published_particle_direction(o,path);
        w.core_.add_opening(o);live.outlets.push_back(o.id);w.spill_outlet_paths_[o.id]=path;
        const auto old=Core::preview_birth(o,1,1.,7);
        assert(w.g21_birth_overlaps_wet(live,old,1.));
        w.r14_uncrossed_invalid_.insert(o.id);w.core_.close_opening(o.id,"INTERNAL_REABSORPTION");
        std::size_t probes=0;
        const auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            ++probes;
            if(rev!=7||(unknown&&p.x>.48))return std::nullopt;
            double d=std::min({p.y+.1,2.-p.y,.6-std::abs(p.z)});
            if(blocked)d=std::min(d,std::abs(p.x-.52)-.045);
            return d;
        };
        w.g21_refresh_adaptive_emission(7,sdf);
        const auto& now=w.core_.opening(o.id);
        if(blocked||unknown){
            assert(now.state==OutletState::Sealed&&w.r14_mouth_invalid(o.id));
            const auto before=probes;
            for(int i=1;i<20;++i){++w.tick_;w.g21_refresh_adaptive_emission(7,sdf);}
            assert(probes==before&&w.core_.parcels().empty());
        }else{
            assert(now.state==OutletState::Ready&&!w.r14_mouth_invalid(o.id));
            assert(now.geometry.sill_m==o.sill_m&&now.geometry.id==o.id&&
                now.geometry.emission_witness.adaptive&&
                now.geometry.emission_witness.version!=old.emission_witness.version);
            assert((now.geometry.exit-o.exit).norm()<=1.25);
            const auto p=Core::preview_birth(now.geometry,1,1.,7);
            assert(!w.g21_birth_overlaps_wet(live,p,1.)&&
                p.energy_head_m<=1.+1e-9&&old.emission_witness.throat.x==o.throat.x);
            Litres emitted=0;
            for(int i=0;i<30;++i){
                const auto r=w.motion_.step(.05,7,sdf,[&](const Parcel& q){
                    return !w.g21_birth_overlaps_wet(live,q,w.core_.reservoir("B").head());
                });
                emitted+=r.emission.emitted_litres;
                assert(w.core_.audit("hydro:water").exact());
            }
            assert(emitted>1);
            for(const auto& q:w.core_.parcels()){
                assert(q.emission_witness.version==now.geometry.emission_witness.version);
                assert(q.energy_head_m<=1.+1e-9);
            }
            std::cout<<"G21_R7_ADAPTIVE_EMISSION_PASS emitted="<<emitted
                <<" old_exit="<<o.exit.x<<" new_exit="<<now.geometry.exit.x
                <<" sill="<<now.geometry.sill_m<<" ledger=1\n";
        }
        assert(w.core_.audit("hydro:water").exact());
        std::cout<<"G21_R7_ADAPTIVE_CONTROL_PASS solid="<<blocked<<" unknown="<<unknown
            <<" probes="<<probes<<" ledger=1\n";
    }
};
}
int main(){G21RuntimeFixture::run(false,false);G21RuntimeFixture::run(true,false);
    G21RuntimeFixture::run(false,true);return 0;}
