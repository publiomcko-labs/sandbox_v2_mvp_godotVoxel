// G2e2: paired real certification scheduler and strict publication gate.
// Synthetic bowl + explicit fixture debit transactions, not a real-world flow replay.
#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
#include <stdexcept>
using namespace sandbox::rpl;
static void must(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
static void policy(){
    G2eDemandWindow w;
    w.observe(7,1,1000,800,.05);
    for(Litres v:{810,820,830,840})w.observe(7,1,1000,v,.05);
    must(w.ready(7,1,1000,840)&&w.net_lps()>199.99,"positive net demand");
    must(!w.ready(8,1,1000,840)&&!w.ready(7,2,1000,840)&&
        !w.ready(7,1,1001,840)&&!w.ready(7,1,1000,839)&&
        !w.ready(7,1,1000,1000),"revision generation limit mass guards");
    for(std::size_t i=0;i<G2eDemandWindow::max_turns;++i){
        must(w.ready(7,1,1000,840),"bounded turn premature stop");w.spent(false);
    }
    must(!w.ready(7,1,1000,840),"turn cap");
    w.observe(8,1,1000,840,.05);
    must(!w.ready(8,1,1000,840),"revision reset");
    for(Litres v:{850,860,870,880})w.observe(8,1,1000,v,.05);
    must(w.ready(8,1,1000,880),"rearm");
    w.observe(8,1,1000,880,.05);
    must(!w.ready(8,1,1000,880),"cold last tick");
    w.observe(8,1,1000,870,.05);
    must(!w.ready(8,1,1000,870),"negative net arrival");
    w.observe(8,2,1000,880,.05);
    for(Litres v:{890,890,890,900})w.observe(8,2,1000,v,.05);
    must(!w.ready(8,2,1000,900),"isolated bursts");
    for(Litres v:{910,920,930,940})w.observe(8,2,1000,v,.05);
    must(w.ready(8,2,1000,940),"sustained demand");
    w.spent(true);
    must(!w.ready(8,2,1000,940),"private result stop");
    w.observe(8,2,1100,940,.05);
    must(!w.ready(8,2,1100,940),"new installed capacity reset");
    std::cout<<"G2E_DEMAND_WINDOW_PASS\n";
}
namespace sandbox::rpl {
struct G21RuntimeFixture{
    static std::optional<double> bowl(Vec3 p,std::uint64_t rev){
        if(rev!=7)return std::nullopt;
        return std::min({p.y,1.4-std::abs(p.x),1.4-std::abs(p.z),1.5-p.y});
    }
    static std::uint64_t count(const ReservoirSystem& w,const char* key){
        auto i=w.survey_reasons_.find(key);
        return i==w.survey_reasons_.end()?0:i->second;
    }
    struct Outcome{
        int first_tick=-1;
        Litres mass_at_extension=0,capacity=0,denied=0,received=0;
        std::uint64_t early=0,turns=0,queries=0;
    };
    static Outcome run(int mode){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        r14::G20RuntimeCertificate progress;r14::RevisionCache cache(7);r14::SurveyResult s;
        for(int n=0;n<1000;++n){
            cache.next_frame(1800);s=progress.tracked({0,.008,0},nullptr,7,bowl,cache);
            if(s.retained_certified()&&s.domain.capacity.back().litres>=20)break;
        }
        must(s.retained_certified()&&s.domain.capacity.size()>=2,"initial measured prefix");
        const auto cap=s.domain.capacity.back().litres;
        must(cap>=20&&progress.geometry.enable_independent_owner_growth(),"independent prefix");
        Basin b;b.id="prefetch";b.revision=7;b.anchor=progress.geometry.closed.anchor;
        b.bottom_m=s.domain.bottom_m;b.spacing_m=s.spacing_m;b.geometry=s.domain;
        b.g21_full_storage_reserved=true;b.r14_status=s.status;b.g20=progress.diagnostic(cache);
        index_certified_basin(b);
        Reservoir owner;owner.id=b.id;owner.material="hydro:water";owner.terrain_revision=7;
        std::vector<CapacityPoint> knots;
        for(const auto& k:s.domain.capacity)knots.push_back({k.head_m,k.litres});
        owner.capacity=Capacity(std::move(knots));owner.litres=cap/2;
        w.core_.add_reservoir(owner);w.basins_.emplace(b.id,b);
        w.g20_owner_progress_.emplace(b.id,std::move(progress));
        w.configure_g2e(mode!=0,mode==2);
        Outcome out;
        auto step=[&](){
            const auto result=w.step(.05,7,[&](Vec3 p,std::uint64_t rev){
                ++out.queries;return bowl(p,rev);
            });
            must(result.ledger_exact,"integrated ledger");
        };
        for(int i=0;i<12;++i)step();
        must(out.queries==0&&count(w,"g2e_predictive_turn")==0,"cold SDF");
        const Litres increment=std::max<Litres>(1,cap/40);
        // Common fixed request schedule. Any unadmitted litres remain
        // with the source, not fictitious mobile arrivals.
        for(int i=0;i<30;++i){
            const auto accepted=w.core_.transfer_finite_owners(w.primary_id(),b.id,increment,7);
            out.received+=accepted;out.denied+=increment-accepted;
            const auto before=w.core_.reservoir(b.id).head();
            const auto mass=w.core_.reservoir(b.id).litres;
            const auto oldcap=w.core_.reservoir(b.id).capacity.maximum();
            step();
            const auto& after=w.core_.reservoir(b.id);
            must(after.litres==mass&&after.head()==before&&w.basins_.size()==1&&
                 w.basins_.at(b.id).outlets.empty()&&w.core_.parcels().empty(),
                 "head/mass/ownership changed by certification");
            if(after.capacity.maximum()>oldcap&&out.first_tick<0){
                out.first_tick=i;out.mass_at_extension=mass;out.capacity=after.capacity.maximum();
                must(r14_same_retained_prefix(s.domain,w.basins_.at(b.id).geometry),"prefix changed");
                if(mode==2)must(mass<cap,"early publication not early");
            }
        }
        must(out.first_tick>=0&&out.capacity>cap,"no certified extension");
        out.early=count(w,"g2e_early_publication_committed");
        out.turns=count(w,"g2e_predictive_turn");
        must(out.early==(mode==2?1u:0u),"publication count");
        const auto q=out.queries,turns=out.turns;
        // No new speculative work after sustained flow stops.
        for(int i=0;i<12;++i)step();
        must(out.queries==q&&count(w,"g2e_predictive_turn")==turns,"idle after extension");
        std::cout<<"G2E2_PAIR mode="<<mode<<" old_cap="<<cap<<" new_cap="<<out.capacity
                 <<" first_tick="<<out.first_tick<<" mass_at_extension="<<out.mass_at_extension
                 <<" denied="<<out.denied<<" received="<<out.received<<" queries="<<out.queries
                 <<" predictive_turns="<<out.turns<<" early_publications="<<out.early<<"\n";
        return out;
    }
    static void gates(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        r14::G20RuntimeCertificate progress;r14::RevisionCache cache(7);r14::SurveyResult s;
        for(int n=0;n<1000;++n){
            cache.next_frame(1800);s=progress.tracked({0,.008,0},nullptr,7,bowl,cache);
            if(s.retained_certified()&&s.domain.capacity.back().litres>=20)break;
        }
        must(s.retained_certified()&&progress.geometry.enable_independent_owner_growth(),"guard prefix");
        const auto cap=s.domain.capacity.back().litres;
        Basin b;b.id="guard";b.revision=7;b.anchor=progress.geometry.closed.anchor;
        b.bottom_m=s.domain.bottom_m;b.spacing_m=s.spacing_m;b.geometry=s.domain;
        b.g21_full_storage_reserved=true;b.r14_status=s.status;b.g20=progress.diagnostic(cache);
        index_certified_basin(b);
        Reservoir owner;owner.id=b.id;owner.material="hydro:water";owner.terrain_revision=7;
        std::vector<CapacityPoint> knots;
        for(const auto& k:s.domain.capacity)knots.push_back({k.head_m,k.litres});
        owner.capacity=Capacity(std::move(knots));owner.litres=cap-5;
        w.core_.add_reservoir(owner);w.basins_.emplace(b.id,b);
        w.g20_owner_progress_.emplace(b.id,std::move(progress));
        auto& p=w.g20_owner_progress_.at(b.id);
        r14::SurveyResult next;
        for(int n=0;n<1000;++n){
            cache.next_frame(1800);next=p.tracked(b.anchor+Vec3{0,.008,0},nullptr,7,bowl,cache);
            if(next.retained_certified()&&next.domain.capacity.size()>b.geometry.capacity.size())break;
        }
        must(next.retained_certified()&&r14_same_retained_prefix(b.geometry,next.domain),"guard measured extension");
        auto& window=w.g2e_windows_[b.id];
        window.observe(7,b.surface_generation,cap,cap-30,.05);
        for(Litres n:{cap-25,cap-20,cap-15,cap-10})
            window.observe(7,b.surface_generation,cap,n,.05);
        auto allowed=[&](){return w.g2e_can_publish(b.id,next,7,false,false,false);};
        must(allowed(),"positive gate");
        must(!w.g2e_can_publish(b.id,next,7,true,false,false)&&
             !w.g2e_can_publish(b.id,next,7,false,true,false)&&
             !w.g2e_can_publish(b.id,next,7,false,false,true),"stale/unknown/budget gate");
        auto& live=w.basins_.at(b.id);
        auto original_window=window;
        window.observe(7,b.surface_generation,cap,owner.litres,.05);
        must(!allowed(),"no same-tick arrival");
        window=original_window;
        live.g21_pending_external_sill_m=.01;
        must(!allowed(),"external crest gate");
        live.g21_pending_external_sill_m=std::numeric_limits<double>::infinity();
        live.geometry.physical_sill=true;must(!allowed(),"physical sill gate");live.geometry.physical_sill=false;
        live.publication_block=G20PublicationBlock{};must(!allowed(),"publication conflict");live.publication_block.reset();
        w.dirty_basins_.insert(b.id);must(!allowed(),"dirty owner");w.dirty_basins_.erase(b.id);
        ++live.surface_generation;must(!allowed(),"generation changed");--live.surface_generation;
        ++next.revision;must(!allowed(),"survey revision changed");--next.revision;
        next.domain.capacity.front().head_m+=.00000001;must(!allowed(),"exact prefix");next.domain.capacity.front().head_m=b.geometry.capacity.front().head_m;
        next.domain.unknown=true;must(!allowed(),"unknown domain");next.domain.unknown=false;
        auto peer=b;peer.id="peer";Reservoir other=owner;other.id=peer.id;
        w.core_.add_reservoir(other);w.basins_.emplace(peer.id,peer);
        must(!allowed(),"overlapping peer even without index");
        must(w.core_.reservoir(b.id).capacity.maximum()==cap&&w.core_.audit("hydro:water").exact(),
             "predicate mutated capacity/ledger");
        std::cout<<"G2E2_PUBLICATION_GATES_PASS\n";
    }
};
}
int main(){
    policy();G21RuntimeFixture::gates();
    const auto off=G21RuntimeFixture::run(0);
    const auto dry=G21RuntimeFixture::run(1);
    const auto on=G21RuntimeFixture::run(2);
    must(on.first_tick<off.first_tick&&on.first_tick<dry.first_tick&&
         on.capacity==off.capacity&&on.capacity==dry.capacity&&
         on.denied<off.denied&&on.denied<dry.denied&&
         on.received>off.received&&on.received>dry.received,
         "early publication benefit not demonstrated");
    std::cout<<"R9G_G2E2_CORE_EARLY_PUBLICATION_PASS native_runtime=NOT_TESTED\n";
}
