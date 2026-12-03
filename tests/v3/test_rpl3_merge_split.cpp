#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <map>
#include <optional>
using namespace sandbox::rpl;

static Opening lip(const ReservoirSystem& model,const Id& id,Vec3 p,
                   double area=0.09,Litres quantum=3){
    Opening o;
    o.id=id;o.source=model.primary_id();o.terrain_revision=7;
    o.throat=p;o.exit=p;o.outward={0,-1,0};
    o.sill_m=0.25;o.area_m2=area;o.coefficient=0.68;
    o.max_lps=20000;o.target_parcel_litres=quantum;
    o.wet_connection_certified=true;
    return o;
}
int main(){
    sandbox::fluids::StaticRecipe recipe;
    recipe.seed=12;
    ReservoirSystem world(recipe,{"hydro:water",1000,1},
                          {"hydro:lava",3000,15},128);
    auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev<7||rev>9)return std::nullopt;
        const bool left=std::hypot(p.x,p.z)<=3.10;
        const bool right=std::hypot(p.x-8.0,p.z)<=3.10;
        const bool excavated=(rev==8 && p.x>=2.65 && p.x<=5.35 &&
                              std::abs(p.z)<=1.25);
        if(!left&&!right&&!excavated)return -1.0;
        return p.y;
    };
    auto first=lip(world,"fixture:a",{0,0.85,0});
    auto second=lip(world,"fixture:b",{8,0.85,0});
    first.max_lps=20;second.max_lps=20;
    world.core().add_opening(first);
    world.core().add_opening(second);
    const auto q=world.step(0.05,7,sdf);
    assert(q.ledger_exact);
    world.core().close_opening(first.id);
    world.core().close_opening(second.id);
    for(int k=0;k<180 && world.basins().size()<2;++k){
        const auto r=world.step(0.05,7,sdf);
        assert(r.ledger_exact);
    }
    assert(world.basins().size()==2);
    Id left,right;
    for(const auto& [id,b]:world.basins()){
        if(b.anchor.x<4.0)left=id;else right=id;
        assert(world.core().reservoir(id).litres>0);
    }
    assert(!left.empty()&&!right.empty());
    // Artificial source injections only initialize two independent cold
    // owners for this focused topology unit test. No GPU flow approval is
    // inferred: physical transit is proved separately with normal brushes.
    auto fill_a=lip(world,"fixture:fill_a",{0,0.85,0},3.0,250);
    auto fill_b=lip(world,"fixture:fill_b",{8,0.85,0},3.0,250);
    world.core().add_opening(fill_a);
    world.core().add_opening(fill_b);
    // G20.2 initial capacity is intentionally shallow. Keep the old
    // 10kL-per-owner topology workload, but drive the real capacity
    // expansion before depositing further batches. No merge/split
    // assertion, target volume or geometric gate is relaxed.
    for(int k=0;k<800;++k){
        const auto configure=[&](Opening& inlet,const Id& id){
            const auto& owner=world.core().reservoir(id);
            const auto wanted=std::min<Litres>(
                std::max<Litres>(0,10000-owner.litres),
                owner.capacity.maximum()-owner.litres);
            if(wanted<=0){world.core().close_opening(inlet.id);return;}
            inlet.max_lps=std::min(20000.0,static_cast<double>(wanted)/0.05);
            world.core().recertify_opening(inlet);
        };
        configure(fill_a,left);configure(fill_b,right);
        const auto e=world.core().step(0.05,7,sdf);
        (void)e;
        assert(world.core().audit("hydro:water").exact());
        for(std::size_t i=0;i<world.core().parcels().size();){
            const auto p=world.core().parcels()[i];
            const Id recipient=p.source_opening==fill_a.id?left:right;
            const Litres transferred=world.core().absorb_at(i,recipient,p.litres);
            assert(transferred==p.litres);
        }
        world.core().close_opening(fill_a.id);world.core().close_opening(fill_b.id);
        assert(world.core().audit("hydro:water").exact());
        if(world.core().reservoir(left).litres>=10000 &&
           world.core().reservoir(right).litres>=10000)break;
        // A saturated owner requests its next measured C(h) in the
        // actual ReservoirSystem scheduler, not by assigning capacity.
        assert(world.step(0.05,7,sdf).ledger_exact);
    }
    assert(world.core().reservoir(left).litres>=10000 &&
           world.core().reservoir(right).litres>=10000);
    assert(world.core().parcels().empty());
    const Litres before=world.core().reservoir(left).litres+
                        world.core().reservoir(right).litres;
    assert(before>=16000);
    // This fixture proves the barrier is genuinely solid before the brush
    // and the bridge is known open after the revisioned excavation.
    assert(sdf({4,0.25,0},7).value()<0.0);
    assert(sdf({4,0.25,0},8).value()>0.16);
    const auto last_rev=world.remapped_basins();
    world.on_edit({4,0.25,0},1.5,false,8,sdf);
    for(int k=0;k<90 && world.basins().size()!=1;++k){
        const auto e=world.step(0.05,8,sdf);
        assert(e.ledger_exact);
    }
    if(world.basins().size()!=1){
        std::cerr<<"TOPOLOGY_MERGE_NOT_YET basins="<<world.basins().size()
                 <<" remapped="<<world.remapped_basins()
                 <<" reasons=";
        for(const auto& [reason,count]:world.survey_reasons())
            std::cerr<<reason<<":"<<count<<",";
        std::cerr<<"\\n";
        const auto& diagnostic_basin=world.basins().begin()->second;
        const auto sample=[&](double x,double y,double z,double& v){
            const auto read=sdf(Vec3{x,y,z},8);
            if(!read)return false;
            v=*read;return true;
        };
        auto no_inlet=[](double,double,double){return false;};
        for(int radius:{12,18}){
            const auto cert=sandbox::fluids::survey_local_domain(
                diagnostic_basin.anchor.x,diagnostic_basin.anchor.z,diagnostic_basin.bottom_m,
                diagnostic_basin.bottom_m+9.0,diagnostic_basin.spacing_m,radius,
                radius==12?4096u:8192u,sample,no_inlet,
                world.core().reservoir(diagnostic_basin.id).head());
            std::cerr<<"radius="<<radius<<" state="<<cert.state
                     <<" open="<<cert.open_boundary
                     <<" sill="<<cert.physical_sill
                     <<" certified="<<cert.certified()
                     <<" slices="<<cert.slices.size()
                     <<" probes="<<cert.sdf_probes<<"\\n";
        }
        for(const auto& [id,b]:world.basins())
            std::cerr<<"owner="<<id<<" anchor="<<b.anchor.x<<","
                     <<b.anchor.y<<","<<b.anchor.z
                     <<" bottom="<<b.bottom_m<<" head="
                     <<world.core().reservoir(id).head()
                     <<" litres="<<world.core().reservoir(id).litres
                     <<" capacity="<<world.core().reservoir(id).capacity.maximum()
                     <<" dirty="<<world.basin_dirty(id)<<"\\n";
    }
    assert(world.basins().size()==1);
    const Id surviving=world.basins().begin()->first;
    const Id retired=surviving==left?right:left;
    assert(world.core().reservoir(surviving).litres==before);
    assert(world.core().reservoir(retired).litres==0);
    assert(world.remapped_basins()>last_rev);
    const auto split_rev=world.remapped_basins();
    world.on_edit({4,0.25,0},1.5,true,9,sdf);
    for(int k=0;k<90 && world.basins().size()!=2;++k){
        const auto e=world.step(0.05,9,sdf);
        assert(e.ledger_exact);
    }
    if(world.basins().size()!=2){
        std::cerr<<"G20_SPLIT_NOT_READY remaps="<<world.remapped_basins()
                 <<" pending="<<world.pending_basins()<<" reasons=";
        for(const auto& [why,n]:world.survey_reasons())std::cerr<<why<<":"<<n<<",";
        std::cerr<<" cut="<<world.g20_last_cut().state
            <<" top="<<world.g20_last_cut().certified_top_m
            <<" litres="<<world.g20_last_cut().capacity_litres<<"\n";
    }
    assert(world.basins().size()==2);
    assert(world.remapped_basins()>split_rev);
    assert(world.core().reservoir(surviving).litres>0);
    assert(world.core().reservoir(retired).litres>0);
    assert(world.core().reservoir(surviving).litres+
           world.core().reservoir(retired).litres==before);
    assert(world.core().audit("hydro:water").exact());
    std::cout<<"RPL3_SDF_MERGE_SPLIT_PASS component_litres="<<before
             <<" revision=9 distinct_reservoirs=2\n";
}
