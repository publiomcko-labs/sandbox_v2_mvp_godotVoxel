#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
#include <optional>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
static auto shallow=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
    if(rev!=7)return std::nullopt;
    const double r=std::hypot(p.x,p.z);
    const double floor=r<0.9?0.0:r<1.8?0.065:-0.35;
    return p.y-floor;
};
int main(){
    // Historical witness cannot cross a disconnected rock partition.
    RetentionHistory h;h.valid=true;h.current_known=true;h.current_floor=true;
    h.revision=7;h.minimum={0,0,0};h.current={0.5,0,0};h.age_s=5;
    RevisionCache seed_cache(7);seed_cache.next_frame();
    auto floor=[](Vec3 p,std::uint64_t)->std::optional<double>{return p.y;};
    const auto seed=g20_connected_minimum(h,7,floor,seed_cache);
    assert(seed && seed->x==h.minimum.x);
    RevisionCache wall_cache(7);wall_cache.next_frame();
    auto wall=[](Vec3 p,std::uint64_t)->std::optional<double>{
        return p.x>0.20 && p.x<0.30?-1.0:p.y;
    };
    assert(!g20_connected_minimum(h,7,wall,wall_cache));

    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},256);
    Opening source;source.id="g20:real_intake";source.source=model.primary_id();
    source.terrain_revision=7;source.throat={0,0.85,0};source.exit=source.throat;
    source.outward={0,-1,0};source.sill_m=0.25;
    source.area_m2=0.09;source.max_lps=20;source.target_parcel_litres=3;
    source.wet_connection_certified=true;
    model.core().add_opening(source);
    assert(model.step(0.05,7,shallow).ledger_exact);
    model.core().close_opening(source.id);
    for(int i=0;i<500 && model.basins().empty();++i)
        assert(model.step(0.05,7,shallow).ledger_exact);
    if(model.basins().empty()){
        std::cerr<<"G20_SHALLOW_RUNTIME_NOT_FORMED reason="<<model.last_survey_reason()
                 <<" target="<<model.g20_last_cut().target_cm
                 <<" closed="<<model.g20_last_cut().closed_cm
                 <<" open="<<model.g20_last_cut().open_cm<<"\n";
    }
    assert(model.basins().size()==1);
    const Id bid=model.basins().begin()->first;
    const auto first_capacity=model.core().reservoir(bid).capacity.maximum();
    const auto first_head=model.core().reservoir(bid).head();
    const auto first_litres=model.core().reservoir(bid).litres;
    assert(first_capacity>first_litres && first_litres==1);
    assert(model.basins().at(bid).geometry.top_m<0.10);
    assert(model.basins().at(bid).outlets.empty());
    const auto first_cert=model.basins().at(bid).geometry;
    std::size_t idle_queries=0;
    auto counted=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        ++idle_queries;return shallow(p,rev);
    };
    for(int i=0;i<100;++i){
        const auto q=model.step(0.05,7,counted);
        assert(q.ledger_exact && q.surveyed==0 && q.motion.reservoir_ticks==0);
        assert(q.remap_visits==0&&q.remap_pending==0&&q.relay_index_builds==0);
        assert(model.core().reservoir(bid).head()==first_head);
        assert(model.core().reservoir(bid).capacity.maximum()==first_capacity);
    }
    assert(idle_queries==0);
    source.max_lps=80;
    model.core().recertify_opening(source);
    Litres previous_capacity=first_capacity;
    std::size_t extensions=0;
    bool spill=false,departed=false;
    Litres emitted=0,relayed=0;
    for(int n=0;n<3000;++n){
        const auto before=model.core().reservoir(bid).head();
        const auto q=model.step(0.05,7,shallow);
        assert(q.ledger_exact && model.basins().contains(bid));
        assert(q.relay_index_builds<=1&&q.remap_visits<=1);
        const auto& owner=model.core().reservoir(bid);
        const auto& basin=model.basins().at(bid);
        assert(owner.litres<=owner.capacity.maximum());
        assert(owner.capacity.maximum()>=previous_capacity);
        if(owner.capacity.maximum()>previous_capacity){
            ++extensions;previous_capacity=owner.capacity.maximum();
            for(std::size_t k=0;k<first_cert.capacity.size();++k){
                assert(first_cert.capacity[k].head_m==basin.geometry.capacity[k].head_m);
                assert(first_cert.capacity[k].litres==basin.geometry.capacity[k].litres);
            }
        }
        for(const auto& id:basin.outlets){
            const auto& out=model.core().opening(id);
            assert(basin.geometry.physical_sill && basin.g20.refined);
            assert(out.geometry.wet_connection_certified);
            assert(out.geometry.area_m2>0 && out.geometry.weir_width_m>0);
            assert(std::abs(out.geometry.sill_m-0.065)<0.015);
            if(out.emitted_litres>emitted){
                assert(before+1e-7>=out.geometry.throat.y);
                emitted=out.emitted_litres;spill=true;
            }
            if(out.relay_litres>relayed){relayed=out.relay_litres;spill=true;}
            for(const auto& p:model.core().parcels())
                if(p.source_opening==id && std::hypot(p.position_m.x,p.position_m.z)>1.8)
                    departed=true;
        }
        if(emitted>0 && departed && extensions>=2)break;
    }
    std::cout<<"G20_RUNTIME_DIAG capacity0="<<first_capacity
        <<" capacity="<<model.core().reservoir(bid).capacity.maximum()
        <<" extensions="<<extensions<<" received="<<model.received_litres().at(bid)
        <<" emitted="<<emitted<<" relayed="<<relayed<<" departed="<<departed
        <<" status="<<model.basins().at(bid).r14_status
        <<" cut="<<model.basins().at(bid).g20.target_cm
        <<" open="<<model.basins().at(bid).g20.open_cm
        <<" closed="<<model.basins().at(bid).g20.closed_cm
        <<" mobile="<<model.core().audit("hydro:water").parcels<<"\n";
    // Discharge must be observed as actual births, not require saturation
    // at the crest and forced relay. Overlapping domains still retain the
    // conservative storage fallback through g21_storage_limit.
    assert(extensions>=2 && spill && departed && emitted>0);
    assert(model.core().reservoir(bid).litres<=g21_storage_limit(model.basins().at(bid),model.core().reservoir(bid)));
    assert(model.received_litres().at(bid)>first_litres);
    assert(model.core().audit("hydro:water").exact());
    std::cout<<"G20_2_REAL_RUNTIME_DEMAND_OVERFLOW_PASS\n";
}
