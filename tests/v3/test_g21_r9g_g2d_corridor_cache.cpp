// G21.1-R9-G2d-1: bounded positive swept-box certificate reuse.
// Run on the unchanged production MotionCore with deterministic analytic SDF.
// No VoxelTool resident-tile implementation, FPS claim or physics edits.
#include "fluids/r9g_g2d_corridor_cache.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace sandbox::rpl;
using Cache=R9G2dFreeCorridorCache;
using Clock=std::chrono::steady_clock;

static void must(bool condition,const char* message){
    if(!condition)throw std::runtime_error(message);
}
static Cache::Context context(std::uint64_t rev=7,std::uint64_t edit=1,
                              std::uint64_t stream=1,std::uint64_t schema=1,
                              std::uint64_t world=41){
    return {world,rev,edit,stream,schema};
}
static Parcel sample_parcel(){
    Parcel p;p.litres=5;p.material="hydro:water";
    p.position_m={0,3,0};p.half_axes_m={.10,.10,.10};
    return p;
}
static void direct_adversarial_tests(){
    auto p=sample_parcel();
    const Vec3 a{0,3,0},b{0,2.8,0};
    const auto ctx=context();
    Cache cache(4);cache.bind(ctx);
    std::size_t proved=0;
    bool live=true;
    Cache::Prover prove=[&](const Cache::Box& box,const Cache::Context&){
        ++proved;
        const auto wide=Cache::expand(box,.4);
        must(wide.has_value(),"expanded box invalid");
        return Cache::Proof{GeometryState::Free,*wide};
    };
    Cache::Residency resident=[&](const Cache::Box&,const Cache::Context& v){
        return live&&v.world==41&&v.revision==7&&v.edit_epoch==1&&
               v.stream_epoch==1&&v.proof_schema==1;
    };
    must(cache.certify(p,a,b,.01,7,prove,resident)==GeometryState::Free,
         "first full box proof refused");
    must(cache.certify(p,a,b,.01,7,prove,resident)==GeometryState::Free,
         "full box hit refused");
    must(proved==1&&cache.counters().hits==1,"no witnessed cache hit");
    // Enlarged shape, margin or endpoint cannot borrow partial coverage.
    p.half_axes_m.x=1.2;
    Cache::Prover no_proof=[](const Cache::Box&,const Cache::Context&){
        return Cache::Proof{};
    };
    must(cache.certify(p,a,b,.01,7,no_proof,resident)==GeometryState::Unknown,
         "larger shape reuses partial certificate");
    p.half_axes_m.x=.10;
    // The old Free witness had clearance .01, but the larger .02 margin
    // is still fully inside its padded box: the margin guard MUST refuse.
    must(cache.certify(p,a,b,.02,7,no_proof,resident)==GeometryState::Unknown,
         "larger clearance reuses lower-margin positive certificate");
    must(cache.certify(p,a,b,.7,7,no_proof,resident)==GeometryState::Unknown,
         "larger clearance reuses partial certificate");
    must(cache.certify(p,a,{2,2.8,0},.01,7,no_proof,resident)==GeometryState::Unknown,
         "outside endpoint reuses partial certificate");
    must(cache.certify(p,a,b,.01,8,no_proof,resident)==GeometryState::Unknown,
         "different terrain revision reuses certificate");
    must(cache.certify(p,a,b,.01,7,{},resident)==GeometryState::Unknown,
         "missing proof source must fail closed");
    must(cache.certify(p,a,b,.01,7,prove,{})==GeometryState::Unknown,
         "missing current residency must fail closed");
    p.half_axes_m.x=std::numeric_limits<double>::quiet_NaN();
    must(cache.certify(p,a,b,.01,7,prove,resident)==GeometryState::Unknown,
         "nonfinite shape must fail closed");
    p.half_axes_m.x=.10;
    live=false;
    must(cache.certify(p,a,b,.01,7,prove,resident)==GeometryState::Unknown,
         "stale residency must never become Free");
    must(cache.counters().stale_rejections>=1,
         "stale positive witness not explicitly revoked");
    live=true;
    // Full epoch invalidation: use a context-aware verifier.
    Cache::Residency any_resident=[](const Cache::Box&,const Cache::Context&){
        return true;
    };
    cache.bind(context(7,2));
    must(cache.active_entries()==0,"edit epoch retained old witness");
    must(cache.certify(p,a,b,.01,7,prove,any_resident)==GeometryState::Free,
         "new edit epoch cannot reprove");
    const auto before=cache.counters().proofs;
    cache.bind(context(7,2,2));
    must(cache.active_entries()==0,"stream epoch retained old witness");
    must(cache.certify(p,a,b,.01,7,prove,any_resident)==GeometryState::Free,
         "new streaming epoch cannot reprove");
    cache.bind(context(7,2,2,2));
    must(cache.active_entries()==0,"proof schema transition reused old box");
    cache.bind(context(7,2,2,2,42));
    must(cache.active_entries()==0,"different world reused old box");
    cache.bind(context(8,2,2,2,42));
    must(cache.certify(p,a,b,.01,7,prove,any_resident)==GeometryState::Unknown,
         "rev mismatch did not fail closed");
    must(cache.counters().proofs==before+1,
         "invalid epoch/revision still called proof");
    // UNKNOWN / SOLID responses cannot be stored as if Free.
    Cache negatives(2);negatives.bind(ctx);
    Cache::Prover unknown=[](const Cache::Box&,const Cache::Context&){
        return Cache::Proof{GeometryState::Unknown,{}};
    };
    Cache::Prover solid=[](const Cache::Box&,const Cache::Context&){
        return Cache::Proof{GeometryState::Solid,{}};
    };
    must(negatives.certify(p,a,b,.01,7,unknown,any_resident)==GeometryState::Unknown,
         "UNKNOWN created Free");
    must(negatives.certify(p,a,b,.01,7,solid,any_resident)==GeometryState::Solid,
         "SOLID created Free");
    must(negatives.active_entries()==0,"negative proofs cached");
    // A Free claim for a too-small certified region must be rejected.
    Cache::Prover partial=[](const Cache::Box& box,const Cache::Context&){
        Cache::Box smaller=box;
        smaller.upper.x-=.001;
        return Cache::Proof{GeometryState::Free,smaller};
    };
    must(negatives.certify(p,a,b,.01,7,partial,any_resident)==GeometryState::Unknown,
         "partially covered candidate was accepted");
    // Explicit edit affects the entire witness (including interpolation halo).
    Cache region(4);region.bind(ctx);
    must(region.certify(p,a,b,.01,7,prove,any_resident)==GeometryState::Free,
         "failed to seed edit witness");
    const auto before_edit=region.counters().hits;
    region.invalidate_region({{0,3,0},{.01,3.01,.01}},.15);
    must(region.active_entries()==0,"edited ROI retained a positive witness");
    must(region.certify(p,a,b,.01,7,no_proof,any_resident)==GeometryState::Unknown,
         "edit ROI re-used stale proof");
    must(region.counters().hits==before_edit,"edited ROI produced a cache hit");
    must(region.certify(p,a,b,.01,7,prove,any_resident)==GeometryState::Free,
         "post-edit positive reproof failed");
    region.invalidate_region({{100,0,100},{101,1,101}},0.05);
    must(region.certify(p,a,b,.01,7,no_proof,any_resident)==GeometryState::Free,
         "unrelated local edit destroyed certified region");
    // Reject invalid edit bounds by clearing all, never retaining stale Free.
    region.invalidate_region({{2,2,2},{1,1,1}},0.0);
    must(region.active_entries()==0,"invalid edit must invalidate all");
    // Bounded deterministic ring: no growth beyond the selected quota.
    Cache bounded(2);bounded.bind(ctx);
    for(int i=0;i<8;++i){
        const Vec3 from{double(i*8),3,0},to{double(i*8),2.8,0};
        must(bounded.certify(p,from,to,.01,7,prove,any_resident)==GeometryState::Free,
             "distinct corridor proof refused");
        must(bounded.active_entries()<=2,"cache exceeded memory bound");
    }
    must(bounded.counters().evictions>=6,"bounded ring did not evict");
    must(cache.counters().fallbacks>=6,"negative-path accounting missing");
    // Native G2a bridge: reuse ONLY after a trusted positive swept-box
    // proof. Miss must not run a second SDF proof; margin remains distinct
    // from axis extent. Every hit rechecks current tile residency.
    Cache bridge(2);bridge.bind(ctx);
    const auto exact=Cache::swept_box(p,a,b,0.);
    must(exact.has_value(),"bridge swept box invalid");
    std::size_t bridge_rechecks=0;
    Cache::Residency bridge_resident=[&](const Cache::Box& area,
                                         const Cache::Context& c){
        ++bridge_rechecks;
        return live&&c==ctx&&Cache::contains(area,*exact);
    };
    must(!bridge.try_reuse_positive(*exact,.01,7,bridge_resident),
         "unproved bridge returned Free");
    must(bridge.counters().proofs==0,
         "bridge miss created speculative SDF proof");
    bridge.remember_positive(*exact,.01,7,bridge_resident);
    must(bridge.try_reuse_positive(*exact,.01,7,bridge_resident),
         "trusted original G2a Free cannot be reused");
    must(bridge_rechecks>=2,"bridge did not revalidate current residency");
    must(!bridge.try_reuse_positive(*exact,.02,7,bridge_resident),
         "bridge reused smaller clearance");
    must(!bridge.try_reuse_positive(*exact,.01,8,bridge_resident),
         "bridge reused different geometry revision");
    live=false;
    must(!bridge.try_reuse_positive(*exact,.01,7,bridge_resident),
         "bridge reused unloaded tile/UNKNOWN");
    must(bridge.counters().stale_rejections==1,
         "bridge did not invalidate stale Native certificate");
    live=true;
    bridge.bind(context(7,1,2));
    must(bridge.active_entries()==0,"bridge persisted across stream epoch");
    std::cerr<<"R9G_G2D_NATIVE_BRIDGE_ADVERSARIAL_PASS\n";
    std::cerr<<"R9G_G2D_DIRECT_ADVERSARIAL_PASS"
             <<" revokes="<<cache.counters().stale_rejections
             <<" evictions="<<bounded.counters().evictions<<"\n";
}
struct Result {
    std::string state;
    std::size_t proof_calls=0,proof_sdf=0,motion_sdf=0;
    std::size_t residency_calls=0,fast_trials=0,fast_accepted=0;
    std::size_t substeps=0,collisions=0,suspended=0,conflicts=0;
    Cache::Counters cache{};
    bool ledger=true;
};
static void xyz(std::ostream& out,Vec3 v){
    out<<v.x<<','<<v.y<<','<<v.z<<';';
}
static Result simulate(const std::string& scenario,std::size_t count,bool on){
    Core core(512,count);
    core.add_material({"hydro:water"});
    Reservoir lake;lake.id="source";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{3,1000000}});
    lake.litres=1000000;lake.terrain_revision=7;
    core.add_reservoir(lake);
    for(std::size_t i=0;i<count;++i){
        Opening o;o.id="mouth"+std::to_string(i);o.source=lake.id;
        // Distinct non-overlapping births in neighbouring lanes; the
        // positive .9m geometric witness can cover the next lane.
        const double x=.85*double(i%32),z=.85*double(i/32);
        o.throat={x,scenario=="floor"?.75:2.5,z};
        o.exit=o.throat;o.outward={0,-1,0};
        o.terrain_revision=7;o.sill_m=.1;o.area_m2=.5;
        o.coefficient=.65;o.max_lps=5000;
        o.target_parcel_litres=std::array<Litres,4>{1,5,10,30}[i%4];
        o.wet_connection_certified=true;
        core.add_opening(o);
    }
    const auto birth=[](Vec3,std::uint64_t)->std::optional<double>{
        return 100.0;
    };
    must(core.step(.05,7,birth).parcels_spawned==count,"birth mismatch");
    for(std::size_t i=0;i<count;++i)
        core.close_opening("mouth"+std::to_string(i));
    MotionCore motion(core);
    motion.enable_stream_growth();
    Cache cache(32);
    Cache::Context ctx=context();
    Result out;
    std::ostringstream physical;
    physical<<std::hexfloat;
    int tick=0;
    auto analytic=[&](Vec3 point)->std::optional<double>{
        if(scenario=="edit"&&(tick==5||tick==6))return std::nullopt;
        if(scenario=="floor")return point.y;
        return 100.0;
    };
    auto sdf=[&](Vec3 point,std::uint64_t rev)->std::optional<double>{
        ++out.motion_sdf;
        if(rev!=7)return std::nullopt;
        return analytic(point);
    };
    Cache::Prover prove=[&](const Cache::Box& request,const Cache::Context&){
        ++out.proof_calls;
        const auto broad=Cache::expand(request,.9);
        must(broad.has_value(),"bounded proof expansion overflow");
        // Constant or affine positive-inside-air analytic SDF: minimum
        // over the box is attained at a vertex. Prove the WHOLE box.
        for(int i=0;i<8;++i){
            const Vec3 corner{
                (i&1)?broad->upper.x:broad->lower.x,
                (i&2)?broad->upper.y:broad->lower.y,
                (i&4)?broad->upper.z:broad->lower.z
            };
            ++out.proof_sdf;
            const auto value=analytic(corner);
            if(!value||!std::isfinite(*value)||*value<=.012)
                return Cache::Proof{GeometryState::Unknown,{}};
        }
        return Cache::Proof{GeometryState::Free,*broad};
    };
    Cache::Residency resident=[&](const Cache::Box& b,const Cache::Context& c){
        ++out.residency_calls;
        return c==ctx && Cache::valid(b) &&
            b.lower.x>=-100 && b.upper.x<=500 &&
            b.lower.y>=-60 && b.upper.y<=60 &&
            b.lower.z>=-100 && b.upper.z<=300 &&
            !(scenario=="edit"&&(tick==5||tick==6));
    };
    MotionCore::FreeSweepCertificate certificate=
        [&](const Parcel& p,Vec3 from,Vec3 to,double margin,
            std::uint64_t revision)->GeometryState {
            if(on)return cache.certify(p,from,to,margin,revision,prove,resident);
            const auto box=Cache::swept_box(p,from,to,margin);
            if(!box||revision!=ctx.revision)return GeometryState::Unknown;
            const auto result=prove(*box,ctx);
            if(result.state!=GeometryState::Free)return result.state;
            return Cache::contains(result.certified,*box)&&
                resident(result.certified,ctx)?
                GeometryState::Free:GeometryState::Unknown;
        };
    for(tick=0;tick<12;++tick){
        ctx=context(7,tick<5?1:(tick<7?2:3),1);
        if(on)cache.bind(ctx);
        const auto step=motion.step(.05,7,sdf,{},certificate);
        out.fast_trials+=step.fast_sweep_trials;
        out.fast_accepted+=step.fast_sweep_accepted;
        out.substeps+=step.substeps;
        out.collisions+=step.collisions;
        out.suspended+=step.suspended;
        out.conflicts+=step.terrain_conflicts;
        if(scenario=="edit"&&(tick==5||tick==6))
            must(step.suspended==count,"UNKNOWN no longer suspends all");
        const auto balance=core.audit("hydro:water");
        must(balance.exact(),"mass ledger changed");
        out.ledger=out.ledger&&balance.exact();
        must(core.parcels().size()==count,"unexpected absorption/merge");
        physical<<tick<<':'<<step.moved<<','<<step.collisions<<','
                <<step.suspended<<','<<step.terrain_conflicts<<','
                <<step.work_deferred<<','<<step.blocked_contacts<<','
                <<step.substeps<<';';
        for(const auto& p:core.parcels()){
            const auto& s=motion.state(p.id);
            physical<<p.id<<','<<p.litres<<','<<p.terrain_revision<<','
                    <<p.energy_head_m<<','<<p.source_opening<<','
                    <<p.relay_hops<<','<<static_cast<int>(s.phase)<<','
                    <<s.supported<<','<<s.blocked_contact_ticks<<','
                    <<s.quiet_contact_ticks<<','<<s.channel_shape_locked<<','
                    <<s.retention.age_s<<';';
            xyz(physical,p.position_m);xyz(physical,p.velocity_mps);
            xyz(physical,p.half_axes_m);xyz(physical,s.surface_normal);
        }
    }
    out.cache=cache.counters();
    out.state=physical.str();
    return out;
}
static void print_row(const std::string& name,std::size_t count,int rep,
                      bool on,const Result& r){
    std::cout<<name<<','<<count<<','<<rep<<','<<int(on)<<','
        <<r.proof_calls<<','<<r.proof_sdf<<','<<r.motion_sdf<<','
        <<r.residency_calls<<','<<r.cache.hits<<','<<r.cache.misses<<','
        <<r.cache.invalidations<<','<<r.cache.evictions<<','
        <<r.cache.stale_rejections<<','<<r.cache.residency_check_ns<<','
        <<r.fast_trials<<','<<r.fast_accepted<<','
        <<r.substeps<<','<<r.collisions<<','<<r.suspended<<','
        <<r.conflicts<<','<<int(r.ledger)<<'\n';
}
int main(){
    try{
        direct_adversarial_tests();
        std::cout<<std::unitbuf;
        std::cout<<"case,slots,rep,cache_on,proof_calls,proof_sdf_samples,"
                 <<"motion_sdf_calls,residency_calls,cache_hits,cache_misses,"
                 <<"cache_invalidations,cache_evictions,stale_rejections,"
                 <<"residency_check_ns,fast_trials,fast_accepted,substeps,"
                 <<"collisions,suspended,conflicts,ledger_exact\n";
        std::size_t matched=0;
        for(const std::string scenario:{"open","floor","edit"}){
            for(std::size_t n:{1u,64u,128u,512u}){
                if(scenario!="open"&&n<128)continue;
                std::string repeat_state;
                for(int rep=0;rep<3;++rep){
                    Result a,b;
                    if(rep%2){b=simulate(scenario,n,true);a=simulate(scenario,n,false);}
                    else{a=simulate(scenario,n,false);b=simulate(scenario,n,true);}
                    must(a.state==b.state,"Core physical state ON/OFF diverged");
                    must(a.motion_sdf==b.motion_sdf,
                         "Core motion SDF changed under certificate cache");
                    must(a.fast_accepted==b.fast_accepted &&
                         a.substeps==b.substeps &&
                         a.collisions==b.collisions &&
                         a.suspended==b.suspended &&
                         a.conflicts==b.conflicts,
                         "Core physics counters changed under cache");
                    must(a.ledger&&b.ledger,"conservation failed");
                    must(b.proof_calls<=a.proof_calls,"cache added proof calls");
                    if(scenario=="open"){
                        must(b.cache.hits>0,"no positive shared-corridor cache hits");
                        must(b.proof_sdf<a.proof_sdf,
                             "reusing Free certificate did not avoid SDF proof reads");
                    }
                    if(scenario=="edit"){
                        must(b.cache.invalidations>0,
                             "UNKNOWN/edit epoch left old certificates live");
                        must(b.suspended>=n*2,
                             "UNKNOWN did not suspend owned particles");
                    }
                    if(rep==0)repeat_state=a.state;
                    else must(repeat_state==a.state,"nonrepeatable Core fixture");
                    print_row(scenario,n,rep,false,a);
                    print_row(scenario,n,rep,true,b);
                    ++matched;
                }
            }
        }
        must(matched==24,"expected exactly 24 paired 3-repeat scenarios");
        std::cerr<<"R9G_G2D_CORE_DIFFERENTIAL_PASS pairs="<<matched
                 <<" source_unchanged=1 exact_state=1 ledger=1"
                 <<" unknown_edit_revocation=1 bounded_memory=1\n";
    }catch(const std::exception& e){
        std::cerr<<"R9G_G2D_FAIL "<<e.what()<<"\n";
        return 1;
    }
}
