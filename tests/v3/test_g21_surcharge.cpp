#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;

// Same explicit basin and fixed SDF in baseline and candidate. A narrow
// pair of low physical saddles, with higher banks on the remaining rim.
static auto terrain=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
    if(rev!=7)return std::nullopt;
    const double r=std::hypot(p.x,p.z);
    const double rim=std::abs(p.z)<0.6?0.065:1.25;
    const double floor=r<0.9?0.0:r<1.8?rim:-0.35;
    return p.y-floor;
};
#ifdef G21_CANDIDATE
static void certified_extension(){
    G20RuntimeCertificate progress;progress.allow_local_partition=false;
    RevisionCache cache(7);SurveyResult survey;
    for(int i=0;i<3500;++i){
        cache.next_frame(1800);
        survey=progress.tracked({0,0.025,0},nullptr,7,terrain,cache);
        if(survey.certified())break;
    }
    assert(survey.certified()&&survey.domain.physical_sill);
    auto cert=survey.domain;
    const auto old=cert;
    const double top=old.top_m;
    G21SurchargeWork work;
    auto unknown=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        return p.y>top+0.005?std::nullopt:terrain(p,rev);
    };
    cache.next_frame(1800);
    assert(!work.advance(cert,progress.geometry.closed.anchor,g20_horizontal_spacing,7,unknown,cache));
    assert(work.state=="PENDING_UNKNOWN");
    assert(cert.capacity.back().litres==old.capacity.back().litres);
    // The same proof resumes at the same revision without fake capacity.
    bool ready=false;
    for(int i=0;i<100&&!ready;++i){
        cache.next_frame(1800);
        ready=work.advance(cert,progress.geometry.closed.anchor,g20_horizontal_spacing,7,terrain,cache);
    }
    assert(ready);
    work.commit(cert);
    assert(r14_same_retained_prefix(old,cert)&&cert.physical_sill);
    assert(cert.spill_head_m==old.spill_head_m);
    assert(cert.spill_edges==old.spill_edges);
    assert(cert.top_m>top&&cert.capacity.back().litres>old.capacity.back().litres);
    const auto capacity=cert.capacity.back().litres;
    // A rock ceiling blocks every new column; do not count detached air
    // above it, and never commit a partially proved band.
    G21SurchargeWork blocked;RevisionCache new_cache(8);
    const double ceiling=cert.top_m+0.003;
    auto solid=[&](Vec3 p,std::uint64_t)->std::optional<double>{
        if(p.y>=ceiling&&p.y<ceiling+0.05)return -0.02;
        return std::abs(p.y-ceiling)+0.001;
    };
    for(int i=0;i<100&&!blocked.blocked;++i){
        new_cache.next_frame(1800);
        assert(!blocked.advance(cert,progress.geometry.closed.anchor,g20_horizontal_spacing,8,solid,new_cache));
    }
    assert(blocked.blocked&&cert.capacity.back().litres==capacity);
    std::cout<<"G21_CERTIFIED_SURCHARGE_PASS old="<<old.capacity.back().litres
             <<" new="<<capacity<<" old_top="<<top<<" new_top="<<cert.top_m
             <<" mouths="<<survey.candidates.size()<<"\n";
}
#endif

int main(){
#ifdef G21_CANDIDATE
    certified_extension();
#endif
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},512);
    Opening source;source.id="g21:inlet";source.source=model.primary_id();
    source.terrain_revision=7;source.throat={0,0.85,0};source.exit=source.throat;
    source.outward={0,-1,0};source.sill_m=0.25;
    source.area_m2=0.09;source.max_lps=20;source.target_parcel_litres=3;
    source.wet_connection_certified=true;
    model.core().add_opening(source);
    assert(model.step(0.05,7,terrain).ledger_exact);
    model.core().close_opening(source.id);
    for(int i=0;i<500&&model.basins().empty();++i)
        assert(model.step(0.05,7,terrain).ledger_exact);
    assert(!model.basins().empty());
    const Id bid=model.basins().begin()->first;
    source.area_m2=.3;source.max_lps=300;source.target_parcel_litres=20;
    model.core().recertify_opening(source);
    Litres initial_spill_capacity=0,peak_volume=0,peak_capacity=0;
    Litres received_when_crossed=0,last_received=0,last_out=0;
    Litres first_cross_volume=0,blocked=0;
    double peak_head=0,initial_spill_top=0,peak_requested=0;
    std::uint64_t full_ticks=0,queries=0;
    double motion_ms=0,total_ms=0;
    auto observe=[&](int n){
        assert(model.basins().contains(bid));
        const auto& b=model.basins().at(bid);
        const auto& own=model.core().reservoir(bid);
        Litres out=0;
        for(const auto& id:b.outlets){
            const auto& o=model.core().opening(id);
            out=add_exact(out,o.emitted_litres);
#ifdef G21_CANDIDATE
            if(o.flow_step==model.core().flow_step())
                peak_requested=std::max(peak_requested,o.requested_lps);
#endif
        }
        const auto receipt=model.received_litres().find(bid);
        const Litres received=receipt==model.received_litres().end()?0:receipt->second;
        if(b.geometry.physical_sill&&initial_spill_capacity==0){
            initial_spill_capacity=own.capacity.maximum();
            initial_spill_top=b.geometry.top_m;
        }
        if(initial_spill_capacity&&own.litres>initial_spill_capacity&&first_cross_volume==0){
            first_cross_volume=own.litres;received_when_crossed=received;
        }
        if(initial_spill_capacity&&own.litres==own.capacity.maximum())++full_ticks;
        peak_volume=std::max(peak_volume,own.litres);
        peak_capacity=std::max(peak_capacity,own.capacity.maximum());
        peak_head=std::max(peak_head,own.head());
        last_received=received;last_out=out;
        if(n%400==0)std::cout<<"G21_RUNTIME_SAMPLE tick="<<n
             <<" stored="<<own.litres<<" cap="<<own.capacity.maximum()
             <<" head="<<own.head()<<" received="<<received<<" emitted="<<out
             <<" mobile="<<model.core().audit("hydro:water").parcels
             <<" parcels="<<model.core().parcels().size()
             <<" sill="<<b.geometry.physical_sill<<"\n";
    };
    // The source is identical across variants; no direct intake, fabricated
    // receiver or imposed pressure. Any excess remains real parcels.
    for(int n=0;n<4000;++n){
        const auto q=model.step(0.05,7,terrain);
        assert(q.ledger_exact);
        queries+=q.motion.sdf_queries;motion_ms+=q.motion_ms;total_ms+=q.total_ms;
        observe(n);
    }
    for(const auto& [id,st]:model.motion().states()){
        if(st.blocked_contact_ticks<100)continue;
        for(const auto& parcel:model.core().parcels())
            if(parcel.id==id)blocked=add_exact(blocked,parcel.litres);
    }
    std::cout<<"G21_RUNTIME_FEED first_cap="<<initial_spill_capacity<<" first_top="<<initial_spill_top
        <<" peak_volume="<<peak_volume<<" peak_capacity="<<peak_capacity
        <<" peak_head="<<peak_head<<" full_ticks="<<full_ticks
        <<" first_cross="<<first_cross_volume<<" received_at_cross="<<received_when_crossed
        <<" received="<<last_received<<" emitted="<<last_out
        <<" peak_requested="<<peak_requested<<" blocked100="<<blocked
        <<" mobile="<<model.core().audit("hydro:water").parcels
        <<" queries="<<queries<<" motion_ms="<<motion_ms<<" total_ms="<<total_ms<<"\n";
    assert(initial_spill_capacity>0&&last_received>0&&last_out>0);
    // Observe natural drainage after source closure. Keep the SDF and
    // current owner unchanged; output below the sill is always forbidden.
    model.core().close_opening(source.id);
    const auto before=model.core().reservoir(bid).litres;
    const auto& b=model.basins().at(bid);
    const auto nominal=model.core().reservoir(bid).capacity.volume_at(b.spill_m);
    for(int n=0;n<2400;++n){
        const auto q=model.step(0.05,7,terrain);
        assert(q.ledger_exact&&model.basins().contains(bid));
        observe(4000+n);
    }
    const auto& after=model.core().reservoir(bid);
    std::cout<<"G21_RUNTIME_DRAIN before="<<before<<" after="<<after.litres
        <<" nominal="<<nominal<<" head="<<after.head()<<" spill="<<b.spill_m
        <<" received="<<last_received<<" emitted="<<last_out<<"\n";
    assert(after.litres>=nominal);
#ifdef G21_CANDIDATE
    assert(first_cross_volume>initial_spill_capacity&&peak_capacity>initial_spill_capacity);
    assert(peak_head>initial_spill_top&&received_when_crossed>0&&peak_requested>0);
    std::cout<<"G21_CONTINUOUS_INTAKE_CROSS_CAPACITY_PASS\n";
#endif
}
