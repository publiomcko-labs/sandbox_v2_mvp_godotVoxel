#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
// Controlled diagnostic, not a reconstruction of the B13/B22 SDF.
// Real small retained pocket with low perimeter and descending exterior;
// no sidewalls extending upwards. Compare sustained inlet and actual outflow.
static auto terrain=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
    if(rev!=7)return std::nullopt;
    const double r=std::hypot(p.x,p.z);
    const double floor=r<0.32?0.0:r<0.78?0.045:-0.28-0.035*std::min(12.0,r-0.78);
    return p.y-floor;
};
int main(){
    G20RuntimeCertificate certifier;certifier.allow_local_partition=false;
    RevisionCache cache(7);SurveyResult survey;
    for(int n=0;n<3500;++n){
        cache.next_frame(1800);
        survey=certifier.tracked({0,0.025,0},nullptr,7,terrain,cache);
        if(survey.certified())break;
    }
    std::cout<<"MICRO_GEOMETRY reason="<<survey.status
        <<" certified="<<survey.certified()<<" sill="<<survey.domain.spill_head_m
        <<" top="<<survey.domain.top_m<<" mouths="<<survey.candidates.size()<<std::endl;
    if(survey.certified()&&survey.domain.physical_sill){
        auto cert=survey.domain;
        std::vector<CapacityPoint> knots;
        for(const auto& k:cert.capacity)knots.push_back({k.head_m,k.litres});
        std::cout<<"MICRO_INITIAL nominal="<<Capacity(knots).volume_at(cert.spill_head_m)
            <<" cap="<<cert.capacity.back().litres<<" footprint="<<cert.slices.back().centers_xz.size()<<std::endl;
        // Geometry alone does not establish hydraulic support; only
        // observe which bands this solver will admit if demanded.
        for(int n=0;n<35;++n){
            G21SurchargeWork work;bool ready=false;
            for(int j=0;j<500&&!ready&&!work.blocked;++j){
                cache.next_frame(1800);
                ready=work.advance(cert,certifier.geometry.closed.anchor,g20_horizontal_spacing,7,terrain,cache);
            }
            if(!ready){
                std::cout<<"MICRO_GEOMETRY_STOP band="<<n<<" state="<<work.state
                    <<" head="<<cert.top_m<<" cap="<<cert.capacity.back().litres
                    <<" attempt="<<work.lateral_escape.attempt<<" visited="<<work.lateral_escape.search_seen.size()
                    <<" cursor="<<work.lateral_escape.search_cursor<<std::endl;
                for(const auto& [reason,count]:work.lateral_escape.rejections)
                    std::cout<<"MICRO_REJECTION "<<reason<<" count="<<count<<std::endl;
                break;
            }
            work.commit(cert);
            std::cout<<"MICRO_BAND n="<<n<<" head="<<cert.top_m
                <<" cap="<<cert.capacity.back().litres<<" cols="<<cert.slices.back().centers_xz.size()
                <<" paths="<<cert.spill_paths.size()<<" rock="<<work.rock_edges
                <<" escape="<<work.physical_edges<<std::endl;
        }
    }
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
    Opening inlet;inlet.id="micro:inlet";inlet.source=model.primary_id();
    inlet.terrain_revision=7;inlet.throat={0,0.85,0};inlet.exit=inlet.throat;
    inlet.outward={0,-1,0};inlet.sill_m=0.25;inlet.area_m2=0.09;
    inlet.max_lps=20;inlet.target_parcel_litres=3;inlet.wet_connection_certified=true;
    model.core().add_opening(inlet);
    for(int n=0;n<3200;++n){
        if(n==2400)model.core().close_opening(inlet.id);
        const auto result=model.step(0.05,7,terrain);
        assert(result.ledger_exact);
        if(n%200!=0&&n!=3199)continue;
        std::cout<<"MICRO_FLOW tick="<<n<<" source="<<model.core().opening(inlet.id).emitted_litres
            <<" mobile="<<model.core().audit("hydro:water").parcels<<" basins="<<model.basins().size()
            <<" parcels="<<model.core().parcels().size()<<" source_state="<<static_cast<int>(model.core().opening(inlet.id).state)<<std::endl;
        std::size_t blocked=0,at_rim=0;
        for(const auto& p:model.core().parcels()){
            const auto st=model.motion().states().find(p.id);
            if(st!=model.motion().states().end()&&st->second.blocked_contact_ticks>=100)++blocked;
            if(std::hypot(p.position_m.x,p.position_m.z)<0.78)++at_rim;
        }
        std::cout<<"MICRO_MOTION blocked100="<<blocked<<" at_rim="<<at_rim<<std::endl;
        for(const auto& [id,b]:model.basins()){
            const auto& owner=model.core().reservoir(id);
            if(!b.geometry.physical_sill)continue;
            Litres emitted=0,accepted=0;double requested=0,realizable=0;
            for(const auto& oid:b.outlets){
                const auto& o=model.core().opening(oid);
                emitted=add_exact(emitted,o.emitted_litres);
                std::cout<<"MICRO_OUTLET "<<oid<<" state="<<static_cast<int>(o.state)<<" emitted="<<o.emitted_litres<<std::endl;
                if(o.flow_step==model.core().flow_step()){
                    requested+=o.requested_lps;realizable+=o.realizable_lps;
                    accepted=add_exact(accepted,o.accepted_step_litres);
                }
            }
            const auto receipt=model.received_litres().find(id);
            const auto received=receipt==model.received_litres().end()?0:receipt->second;
            std::cout<<"MICRO_OWNER id="<<id<<" nominal="<<owner.capacity.volume_at(b.spill_m)
                <<" stored="<<owner.litres<<" cap="<<owner.capacity.maximum()<<" head="<<owner.head()
                <<" sill="<<b.spill_m<<" in="<<received<<" out="<<emitted<<" demand="<<requested
                <<" realizable="<<realizable<<" accepted="<<accepted<<" state="<<b.g21_expansion_state<<std::endl;
        }
    }
    std::cout<<"MICRO_DIAGNOSTIC_LEDGER_EXACT\n";
}
