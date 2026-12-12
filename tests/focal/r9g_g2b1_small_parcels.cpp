// G2b-1: actual integrated consolidation scheduler + real RPL0 debits.
// Synthetic pose/support/departure fixtures are NOT Native hydrology evidence.
#include "fluids/rpl2_basins.hpp"
#include <cmath>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <vector>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static void must(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
    static ReservoirSystem world(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        return ReservoirSystem(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
    }
    static std::optional<double> air(Vec3,std::uint64_t){return 10.0;}
    static void birth(ReservoirSystem& w,const Id& name,Litres litres,std::size_t n){
        Reservoir source;source.id=name;source.material="hydro:water";
        source.kind=ReservoirKind::FixedHead;source.boundary_head_m=10;
        source.terrain_revision=7;w.core_.add_reservoir(source);
        Opening o;o.id=name+":lip";o.source=name;o.throat={0,2,0};o.exit=o.throat;
        o.outward={1,0,0};o.sill_m=.5;o.area_m2=10;
        o.max_lps=20.0*static_cast<double>(litres);o.target_parcel_litres=litres;
        o.terrain_revision=7;o.wet_connection_certified=true;
        o.emission_witness.version=1;o.emission_witness.revision=7;
        o.emission_witness.throat=o.throat;o.emission_witness.outward=o.outward;
        o.emission_witness.end={1,2,0};o.emission_witness.direction=o.outward;
        o.emission_witness.tangent=o.outward;
        w.core_.add_opening(o);
        for(std::size_t i=0;i<n;++i){
            const auto q=w.core_.step(.05,7,air);
            must(q.parcels_spawned==1&&q.emitted_litres==litres,"fixture real debit");
        }
        w.core_.close_opening(o.id);
    }
    static auto& parcels(ReservoirSystem& w){
        return const_cast<std::vector<Parcel>&>(w.core_.parcels());
    }
    static auto& states(ReservoirSystem& w){
        return const_cast<std::map<std::uint64_t,MotionState>&>(w.motion_.states());
    }
    static void pose(ReservoirSystem& w){
        auto& p=parcels(w);
        for(std::size_t i=0;i<p.size();++i){
            const double r=equivalent_radius(p[i].litres);
            p[i].position_m={4.0*static_cast<double>(i/2)+.05*static_cast<double>(i%2),2,0};
            p[i].velocity_mps={.1,0,0};p[i].energy_head_m=3;
            p[i].half_axes_m={r,r,r};
            states(w)[p[i].id].supported=true;
            w.confirmed_departure_.insert(p[i].id);
        }
        must(w.core_.audit("hydro:water").exact(),"fixture ledger");
    }
    static std::size_t small(const ReservoirSystem& w){
        std::size_t n=0;for(const auto& p:w.core_.parcels())if(p.litres<=5)++n;
        return n;
    }
    static void setup(ReservoirSystem& w,std::size_t n){
        const std::size_t big=n>=512?180u:50u;
        birth(w,"big",1200,big);
        birth(w,"ordinary",20,2);
        birth(w,"small",5,n-big-2);
        pose(w);
    }
    static void pressure(std::size_t n){
        auto off=world(),on=world();setup(off,n);setup(on,n);on.configure_g2b(true);
        const auto water=on.core_.audit("hydro:water").parcels;
        const auto initial_small=small(on);
        Rpl2Report a,b;
        off.consolidate_local(7,air,a);on.consolidate_local(7,air,b);
        must(a.coalesced==0,"baseline saturation fixture");
        const std::size_t cap=n>=160?20u:6u;
        must(b.g2b_priority_turn&&b.g2b_small_pair_merges==cap&&b.coalesced==cap,
             "small-first did not release full bounded slots");
        must(b.coalesce_attempts<= (n>=160?88u:24u),"attempt budget");
        must(small(on)==initial_small-2*cap&&on.core_.parcels().size()==n-cap,
             "small cohort reduction");
        must(on.core_.audit("hydro:water").exact()&&
             on.core_.audit("hydro:water").parcels==water&&
             off.core_.audit("hydro:water").exact(),"conservation");
        // A regular lane follows even at low density (even-tick scheduler).
        // Its independent cursor starts at the original ordinary scan.
        Rpl2Report c;on.consolidate_local(7,air,c);
        must(!c.g2b_priority_turn&&c.g2b_volume_rejected>0,"ordinary lane / cheap volume filter");
        must(c.coalesce_attempts<= (n>=160?88u:24u),"ordinary attempt budget");
        bool ordinary_merged=false;
        for(const auto& p:on.core_.parcels()){
            if(p.source_opening=="ordinary:lip"&&p.litres==40)ordinary_merged=true;
            must(on.confirmed_departure_.contains(p.id),"live departure lost");
        }
        must(ordinary_merged&&on.core_.audit("hydro:water").exact()&&
             on.core_.audit("hydro:water").parcels==water,"ordinary fairness/mass");
        std::cout<<"G2B_PRESSURE parcels="<<n<<" baseline_attempts="<<a.coalesce_attempts
                 <<" baseline_merges="<<a.coalesced<<" priority_merges="<<b.coalesced
                 <<" small_before="<<initial_small<<" small_after="<<initial_small-2*cap
                 <<" ordinary_prefilter="<<c.g2b_volume_rejected<<"\n";
    }
    static void guard(int mode){
        auto w=world();birth(w,"tiny",5,2);pose(w);w.configure_g2b(true);
        auto& p=parcels(w);const auto first=p[0].id,second=p[1].id;
        switch(mode){
            case 0:p[1].relay_hops=1;break;
            case 1:p[1].relay_origin_opening="other";break;
            case 2:p[1].relay_origin_owner="other";break;
            case 3:p[1].emission_witness.end.x+=.1;break;
            case 4:w.confirmed_departure_.erase(second);break;
            case 5:p[1].terrain_revision=8;break;
            case 6:states(w)[first].split_lineage_id=77;states(w)[second].split_lineage_id=77;
                states(w)[first].split_reference_position=p[0].position_m;
                states(w)[second].split_reference_position=p[1].position_m;break;
            case 7:p[1].emission_witness.revision=6;break;
            case 8:p[1].emission_witness.adaptive=true;break;
            default:break;
        }
        std::size_t reads=0;
        const auto known=[&](Vec3,std::uint64_t)->std::optional<double>{++reads;return 10.;};
        Rpl2Report r;w.consolidate_local(7,known,r);
        must(r.coalesced==0&&p.size()==2&&w.core_.audit("hydro:water").exact(),
             "guard allowed incompatible merge");
        must(reads==0,"incompatible pair consumed SDF");
        if(mode!=6)must(r.g2b_provenance_rejected==1&&r.coalesce_attempts==0,
                        "provenance prefilter missing");
        else must(r.coalesce_attempts==1,"split lineage original guard not reached");
    }
    static void retry(){
        auto w=world();birth(w,"tiny",5,2);pose(w);w.configure_g2b(true);
        const auto first=parcels(w)[0].id,second=parcels(w)[1].id;
        Rpl2Report a,b,c;
        w.consolidate_local(7,[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;},a);
        w.consolidate_local(7,[](Vec3,std::uint64_t)->std::optional<double>{return -1.;},b);
        must(!a.coalesced&&!b.coalesced&&parcels(w).size()==2,"unknown/solid authorized merge");
        w.consolidate_local(7,air,c);
        must(c.coalesced==1&&parcels(w).size()==1,"retry starved");
        w.configure_g2b(true,true);
        // Unit-check the same profile accumulator used at the end of
        // every real integrated step, including its exact cohort units.
        ReservoirSystem::G2bProfile profile;
        profile.observe(c,w.core_.parcels(),w.motion_,w.confirmed_departure_,7,true);
        must(profile.ticks==1&&profile.scheduled==1&&profile.priority_turns==1&&
             profile.parcel_ticks==1&&profile.small_ticks==0&&profile.medium_ticks==1&&
             profile.medium_litre_ticks==10&&profile.merges==1&&profile.small_pair_merges==1&&
             profile.attempts==1&&profile.direct_births==0,"G2b profile accounting");
        const auto& p=parcels(w).front();
        const auto v=4*pi*p.half_axes_m.x*p.half_axes_m.y*p.half_axes_m.z/3;
        must(p.id==first&&p.litres==10&&std::abs(v-.01)<1e-12&&
             std::abs(p.velocity_mps.x-.1)<1e-12&&p.energy_head_m<=3+1e-9&&
             p.emission_witness.version==1&&p.terrain_revision==7&&
             w.confirmed_departure_.contains(first)&&!w.confirmed_departure_.contains(second)&&
             w.core_.audit("hydro:water").exact(),"merge owner/volume/head/receipt");
        std::cout<<"G2B_ADVERSARIAL_RETRY_PASS\n";
    }
};
}
int main(){
    for(std::size_t n:{64u,128u,512u})G21RuntimeFixture::pressure(n);
    for(int mode=0;mode<=8;++mode)G21RuntimeFixture::guard(mode);
    G21RuntimeFixture::retry();
    std::cout<<"R9G_G2B1_CORE_SCHEDULER_PASS native_runtime=NOT_TESTED\n";
}
