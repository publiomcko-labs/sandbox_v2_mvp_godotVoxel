#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
namespace r9g_profile {
using Clock=std::chrono::steady_clock;
enum Phase {Other,Grid,Support,Pressure,Integrate,Sweep,Refine,Reseat,Narrow,Impact,Morph,Retention,Birth,Cleanup,WorldPrepare,WorldAbsorber,Coalesce,Relay,PhaseCount};
inline constexpr const char* names[]={"other","grid","support","pressure","integrate","sweep","refine","reseat","narrow","impact","morph","retention","birth","cleanup","world_prepare","world_absorber","coalesce","relay"};
inline bool enabled=false;
struct Counts {std::uint64_t ns=0,entries=0,body=0,normal=0,hit=0,miss=0,sample=0;};
inline std::array<Counts,PhaseCount> data{};
inline Phase active=Other;
inline Clock::time_point since;
inline unsigned depth=0;
inline std::uint64_t steps=0,collisions=0,blocked=0,substeps=0,world_steps=0,relay_attempts=0,relayed=0,absorbed=0,formed=0,merges=0,merge_attempts=0;
inline double motion_ms=0,absorb_ms=0,consolidate_ms=0,relay_ms=0,intake_ms=0,world_ms=0;
inline void charge(){const auto now=Clock::now();data[active].ns+=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now-since).count());since=now;}
struct Scope {
    bool on; Phase prior;
    explicit Scope(Phase phase):on(enabled),prior(active){
        if(!on)return;
        if(depth)charge();else since=Clock::now();
        ++depth;active=phase;++data[phase].entries;
    }
    void change(Phase phase){if(on){charge();active=phase;++data[phase].entries;}}
    ~Scope(){if(on){charge();--depth;active=prior;}}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
inline void body(){if(enabled)++data[active].body;}
inline void normal(){if(enabled)++data[active].normal;}
inline void cache(bool hit){if(enabled){if(hit)++data[active].hit;else ++data[active].miss;}}
struct ParcelClass {std::uint64_t count=0,ns=0,miss=0,hit=0;double distance=0,retention_age=0;};
inline std::array<ParcelClass,6*3*2> classes{};
inline std::uint64_t queries(bool hit){std::uint64_t n=0;for(const auto& v:data)n+=hit?v.hit:v.miss;return n;}
template<class Parcel,class State,class Report> struct ParcelScope{
    const Parcel& p;const State& state;const Report& report;bool on;
    decltype(p.position_m) start;Clock::time_point begin{};
    std::uint64_t hits=0,misses=0,old_collisions=0,old_blocked=0;
    ParcelScope(const Parcel& parcel,const State& st,const Report& rep):
        p(parcel),state(st),report(rep),on(enabled),start(parcel.position_m){
        if(on){begin=Clock::now();hits=report.sdf_cache_hits;misses=report.sdf_queries;old_collisions=report.collisions;old_blocked=report.blocked_contacts;}
    }
    ~ParcelScope(){if(!on)return;
        // MotionPhase ordering from pinned header: Active,Unknown,Conflict,Settling,Deferred.
        const int phase=static_cast<int>(state.phase);
        const unsigned kind=(phase==1||phase==2||phase==4)?5u:
            (report.blocked_contacts>old_blocked?4u:report.collisions>old_collisions?3u:
            phase==3?2u:state.supported?1u:0u);
        const unsigned vol=p.litres<=5?0u:p.litres<=20?1u:2u;
        auto& c=classes[(kind*3+vol)*2+(p.relay_hops?1u:0u)];
        ++c.count;c.ns+=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count());
        c.hit+=report.sdf_cache_hits-hits;c.miss+=report.sdf_queries-misses;
        c.distance+=(p.position_m-start).norm();c.retention_age+=state.retention.age_s;
    }
};
template<class R> inline void motion(const R& r){if(enabled){++steps;collisions+=r.collisions;blocked+=r.blocked_contacts;substeps+=r.substeps;}}
template<class R> inline void world(const R& r){if(enabled){++world_steps;world_ms+=r.total_ms;motion_ms+=r.motion_ms;absorb_ms+=r.absorber_ms;consolidate_ms+=r.consolidate_ms;relay_ms+=r.relay_ms;intake_ms+=r.intake_contact_ms;relay_attempts+=r.relay_attempts;relayed+=r.relayed_litres;absorbed+=r.absorbed_litres;formed+=r.formed;merges+=r.coalesced;merge_attempts+=r.coalesce_attempts;}}
inline void reset(){data={};classes={};steps=collisions=blocked=substeps=world_steps=relay_attempts=relayed=absorbed=formed=merges=merge_attempts=0;motion_ms=absorb_ms=consolidate_ms=relay_ms=intake_ms=world_ms=0;active=Other;depth=0;}
inline void dump(const char* tag,std::FILE* out=stderr){
    if(!enabled)return;
    std::fprintf(out,"R9G_PHASE_TOTAL %s steps=%llu collisions=%llu blocked=%llu substeps=%llu world_steps=%llu relay_attempts=%llu relayed_l=%llu absorbed_l=%llu formed=%llu merges=%llu merge_attempts=%llu world_ms=%.6f motion_ms=%.6f absorber_ms=%.6f consolidate_ms=%.6f relay_ms=%.6f intake_ms=%.6f\n",tag,(unsigned long long)steps,(unsigned long long)collisions,(unsigned long long)blocked,(unsigned long long)substeps,(unsigned long long)world_steps,(unsigned long long)relay_attempts,(unsigned long long)relayed,(unsigned long long)absorbed,(unsigned long long)formed,(unsigned long long)merges,(unsigned long long)merge_attempts,world_ms,motion_ms,absorb_ms,consolidate_ms,relay_ms,intake_ms);
    for(unsigned i=0;i<PhaseCount;++i){const auto& v=data[i];if(!v.entries&&!v.body&&!v.normal&&!v.hit&&!v.miss)continue;
        std::fprintf(out,"R9G_PHASE %s %s ns=%llu entries=%llu body=%llu normal=%llu hit=%llu miss=%llu\n",tag,names[i],(unsigned long long)v.ns,(unsigned long long)v.entries,(unsigned long long)v.body,(unsigned long long)v.normal,(unsigned long long)v.hit,(unsigned long long)v.miss);}
    for(unsigned i=0;i<classes.size();++i){const auto& c=classes[i];if(!c.count)continue;
        std::fprintf(out,"R9G_CLASS %s kind=%u volume_bin=%u relay=%u count=%llu ns=%llu hit=%llu miss=%llu distance_m=%.9f retention_age_sum_s=%.9f\n",tag,i/6,(i/2)%3,i%2,(unsigned long long)c.count,(unsigned long long)c.ns,(unsigned long long)c.hit,(unsigned long long)c.miss,c.distance,c.retention_age);}
}
inline void finish(){
    if(!enabled)return;
    const char* path=std::getenv("R9G_PROFILE_OUT");
    if(!path){dump("fixture");return;}
    auto* out=std::fopen(path,"w");
    if(!out){std::fputs("R9G_PROFILE_OUT_FAILED\n",stderr);return;}
    dump("fixture",out);std::fclose(out);
}
struct Driver{Driver(){const char* e=std::getenv("R9G_PROFILE");enabled=e&&e[0]=='1';std::atexit(finish);}};
inline Driver driver;
}
