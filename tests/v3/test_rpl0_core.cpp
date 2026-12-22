#include "fluids/rpl0_core.hpp"
#include "fluids/rpl0_static_adapter.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
#include <set>
using namespace sandbox::rpl;

static Capacity curve(){return Capacity({{0,0},{1,1000},{2,2000},{3,3000}});}
static Reservoir reservoir(Id id,Litres v,bool ocean=false){
    Reservoir r;
    r.id=std::move(id);r.material="hydro:water";r.capacity=curve();
    r.litres=ocean?0:v;
    r.kind=ocean?ReservoirKind::FixedHead:ReservoirKind::Finite;
    r.boundary_head_m=2.5;
    r.terrain_revision=7;
    return r;
}
static Opening opening(Id id,Id source,Vec3 direction,
                       OpeningKind kind=OpeningKind::Orifice){
    Opening o;
    o.id=std::move(id);o.source=std::move(source);
    o.terrain_revision=7;o.kind=kind;
    o.throat={0,0.5,0};o.exit={0,0.5,0};
    o.outward=direction;o.sill_m=0.5;o.area_m2=0.5;
    o.coefficient=0.75;o.max_lps=5000;o.target_parcel_litres=10;
    o.wet_connection_certified=true;
    return o;
}
static auto air=[](Vec3,std::uint64_t revision)->std::optional<double>{
    if(revision!=7)return std::nullopt;
    return 100.0;
};
static void conserved(Core& core){
    assert(core.audit("hydro:water").exact());
}
static double shape_volume(const Parcel& p){
    return 4.0*pi*p.half_axes_m.x*p.half_axes_m.y*p.half_axes_m.z/3.0;
}
int main(){
    // SCOUT R1 hooks: a managed opening emits nothing; litres move only through
    // scout_debit/scout_credit and the RPL ledger stays exact.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        c.add_reservoir(reservoir("pond",100));
        c.add_opening(opening("east","lake",{1,0,0}));
        c.set_scout_managed("east",true);
        assert(c.scout_managed("east")&&c.scout_managed_count()==1);
        for(int i=0;i<20;++i){
            const auto s=c.step(0.05,7,air);
            assert(s.parcels_spawned==0&&s.emitted_litres==0);
        }
        assert(c.reservoir("lake").litres==2500&&c.parcels().empty());
        const Litres taken=c.scout_debit("lake",400,0.5);  // floor at the sill head
        assert(taken==400&&c.reservoir("lake").litres==2100);
        assert(c.scout_debit("lake",100000,2.0)<100000);   // never below the floor volume
        conserved(c);
        const Litres in=c.scout_credit("pond",5000);       // only up to capacity
        assert(in==2900&&c.reservoir("pond").litres==3000);
        conserved(c);
        // A parcel handed to the scout world leaves as `drained`; the ledger stays exact.
        c.set_scout_managed("east",false);
        const auto born=c.step(0.05,7,air);
        assert(born.parcels_spawned>0&&!c.parcels().empty());
        const Litres first=c.parcels().front().litres;
        c.set_scout_managed("east",true);
        assert(c.scout_source_managed("lake")&&!c.scout_source_managed("pond"));
        assert(c.scout_absorb_rest(0,"pond")==first);
        conserved(c);
        const auto inbox=c.scout_take_inbox();
        assert(inbox.size()==1&&inbox.at("pond")==first&&c.scout_take_inbox().empty());
        // Unmarking restores autonomous emission.
        c.set_scout_managed("east",false);
        const auto s=c.step(0.05,7,air);
        assert(s.parcels_spawned>0);
        conserved(c);
        std::cout<<"SCOUT_R1_CORE_HOOKS_PASS\n";
    }
    // Lateral opening: 3D initial velocity is normal-aligned.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        c.add_opening(opening("east","lake",{1,0,0}));
        const auto s=c.step(0.05,7,air);
        assert(s.parcels_spawned>0&&s.reservoir_ticks==0);
        assert(c.reservoir("lake").litres==2500-s.emitted_litres);
        for(const auto& p:c.parcels()){
            assert(p.velocity_mps.x>0&&p.velocity_mps.y==0&&p.velocity_mps.z==0);
            assert(p.position_m.x>0&&p.litres>0);
            assert(std::abs(shape_volume(p)-p.litres/1000.0)<1e-12);
        }
        conserved(c);
    }
    // Downward opening begins with a downward velocity, not a route.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        c.add_opening(opening("bottom","lake",{0,-1,0}));
        assert(c.step(0.05,7,air).parcels_spawned>0);
        assert(c.parcels().front().velocity_mps.y<0);
        assert(c.parcels().front().position_m.y<0.5);
        conserved(c);
    }
    // Physical crest blocks below sill and activates when recertified lower.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        auto weir=opening("crest","lake",{0,0,1},OpeningKind::Overflow);
        weir.sill_m=2.7;weir.weir_width_m=2;
        c.add_opening(weir);
        assert(c.step(0.05,7,air).emitted_litres==0);
        assert(c.active_openings()==0);
        assert(c.step(0.05,7,air).openings_checked==0);
        weir.sill_m=2.0;c.recertify_opening(weir);
        assert(c.step(0.05,7,air).emitted_litres>0);
        assert(c.parcels().front().velocity_mps.z>0);
        conserved(c);
    }
    // A physically identified receiving owner can rise after installation.
    // The same directional mouth must stop, remain cold, and resume on a
    // real head-change event without a periodic scan or reverse emission.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("upper",1800));
        c.add_reservoir(reservoir("lower",2200));
        c.add_reservoir(reservoir("sink",0));
        auto o=opening("directional","upper",{1,0,0},OpeningKind::Overflow);
        o.sill_m=1.0;o.downstream_owner="lower";
        c.add_opening(o);
        assert(c.step(.05,7,air).emitted_litres==0);
        assert(c.step(.05,7,air).openings_checked==0);
        // Upstream greater than downstream, but both above the crest:
        // no parcel may be born through the submerged directional mouth.
        assert(c.transfer_finite_owners("lower","sink",600,7)==600);
        assert(c.reservoir("upper").head()>c.reservoir("lower").head());
        assert(c.reservoir("lower").head()>o.sill_m);
        assert(c.step(.05,7,air).emitted_litres==0);
        assert(c.step(.05,7,air).openings_checked==0);
        assert(c.transfer_finite_owners("lower","sink",900,7)==900);
        assert(c.step(.05,7,air).emitted_litres>0);
        assert(c.transfer_finite_owners("sink","lower",1500,7)==1500);
        assert(c.step(.05,7,air).emitted_litres==0);
        conserved(c);
        c.merge_finite_owners("sink","lower",curve(),7);
        assert(c.step(.05,7,air).emitted_litres==0);
        conserved(c);
        std::cout<<"G21_OWNER_LIVE_HEAD PASS"<<std::endl;
    }
    // Independent outlets share scarce finite supply and never double-own.
    {
        Core c(200,200);
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",1050));
        auto a=opening("a","lake",{1,0,0});
        a.sill_m=1.0;a.max_lps=5000;
        auto b=opening("b","lake",{-1,0,0});
        b.sill_m=1.0;b.max_lps=5000;
        c.add_opening(a);c.add_opening(b);
        Litres total=0;
        std::set<Id> outlets;
        for(int n=0;n<20;++n){
            total=add_exact(total,c.step(0.05,7,air).emitted_litres);
            conserved(c);
        }
        for(const auto& p:c.parcels())outlets.insert(p.source_opening);
        assert(outlets.size()==2);
        assert(total==50&&c.reservoir("lake").litres==1000);
        assert(c.step(0.05,7,air).emitted_litres==0);
    }
    // Sealed rock, UNKNOWN, stale revision, explicit recovery.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        auto o=opening("gate","lake",{1,0,0});
        c.add_opening(o);
        auto solid=[](Vec3,std::uint64_t)->std::optional<double>{return -1;};
        assert(c.step(0.05,7,solid).emitted_litres==0);
        assert(c.opening("gate").state==OutletState::Sealed);
        assert(c.step(0.05,7,air).openings_checked==0);
        c.recertify_opening(o);
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        assert(c.step(0.05,7,unknown).emitted_litres==0);
        assert(c.opening("gate").state==OutletState::Unknown);
        c.recertify_opening(o);
        assert(c.step(0.05,8,air).emitted_litres==0);
        assert(c.opening("gate").state==OutletState::Unknown);
        c.recertify_opening(o);
        assert(c.step(0.05,7,air).emitted_litres>0);
        conserved(c);
    }
    // Spawn cannot overlap an interior known solid.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        c.add_opening(opening("blocked","lake",{1,0,0}));
        auto interior=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return p.x>0.11?-0.2:2.0;
        };
        assert(c.step(0.05,7,interior).emitted_litres==0);
        assert(c.parcels().empty());
        conserved(c);
    }
    // Entity budget limits minted mass and wakes on accounting intake.
    {
        Core c(1,1);
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        c.add_reservoir(reservoir("receiver",0));
        c.add_opening(opening("gate","lake",{1,0,0}));
        assert(c.step(0.05,7,air).parcels_spawned==1);
        assert(c.step(0.05,7,air).parcels_spawned==0);
        assert(c.opening("gate").state==OutletState::Budget);
        const Litres amount=c.parcels().front().litres;
        assert(c.absorb(c.parcels().front().id,"receiver"));
        assert(c.reservoir("receiver").litres==amount);
        conserved(c);
        assert(c.step(0.05,7,air).parcels_spawned==1);
        conserved(c);
    }
    // Fixed-head ocean injection is explicit, not a finite owner copy.
    {
        Core c(20,20);
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("sea",0,true));
        c.add_opening(opening("coast","sea",{0,0,-1}));
        const auto s=c.step(0.05,7,air);
        const auto l=c.audit("hydro:water");
        assert(s.emitted_litres>0&&l.initial==0&&l.injected==s.emitted_litres);
        assert(l.finite==0&&l.parcels==s.emitted_litres);
    }
    // Fractional sub-litre discharge accumulates across safe ticks.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        auto o=opening("tiny","lake",{1,0,0});
        o.max_lps=3;o.target_parcel_litres=1;
        c.add_opening(o);
        Litres got=0;
        for(int n=0;n<20;++n)got+=c.step(0.05,7,air).emitted_litres;
        assert(got==3);conserved(c);
    }
    // Static ED-DFL recipe can be reused without FIFO/transport core.
    {
        sandbox::fluids::StaticRecipe recipe;recipe.seed=11;
        Core c;
        c.add_material({"hydro:water"});
        auto lake=pristine_lake(recipe,recipe.center_x,recipe.center_z,
                                "hydro:water",7);
        assert(lake.litres==recipe.capacity_litres(recipe.head));
        assert(lake.id==recipe.reservoir_id(recipe.center_x,recipe.center_z));
        c.add_reservoir(std::move(lake));conserved(c);
        assert(c.step(0.05,7,air).openings_checked==0);
    }
    // Air endpoints separated by rock still form a blocked aperture.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("lake",2500));
        auto o=opening("cross_wall","lake",{1,0,0});
        o.throat={0,0.5,0};o.exit={0.5,0.5,0};
        c.add_opening(o);
        auto wall=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return p.x>0.19&&p.x<0.31?-1.0:1.0;
        };
        assert(c.step(0.05,7,wall).emitted_litres==0);
        assert(c.opening("cross_wall").state==OutletState::Sealed);
        conserved(c);
    }
    // SDF-certified topology merge conserves integer litres and preserves
    // historical outlet identity without continued source simulation.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_reservoir(reservoir("A",1300));
        c.add_reservoir(reservoir("B",650));
        auto historical=opening("B:old","B",{1,0,0});
        c.add_opening(historical);
        c.merge_finite_owners("A","B",curve(),9);
        assert(c.reservoir("A").litres==1950);
        assert(c.reservoir("B").litres==0);
        assert(c.opening("B:old").state==OutletState::Sealed);
        assert(c.reservoir("A").terrain_revision==9);
        assert(c.active_openings()==0);
        assert(c.step(0.05,9,air).reservoir_ticks==0);
        conserved(c);
        c.repartition_finite_owners("A","B",curve(),curve(),650,10);
        assert(c.reservoir("A").litres==1300);
        assert(c.reservoir("B").litres==650);
        assert(c.reservoir("A").terrain_revision==10);
        assert(c.reservoir("B").terrain_revision==10);
        assert(c.opening("B:old").state==OutletState::Sealed);
        for(int n=0;n<64;++n){
            const auto q=c.step(0.05,10,air);
            assert(q.reservoir_ticks==0&&q.parcels_spawned==0);
            conserved(c);
        }
    }
    // Mod material segregation survives refused accounting transfer.
    {
        Core c;
        c.add_material({"hydro:water"});
        c.add_material({"hydro:lava",3000,10});
        c.add_reservoir(reservoir("lake",2500));
        auto lava=reservoir("lava",0);lava.material="hydro:lava";
        c.add_reservoir(lava);
        c.add_opening(opening("gate","lake",{1,0,0}));
        assert(c.step(0.05,7,air).parcels_spawned>0);
        assert(!c.absorb(c.parcels().front().id,"lava"));
        assert(c.audit("hydro:lava").exact());
        conserved(c);
    }
    std::cout<<"RPL0_CORE_GCC_MSVC_FOCAL_PASS\n";
}
