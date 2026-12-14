#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static constexpr std::uint64_t rev=37;
    static constexpr Litres initial=2500;
    static constexpr const char* mouth="C:overflow:0:g:2";
    static auto sdf(int mode=0){
        return [mode](Vec3 p,std::uint64_t r)->std::optional<double>{
            if(r!=rev||(mode==1&&p.x>.83))return std::nullopt;
            if(mode==2&&p.x>.83)return -0.02;
            // Conservative 135mm ceiling on SDF. Core rejects a swept
            // 2L birth but accepts 1L, and Motion can grow it to 2L.
            return std::min({.135,p.y+.1,2.-p.y,.6-std::abs(p.z)});
        };
    }
    static void setup(ReservoirSystem& w,bool exterior=false,bool adaptive=false,
                      bool stale=false,int rate=40){
        Basin b;b.id="C";b.anchor={0,0,0};b.bottom_m=0;b.revision=rev;b.spacing_m=.375;
        b.g20.initialized=true;b.g20.refined=true;b.geometry.state="r14_spill_bounded";
        auto& g=b.geometry;g.bottom_m=0;g.top_m=1.2;g.spill_head_m=.4;
        g.physical_sill=true;g.capacity={{0,0},{.4,1000},{1.2,3000}};
        for(double y:{.4,.8,1.2}){
            sandbox::fluids::DomainFootprint layer;layer.head=y;
            layer.centers_xz={{0,0},{.375,0}};g.slices.push_back(layer);
        }
        index_certified_basin(b);b.g21_full_storage_reserved=true;
        Reservoir owner;owner.id=b.id;owner.material="hydro:water";owner.terrain_revision=rev;
        owner.capacity=Capacity({{0,0},{.4,1000},{1.2,3000}});owner.litres=initial;
        w.core_.add_reservoir(owner);w.basins_.emplace(b.id,b);
        Opening o;o.id=mouth;o.source="C";o.kind=OpeningKind::Overflow;
        o.terrain_revision=rev;o.sill_m=.4;o.throat={exterior?.50:.20,.70,0};
        o.exit={exterior?.60:.30,.70,0};o.outward={1,0,0};o.area_m2=.04;
        o.weir_width_m=.5;o.max_lps=rate;o.target_parcel_litres=20;o.wet_connection_certified=true;
        std::vector<std::array<double,3>> chain;
        for(int i=0;i<=14;++i)chain.push_back({.30+.05*i,.70,0});
        w.next_emission_pose_=5;
        w.g21_set_published_particle_direction(o,chain);
        if(exterior)o.emission_witness.version=6;
        o.emission_witness.adaptive=adaptive;
        if(stale)o.emission_witness.revision=rev-1;
        w.core_.add_opening(o);w.basins_.at("C").outlets.push_back(o.id);
        w.spill_outlet_paths_[o.id]=chain;
        w.g21_update_owner_index("C");
        assert(w.core_.opening(mouth).geometry.particle_route_certified);
    }
    static Litres internal(const ReservoirSystem& w){
        const auto& a=w.r14_internal_mouth_litres();
        const auto it=a.find(mouth);return it==a.end()?0:it->second;
    }
    static void ledger(const ReservoirSystem& w){
        assert(w.core_.audit("hydro:water").exact()&&w.core_.audit("hydro:lava").exact());
    }
    static void pose5(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        setup(w);
        const auto air=sdf();
        const auto o=w.core_.opening(mouth).geometry;
        const auto p=Core::preview_birth(o,1,w.core_.reservoir("C").head(),rev);
        assert(w.core_.probe_minimum_birth(o,rev,air)==GeometryState::Free);
        assert(w.g21_birth_overlaps_wet(w.basins_.at("C"),p,w.core_.reservoir("C").head()));
        const auto first=w.step(.05,rev,air);ledger(w);
#ifdef RF_FIX0_BASELINE
        assert(first.motion.emission.parcels_spawned==1&&first.motion.emission.stream_grown_litres==1);
        assert(first.motion.emission.emitted_litres==2&&internal(w)==2&&w.core_.parcels().empty());
        for(int i=1;i<40;++i){
            const auto q=w.step(.05,rev,air);ledger(w);
            assert(q.motion.emission.emitted_litres==2&&w.core_.parcels().empty());
        }
        assert(internal(w)==80&&w.core_.opening(mouth).emitted_litres==80&&
               w.core_.reservoir("C").litres==initial);
        std::cout<<"RF_FIX0_BASELINE_REPRO births=40 grew_L=40 internal_L=80 ledger=1\n";
#else
        assert(first.motion.emission.emitted_litres==0&&w.core_.parcels().empty());
        assert(w.core_.reservoir("C").litres==initial&&internal(w)==0);
        assert(w.core_.opening(mouth).seal_reason=="RF_FIX0_INTERNAL_BIRTH");
        // Same revision, same domain, same path: recovery must be through
        // the existing bounded adaptive recertification, not teleportation.
        w.g21_refresh_adaptive_emission(rev,air);
        const auto recovered=w.core_.opening(mouth).geometry;
        assert(recovered.emission_witness.version!=o.emission_witness.version&&
               recovered.emission_witness.adaptive&&recovered.sill_m==o.sill_m);
        assert(recovered.target_parcel_litres==20&&recovered.area_m2==o.area_m2);
        Litres emitted=0;
        for(int i=0;i<40;++i){
            const auto q=w.step(.05,rev,air);ledger(w);
            emitted+=q.motion.emission.emitted_litres;
            assert(internal(w)==0);
        }
        assert(emitted>0);
        std::cout<<"RF_FIX0_CORRECTED_POSE5_PASS old_L=0 internal_L=0 recovered_L="<<emitted<<" ledger=1\n";
#endif
    }
#ifndef RF_FIX0_BASELINE
    static void exterior(int rate,bool adaptive){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        setup(w,true,adaptive,false,rate);
        const auto q=w.step(.05,rev,sdf());ledger(w);
        assert(q.motion.emission.emitted_litres>0&&q.motion.emission.parcels_spawned==1);
        assert(internal(w)==0&&w.core_.reservoir("C").litres<initial);
        if(rate==20)assert(q.motion.emission.emitted_litres==1);
        if(rate==40)assert(q.motion.emission.emitted_litres==2&&q.motion.emission.stream_grown_litres==1);
        std::cout<<"RF_FIX0_EXTERIOR_PASS rate="<<rate<<" adaptive="<<adaptive
            <<" emitted_L="<<q.motion.emission.emitted_litres<<" grew_L="<<q.motion.emission.stream_grown_litres<<"\n";
    }
    static void refusal(int mode){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        setup(w,true,false,mode==3);
        const auto air=sdf(mode);
        const auto o=w.core_.opening(mouth).geometry;
        auto p=Core::preview_birth(o,1,w.core_.reservoir("C").head(),rev);
        p.material="hydro:water";
        std::map<Id,GeometryState> checks;
        const auto v=w.rf0_birth_verdict(p,rev,air,checks);
        assert(v==(mode==2?ReservoirSystem::RF0BirthVerdict::RouteSolid:ReservoirSystem::RF0BirthVerdict::Pending));
        const auto q=w.step(.05,rev,air);ledger(w);
        assert(q.motion.emission.emitted_litres==0&&w.core_.reservoir("C").litres==initial&&
               w.core_.parcels().empty()&&internal(w)==0);
        std::cout<<"RF_FIX0_REFUSAL_PASS mode="<<mode<<" debit=0\n";
    }
    static void growth_body(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        setup(w,true);
        const auto air=sdf();
        auto p=Core::preview_birth(w.core_.opening(mouth).geometry,1,
                                   w.core_.reservoir("C").head(),rev);
        p.material="hydro:water";
        std::map<Id,GeometryState> checks;
        assert(w.rf0_birth_verdict(p,rev,air,checks)==ReservoirSystem::RF0BirthVerdict::Allowed);
        // A larger merged body may enter the owner's occupied band even
        // if the new proposed one-litre body is exterior. The exact same
        // guard used by Motion grow must refuse the combined body.
        p.id=1;p.litres=8;p.half_axes_m={.20,.10,.10};
        assert(w.rf0_birth_verdict(p,rev,air,checks)==ReservoirSystem::RF0BirthVerdict::Internal);
        assert(w.core_.reservoir("C").litres==initial&&w.core_.parcels().empty());
        std::cout<<"RF_FIX0_COMBINED_BODY_REFUSAL_PASS\n";
    }
    static void existing_return(bool confirmed){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
        setup(w);
        // Install an already owned, historical mobile body via the old
        // low-level Motion entry (no new production bypass). This tests
        // safety absorption and the confirmed-return branch, not crossing
        // geometry; E3/E4 separately exercise physical downstream motion.
        const auto q=w.motion_.step(.05,rev,sdf());
        assert(q.emission.emitted_litres==2&&w.core_.parcels().size()==1);
        const auto id=w.core_.parcels().front().id;
        w.core_.close_opening(mouth);
        if(confirmed)w.confirmed_departure_.insert(id);
        const auto r=w.step(.05,rev,sdf());ledger(w);
        assert(r.absorbed_litres==2&&w.core_.parcels().empty()&&
               w.core_.reservoir("C").litres==initial);
        assert(internal(w)==(confirmed?0:2));
        if(confirmed)assert(w.received_from_outlet().at("C").at(mouth)==2);
        std::cout<<"RF_FIX0_EXISTING_RETURN_PASS confirmed="<<confirmed<<" retained_L=2\n";
    }
#endif
};
}
static void rf_fix0_cases(){
    std::cout<<std::unitbuf;G21RuntimeFixture::pose5();
#ifndef RF_FIX0_BASELINE
    for(bool adaptive:{false,true})for(int rate:{20,40,60})G21RuntimeFixture::exterior(rate,adaptive);
    for(int mode:{1,2,3})G21RuntimeFixture::refusal(mode);
    G21RuntimeFixture::growth_body();
    G21RuntimeFixture::existing_return(false);G21RuntimeFixture::existing_return(true);
    std::cout<<"RF_FIX0_FOCAL_PASS\n";
#endif
}

#ifndef RF_FIX0_EMBEDDED
int main(){rf_fix0_cases();}
#endif
