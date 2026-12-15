// RF22B differential: same source compiled against exact historical and candidate headers.
#include "fluids/rpl1_motion.hpp"
#include "fluids/g20_cut_geometry.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <iomanip>
using namespace sandbox::rpl;
static constexpr double dt=.05;
static constexpr std::uint64_t revision=7;
static auto air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.;};
static void seed(Core& c,Litres litres){
    c.add_material({"hydro:water"});
    Reservoir lake;lake.id="lake";lake.material="hydro:water";
    lake.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
    lake.litres=2500;lake.terrain_revision=revision;c.add_reservoir(lake);
    Opening o;o.id="mouth";o.source="lake";o.throat={1,1.6,.5};o.exit=o.throat;
    o.outward={0,-1,0};o.terrain_revision=revision;o.sill_m=.1;o.area_m2=.15;
    o.coefficient=.65;o.target_parcel_litres=litres;o.max_lps=static_cast<double>(litres)/dt;
    o.wet_connection_certified=true;c.add_opening(o);
    auto q=c.step(dt,revision,air);
    assert(q.parcels_spawned==1&&q.emitted_litres==litres);
    c.close_opening(o.id);assert(c.audit("hydro:water").exact());
}
static Parcel& owner(Core& c){return const_cast<Parcel&>(c.parcels().front());}
struct Valley {
    double base=0.;
    std::optional<double> sample(Vec3 p,std::uint64_t rev)const{
        if(rev!=revision&&rev!=revision+1)return std::nullopt;
        // Exactly affine in each unit voxel (break at integer x=1).
        return (p.y-base-4.*std::abs(p.x-1.))/std::sqrt(17.);
    }
    GeometryState body(const Parcel& p,std::uint64_t rev)const{
        if(rev!=revision&&rev!=revision+1)return GeometryState::Unknown;
        const auto a=p.half_axes_m;
        const double extreme=std::abs(p.position_m.x-1.)+a.x+1e-6;
        const double clearance=(p.position_m.y-a.y-1e-6-base-4.*extreme)/std::sqrt(17.);
        return clearance>.002?GeometryState::Free:GeometryState::Unknown;
    }
};
static void valley(){
    Core c(16,1);seed(c,1);auto& p=owner(c);
    const double r=equivalent_radius(1),h=std::max(.035,r*.43);
    const double spread=std::sqrt(r*r*r/h);
    p.position_m={1.,.6,.5};p.half_axes_m={spread,h,spread};
    p.velocity_mps={};p.energy_head_m=p.position_m.y;
    p.terrain_revision=revision;
    const auto initial=p;
    Valley v{p.position_m.y-h-4.*spread-.0032*std::sqrt(17.)};
    auto sample=[&](Vec3 at,std::uint64_t rev){return v.sample(at,rev);};
    assert(v.body(p,revision)==GeometryState::Free);
    auto central=retention_observe(p,revision,sample);assert(central&&!central->floor);
    MotionCore motion(c);motion.enable_stream_growth();
    int first=-1;
#ifdef RF22B_CANDIDATE
    std::size_t tries=0,proofs=0,queries=0;
    bool resident=true;
    MotionCore::LocalFloorCertificate local=[&](const Parcel& at,std::uint64_t rev){
        if(!resident)return LocalFloorResult{LocalFloorStatus::Unknown};
        return rf22b_local_floor(at,rev,sample,[&](const Parcel& body,std::uint64_t r2){return v.body(body,r2);});
    };
#endif
    for(int tick=0;tick<45;++tick){
#ifdef RF22B_CANDIDATE
        const auto report=motion.step(dt,revision,sample,{},{},{},local);
        tries+=report.rf22b_floor_attempts;proofs+=report.rf22b_floor_accepted;
        queries+=report.rf22b_floor_samples;
        assert(report.rf22b_floor_attempts<=32);
#else
        motion.step(dt,revision,sample);
#endif
        assert(c.parcels().size()==1&&c.audit("hydro:water").exact());
        assert(p.id==initial.id&&p.litres==initial.litres&&p.material==initial.material);
        assert((p.position_m-initial.position_m).norm()<1e-12);
        assert(p.velocity_mps.norm()<1e-12&&std::abs(p.energy_head_m-initial.energy_head_m)<1e-12);
        assert((p.half_axes_m-initial.half_axes_m).norm()<1e-12);
        if(motion.retention_candidate(p.id)&&first<0)first=tick;
        std::cout<<std::setprecision(17)<<"KIN "<<tick<<' '<<p.id<<' '<<p.litres<<' '
            <<p.position_m.x<<' '<<p.position_m.y<<' '<<p.position_m.z<<' '
            <<p.velocity_mps.x<<' '<<p.velocity_mps.y<<' '<<p.velocity_mps.z<<' '
            <<p.half_axes_m.x<<' '<<p.half_axes_m.y<<' '<<p.half_axes_m.z<<' '
            <<p.energy_head_m<<'\n';
    }
    const auto& hist=motion.state(p.id).retention;
#ifdef RF22B_CANDIDATE
    assert(first==40&&hist.alternate_floor&&motion.retention_candidate(p));
    assert(tries==45&&proofs==45&&queries>0&&queries<=45*48);
    assert(std::abs(hist.current.x-p.position_m.x)>1e-3);
    r14::RevisionCache cache(revision);cache.next_frame(1800);
    auto minimum=r14::g20_connected_minimum(hist,revision,sample,cache);
    assert(minimum&&(hist.current-*minimum).norm()<1e-9);
    std::cout<<"LOCAL "<<tries<<' '<<proofs<<' '<<queries<<" seed=known ledger=exact\n";
    Parcel changed=p;changed.half_axes_m.x*=1.01;
    assert(!motion.retention_candidate(changed));
    resident=false;motion.step(dt,revision,sample,{},{},{},local);
    assert(!motion.retention_candidate(p));
    resident=true;motion.step(dt,revision,sample,{},{},{},local);
    assert(!motion.retention_candidate(p)&&motion.state(p.id).retention.age_s==0.);
    motion.step(dt,revision+1,sample,{},{},{},local);
    assert(!motion.retention_candidate(p)&&motion.state(p.id).retention.age_s==0.);
#else
    assert(first==-1&&hist.current_known&&!hist.current_floor&&hist.age_s>=2.);
#endif
    std::cout<<"FIRST "<<first<<'\n';
}
static void core_transaction(){
    Core c(16,1);seed(c,3);const auto id=owner(c).id;
    Reservoir r;r.id="receiver";r.material="hydro:water";r.capacity=Capacity({{0,0},{1,2}});
    r.litres=0;r.terrain_revision=revision;c.add_reservoir(r);
    // The existing transaction API requires external contact certification;
    // this control tests accounting/headroom ONLY, not physical admission.
    assert(c.absorb_at(0,"receiver")==2);
    assert(c.parcels().size()==1&&owner(c).id==id&&owner(c).litres==1);
    assert(c.absorb_at(0,"receiver")==0&&c.reservoir("receiver").litres==2);
    assert(c.audit("hydro:water").exact());
    std::cout<<"TRANSACTION partial=2 residual=1 full_refusal=0 ledger=exact\n";
}
#ifdef RF22B_CANDIDATE
static void controls(){
    RetentionConfig config;RetentionHistory h;Parcel p;p.id=91;p.litres=1;
    p.position_m={1,.6,.5};p.half_axes_m={.08,.035,.08};p.terrain_revision=revision;
    RetentionObservation central{{1,.565,.5},false},alternate{{1.08,.55,.5},true};
    for(int i=0;i<80;++i)h.observe(central,revision,dt,config);
    assert(h.age_s>2&&!h.candidate(config));
    h.observe_alternate(alternate,p,revision,dt,config);
    assert(h.age_s==0&&!h.candidate(config));
    for(int i=0;i<39;++i)h.observe_alternate(alternate,p,revision,dt,config);
    assert(!h.candidate(config));
    h.observe_alternate(alternate,p,revision,0.,config);assert(!h.candidate(config));
    h.observe_alternate(alternate,p,revision,dt,config);assert(h.candidate(config));
    auto joined=RetentionHistory::joined(h,h,config);assert(!joined.candidate(config));
    h.pause("unknown");h.observe_alternate(alternate,p,revision,dt,config);
    assert(h.age_s==0&&!h.candidate(config));
    p.litres=2;h.observe_alternate(alternate,p,revision,dt,config);assert(h.age_s==0);
    alternate.lower.x+=.002;h.observe_alternate(alternate,p,revision,dt,config);assert(h.age_s==0);
    p.terrain_revision=revision+1;
    h.observe_alternate(alternate,p,revision+1,dt,config);assert(h.age_s==0);
    h.observe({central.lower,true},revision+1,dt,config);assert(!h.alternate_floor&&h.age_s==0);
    RetentionHistory legacy;
    for(int i=0;i<41;++i)legacy.observe({central.lower,true},revision,dt,config);
    assert(legacy.candidate(config));
    auto body=[](const Parcel&,std::uint64_t){return GeometryState::Free;};
    auto far=[](Vec3 at,std::uint64_t)->std::optional<double>{return at.y+1.;};
    auto wall=[](Vec3 at,std::uint64_t)->std::optional<double>{return at.x-1.06;};
    auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
    p.litres=1;p.terrain_revision=revision;
    assert(rf22b_local_floor(p,revision,far,body).status!=LocalFloorStatus::Certified);
    assert(rf22b_local_floor(p,revision,wall,body).status!=LocalFloorStatus::Certified);
    assert(rf22b_local_floor(p,revision,unknown,body).status==LocalFloorStatus::Unknown);
    Valley v{p.position_m.y-p.half_axes_m.y-4.*p.half_axes_m.x-.0032*std::sqrt(17.)};
    auto sample=[&](Vec3 at,std::uint64_t rev){return v.sample(at,rev);};
    auto blocked=[](const Parcel&,std::uint64_t){return GeometryState::Unknown;};
    assert(rf22b_local_floor(p,revision,sample,blocked).status==LocalFloorStatus::BodyUnproved);
    assert(rf22b_local_floor(p,revision+1,sample,body).status==LocalFloorStatus::Unknown);
    std::size_t attempts=0,deferred=0;
    for(int i=0;i<32;++i)assert(rf22b_take_floor_attempt(attempts,deferred));
    assert(!rf22b_take_floor_attempt(attempts,deferred)&&attempts==32&&deferred==1);
    std::cout<<"CONTROLS clock/unknown/revision/merge/central/remote/wall/body/budget pass\n";
}
#endif
static void free_fall(){
    Core c(16,1);seed(c,1);auto& p=owner(c);
    p.position_m={1.,1.6,.5};p.velocity_mps={};p.energy_head_m=1.6;
    const double start=p.position_m.y;
    MotionCore m(c);m.enable_stream_growth();
#ifdef RF22B_CANDIDATE
    MotionCore::LocalFloorCertificate local=[](const Parcel&,std::uint64_t){
        assert(false&&"free fall must not spend local floor work");
        return LocalFloorResult{LocalFloorStatus::Unknown};
    };
    const auto q=m.step(dt,revision,air,{},{},{},local);
    assert(q.rf22b_floor_attempts==0);
#else
    m.step(dt,revision,air);
#endif
    assert(p.position_m.y<start&&!m.retention_candidate(p.id)&&c.audit("hydro:water").exact());
    std::cout<<std::setprecision(17)<<"FALL "<<p.position_m.y<<' '<<p.velocity_mps.y<<' '<<p.energy_head_m<<'\n';
}
int main(){
    valley();free_fall();core_transaction();
#ifdef RF22B_CANDIDATE
    controls();
#endif
    std::cout<<"RF22B_DIFFERENTIAL_COMPLETE\n";
}
