// G2e1: fixed-window predictor and actual dry retained geometry work.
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
    static void integrated(){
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
        w.configure_g2e(true);
        const auto transfer=[&](Litres n){
            must(w.core_.transfer_finite_owners(w.primary_id(),b.id,n,7)==n,"fixture debit");
        };
        auto step=[&](){must(w.step(.05,7,bowl).ledger_exact,"integrated ledger");};
        std::size_t idle=0;
        for(int i=0;i<12;++i){
            const auto result=w.step(.05,7,[&](Vec3 p,std::uint64_t rev){++idle;return bowl(p,rev);});
            must(result.ledger_exact,"cold ledger");
        }
        must(idle==0&&count(w,"g2e_predictive_turn")==0,"cold owner SDF");
        const Litres increment=std::max<Litres>(1,cap/40);
        // At least four observed net arrivals before the next regular idle slot.
        for(int i=0;i<12&&count(w,"g2e_predictive_turn")==0;++i){
            must(w.core_.reservoir(b.id).litres+increment<cap,"fixture premature saturation");
            transfer(increment);step();
            must(w.core_.reservoir(b.id).capacity.maximum()==cap,"early capacity publication");
        }
        must(count(w,"g2e_predictive_turn")>0,"no actual dry work");
        must(count(w,"g2e_predictive_turn")<=4,"predictive budget");
        const auto& now=w.core_.reservoir(b.id);
        must(now.litres<cap&&now.capacity.maximum()==cap&&w.basins_.size()==1&&
             w.basins_.at(b.id).outlets.empty()&&w.core_.parcels().empty(),
             "private geometry changed ownership");
        // Actual demand is still the sole authority for publication.
        transfer(cap-now.litres);
        for(int i=0;i<1000&&w.core_.reservoir(b.id).capacity.maximum()==cap;++i)step();
        const auto grown=w.core_.reservoir(b.id).capacity.maximum();
        must(grown>cap&&w.core_.reservoir(b.id).litres==cap&&
             r14_same_retained_prefix(s.domain,w.basins_.at(b.id).geometry),
             "ordinary publication did not extend exact prefix");
        std::cout<<"G2E_DRY_WORK_PASS capacity_before="<<cap<<" capacity_after="<<grown
                 <<" early_turns="<<count(w,"g2e_predictive_turn")<<" idle_sdf="<<idle<<" ledger=1\n";
    }
    static void gates(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        Basin b;b.id="guard";b.revision=7;b.geometry.state="r14_retained_pending";
        b.geometry.bottom_m=0;b.geometry.top_m=1;b.geometry.capacity={{0,0},{1,1000}};
        Reservoir owner;owner.id=b.id;owner.material="hydro:water";owner.terrain_revision=7;
        owner.capacity=Capacity({{0,0},{1,1000}});owner.litres=900;
        w.core_.add_reservoir(owner);w.basins_.emplace(b.id,b);
        r14::G20RuntimeCertificate p;p.revision=7;p.geometry.independent_owner_growth=true;
        w.g20_owner_progress_.emplace(b.id,std::move(p));
        auto& live=w.basins_.at(b.id);
        must(w.g2e_owner_eligible(b.id,7),"base eligibility fixture");
        live.g21_pending_external_sill_m=.8;
        must(!w.g2e_owner_eligible(b.id,7),"pending crest guard");
        live.g21_pending_external_sill_m=std::numeric_limits<double>::infinity();
        live.geometry.physical_sill=true;
        must(!w.g2e_owner_eligible(b.id,7),"physical sill guard");
        live.geometry.physical_sill=false;live.geometry.virtual_partition=true;
        must(!w.g2e_owner_eligible(b.id,7),"partition guard");
        live.geometry.virtual_partition=false;live.publication_block=G20PublicationBlock{};
        must(!w.g2e_owner_eligible(b.id,7),"ownership blocker");
        live.publication_block.reset();w.dirty_basins_.insert(b.id);
        must(!w.g2e_owner_eligible(b.id,7),"edit guard");
        w.dirty_basins_.erase(b.id);
        must(!w.g2e_owner_eligible(b.id,8),"stale revision");
        std::cout<<"G2E_OWNER_GATES_PASS\n";
    }
};
}
int main(){
    policy();G21RuntimeFixture::gates();G21RuntimeFixture::integrated();
    std::cout<<"R9G_G2E1_CORE_DRY_PREFETCH_PASS native_runtime=NOT_TESTED\n";
}
