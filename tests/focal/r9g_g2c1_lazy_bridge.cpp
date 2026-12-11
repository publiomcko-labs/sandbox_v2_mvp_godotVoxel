// G2c-1 differential: production coalesce_supported, synthetic owned parcels.
#include "fluids/rpl1_motion.hpp"
#include <cmath>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <vector>
using namespace sandbox::rpl;
static void must(bool v,const char* why){if(!v)throw std::runtime_error(why);}
static bool eq(Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static void same(const Core& a,const Core& b){
    const auto& x=a.parcels();const auto& y=b.parcels();
    must(x.size()==y.size(),"parcel count");
    for(std::size_t i=0;i<x.size();++i){
        const auto& p=x[i];const auto& q=y[i];
        must(p.id==q.id&&p.litres==q.litres&&p.material==q.material&&
             p.source_opening==q.source_opening&&p.terrain_revision==q.terrain_revision&&
             p.relay_origin_opening==q.relay_origin_opening&&
             p.relay_origin_owner==q.relay_origin_owner&&p.relay_hops==q.relay_hops&&
             p.emission_witness.version==q.emission_witness.version&&
             eq(p.position_m,q.position_m)&&eq(p.velocity_mps,q.velocity_mps)&&
             eq(p.half_axes_m,q.half_axes_m)&&eq(p.forward,q.forward)&&
             p.energy_head_m==q.energy_head_m,"physical parcel divergence");
    }
    const auto l=a.audit("hydro:water"),k=b.audit("hydro:water");
    must(l.exact()&&k.exact()&&l.initial==k.initial&&l.finite==k.finite&&
         l.parcels==k.parcels&&l.injected==k.injected&&l.drained==k.drained,"ledger divergence");
}
// Only the fixture changes pose/head after real RPL0 births. Never changes
// parcel IDs/litres, adds an artificial owner, or modifies production state APIs.
static void setup(Core& c,std::size_t count){
    c.add_material({"hydro:water",1000,1});
    Reservoir lake;lake.id="src";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{1,1000000},{2,2000000}});
    lake.litres=1600000;lake.terrain_revision=7;c.add_reservoir(lake);
    Opening o;o.id="lip";o.source="src";o.throat={0,1.25,0};o.exit=o.throat;
    o.outward={1,0,0};o.sill_m=.5;o.area_m2=.8;o.max_lps=8000;
    o.target_parcel_litres=100;o.terrain_revision=7;o.wet_connection_certified=true;
    c.add_opening(o);
    auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 10.0;};
    for(std::size_t i=0;i<count;++i){
        must(c.step(.05,7,air).parcels_spawned==1,"fixture birth");
    }
    c.close_opening("lip");
    auto& p=const_cast<std::vector<Parcel>&>(c.parcels());
    must(p.size()==count,"fixture count");
    for(std::size_t i=0;i<count;++i){
        must(p[i].litres==100,"fixture 100L");
        const double x=4.0*static_cast<double>(i/2)+.02*static_cast<double>(i%2);
        const double axis=std::sqrt(3.0*.1/(4.0*pi*.055));
        p[i].position_m={x,1.25,0};p[i].velocity_mps={0,0,0};
        p[i].half_axes_m={axis,.055,axis};p[i].energy_head_m=1.25;
    }
    must(c.audit("hydro:water").exact(),"fixture ledger");
}
static void run(std::size_t n){
    Core a(n,1),b(n,1);setup(a,n);setup(b,n);
    MotionCore off(a),on(b);on.enable_g2c_lazy_merge_bridge();
    off.enable_g2c_merge_profile(true);on.enable_g2c_merge_profile(true);
    std::uint64_t off_reads=0,on_reads=0;
    int geometry=0;
    auto sa=[&](Vec3,std::uint64_t)->std::optional<double>{
        ++off_reads;if(geometry==1)return std::nullopt;
        return geometry==2?-1.0:10.0;
    };
    auto sb=[&](Vec3,std::uint64_t)->std::optional<double>{
        ++on_reads;if(geometry==1)return std::nullopt;
        return geometry==2?-1.0:10.0;
    };
    for(int rep=0;rep<3;++rep){
        for(std::size_t i=0;i<n;i+=2){
            const auto first=a.parcels()[i].id,second=a.parcels()[i+1].id;
            must(!off.coalesce_supported(first,second,7,sa),"OFF impossible merge");
            must(!on.coalesce_supported(first,second,7,sb),"ON impossible merge");
        }
        same(a,b);
    }
    must(off_reads>0&&on_reads==0,"no redundant bridge saving");
    const auto& op=off.g2c_merge_profile();
    const auto& np=on.g2c_merge_profile();
    must(op.attempts==3*n/2&&np.attempts==op.attempts,"profile attempts");
    must(op.sdf_reads==off_reads&&op.bridge_reads==off_reads&&
         np.sdf_reads==0&&np.bridge_reads==0,"profile read counts");
    must(np.skips==np.attempts&&np.skipped_bridge_reads_upper==off_reads&&
         op.skips==0&&op.bridge_attempts==op.attempts&&
         np.bridge_attempts==0,"profile bridge counts");
    must(on.merge_rejects().at("g2c_bridge_skipped_no_eligible_shape")==3*n/2,"skip count");
    std::cout<<"G2C_WIDTH_ENERGY_BLOCK parcels="<<n<<" attempts="<<3*n/2
             <<" sdf_off="<<off_reads<<" sdf_on="<<on_reads<<'\n';
    // Same exact pair, current energy changed: no stale rejection survives.
    for(Core* c:{&a,&b}){
        auto& p=const_cast<std::vector<Parcel>&>(c->parcels());
        p[0].energy_head_m=2.0;p[1].energy_head_m=2.0;
    }
    const auto first=a.parcels()[0].id,second=a.parcels()[1].id;
    geometry=1;
    must(!off.coalesce_supported(first,second,7,sa)&&!on.coalesce_supported(first,second,7,sb),"UNKNOWN bridge accepted");same(a,b);
    geometry=2;
    must(!off.coalesce_supported(first,second,7,sa)&&!on.coalesce_supported(first,second,7,sb),"SOLID bridge accepted");same(a,b);
    geometry=0;
    must(!off.coalesce_supported(first,second,8,sa)&&!on.coalesce_supported(first,second,8,sb),"stale revision accepted");same(a,b);
    for(Core* c:{&a,&b}){
        auto& p=const_cast<std::vector<Parcel>&>(c->parcels());
        p[0].terrain_revision=8;p[1].terrain_revision=8;
    }
    must(off.coalesce_supported(first,second,8,sa)&&on.coalesce_supported(first,second,8,sb),"valid retry refused");same(a,b);
    must(a.parcels().size()==n-1,"merge did not release owner");
    must(op.accepted==1&&np.accepted==1&&op.sdf_reads==off_reads&&
         np.sdf_reads==on_reads,"profile retry counters");
    must(a.parcels()[0].litres==200,"merge volume");
    std::cout<<"G2C_RETRY_PASS parcels="<<n<<'\n';
}
int main(){
    for(std::size_t n:{2u,64u,128u,512u})run(n);
    std::cout<<"R9G_G2C1_LAZY_BRIDGE_CORE_PASS native_runtime=NOT_TESTED\n";
}
