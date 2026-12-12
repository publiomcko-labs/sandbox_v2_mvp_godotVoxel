// G2e4: actual competing owner turns, same physical demand, bounded loans.
#include "fluids/rpl2_basins.hpp"
#include <iostream>
#include <stdexcept>
using namespace sandbox::rpl;
static void must(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static void policy(){
    G2eOwnerTurnCredit c;
    for(unsigned i=0;i<7;++i){
        must(!c.can_loan(true,false,false,true),"credit before seven turns");
        c.ordinary();
    }
    must(c.can_loan(true,false,false,true),"loan after seven");
    must(!c.can_loan(false,false,false,true)&&!c.can_loan(true,true,false,true)&&
         !c.can_loan(true,false,true,true)&&!c.can_loan(true,false,false,false),
         "ordinary demand/mobile/protected/current arrival veto");
    c.ordinary();must(c.credit==7,"credit cannot accumulate");
    c.loan();must(!c.can_loan(true,false,false,true),"no consecutive loan");
    for(unsigned i=0;i<7;++i)c.ordinary();
    c.reset();must(c.credit==0,"revision/reset");
    std::cout<<"G2E4_CREDIT_POLICY_PASS\n";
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
    static sandbox::fluids::DomainCertificate install(ReservoirSystem& w,
            Id id,double x,bool saturated){
        r14::G20RuntimeCertificate p;r14::RevisionCache cache(7);r14::SurveyResult s;
        auto sdf=[&](Vec3 at,std::uint64_t rev){at.x-=x;return bowl(at,rev);};
        for(int n=0;n<1000;++n){
            cache.next_frame(1800);s=p.tracked({x,.008,0},nullptr,7,sdf,cache);
            if(s.retained_certified()&&s.domain.capacity.back().litres>=20)break;
        }
        must(s.retained_certified()&&p.geometry.enable_independent_owner_growth(),"measured independent prefix");
        Basin b;b.id=id;b.revision=7;b.anchor=p.geometry.closed.anchor;
        b.bottom_m=s.domain.bottom_m;b.spacing_m=s.spacing_m;b.geometry=s.domain;
        b.g21_full_storage_reserved=true;b.r14_status=s.status;b.g20=p.diagnostic(cache);
        index_certified_basin(b);
        Reservoir owner;owner.id=id;owner.material="hydro:water";owner.terrain_revision=7;
        std::vector<CapacityPoint> knots;
        for(const auto& k:s.domain.capacity)knots.push_back({k.head_m,k.litres});
        owner.capacity=Capacity(std::move(knots));
        owner.litres=saturated?owner.capacity.maximum():owner.capacity.maximum()/2;
        w.core_.add_reservoir(owner);w.basins_.emplace(id,std::move(b));
        w.g20_owner_progress_.emplace(id,std::move(p));
        w.g21_update_owner_index(id);
        return s.domain;
    }
    struct Outcome{
        int first=-1;
        Litres denied=0,accepted=0,at_extension=0,capacity=0;
        std::uint64_t loans=0,ordinary=0,peer_a=0,peer_b=0,queries=0;
    };
    static Outcome run(bool fair,bool protect=false,bool target_unknown=false){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        const auto prefix=install(w,"target",0,false);
        const auto peer1=install(w,"peer_a",30,true);
        const auto peer2=install(w,"peer_b",60,true);
        const auto cap=prefix.capacity.back().litres;
        // Peers have real installed certificates, but further SDF is
        // temporarily unavailable. They remain ordinary saturated demand.
        // A protected recovery is a separate adversarial variant.
        if(protect)w.g20_owner_progress_.at("peer_a").owner_recovery=true;
        w.configure_g2e(true,true,true,fair);
        Outcome out;
        std::uint64_t since_loan=0;
        std::optional<Id> last_ordinary;
        auto step=[&](){
            const auto before_o=count(w,"g2e4_ordinary_demand_turns");
            const auto before_l=count(w,"g2e4_loan_turns");
            const auto before_f=count(w,"r14_pending_owner_fair_turns");
            const auto tick=w.tick_;
            const auto cursor=w.r14_last_pending_owner_;
            auto result=w.step(.05,7,[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
                ++out.queries;
                if(std::abs(p.x)>10||target_unknown)return std::nullopt;
                return bowl(p,rev);
            });
            must(result.ledger_exact,"ledger");
            const auto ordinary=count(w,"g2e4_ordinary_demand_turns")-before_o;
            const auto loan=count(w,"g2e4_loan_turns")-before_l;
            must(ordinary+loan<=1&&count(w,"r14_pending_owner_fair_turns")-before_f<=1,
                 "one owner turn budget");
            if(loan){
                must(fair&&!protect&&tick%4!=0&&since_loan>=7,"protected cadence/credit");
                must(cursor==w.r14_last_pending_owner_,"ordinary cursor disturbed");
                since_loan=0;
            }
            if(ordinary){
                ++since_loan;
                must(w.r14_last_pending_owner_.has_value(),"ordinary selection");
                const auto& id=*w.r14_last_pending_owner_;
                if(id=="peer_a")++out.peer_a;
                if(id=="peer_b")++out.peer_b;
                if(last_ordinary&&(*last_ordinary=="peer_a"||*last_ordinary=="peer_b")&&
                   (id=="peer_a"||id=="peer_b"))
                    must(id!=*last_ordinary,"saturated peer starvation");
                last_ordinary=id;
            }
            must(w.core_.reservoir("peer_a").capacity.maximum()==peer1.capacity.back().litres&&
                 w.core_.reservoir("peer_b").capacity.maximum()==peer2.capacity.back().litres,
                 "UNKNOWN peer capacity changed");
        };
        for(int i=0;i<12;++i)step();
        must(count(w,"g2e4_loan_turns")==0,"cold loan");
        const auto increment=std::max<Litres>(1,cap/40);
        for(int i=0;i<30;++i){
            const auto accepted=w.core_.transfer_finite_owners(w.primary_id(),"target",increment,7);
            out.accepted+=accepted;out.denied+=increment-accepted;
            const auto& before=w.core_.reservoir("target");
            const auto mass=before.litres,oldcap=before.capacity.maximum();
            const auto head=before.head();
            step();
            const auto& after=w.core_.reservoir("target");
            must(after.litres==mass&&after.head()==head&&w.basins_.size()==3&&
                 w.basins_.at("target").outlets.empty()&&w.core_.parcels().empty(),
                 "mass/head/ownership");
            if(after.capacity.maximum()>oldcap&&out.first<0){
                out.first=i;out.capacity=after.capacity.maximum();out.at_extension=mass;
                must(r14_same_retained_prefix(prefix,w.basins_.at("target").geometry),"prefix");
            }
        }
        out.loans=count(w,"g2e4_loan_turns");
        out.ordinary=count(w,"g2e4_ordinary_demand_turns");
        must(out.loans*7<=out.ordinary&&out.peer_a>0&&out.peer_b>0,"fairness aggregate");
        if(protect)must(out.loans==0,"protected recovery loan");
        if(target_unknown)must(count(w,"g2e_early_publication_committed")==0&&out.first<0,"UNKNOWN publication");
        const auto before=count(w,"g2e4_loan_turns");
        for(int i=0;i<8;++i)step();
        must(count(w,"g2e4_loan_turns")==before,"flow interruption");
        std::cout<<"G2E4_CONCURRENT fair="<<fair<<" protected="<<protect
                 <<" unknown="<<target_unknown<<" first_tick="<<out.first
                 <<" mass="<<out.at_extension<<" capacity="<<out.capacity
                 <<" denied="<<out.denied<<" admitted="<<out.accepted
                 <<" loans="<<out.loans<<" ordinary="<<out.ordinary
                 <<" peer_a="<<out.peer_a<<" peer_b="<<out.peer_b
                 <<" sdf="<<out.queries<<" ledger=1\n";
        return out;
    }
};
}
int main(){
    policy();
    const auto old=G21RuntimeFixture::run(false);
    const auto fair=G21RuntimeFixture::run(true);
    must(old.first>=0&&fair.first>=0&&fair.first<old.first&&fair.at_extension<old.at_extension&&
         fair.capacity==old.capacity&&fair.denied<old.denied&&fair.accepted>old.accepted&&
         fair.loans>0&&old.loans==0,"concurrent benefit not proven");
    G21RuntimeFixture::run(true,true);
    G21RuntimeFixture::run(true,false,true);
    std::cout<<"R9G_G2E4_CORE_FAIR_LOAN_PASS native_runtime=NOT_TESTED\n";
}
