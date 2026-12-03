#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
#include <optional>
using namespace sandbox::rpl;
int main(int argc,char** argv){
    assert(argc==2);
    const double seconds=std::stod(argv[1]);
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
    model.configure_retention({seconds,0.05});
    std::size_t probes=0,peak_parcels=0,parcel_ticks=0;
    Litres peak_mobile=0;
    auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        ++probes;if(rev!=7)return std::nullopt;
        if(std::hypot(p.x,p.z)>3.1)return -1.0;
        return p.y;
    };
    Opening inlet;inlet.id="compare:inlet";inlet.source=model.primary_id();
    inlet.terrain_revision=7;inlet.throat={0,0.85,0};inlet.exit=inlet.throat;
    inlet.outward={0,-1,0};inlet.sill_m=0.25;inlet.area_m2=0.09;
    inlet.max_lps=20;inlet.target_parcel_litres=3;inlet.wet_connection_certified=true;
    model.core().add_opening(inlet);
    int first_survey=-1,first_form=-1,first_absorb=-1;
    std::size_t first_survey_probes=0,form_probes=0,absorb_probes=0;
    double geometry_ms=0,formation_ms=0,step_ms=0;
    Litres absorbed=0;
    for(int i=0;i<640;++i){
        if(i==1||i==340)model.core().close_opening(inlet.id);
        if(i==240)model.core().recertify_opening(inlet);
        const auto before=probes;
        const auto start=std::chrono::steady_clock::now();
        const auto q=model.step(0.05,7,sdf);
        const double ms=std::chrono::duration<double,std::milli>(
            std::chrono::steady_clock::now()-start).count();
        step_ms+=ms;
        assert(q.ledger_exact);
        peak_parcels=std::max(peak_parcels,model.core().parcels().size());
        parcel_ticks+=model.core().parcels().size();
        peak_mobile=std::max(peak_mobile,model.core().audit("hydro:water").parcels);
        if(first_survey<0&&q.surveyed){first_survey=i;first_survey_probes=before;}
        if(first_form<0&&first_survey>=0)geometry_ms+=q.absorber_ms;
        if(first_form<0)formation_ms+=ms;
        if(first_form<0&&q.formed){first_form=i;form_probes=probes;}
        if(first_absorb<0&&q.absorbed_litres>0){first_absorb=i;absorb_probes=probes;}
        absorbed=add_exact(absorbed,q.absorbed_litres);
    }
    assert(model.core().audit("hydro:water").exact());
    assert(first_form>=0&&first_absorb>=0&&first_survey>=0);
    std::cout<<"G20_3_TIMER seconds="<<seconds<<" peak_parcels="<<peak_parcels
        <<" parcel_ticks="<<parcel_ticks<<" peak_mobile_litres="<<peak_mobile
        <<" first_survey_tick="<<first_survey
        <<" first_form_tick="<<first_form<<" first_absorb_tick="<<first_absorb
        <<" first_form_s="<<(first_form+1)*0.05
        <<" first_absorb_s="<<(first_absorb+1)*0.05
        <<" survey_to_form_s="<<(first_form-first_survey)*0.05
        <<" total_probes_to_form="<<form_probes
        <<" total_probes_to_absorb="<<absorb_probes
        <<" probes_during_formation="<<form_probes-first_survey_probes
        <<" formation_ms="<<formation_ms<<" absorber_ms_during_formation="<<geometry_ms
        <<" full_probes="<<probes<<" full_step_ms="<<step_ms
        <<" absorbed_litres="<<absorbed<<" basins="<<model.basins().size()
        <<" mobile_litres="<<model.core().audit("hydro:water").parcels<<"\n";
}
