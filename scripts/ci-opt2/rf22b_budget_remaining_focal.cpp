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
static void seed(Core& c,int index,double z,Litres amount=1){
    Opening o;o.id="rf22b:mouth:"+std::to_string(index);o.source="rf22b:source";
    o.throat={1.,1.6,z};o.exit=o.throat;o.outward={0,-1,0};
    o.terrain_revision=kBRev;o.sill_m=.1;o.area_m2=.15;o.coefficient=.65;
    o.target_parcel_litres=amount;o.max_lps=20.*static_cast<double>(amount);o.wet_connection_certified=true;
    c.add_opening(o);
    const auto q=c.step(kBDt,kBRev,air);
    assert(q.parcels_spawned==1&&q.emitted_litres==amount);
    c.close_opening(o.id);
    // Real owner born and debited by Core; only arrange the starting body.
    auto& p=const_cast<Parcel&>(c.parcels().back());
    const double r=equivalent_radius(amount),h=std::max(.035,r*.43);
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
static bool competition(int owners,std::size_t ticks){
    Core c(owners==40?64:160,1);c.add_material({"hydro:water"});add_source(c);
    for(int i=0;i<owners;++i)seed(c,i,.5+3.*i);
    assert(c.parcels().size()==static_cast<std::size_t>(owners));
    const auto v=scene(c.parcels().front(),false);
    auto sample=[&](Vec3 at,std::uint64_t rev){return v.sample(at,rev);};
    MotionCore m(c);m.enable_stream_growth();
    std::map<std::uint64_t,std::size_t> proofs,first;
#ifdef RF22B_RECOVERY
    std::map<std::uint64_t,std::size_t> last,streak;
    std::size_t now=0,rotations=0;std::uint64_t max_wait=0;
    const auto initial=c.parcels();
#endif
    std::size_t attempted=0,deferred=0,samples=0,body_checks=0;
    MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
        ++proofs[p.id];
#ifdef RF22B_RECOVERY
        streak[p.id]=(last.contains(p.id)&&last.at(p.id)+1==now)?streak[p.id]+1:1;
        last[p.id]=now;
#endif
        return rf22b_local_floor(p,rev,sample,[&](const Parcel& body,std::uint64_t rev2){
            ++body_checks;return v.body(body,rev2);
        });
    };
    for(std::size_t t=0;t<ticks;++t){
#ifdef RF22B_RECOVERY
        now=t;
#endif
        const auto q=m.step(kBDt,kBRev,sample,{},{},{},local);
        assert(c.parcels().size()==static_cast<std::size_t>(owners)&&c.audit("hydro:water").exact());
        assert(q.rf22b_floor_attempts<=32);
        attempted+=q.rf22b_floor_attempts;deferred+=q.rf22b_floor_deferred;samples+=q.rf22b_floor_samples;
#ifdef RF22B_RECOVERY
        rotations+=q.rf22b_rotations;max_wait=std::max(max_wait,q.rf22b_max_wait_ticks);
        assert(q.rf22b_grants<=32&&q.rf22b_grants+q.rf22b_waiting<=c.parcels().size()&&q.rf22b_extensions==0);
        for(std::size_t j=0;j<initial.size();++j){
            const auto& p=c.parcels()[j];const auto& x=initial[j];
            assert(p.id==x.id&&p.litres==x.litres&&(p.position_m-x.position_m).norm()<1e-12);
            assert((p.half_axes_m-x.half_axes_m).norm()<1e-12&&p.velocity_mps.norm()<1e-12&&std::abs(p.energy_head_m-x.energy_head_m)<1e-12);
            if(m.retention_candidate(p))assert(last.at(p.id)==t&&streak.at(p.id)>=41);
        }
#endif
        for(const auto& p:c.parcels())if(m.retention_candidate(p))first.try_emplace(p.id,t);
    }
    std::size_t never_attempted=0,never_candidate=0;
    for(const auto& p:c.parcels()){
        never_attempted+=proofs[p.id]==0;never_candidate+=!first.contains(p.id);
        std::cout<<"RF22B_OWNER id="<<p.id<<" attempts="<<proofs[p.id]<<" first_candidate=";
        if(first.contains(p.id))std::cout<<first.at(p.id);else std::cout<<"none";
        std::cout<<std::endl;
    }
    std::cout<<"RF22B_COMPETITION owners="<<owners<<" ticks="<<ticks<<" attempts="<<attempted
        <<" deferred="<<deferred<<" body_checks="<<body_checks<<" samples="<<samples
        <<" never_attempted="<<never_attempted<<" never_candidate="<<never_candidate
        <<" ledger=exact"<<std::endl;
#ifdef RF22B_RECOVERY
    const std::size_t bound=((static_cast<std::size_t>(owners)+31)/32)*41;
    std::size_t latest=0;for(const auto& e:first)latest=std::max(latest,e.second);
    assert(latest<bound&&max_wait<bound);
    std::cout<<"RF22B_BOUND "<<owners<<" latest="<<latest<<" bound="<<bound<<" max_wait="<<max_wait<<" rotations="<<rotations<<std::endl;
#else
    assert(owners==40&&ticks==125&&never_attempted==8&&never_candidate==8&&attempted==4000&&deferred==1000&&samples==24000);
#endif
    // No receiver in this control: continued proof demand by early owners is legal.
    // A persistent unfed tail is material B budget starvation, not a PASS.
    return never_attempted==0&&never_candidate==0;
}

#ifdef RF22B_RECOVERY
static bool churn(){
    Core c(128,1);c.add_material({"hydro:water"});add_source(c);
    for(int i=0;i<48;++i)seed(c,i,.5+3.*i);
    const auto v=scene(c.parcels().front(),false);
    auto sample=[&](Vec3 p,std::uint64_t rev){return v.sample(p,rev);};
    MotionCore m(c);m.enable_stream_growth();
    std::map<std::uint64_t,std::size_t> last,streak;
    std::set<std::uint64_t> qualified,after_revision;
    std::size_t now=0,accepted=0,deferred=0,removed=0,born=0;
    std::uint64_t target=0,max_wait=0;
    MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
        if(now==75&&p.id==target)return LocalFloorResult{LocalFloorStatus::Unknown};
        auto result=rf22b_local_floor(p,rev,sample,[&](const Parcel& body,std::uint64_t r2){return v.body(body,r2);});
        if(result.status==LocalFloorStatus::Certified){
            streak[p.id]=(last.contains(p.id)&&last.at(p.id)+1==now&&now!=60&&!(now==110&&p.id==target))?streak[p.id]+1:1;
            last[p.id]=now;
        }return result;
    };
    for(now=0;now<250;++now){
        if(now==15){
            // Actual accounting removal of live and queued IDs; this is
            // an isolated scheduler control, not an admission assertion.
            for(int j=0;j<5;++j){assert(c.absorb_at(0,"rf22b:source")==1);++removed;}
            for(int j=0;j<5;++j){assert(c.absorb_at(c.parcels().size()-1,"rf22b:source")==1);++removed;}
            for(int j=48;j<60;++j){seed(c,j,.5+3.*j);++born;}
            target=c.parcels().front().id;
        }
        if(now==60){streak.clear();last.clear();}
        if(now==110){auto& p=const_cast<Parcel&>(c.parcels().front());p.position_m.z+=.1;}
        const auto rev=now>=60?kBRev+1:kBRev;
        const auto q=m.step(kBDt,rev,sample,{},{},{},local);
        assert(q.rf22b_floor_attempts<=32&&q.rf22b_grants+q.rf22b_waiting<=c.parcels().size());
        assert(c.audit("hydro:water").exact());
        accepted+=q.rf22b_floor_accepted;deferred+=q.rf22b_floor_deferred;
        max_wait=std::max(max_wait,q.rf22b_max_wait_ticks);
        for(const auto& p:c.parcels())if(m.retention_candidate(p)){
            assert(last.at(p.id)==now&&streak.at(p.id)>=41);
            qualified.insert(p.id);if(now>=60)after_revision.insert(p.id);
        }
        if(now==60)assert(after_revision.empty());
        if(now==110)assert(!m.retention_candidate(c.parcels().front()));
    }
    std::size_t missing=0;
    for(const auto& p:c.parcels())missing+=!after_revision.contains(p.id);
    std::cout<<"RF22B_CHURN removed="<<removed<<" born="<<born<<" active="<<c.parcels().size()<<" missing="<<missing<<" accepted="<<accepted<<" deferred="<<deferred<<" max_wait="<<max_wait<<" ledger=exact"<<std::endl;
    return missing==0;
}
static bool competing_formation(){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},64);
    add_source(model.core());
    auto remote=[&](int i){
        seed(model.core(),i,12.5+1.5*(i/4));
        auto& p=const_cast<Parcel&>(model.core().parcels().back());
        p.position_m.x=1.+2.*(i%4);
    };
    for(int i=0;i<32;++i)remote(i);
    seed(model.core(),32,.5);
    const auto target=model.core().parcels().back().id;
    for(int i=33;i<40;++i)remote(i);
    const auto v=scene(model.core().parcels().front(),false);
    // Real thick rock between the bounded target chamber and the four
    // independent remote valleys. No thin-wall alias or synthetic receiver.
    auto distance=[](double x){return std::min({std::abs(x-1.),std::abs(x-3.),std::abs(x-5.),std::abs(x-7.)});};
    auto sample=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=kBRev)return std::nullopt;
        return std::min((p.y-v.bed-4.*distance(p.x))/std::sqrt(17.),
            std::max(std::min(p.z+1.,2.-p.z),p.z-10.));
    };
    std::size_t target_proofs=0,extensions=0,max_active=0,formed=0,target_surveys=0;
    int first=-1,target_formed=-1;std::size_t concurrent_at_formation=0;
    MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
        if(p.id==target)++target_proofs;
        return rf22b_local_floor(p,rev,sample,[&](const Parcel& at,std::uint64_t r2){
            if(r2!=kBRev)return GeometryState::Unknown;
            const auto a=at.half_axes_m;
            const double x=distance(at.position_m.x)+a.x+1e-6;
            const double clear=(at.position_m.y-a.y-1e-6-v.bed-4.*x)/std::sqrt(17.);
            const double z=std::max(std::min(at.position_m.z+1.,2.-at.position_m.z),at.position_m.z-10.)-a.z-1e-6;
            return clear>.002&&z>.002?GeometryState::Free:GeometryState::Unknown;
        });
    };
    bool absent=false;
    for(std::size_t now=0;now<1000;++now){
        const auto before=model.core().parcels().size();
        const auto q=model.step(kBDt,kBRev,sample,{},{},local);
        assert(q.ledger_exact&&model.core().audit("hydro:water").exact());
        assert(q.motion.rf22b_floor_attempts<=32&&q.motion.rf22b_extensions<=16);
        max_active=std::max(max_active,before);extensions=std::max(extensions,q.motion.rf22b_extensions);formed+=q.formed;
        if(q.surveyed&&model.last_temporal_parcel()==target){
            ++target_surveys;std::cout<<"RF22B_TARGET_SURVEY tick="<<now<<" status="<<model.last_survey_reason()<<" extensions="<<q.motion.rf22b_extensions<<" formed="<<q.formed<<std::endl;
        }
        auto it=std::find_if(model.core().parcels().begin(),model.core().parcels().end(),[&](const Parcel& p){return p.id==target;});
        if(now==0)assert(target_proofs==0);
        if(it!=model.core().parcels().end()&&model.motion().retention_candidate(*it)&&first<0)first=static_cast<int>(now);
        if(it==model.core().parcels().end()){
            absent=true;
            if(q.formed&&model.last_temporal_parcel()==target&&q.absorbed_litres>=1){
                target_formed=static_cast<int>(now);concurrent_at_formation=before;
            }
            break;
        }
    }
    std::cout<<"RF22B_CONCURRENT_FORMATION target="<<target<<" first="<<first<<" formed_tick="<<target_formed<<" concurrent="<<concurrent_at_formation<<" peak="<<max_active<<" target_proofs="<<target_proofs<<" target_surveys="<<target_surveys<<" extensions="<<extensions<<" all_formed="<<formed<<" absent="<<absent<<" reason="<<model.last_survey_reason()<<" ledger=exact"<<std::endl;
    for(const auto& [reason,n]:model.survey_reasons())std::cout<<"RF22B_CONCURRENT_GATE "<<reason<<" "<<n<<std::endl;
    return target_formed>=0&&first>=40&&concurrent_at_formation>1;
}
static bool topology(bool split_only=false){
    bool split_ok=false,merge_ok=false,growth_ok=false;
    {
        Core c(16,1);c.add_material({"hydro:water"});add_source(c);seed(c,0,.5,2);
        // 2L with the same narrow cross-section as the proved 1L
        // stationary owner; extend only its length. Exact ellipsoid volume.
        auto& initial=const_cast<Parcel&>(c.parcels().front());
        const double r=equivalent_radius(1),h=.035,spread=std::sqrt(r*r*r/h);
        initial.half_axes_m={spread,h,2.*spread};
        assert(std::abs(4.*pi*initial.half_axes_m.x*initial.half_axes_m.y*initial.half_axes_m.z/3.-.002)<1e-12);
        const auto v=scene(initial,false);
        auto sample=[&](Vec3 p,std::uint64_t rev){return v.sample(p,rev);};
        MotionCore m(c);m.enable_stream_growth();
        MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
            return rf22b_local_floor(p,rev,sample,[&](const Parcel& at,std::uint64_t r2){return v.body(at,r2);});
        };
        for(int i=0;i<42;++i){
            const auto q=m.step(kBDt,kBRev,sample,{},{},{},local);
            if(i==0||i==1||i==40||i==41){
                const auto& p=c.parcels().front();const auto& hist=m.state(p.id).retention;
                std::cout<<"RF22B_SPLIT_PRE tick="<<i<<" proofs="<<q.rf22b_floor_accepted<<" age="<<hist.age_s<<" reason="<<hist.reason<<" y="<<p.position_m.y<<" axes="<<p.half_axes_m.x<<","<<p.half_axes_m.y<<","<<p.half_axes_m.z<<std::endl;
            }
        }
        const auto id=c.parcels().front().id;const bool aged=m.retention_candidate(c.parcels().front());
        if(aged&&m.split(id,kBRev,sample)){
            assert(c.parcels().size()==2&&c.audit("hydro:water").exact());
            for(const auto& p:c.parcels())assert(!m.retention_candidate(p));
            const auto q=m.step(kBDt,kBRev,sample,{},{},{},local);
            assert(q.rf22b_floor_attempts<=32);
            for(const auto& p:c.parcels())assert(!m.retention_candidate(p));
            split_ok=true;
        }
        std::cout<<"RF22B_SPLIT aged="<<aged<<" actual="<<split_ok<<" ledger="<<c.audit("hydro:water").exact()<<std::endl;
    }
    if(split_only)return split_ok;
    {
        Core c(16,1);c.add_material({"hydro:water"});add_source(c);seed(c,0,.5);
        const auto initial=c.parcels().front();const auto v=scene(initial,false);
        auto sample=[&](Vec3 p,std::uint64_t rev){return v.sample(p,rev);};
        MotionCore m(c);m.enable_stream_growth();
        MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
            return rf22b_local_floor(p,rev,sample,[&](const Parcel& at,std::uint64_t r2){return v.body(at,r2);});
        };
        for(int i=0;i<42;++i)m.step(kBDt,kBRev,sample,{},{},{},local);
        const bool aged=m.retention_candidate(c.parcels().front());
        auto o=c.opening(initial.source_opening).geometry;c.recertify_opening(o);
        const auto emitted=c.step(kBDt,kBRev,air);c.close_opening(o.id);
        assert(emitted.parcels_spawned==1);
        auto& other=const_cast<Parcel&>(c.parcels().back());
        other.position_m=initial.position_m+Vec3{0,0,.12};other.half_axes_m=initial.half_axes_m;
        other.velocity_mps={};other.energy_head_m=initial.energy_head_m;
        const auto second=other.id;
        if(aged&&m.coalesce_supported(initial.id,second,kBRev,sample)){
            assert(c.parcels().size()==1&&c.parcels().front().litres==2&&c.audit("hydro:water").exact());
            assert(!m.retention_candidate(c.parcels().front()));
            m.step(kBDt,kBRev,sample,{},{},{},local);
            assert(!m.retention_candidate(c.parcels().front()));merge_ok=true;
        }
        std::cout<<"RF22B_MERGE aged="<<aged<<" actual="<<merge_ok<<" ledger="<<c.audit("hydro:water").exact()<<std::endl;
        for(const auto& e:m.merge_rejects())std::cout<<"RF22B_MERGE_GATE "<<e.first<<" "<<e.second<<std::endl;
    }
    {
        Core c(16,1);c.add_material({"hydro:water"});add_source(c);seed(c,0,.5);
        const auto initial=c.parcels().front();const auto v=scene(initial,false);
        auto sample=[&](Vec3 p,std::uint64_t rev){return v.sample(p,rev);};
        MotionCore m(c);m.enable_stream_growth();
        MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
            return rf22b_local_floor(p,rev,sample,[&](const Parcel& at,std::uint64_t r2){return v.body(at,r2);});
        };
        for(int i=0;i<42;++i)m.step(kBDt,kBRev,sample,{},{},{},local);
        const bool aged=m.retention_candidate(c.parcels().front());
        auto o=c.opening(initial.source_opening).geometry;
        const double radius=equivalent_radius(1);
        o.outward={0,0,1};o.exit=initial.position_m+Vec3{0,.117,-radius-.04};o.throat=o.exit;o.coefficient=.1;
        c.recertify_opening(o);
        const auto q=m.step(kBDt,kBRev,sample,{},{},{},local);c.close_opening(o.id);
        assert(q.rf22b_floor_attempts<=32&&c.audit("hydro:water").exact());
        if(aged&&q.emission.stream_grown_litres==1){
            assert(c.parcels().size()==1&&c.parcels().front().litres==2);
            assert(!m.retention_candidate(c.parcels().front()));growth_ok=true;
        }
        std::cout<<"RF22B_GROWTH aged="<<aged<<" actual="<<growth_ok<<" grown="<<q.emission.stream_grown_litres<<" emitted="<<q.emission.emitted_litres<<" ledger=exact"<<std::endl;
    }
    return split_ok&&merge_ok&&growth_ok;
}
static bool capacity_and_origin(){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},64);
    add_source(model.core());seed(model.core(),0,.5);
    const auto v=scene(model.core().parcels().front(),true);
    auto sample=[&](Vec3 p,std::uint64_t rev){return v.sample(p,rev);};
    MotionCore::LocalFloorCertificate local=[&](const Parcel& p,std::uint64_t rev){
        return rf22b_local_floor(p,rev,sample,[&](const Parcel& at,std::uint64_t r2){return v.body(at,r2);});
    };
    for(int i=0;i<400&&model.basins().empty();++i){const auto q=model.step(kBDt,kBRev,sample,{},{},local);assert(q.ledger_exact);}
    if(model.basins().size()!=1)return false;
    const Id bid=model.basins().begin()->first;
    int serial=1;
    auto limit=[&](){return g21_admission_limit(model.basins().at(bid),model.core().reservoir(bid));};
    auto arrival=[&](double z,Litres amount){
        seed(model.core(),serial++,z,amount);
        auto& p=const_cast<Parcel&>(model.core().parcels().back());
        p.position_m.y=v.bed+4.*p.half_axes_m.x+p.half_axes_m.y+.0032*std::sqrt(17.);
        // Initial arrival body is chosen by the unchanged physical contact
        // predicate against the actually formed receiver, never by a fake
        // receiver, forced debit, forged history or altered runtime guard.
        const Vec3 initial=p.position_m;
        bool contact=false;G20ContactEvidence evidence;
        for(int y=0;y<=30&&!contact;++y)for(int dz=0;dz<=20&&!contact;++dz){
            p.position_m=initial+Vec3{0.,.005*y,(dz%2==0?1.:-1.)*.025*((dz+1)/2)};
            if(v.body(p,kBRev)!=GeometryState::Free)continue;
            contact=g20_parcel_contact(model.basins().at(bid),p,model.core().reservoir(bid).head(),kBRev,sample,&evidence);
        }
        if(!contact)p.position_m=initial;
        p.energy_head_m=p.position_m.y;
        std::cout<<"RF22B_ARRIVAL_INIT id="<<p.id<<" amount="<<amount<<" physical_contact="<<contact<<" reason="<<static_cast<int>(evidence.reason)<<" y="<<p.position_m.y<<" z="<<p.position_m.z<<" head="<<model.core().reservoir(bid).head()<<std::endl;
        return p.id;
    };
    // Fill with actual small arrivals via the ReservoirSystem intake.
    for(int i=0;i<100&&model.core().reservoir(bid).litres+1<limit();++i){
        arrival(.5,1);
        const auto q=model.step(kBDt,kBRev,sample,{},{},local);
        assert(q.ledger_exact);
        if(q.absorbed_litres!=1){std::cout<<"RF22B_FILL_STOP "<<i<<" absorbed="<<q.absorbed_litres<<" suspended="<<q.motion.suspended<<" conflict="<<q.motion.terrain_conflicts<<" basin_head="<<model.core().reservoir(bid).head()<<" limit="<<limit()<<std::endl;for(const auto& e:model.survey_reasons())std::cout<<"RF22B_FILL_GATE "<<e.first<<" "<<e.second<<std::endl;return false;}
    }
    const Litres free=limit()-model.core().reservoir(bid).litres;
    if(free!=1){std::cout<<"RF22B_FILL_HEADROOM "<<free<<std::endl;return false;}
    const auto residual=arrival(.5,3);const auto refused=arrival(1.2,1);
    const auto q=model.step(kBDt,kBRev,sample,{},{},local);
    assert(q.ledger_exact&&model.core().audit("hydro:water").exact());
    Litres rem=0,ref=0;for(const auto& p:model.core().parcels()){if(p.id==residual)rem=p.litres;if(p.id==refused)ref=p.litres;}
    const bool partial=q.absorbed_litres==1&&rem==2&&ref==1;
    // External arrivals above used a real independent source. An opening
    // claiming this G20 origin but lacking the installed exterior route
    // must not be debited, regardless of local proof or remaining capacity.
    Opening bad;bad.id="rf22b:origin-invalid";bad.source=bid;bad.throat={1,.6,.5};bad.exit=bad.throat;bad.outward={0,0,1};
    bad.terrain_revision=kBRev;bad.sill_m=model.core().reservoir(bid).head()-.02;
    bad.area_m2=.15;bad.max_lps=20;bad.target_parcel_litres=1;bad.wet_connection_certified=true;
    model.core().add_opening(bad);
    const auto before=model.core().opening(bad.id).emitted_litres;
    const auto deny=model.step(kBDt,kBRev,sample,{},{},local);
    assert(deny.ledger_exact&&model.core().audit("hydro:water").exact());
    const bool origin=model.core().opening(bad.id).emitted_litres==before;
    std::cout<<"RF22B_CAPACITY free="<<free<<" intake="<<q.absorbed_litres<<" residual="<<rem<<" full_refused="<<ref<<" invalid_origin_no_debit="<<origin<<" ledger=exact"<<std::endl;
    return partial&&origin;
}
#endif
int main(int argc,char** argv){
#ifdef RF22B_RECOVERY
    if(argc==2&&std::string(argv[1])=="remaining"){
        const bool original=competition(40,125);
        const bool concurrent=competing_formation();
        const bool shape=topology(true);
        const bool capacity=capacity_and_origin();
        std::cout<<"RF22B_REMAINING_RESULT original_exact_cap="<<original<<" concurrent="<<concurrent<<" split="<<shape<<" capacity="<<capacity<<std::endl;
        if(original&&concurrent&&shape&&capacity){std::cout<<"RF22B_REMAINING_PASS"<<std::endl;return 0;}return 2;
    }
#else
    (void)argc;(void)argv;
#endif
    const bool control=integration(false,false);
    const bool invalid=integration(true,true);
    const bool positive=integration(true,false);
    const bool original=competition(40,125);
#ifdef RF22B_RECOVERY
    const bool large=competition(100,164);
    const bool dynamic=churn();
    const bool concurrent=competing_formation();
    const bool shape=topology();
    const bool capacity=capacity_and_origin();
    std::cout<<"RF22B_RECOVERY_RESULT prefix="<<(control&&invalid&&positive)<<" original="<<original<<" large="<<large<<" churn="<<dynamic<<" concurrent="<<concurrent<<" topology="<<shape<<" capacity="<<capacity<<std::endl;
    if(control&&invalid&&positive&&original&&large&&dynamic&&concurrent&&shape&&capacity){
        std::cout<<"RF22B_RECOVERY_PASS"<<std::endl;return 0;
    }return 2;
#else
    assert(control&&invalid&&positive&&!original);
    std::cout<<"RF22B_RECOVERY_BASELINE_STARVATION_CONFIRMED"<<std::endl;return 0;
#endif
}
