#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
using namespace sandbox::rpl;
int main(int argc,char** argv){
    const double retention=argc>1?std::atof(argv[1]):2.0;
    const bool motion_only=argc>2&&std::string(argv[2])=="motion";
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
    model.configure_retention({retention,0.05});
    MotionCore motion(model.core());motion.enable_stream_growth();
    motion.configure_retention({retention,0.05});
    std::size_t probes=0;
    // Same bounded depression, shallow rim and downstream lower exterior
    // as the G20.2 real-demand test. Two ordinary physical emitters.
    auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        ++probes;if(rev!=7)return std::nullopt;
        const double radius=std::hypot(p.x,p.z);
        const double floor=radius<0.9?0.0:radius<1.8?0.065:-0.35;
        return p.y-floor;
    };
    auto inlet=[&](const Id& id,double x,double z,double rate){
        Opening o;o.id=id;o.source=model.primary_id();o.terrain_revision=7;
        o.throat={x,0.85,z};o.exit=o.throat;o.outward={0,-1,0};
        o.sill_m=0.25;o.area_m2=0.4;o.max_lps=rate;o.target_parcel_litres=8;
        o.wet_connection_certified=true;model.core().add_opening(o);return o;
    };
    const auto a=inlet("compare:a",-0.4,0,80),b=inlet("compare:b",0.4,0,20);
    std::size_t motion_queries=0,motion_hits=0,peak_parcels=0,parcel_ticks=0;
    Litres absorbed=0,peak_mobile=0,blocked=0;
    double motion_ms=0,absorber_ms=0,consolidate_ms=0,total_ms=0;
    for(int tick=0;tick<1400;++tick){
        if(tick==1000){model.core().close_opening(a.id);model.core().close_opening(b.id);}
        const auto start=std::chrono::steady_clock::now();
        if(motion_only){
            const auto q=motion.step(0.05,7,sdf);
            motion_queries+=q.sdf_queries;motion_hits+=q.sdf_cache_hits;
            motion_ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        }else{
            const auto q=model.step(0.05,7,sdf);
            assert(q.ledger_exact);
            motion_queries+=q.motion.sdf_queries;motion_hits+=q.motion.sdf_cache_hits;
            motion_ms+=q.motion_ms;absorber_ms+=q.absorber_ms;consolidate_ms+=q.consolidate_ms;
            absorbed=add_exact(absorbed,q.absorbed_litres);
        }
        total_ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        const auto audit=model.core().audit("hydro:water");assert(audit.exact());
        peak_mobile=std::max(peak_mobile,audit.parcels);
        peak_parcels=std::max(peak_parcels,model.core().parcels().size());
        parcel_ticks+=model.core().parcels().size();
    }
    const auto& states=motion_only?motion.states():model.motion().states();
    double sum_x=0,sum_y=0,sum_z=0;
    for(const auto& p:model.core().parcels()){
        sum_x+=p.position_m.x*p.litres;sum_y+=p.position_m.y*p.litres;sum_z+=p.position_m.z*p.litres;
        const auto it=states.find(p.id);
        if(it!=states.end()&&it->second.blocked_contact_ticks>=100)blocked=add_exact(blocked,p.litres);
    }
    Litres stored=0;
    for(const auto& [id,basin]:model.basins()){(void)basin;stored=add_exact(stored,model.core().reservoir(id).litres);}
    std::cout<<"G20_INTEGRATED_COMPARE mode="<<(motion_only?"motion":"integrated")
        <<" retention="<<retention<<" ticks=1400 probes="<<probes
        <<" motion_queries="<<motion_queries<<" motion_hits="<<motion_hits
        <<" motion_ms="<<motion_ms<<" absorber_ms="<<absorber_ms
        <<" consolidate_ms="<<consolidate_ms<<" total_ms="<<total_ms
        <<" stored="<<stored<<" absorbed="<<absorbed
        <<" mobile="<<model.core().audit("hydro:water").parcels<<" peak_mobile="<<peak_mobile
        <<" blocked="<<blocked<<" peak_parcels="<<peak_parcels<<" parcel_ticks="<<parcel_ticks
        <<" basins="<<model.basins().size()<<" sum_xyz="<<sum_x<<":"<<sum_y<<":"<<sum_z
        <<" ledger=exact\n";
}
