// RF22B functional closure: real ReservoirSystem plus isolated budget competition.
// Initial positions only are fixture-controlled; no synthetic retention or receiver.
#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <set>
using namespace sandbox::rpl;
constexpr std::uint64_t kBRev=7;
constexpr double kBDt=.05;
struct Valley {
    bool bounded=false;
    double bed=0.;
    double zlo=-1.,zhi=2.;
    std::optional<double> sample(Vec3 p,std::uint64_t rev)const{
        if(rev!=kBRev&&rev!=kBRev+1)return std::nullopt;
        const double v=(p.y-bed-4.*std::abs(p.x-1.))/std::sqrt(17.);
        return bounded?std::min({v,p.z-zlo,zhi-p.z}):v;
    }
    GeometryState body(const Parcel& p,std::uint64_t rev)const{
        if(rev!=kBRev&&rev!=kBRev+1)return GeometryState::Unknown;
        const auto a=p.half_axes_m;
        const double extent=std::abs(p.position_m.x-1.)+a.x+1e-6;
        const double v=(p.position_m.y-a.y-1e-6-bed-4.*extent)/std::sqrt(17.);
        if(bounded&&(p.position_m.z-a.z-zlo<=.002001||
                     zhi-p.position_m.z-a.z<=.002001))return GeometryState::Unknown;
        return v>.002?GeometryState::Free:GeometryState::Unknown;
    }
};
static auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
static void add_source(Core& c){
    Reservoir lake;lake.id="rf22b:source";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
    lake.litres=2500;lake.terrain_revision=kBRev;c.add_reservoir(lake);
}
static void seed(Core& c,int index,double z){
    Opening o;o.id="rf22b:mouth:"+std::to_string(index);o.source="rf22b:source";
    o.throat={1.,1.6,z};o.exit=o.throat;o.outward={0,-1,0};
    o.terrain_revision=kBRev;o.sill_m=.1;o.area_m2=.15;o.coefficient=.65;
    o.target_parcel_litres=1;o.max_lps=20.;o.wet_connection_certified=true;
    c.add_opening(o);
    const auto q=c.step(kBDt,kBRev,air);
    assert(q.parcels_spawned==1&&q.emitted_litres==1);
    c.close_opening(o.id);
    // Real owner born and debited by Core; only arrange the starting body.
    auto& p=const_cast<Parcel&>(c.parcels().back());
    const double r=equivalent_radius(1),h=std::max(.035,r*.43);
    const double spread=std::sqrt(r*r*r/h);
    p.position_m={1.,.6,z};p.half_axes_m={spread,h,spread};
    p.velocity_mps={};p.energy_head_m=p.position_m.y;p.terrain_revision=kBRev;
    assert(c.audit("hydro:water").exact());
}
static Valley scene(const Parcel& p,bool bounded){
    return {bounded,p.position_m.y-p.half_axes_m.y-4.*p.half_axes_m.x-.0032*std::sqrt(17.),-1.,2.};
}
static bool integration(bool enabled,bool invalidate){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},64);
    add_source(model.core());seed(model.core(),0,.5);
    const Parcel initial=model.core().parcels().front();const auto v=scene(initial,true);
    auto sample=[&](Vec3 at,std::uint64_t rev){return v.sample(at,rev);};
    assert(v.body(initial,kBRev)==GeometryState::Free);
    const auto central=retention_observe(initial,kBRev,sample);assert(central&&!central->floor);
    bool resident=true;std::size_t callbacks=0,body_checks=0,accepted=0,samples=0,surveys=0;
    MotionCore::LocalFloorCertificate local;
    if(enabled)local=[&](const Parcel& p,std::uint64_t rev){
        ++callbacks;
        if(!resident)return LocalFloorResult{LocalFloorStatus::Unknown};
        return rf22b_local_floor(p,rev,sample,[&](const Parcel& body,std::uint64_t rev2){
            ++body_checks;return v.body(body,rev2);
        });
    };
    int first_candidate=-1,first_survey=-1,first_formed=-1;
    Litres absorbed=0;
    const int ticks=enabled&&!invalidate?400:100;
    for(int t=0;t<ticks;++t){
        // Interrupt the otherwise continuous certificate before its 2s gate.
        resident=!invalidate||t!=39;
        const auto rev=invalidate&&t>=78?kBRev+1:kBRev;
        const auto q=model.step(kBDt,rev,sample,{}, {},local);
        assert(q.ledger_exact&&model.core().audit("hydro:water").exact());
        assert(q.motion.rf22b_floor_attempts<=32);
        accepted+=q.motion.rf22b_floor_accepted;samples+=q.motion.rf22b_floor_samples;
        surveys+=q.surveyed;absorbed+=q.absorbed_litres;
        if(q.surveyed&&first_survey<0)first_survey=t;
        if(!model.core().parcels().empty()&&model.motion().retention_candidate(model.core().parcels().front())&&first_candidate<0)first_candidate=t;
        if(q.formed&&first_formed<0)first_formed=t;
        if(t<40)assert(q.formed==0&&q.absorbed_litres==0&&q.surveyed==0);
        if(!enabled||invalidate){
            assert(q.formed==0&&q.absorbed_litres==0);
            assert(model.core().parcels().size()==1);
        }
        if(first_formed>=0)break;
    }
    std::cout<<std::setprecision(17)<<"RF22B_INTEGRATION enabled="<<enabled<<" invalidate="<<invalidate
        <<" candidate="<<first_candidate<<" survey="<<first_survey<<" formed="<<first_formed
        <<" surveyed="<<surveys<<" absorbed="<<absorbed<<" callbacks="<<callbacks
        <<" body_checks="<<body_checks<<" accepted="<<accepted<<" samples="<<samples
        <<" reason="<<model.last_survey_reason()<<" ledger=exact"<<std::endl;
    for(const auto& [reason,n]:model.survey_reasons())std::cout<<"RF22B_GATE "<<reason<<" "<<n<<std::endl;
    if(!enabled||invalidate)return first_survey<0&&first_formed<0&&absorbed==0;
    if(first_formed<0)return false;
    assert(first_survey>=40&&first_formed>=first_survey);
    assert(model.basins().size()==1&&absorbed==1&&model.core().parcels().empty());
    const auto& b=model.basins().begin()->second;
    const auto& o=model.core().reservoir(b.id);
    assert(o.litres==1&&o.capacity.maximum()>=1&&o.terrain_revision==kBRev);
    assert(b.geometry.certified()&&model.last_temporal_candidate().alternate_floor);
    assert(model.last_temporal_candidate().age_s+1e-9>=2.);
    std::cout<<"RF22B_FORMATION capacity="<<o.capacity.maximum()<<" stored="<<o.litres
        <<" head="<<o.head()<<" bottom="<<b.bottom_m<<" seed="<<b.g20.seed_reason<<std::endl;
    return true;
}
static bool competition(){
    Core c(64,1);c.add_material({"hydro:water"});add_source(c);
    for(int i=0;i<40;++i)seed(c,i,.5+3.*i);
    assert(c.parcels().size()==40);
    const auto v=scene(c.parcels().front(),false);
    auto sample=[&](Vec3 at,std::uint64_t rev){return v.sample(at,rev);};
    MotionCore m(c);m.enable_stream_growth();
    std::map<std::uint64_t,std::size_t> proofs,first;
    std::size_t attempted=0,deferred=0,samples=0,body_checks=0;
    MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
        ++proofs[p.id];
        return rf22b_local_floor(p,rev,sample,[&](const Parcel& body,std::uint64_t rev2){
            ++body_checks;return v.body(body,rev2);
        });
    };
    constexpr std::size_t ticks=125;
    for(std::size_t t=0;t<ticks;++t){
        const auto q=m.step(kBDt,kBRev,sample,{},{},{},local);
        assert(c.parcels().size()==40&&c.audit("hydro:water").exact());
        assert(q.rf22b_floor_attempts<=32);
        attempted+=q.rf22b_floor_attempts;deferred+=q.rf22b_floor_deferred;samples+=q.rf22b_floor_samples;
        for(const auto& p:c.parcels())if(m.retention_candidate(p))first.try_emplace(p.id,t);
    }
    std::size_t never_attempted=0,never_candidate=0;
    for(const auto& p:c.parcels()){
        never_attempted+=proofs[p.id]==0;never_candidate+=!first.contains(p.id);
        std::cout<<"RF22B_OWNER id="<<p.id<<" attempts="<<proofs[p.id]<<" first_candidate=";
        if(first.contains(p.id))std::cout<<first.at(p.id);else std::cout<<"none";
        std::cout<<std::endl;
    }
    std::cout<<"RF22B_COMPETITION owners=40 ticks="<<ticks<<" attempts="<<attempted
        <<" deferred="<<deferred<<" body_checks="<<body_checks<<" samples="<<samples
        <<" never_attempted="<<never_attempted<<" never_candidate="<<never_candidate
        <<" ledger=exact"<<std::endl;
    // No receiver in this control: continued proof demand by early owners is legal.
    // A persistent unfed tail is material B budget starvation, not a PASS.
    return never_attempted==0&&never_candidate==0;
}
int main(){
    const bool control=integration(false,false);
    const bool invalid=integration(true,true);
    const bool positive=integration(true,false);
    const bool concurrent=competition();
    std::cout<<"RF22B_CLOSURE_RESULT controls="<<control<<" invalidation="<<invalid
        <<" positive="<<positive<<" competition="<<concurrent<<std::endl;
    if(control&&invalid&&positive&&concurrent){
        std::cout<<"RF22B_INTEGRATED_FOCALS_PASS"<<std::endl;return 0;
    }
    return 2;
}
