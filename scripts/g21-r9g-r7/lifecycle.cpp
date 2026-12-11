// R9-G1 R7: exact Core birth-to-certified-support sink debit, 512 parcels.
// Synthetic SDF fixture only; NOT a replay/approval of R9-F Native 512.
#include "fluids/rpl1_motion.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace sandbox::rpl;
using Clock=std::chrono::steady_clock;
static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct AgeEvent {std::uint64_t id; Litres litres; double age; bool absorbed;};
struct Result {
    std::string signature;
    std::size_t born=0,absorbed=0,remaining=0,full_512_ticks=0;
    Litres born_litres=0,accepted_litres=0;
    std::size_t sdf_queries=0,sdf_hits=0,blocked=0,collisions=0;
    std::size_t no_support=0,contact_not_certified=0,capacity_refused=0;
    double median_ms=0,p95_ms=0,age_median_s=0,age_p95_s=0;
    std::vector<AgeEvent> events;
};
static double quantile(std::vector<double> v,double q){
    if(v.empty())return 0;
    std::sort(v.begin(),v.end());
    return v.at(static_cast<std::size_t>(std::ceil(q*v.size()))-1);
}
static Result run(bool diagnostic){
    Core core(512,512);
    core.add_material({"hydro:water"});
    Reservoir source;source.id="source";source.material="hydro:water";
    source.capacity=Capacity({{0,0},{3,1000000}});
    source.litres=1000000;source.terrain_revision=7;core.add_reservoir(source);
    Reservoir receiver;receiver.id="receiver";receiver.material="hydro:water";
    receiver.capacity=Capacity({{0,.60},{3,1000000}});
    receiver.terrain_revision=7;core.add_reservoir(receiver);
    auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return p.y; // immovable known planar floor, normal +Y
    };
    std::vector<Id> mouths;
    for(std::size_t i=0;i<512;++i){
        Opening o;o.id="mouth"+std::to_string(i);o.source=source.id;
        const auto x=4.*static_cast<double>(i%32);
        const auto z=4.*static_cast<double>(i/32);
        o.throat={x,.75,z};o.exit=o.throat;o.outward={0,-1,0};
        o.terrain_revision=7;o.sill_m=.10;o.area_m2=.50;o.coefficient=.65;
        o.max_lps=5000;o.target_parcel_litres=std::array<Litres,4>{1,5,10,30}[i%4];
        o.wet_connection_certified=true;
        mouths.push_back(o.id);core.add_opening(o);
    }
    const auto birth=core.step(.05,7,sdf);
    check(birth.parcels_spawned==512&&core.parcels().size()==512,"512 births absent");
    Result result;result.born=512;
    std::map<std::uint64_t,Litres> born;
    for(const auto& p:core.parcels()){
        check(born.emplace(p.id,p.litres).second,"duplicate birth id");
        result.born_litres+=p.litres;
    }
    for(const auto& id:mouths)core.close_opening(id);
    MotionCore motion(core);motion.enable_stream_growth();
    std::vector<double> ticks;
    std::ostringstream signature;
    signature<<std::hexfloat;
    std::set<std::uint64_t> finished;
    for(int tick=1;tick<=36;++tick){
        const auto t0=Clock::now();
        const auto m=motion.step(.05,7,sdf);
        const auto elapsed=std::chrono::duration<double,std::milli>(
            Clock::now()-t0).count();
        if(tick<=12){
            ticks.push_back(elapsed);
            check(core.parcels().size()==512,"512 parcels not sustained for profile window");
            ++result.full_512_ticks;
        }
        result.sdf_queries+=m.sdf_queries;
        result.sdf_hits+=m.sdf_cache_hits;
        result.blocked+=m.blocked_contacts;
        result.collisions+=m.collisions;
        check(core.audit("hydro:water").exact(),"ledger changed in motion step");
        signature<<tick<<":"<<m.moved<<","<<m.collisions<<","<<m.blocked_contacts
                 <<","<<m.sdf_queries<<","<<m.sdf_cache_hits<<";";
        for(const auto& p:core.parcels()){
            const auto& state=motion.state(p.id);
            signature<<p.id<<","<<p.litres<<","<<p.position_m.x<<","<<p.position_m.y
                     <<","<<p.position_m.z<<","<<p.velocity_mps.x<<","
                     <<p.velocity_mps.y<<","<<p.velocity_mps.z<<","
                     <<state.supported<<","<<static_cast<int>(state.phase)<<","
                     <<state.blocked_contact_ticks<<";";
        }
        // Receiver debit is part of this controlled fixture only. Do not assume
        // it proves full RPL3 intake; require known floor contact, support, and
        // enough exact capacity before calling the unchanged RPL0 absorb_at.
        if(tick<13)continue;
        for(std::size_t i=0;i<core.parcels().size();){
            const Parcel p=core.parcels()[i];
            const auto& state=motion.state(p.id);
            if(!state.supported || state.phase==MotionPhase::SuspendedUnknown ||
               state.phase==MotionPhase::TerrainConflict){
                ++result.no_support;++i;continue;
            }
            const auto underside=sdf({p.position_m.x,
                                     p.position_m.y-p.half_axes_m.y-.022,
                                     p.position_m.z},7);
            if(!underside || !std::isfinite(*underside) ||
               *underside<-.06 || *underside>.11){
                ++result.contact_not_certified;++i;continue;
            }
            if(core.reservoir(receiver.id).capacity.maximum()-
               core.reservoir(receiver.id).litres<p.litres){
                ++result.capacity_refused;++i;continue;
            }
            const Litres accepted=core.absorb_at(i,receiver.id,p.litres);
            check(accepted==p.litres,"partial sink debit not allowed");
            check(finished.insert(p.id).second,"duplicate terminal debit");
            result.absorbed++;
            result.accepted_litres+=accepted;
            result.events.push_back({p.id,accepted,tick*.05,true});
        }
        check(core.audit("hydro:water").exact(),"sink lost mass");
        if(core.parcels().empty())break;
    }
    check(core.audit("hydro:water").exact(),"final balance not exact");
    result.remaining=core.parcels().size();
    for(const auto& p:core.parcels()){
        check(!finished.contains(p.id),"live parcel already absorbed");
        result.events.push_back({p.id,p.litres,36*.05,false});
    }
    check(result.events.size()==512,"missing birth/debit/censored ID");
    check(result.born_litres==result.accepted_litres+
          std::accumulate(core.parcels().begin(),core.parcels().end(),Litres{0},
                         [](Litres n,const Parcel& p){return n+p.litres;}),
          "birth-to-sink mass mismatch");
    check(core.reservoir(receiver.id).litres==result.accepted_litres,
          "received source ledger mismatch");
    check(result.absorbed>=16,"no positive certified contact absorption");
    result.signature=signature.str();
    result.median_ms=quantile(ticks,.5);
    result.p95_ms=quantile(ticks,.95);
    std::vector<double> ages;
    for(const auto& e:result.events)if(e.absorbed)ages.push_back(e.age);
    result.age_median_s=quantile(ages,.5);
    result.age_p95_s=quantile(ages,.95);
    if(diagnostic){
        for(const auto& e:result.events){
            std::cerr<<"R9G_LIFECYCLE_EVENT "<<e.id<<' '<<e.litres<<' '
                     <<std::setprecision(8)<<e.age<<' '
                     <<(e.absorbed?"accepted":"censored")<<'\n';
        }
    }
    return result;
}
static void emit(int rep,bool on,const Result& r){
    std::cout<<rep<<","<<(on?1:0)<<","<<r.born<<","<<r.absorbed<<","
             <<r.remaining<<","<<r.full_512_ticks<<","<<r.born_litres<<","
             <<r.accepted_litres<<","<<r.median_ms<<","<<r.p95_ms<<","
             <<r.age_median_s<<","<<r.age_p95_s<<","<<r.sdf_queries<<","
             <<r.sdf_hits<<","<<r.blocked<<","<<r.collisions<<","
             <<r.no_support<<","<<r.contact_not_certified<<","
             <<r.capacity_refused<<'\n';
}
int main(){
    std::cout<<std::unitbuf<<std::setprecision(9);
    std::cout<<"rep,diagnostic_on,born,absorbed,censored,full_512_ticks,"
                "born_litres,accepted_litres,median_512_motion_ms,"
                "p95_512_motion_ms,age_median_s,age_p95_s,sdf_misses,"
                "sdf_hits,blocked,collisions,no_support_trials,"
                "contact_not_certified_trials,capacity_refused_trials\n";
    for(int rep=0;rep<3;++rep){
        Result off,on;
        if(rep%2==0){off=run(false);on=run(rep==0);}
        else{on=run(false);off=run(false);}
        check(off.signature==on.signature,"physical differential diverged");
        check(off.born==512 && on.born==512&&off.full_512_ticks==12,
              "512-slot guard failed");
        check(off.absorbed==on.absorbed&&off.accepted_litres==on.accepted_litres,
              "terminal outcomes disagree");
        emit(rep,false,off);emit(rep,true,on);
    }
    std::cerr<<"R9G_G1_512_LIFECYCLE_FOCAL_PASS"
             <<" exact_birth=1 exact_sink_debit=1"
             <<" workload=analytic_floor_only R9F_native_birth_age=UNOBSERVED\n";
}
