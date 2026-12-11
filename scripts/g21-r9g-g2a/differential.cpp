// R9-G1 first focal: actual Core births and MotionCore, analytic SDF only.
#include "fluids/rpl1_motion.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace sandbox::rpl;
using Clock=std::chrono::steady_clock;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static double ms(Clock::time_point start){
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
struct Result {
    std::string state;
    std::vector<double> ticks;
    double diagnostic_ms=0;
    std::size_t queries=0,hits=0,substeps=0,collisions=0,blocked=0,
        support=0,settling=0,unknown=0,conflicts=0,work=0,narrow=0,
        raw_samples=0,logical_calls=0;
    std::array<std::size_t,3> volume_ticks{};
    std::size_t fast_trials=0,fast_accepted=0,fast_fallbacks=0,
        fast_saved=0;
};
static double quantile(std::vector<double> values,double q){
    std::sort(values.begin(),values.end());
    return values.at(static_cast<std::size_t>(std::ceil(q*values.size()))-1);
}
static void xyz(std::ostream& out,Vec3 v){out<<v.x<<','<<v.y<<','<<v.z<<';';}
static Result run(const std::string& scenario,std::size_t count,bool profile,bool fast){
    Core core(512,count);
    core.add_material({"hydro:water"});
    Reservoir lake;lake.id="source";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{3,1000000}});lake.litres=1000000;lake.terrain_revision=7;
    core.add_reservoir(lake);
    int tick=-1;
    std::size_t raw_samples=0;
    const bool floor=scenario=="contact"||scenario=="slope";
    const bool horizontal=scenario=="tunnel"||scenario=="thin_wall";
    const int warm=floor||horizontal?20:4,measured=12;
    auto sdf=[&](Vec3 p,std::uint64_t revision)->std::optional<double>{
        if(profile)++raw_samples;
        if(scenario=="unknown_edit"&&tick>=warm+4&&tick<warm+6)return std::nullopt;
        if(scenario=="unknown_edit"&&tick==warm+8&&revision==8)return -1.;
        const double x=std::remainder(p.x,4.0),z=std::remainder(p.z,4.0);
        if(scenario=="wide_cave")return std::min({p.y+30.,5.-p.y,1.9-std::abs(x),1.9-std::abs(z)});
        if(scenario=="contact")return p.y;
        if(scenario=="slope")return (p.y-.02*p.z)/std::sqrt(1.0004);
        if(scenario=="tunnel")return std::min({p.y,1.3-p.y,.29-std::abs(z)});
        if(scenario=="thin_wall"){
            const double wall=x<.9?.9-x:(x>.93?x-.93:-std::min(x-.9,.93-x));
            return std::min(p.y,wall);
        }
        return 100.;
    };
    std::vector<Id> mouths;
    for(std::size_t i=0;i<count;++i){
        Opening o;o.id="mouth"+std::to_string(i);o.source=lake.id;
        const double x=4.*static_cast<double>(i%32),z=4.*static_cast<double>(i/32);
        const double y=scenario=="slope"?.75+.02*z:((floor||horizontal)? .75:2.);
        o.throat={x,y,z};o.exit=o.throat;o.outward=horizontal?Vec3{1,0,0}:Vec3{0,-1,0};
        o.terrain_revision=7;o.sill_m=.1;o.area_m2=.5;o.coefficient=.65;
        o.max_lps=5000;o.target_parcel_litres=std::array<Litres,4>{1,5,10,30}[i%4];
        o.wet_connection_certified=true;
        mouths.push_back(o.id);core.add_opening(o);
    }
    const auto birth=core.step(.05,7,sdf);
    check(birth.parcels_spawned==count&&core.parcels().size()==count,"birth load mismatch");
    for(const auto& id:mouths)core.close_opening(id);
    MotionCore motion(core);motion.enable_stream_growth();
    Result result;std::ostringstream state;state<<std::hexfloat;
    for(tick=0;tick<warm+measured;++tick){
        const auto revision=static_cast<std::uint64_t>(
            scenario=="unknown_edit"&&tick>=warm+8?(tick==warm+8?8:9):7);
        raw_samples=0;
        const auto start=Clock::now();
        // Exact bounded analytic proof for these deterministic SDFs only.
        // No production terrain sampler has the full tile-residency proof yet.
        // A false/missing revision, UNKNOWN epoch, support or seam is fallback.
        MotionCore::FreeSweepCertificate free_certificate=
            [&](const Parcel& p,Vec3 from,Vec3 to,double margin,
                std::uint64_t request_revision)->GeometryState{
                if(request_revision!=revision ||
                   scenario=="contact"||scenario=="slope" ||
                   scenario=="tunnel"||scenario=="thin_wall")
                    return GeometryState::Unknown;
                if(scenario=="unknown_edit"&&tick>=warm+4)
                    return GeometryState::Unknown;
                if(scenario=="free_fall"||scenario=="unknown_edit")
                    return GeometryState::Free; // proven constant SDF=100 at this epoch
                if(scenario=="wide_cave"){
                    // The real source function in this fixture has planes
                    // y=-30, y=5, and repeated 4m XZ cave walls at +/-1.9.
                    // Stay in one continuous cell; enclosing sphere is
                    // conservative for ANY ellipsoid orientation.
                    const double r=std::max({p.half_axes_m.x,p.half_axes_m.y,
                                             p.half_axes_m.z})+margin;
                    auto clear=[&](Vec3 v)->bool{
                        const double x=std::remainder(v.x,4.0);
                        const double z=std::remainder(v.z,4.0);
                        return v.y+30.0>r && 5.0-v.y>r &&
                            1.9-std::abs(x)>r && 1.9-std::abs(z)>r;
                    };
                    const auto cell=[](double x){return std::floor((x+2.0)/4.0);};
                    return clear(from)&&clear(to)&&
                        cell(from.x)==cell(to.x)&&cell(from.z)==cell(to.z)
                            ?GeometryState::Free:GeometryState::Unknown;
                }
                return GeometryState::Unknown;
            };
        const auto report=motion.step(.05,revision,sdf,{},
            fast?free_certificate:MotionCore::FreeSweepCertificate{});
        const double elapsed=ms(start);
        check(core.audit("hydro:water").exact(),"ledger mismatch");
        check(core.parcels().size()==count,"unexpected parcel count");
        if(scenario=="unknown_edit"&&tick>=warm+4&&tick<warm+6)
            check(report.suspended==count,"UNKNOWN did not suspend all parcels");
        if(scenario=="unknown_edit"&&tick==warm+8)
            check(report.terrain_conflicts==count,"edit did not flag conflict");
        if(tick>=warm){
            result.ticks.push_back(elapsed);
            result.queries+=report.sdf_queries;result.hits+=report.sdf_cache_hits;
            result.substeps+=report.substeps;result.collisions+=report.collisions;
            result.blocked+=report.blocked_contacts;result.unknown+=report.suspended;
            result.conflicts+=report.terrain_conflicts;result.work+=report.work_deferred;
            result.narrow+=report.narrowing_morphs;
            result.fast_trials+=report.fast_sweep_trials;
            result.fast_accepted+=report.fast_sweep_accepted;
            result.fast_fallbacks+=report.fast_sweep_fallbacks;
            result.fast_saved+=report.fast_sweep_saved_body_probes;
            if(profile){
                const auto begin=Clock::now();
                result.raw_samples+=raw_samples;
                for(const auto& p:core.parcels()){
                    const auto& s=motion.state(p.id);
                    result.support+=s.supported?1:0;
                    result.settling+=s.phase==MotionPhase::SettlingCandidate?1:0;
                    ++result.volume_ticks[p.litres<=5?0:(p.litres<=20?1:2)];
                }
                result.diagnostic_ms+=ms(begin);
            }
        }
        // Same deterministic state comparison in both modes, outside timers.
        state<<tick<<':'<<report.moved<<','<<report.collisions<<','<<report.suspended<<','
             <<report.terrain_conflicts<<','<<report.work_deferred<<','
             <<report.blocked_contacts<<','<<report.substeps<<';';
        for(const auto& p:core.parcels()){
            const auto& s=motion.state(p.id);
            check(p.position_m.finite()&&p.velocity_mps.finite()&&p.litres>0,"invalid parcel");
            state<<p.id<<','<<p.litres<<','<<p.terrain_revision<<','<<p.energy_head_m<<','
                 <<p.source_opening<<','<<p.relay_hops<<','<<static_cast<int>(s.phase)<<','
                 <<s.supported<<','<<s.blocked_contact_ticks<<','<<s.quiet_contact_ticks<<','
                 <<s.channel_shape_locked<<','<<s.retention.age_s<<';';
            xyz(state,p.position_m);xyz(state,p.velocity_mps);xyz(state,p.half_axes_m);
            xyz(state,s.surface_normal);
        }
    }
    result.state=state.str();result.logical_calls=result.queries+result.hits;
    return result;
}
static void emit(const std::string& name,std::size_t count,int rep,bool on,const Result& r){
    std::cout<<name<<','<<count<<','<<rep<<','<<on<<','<<quantile(r.ticks,.5)<<','
             <<quantile(r.ticks,.95)<<','<<r.diagnostic_ms<<','<<r.queries<<','<<r.hits<<','
             <<r.logical_calls<<','<<r.raw_samples<<','<<r.substeps<<','<<r.collisions<<','
             <<r.blocked<<','<<r.support<<','<<r.settling<<','<<r.unknown<<','<<r.conflicts<<','
             <<r.work<<','<<r.narrow<<','<<r.volume_ticks[0]<<','<<r.volume_ticks[1]<<','
             <<r.volume_ticks[2]<<','<<r.fast_trials<<','<<r.fast_accepted<<','
             <<r.fast_fallbacks<<','<<r.fast_saved<<'\n';
}
int main(){
    std::cout<<std::unitbuf<<std::setprecision(10);
    std::cout<<"case,slots,rep,diagnostic_on,median_ms,p95_ms,export_ms,sdf_misses,sdf_hits,"
        "logical_cache_calls,observed_sampler_calls,substeps,collisions,blocked,supported_ticks,"
        "settling_ticks,suspended,conflicts,deferred,narrowing,vol_1_5_ticks,vol_6_20_ticks,vol_gt20_ticks,"
        "fast_trials,fast_accepted,fast_fallbacks,fast_saved_body_checks\n";
    for(const std::string name:{"free_fall","wide_cave","contact","slope","tunnel","thin_wall","unknown_edit"}){
        for(const std::size_t slots:{1u,64u,128u,512u}){
            if(name!="free_fall"&&name!="wide_cave"&&slots!=128&&slots!=512)continue;
            std::string reference;
            for(int rep=0;rep<3;++rep){
                Result a,b;
                if(rep%2==0){a=run(name,slots,false,false);b=run(name,slots,true,true);}
                else{b=run(name,slots,true,true);a=run(name,slots,false,false);}
                check(a.state==b.state,"ON/OFF state divergence");
                if(rep==0)reference=a.state;
                else check(reference==a.state,"repetition state divergence");
                check(b.volume_ticks[0]+b.volume_ticks[1]+b.volume_ticks[2]==slots*12,
                      "volume census mismatch");
                check(a.fast_trials==0 && a.fast_accepted==0 && a.fast_saved==0,
                      "baseline path must be unchanged");
                check(b.fast_trials==b.fast_accepted+b.fast_fallbacks,
                      "fast certificate accounting mismatch");
                check((name!="free_fall"&&name!="wide_cave"&&name!="unknown_edit") ||
                      b.fast_accepted>0,"analytic free-space certificate unused");
                check(name=="contact"||name=="slope"||name=="tunnel"||
                      name=="thin_wall" ? b.fast_accepted==0:true,
                      "unproved contact/tunnel/wall skipped");
                check(b.fast_saved>=b.fast_accepted,
                      "saved body checks accounting invalid");
                if(b.fast_accepted>0)
                    check(b.queries<a.queries,
                          "certified swept space did not reduce SDF queries");
                emit(name,slots,rep,false,a);emit(name,slots,rep,true,b);
            }
        }
    }
    std::cerr<<"R9G_G2A_CERTIFIED_FAST_SWEEP_PASS exact_physical_state=1 "
        "three_ordered_pairs=1 unknown_and_edits_fallback=1 "
        "analytic_sdf_only=1 native_voxel_adapter_unsupported=1\n";
}
