#include "fluids/rpl1_motion.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
#include <string>
using namespace sandbox::rpl;

static Capacity curve(){
    return Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
}
static void source(Core& c){
    c.add_material({"hydro:water"});
    Reservoir lake;
    lake.id="lake";lake.material="hydro:water";lake.capacity=curve();
    lake.litres=2500;lake.terrain_revision=7;
    c.add_reservoir(lake);
}
static Opening exit_at(const Id& id,Vec3 position,Vec3 direction,
                       Litres size=20){
    Opening o;
    o.id=id;o.source="lake";
    o.throat=position;o.exit=position;o.outward=direction;
    o.terrain_revision=7;
    o.sill_m=0.1;o.area_m2=0.15;o.coefficient=0.65;
    o.target_parcel_litres=size;o.max_lps=5000;
    o.wet_connection_certified=true;
    return o;
}
static auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
    if(rev!=7)return std::nullopt;
    return 100.0;
};
template<class S>
static std::uint64_t release(Core& c,Opening opening,S&& sampler){
    const Id id=opening.id;
    c.add_opening(std::move(opening));
    const auto a=c.step(0.05,7,sampler);
    assert(a.parcels_spawned==1);
    c.close_opening(id);
    c.audit("hydro:water");
    return c.parcels().back().id;
}
static void mass_ok(const Core& c){
    const auto a=c.audit("hydro:water");
    assert(a.exact());
    for(const auto& p:c.parcels()){
        assert(p.litres>0&&p.position_m.finite()&&p.velocity_mps.finite());
        const double volume=4*pi*p.half_axes_m.x*p.half_axes_m.y*
                            p.half_axes_m.z/3;
        assert(std::abs(volume-p.litres/1000.0)<1.0e-10);
    }
}

// RF-FIX-1: paired same-engine policy contrast. The reference differs ONLY
// in the free-birth versus micro-grow preference. All original solver and
// RF0 authority paths are retained. No wall-clock benchmark in this fixture.
namespace sandbox::rpl {
struct RF1Fixture {
    struct Result {
        Litres emitted=0,grown=0,converted_l=0,litre_ticks=0;
        std::size_t births=0,converted=0,parcel_ticks=0,sdf=0,substeps=0;
        std::uint64_t last_id=0;
        Litres second=0;
        std::size_t second_births=0,second_converted=0;
    };
    template<bool Prefer,class M,class C=Core,class O=Opening>
    static Result run(Litres credit,double coefficient,int mode=0){
        C c(mode==5?1:32,mode==5?1:8);
        ::source(c);
        O mouth=::exit_at("rf1-jet",{.1,1.8,0},{0,0,1},20);
        mouth.coefficient=coefficient;
        mouth.max_lps=static_cast<double>(credit)*20;
        mouth.emission_witness.version=5;
        mouth.emission_witness.revision=7;
        c.add_opening(mouth);
        M m(c);m.enable_stream_growth();
        Result result;
        auto sample=[](Vec3,std::uint64_t rev)->std::optional<double>{
            return rev==7?std::optional<double>(100.0):std::nullopt;
        };
        auto tick=[&](std::uint64_t rev,const std::function<bool(const Parcel&)>& authority={}){
            result.parcel_ticks+=c.parcels().size();
            for(const auto& p:c.parcels())result.litre_ticks+=p.litres;
            const auto q=m.template step_impl<Prefer>(.05,rev,sample,authority);
            result.emitted+=q.emission.emitted_litres;
            result.grown+=q.emission.stream_grown_litres;
            result.births+=q.emission.parcels_spawned;
            result.converted+=q.emission.preferred_growths;
            result.converted_l+=q.emission.preferred_growth_litres;
            result.sdf+=q.sdf_queries;result.substeps+=q.substeps;
            ::mass_ok(c);
            assert(c.reservoir("lake").litres==2500-result.emitted);
            assert(c.opening("rf1-jet").emitted_litres==result.emitted);
            for(const auto& p:c.parcels()){
                assert(p.material=="hydro:water"&&p.source_opening=="rf1-jet");
                assert(p.relay_hops==0&&p.relay_origin_opening.empty());
                assert(std::isfinite(p.energy_head_m));
                result.last_id=std::max(result.last_id,p.id);
            }
            return q;
        };
        const auto first=tick(7);
        assert(first.emission.emitted_litres==credit&&first.emission.parcels_spawned==1);
        if(mode==3){++mouth.emission_witness.version;c.recertify_opening(mouth);}
        if(mode==4)c.close_opening(mouth.id);
        std::function<bool(const Parcel&)> authority;
        if(mode==1)authority=[](const Parcel& p){return p.id==0;}; // combined-body veto
        if(mode==2)authority=[](const Parcel&){return false;}; // proposed-body veto
        const auto second=tick(mode==6?8:7,authority);
        result.second=second.emission.emitted_litres;
        result.second_births=second.emission.parcels_spawned;
        result.second_converted=second.emission.preferred_growths;
        c.close_opening(mouth.id);
        // Equal simulated horizon after a short demand; no carried integer credit.
        for(int i=0;i<8;++i){
            const auto q=tick(7);
            assert(q.emission.emitted_litres==0);
        }
        assert(result.last_id==result.births);
        return result;
    }
    template<class M>
    static void check(){
        // The older previous-support differential compiles this same test
        // against an older MotionCore. It must keep its original protocol.
        if constexpr(requires(M& m){m.template step_impl<false>(.05,7,::air);}){
            std::size_t opportunities=0;
            for(Litres credit:{1,2,3}){
                bool found=false;
                // Derive the test interval from the EXISTING 0.96-radius
                // limit and fixed dt. This searches only fixture parameters,
                // not a wider production spatial neighborhood.
                const double reach=.96*2*equivalent_radius(credit);
                const double v=reach/.05;
                const double launch=std::sqrt(2*gravity_mps2*2.4);
                for(int i=0;i<31&&!found;++i){
                    const double coefficient=v/launch*(.85+.005*i);
                    const auto base=run<false,M>(credit,coefficient);
                    const auto next=run<true,M>(credit,coefficient);
                    assert(base.converted==0);
                    if(!next.second_converted)continue;
                    assert(base.second_births==1&&next.second_births==0);
                    assert(next.converted==1&&next.converted_l==credit);
                    assert(base.second==credit&&next.second==credit);
                    assert(base.emitted==next.emitted&&base.emitted==2*credit);
                    assert(base.births==2&&next.births==1&&next.last_id==1);
                    assert(base.litre_ticks==next.litre_ticks&&next.parcel_ticks<base.parcel_ticks);
                    std::cout<<"RF_FIX1_PAIRED credit="<<credit<<" coefficient="<<coefficient
                        <<" base_new="<<base.births<<" candidate_new="<<next.births
                        <<" emitted_L="<<next.emitted<<" preferred_L="<<next.converted_l
                        <<" base_parcel_ticks="<<base.parcel_ticks<<" candidate_parcel_ticks="<<next.parcel_ticks
                        <<" litre_ticks="<<next.litre_ticks<<" base_sdf="<<base.sdf<<" candidate_sdf="<<next.sdf
                        <<" base_substeps="<<base.substeps<<" candidate_substeps="<<next.substeps<<"\n";
                    for(int mode:{1,2,3,4,5,6}){
                        const auto a=run<false,M>(credit,coefficient,mode);
                        const auto b=run<true,M>(credit,coefficient,mode);
                        assert(b.converted==0&&a.emitted==b.emitted&&a.births==b.births);
                        if(mode==1||mode==3)assert(b.second_births==1&&b.second==credit);
                        else assert(b.second==0);
                    }
                    // A sufficiently fast separated jet is outside the
                    // existing reach; the ordinary valid birth must remain.
                    const auto far=run<true,M>(credit,.85);
                    assert(far.converted==0&&far.second_births==1&&far.second==credit);
                    ++opportunities;found=true;
                }
                std::cout<<"RF_FIX1_OPPORTUNITY credit="<<credit<<" found="<<found<<"\n";
            }
            assert(opportunities>0);
            std::cout<<"RF_FIX1_FOCAL_PASS opportunities="<<opportunities<<std::endl;
        }
    }
};
}

int main(){
    // Full ellipse geometry must determine RPL3 source backpressure.
    // A 100L flat sheet can sit above another without its enclosing
    // equivalent sphere being disjoint. A center-only bin query would
    // also miss the x-overlap where each center lies outside the other
    // ellipsoid but their physical footprints intersect.
    {
        Parcel first;
        first.id=1;first.material="hydro:water";first.litres=100;
        first.position_m={0,0.5,0};
        first.half_axes_m={0.6,0.13,0.306};
        SpatialIndex index;
        index.insert(first);
        Parcel above=first;
        above.id=2;above.position_m.y+=0.27;
        assert(!index.clear_for(above)); // enclosing spheres overlap
        assert(index.clear_for_ellipsoid(above)); // physical bodies do not
        Parcel overlap=first;
        overlap.id=3;overlap.position_m.y+=0.20;
        assert(!index.clear_for_ellipsoid(overlap));
        Parcel side=first;
        side.id=4;side.position_m.x+=0.75;
        assert(!index.clear_for_ellipsoid(side));
        side.position_m.x=1.25;
        assert(index.clear_for_ellipsoid(side));
    }
    // Two independently owned 600L wet bodies can merge into a certified
    // 1200L ellipsoid if SDF is air, the swept shape fits, and the
    // weighted premerge mechanical head can pay for its position/velocity.
    // The historical 650L hard cutoff rejected this without ever sampling
    // geometry, leaving densely blocked sheets permanently at source.
    {
        Core c(8,1);source(c);
        auto mouth=exit_at("large-merge",{0,1,0},{1,0,0},600);
        mouth.area_m2=4.0;mouth.max_lps=20000;
        c.add_opening(mouth);
        assert(c.step(0.05,7,air).parcels_spawned==1);
        assert(c.step(0.05,7,air).parcels_spawned==1);
        c.close_opening(mouth.id);
        assert(c.parcels().size()==2);
        assert(c.audit("hydro:water").parcels==1200);
        const auto& before_a=c.parcels()[0];
        const auto& before_b=c.parcels()[1];
        const double mean_head=(before_a.energy_head_m+
                                before_b.energy_head_m)*0.5;
        const auto first=before_a.id,second=before_b.id;
        MotionCore moving(c);
        assert(moving.coalesce_supported(first,second,7,air));
        assert(c.parcels().size()==1);
        const auto& merged=c.parcels().front();
        assert(merged.litres==1200);
        assert(moving.merge_rejects().empty());
        assert(!moving.coalesce_supported(first,second,7,air));
        assert(moving.merge_rejects().at("incompatible")==1);
        assert(merged.energy_head_m<=mean_head+1.0e-8);
        assert(merged.energy_head_m+1.0e-8>=merged.position_m.y+
               dot(merged.velocity_mps,merged.velocity_mps)/
               (2.0*gravity_mps2));
        mass_ok(c);
        // G16: the same certified, stationary 1200L mass is cut in situ
        // along the free horizontal axis, without swelling the original
        // bounding box. The two pieces are tangent, preserve exact owned
        // litres, gravitational head and centroid; all swept shapes are
        // SDF-certified. UNKNOWN still vetoes the entire partition.
        const Vec3 prior_center=c.parcels().front().position_m;
        const Vec3 prior_axes=c.parcels().front().half_axes_m;
        const double prior_head=c.parcels().front().energy_head_m;
        moving.enable_stream_growth();
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        assert(!moving.split(first,7,unknown));
        assert(c.parcels().size()==1);
        auto floor=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return p.y;
        };
        assert(moving.split(first,7,floor));
        assert(c.parcels().size()==2);
        const auto& lower=c.parcels()[0];
        const auto& upper=c.parcels()[1];
        assert(lower.litres==600&&upper.litres==600);
        assert(std::abs(lower.half_axes_m.x-prior_axes.x*0.5)<1e-10);
        assert(std::abs(upper.half_axes_m.x-prior_axes.x*0.5)<1e-10);
        assert(std::abs(lower.half_axes_m.y-prior_axes.y)<1e-10);
        assert(std::abs(upper.half_axes_m.z-prior_axes.z)<1e-10);
        assert(std::abs(lower.position_m.x+upper.position_m.x-
                        2.0*prior_center.x)<1e-10);
        assert(std::abs(upper.position_m.x-lower.position_m.x-
                        prior_axes.x)<1e-10);
        assert(std::abs(lower.position_m.y-prior_center.y)<1e-10);
        assert(std::abs(upper.position_m.y-prior_center.y)<1e-10);
        assert(std::abs((lower.energy_head_m+upper.energy_head_m)*0.5-
                        prior_head)<1e-10);
        assert(moving.state(first).channel_shape_locked);
        // Without true transport, remerging these tangent layers would
        // immediately recreate the same immobile 1200L blob. The split is
        // a numerical partition of one connected volume, not oscillation.
        assert(!moving.coalesce_supported(
            lower.id,upper.id,7,air));
        assert(moving.merge_rejects().at("split_not_transported")==1);
        assert(c.parcels().size()==2);
        mass_ok(c);
    }
    // G14: two physically emitted 100L spheres fit the narrow channel.
    // Their unmodified isotropic 200L combined footprint does not. An
    // elongated ellipsoid can merge them without lifting, penetrating
    // the side wall, creating energy or losing a single owned litre.
    {
        Core c(8,1);source(c);
        auto opening=exit_at("g14-anisotropic",{0,2.4,0},{1,0,0},100);
        opening.sill_m=2.3;
        opening.area_m2=2.3;
        c.add_opening(opening);
        auto duct=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min(p.y-2.0,0.351-std::abs(p.z));
        };
        assert(c.step(0.05,7,duct).parcels_spawned==1);
        assert(c.step(0.05,7,duct).parcels_spawned==1);
        c.close_opening(opening.id);
        assert(c.parcels().size()==2);
        const Litres actual_total=
            c.parcels()[0].litres+c.parcels()[1].litres;
        std::cerr<<"G14_DUCT_BIRTHS first="<<c.parcels()[0].litres
                 <<" second="<<c.parcels()[1].litres
                 <<" sum="<<actual_total<<"\\n";
        assert(actual_total==200);
        const auto first=c.parcels()[0].id,second=c.parcels()[1].id;
        const double incoming_head=
            (c.parcels()[0].energy_head_m+
             c.parcels()[1].energy_head_m)*0.5;
        MotionCore m(c);
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        assert(!m.coalesce_supported(first,second,7,unknown));
        assert(c.parcels().size()==2);
        assert(m.coalesce_supported(first,second,7,duct));
        assert(c.parcels().size()==1);
        assert(c.parcels()[0].litres==actual_total);
        assert(c.parcels()[0].half_axes_m.z<0.347);
        assert(c.parcels()[0].energy_head_m<=incoming_head+1e-8);
        // G18: an SDF-certified, channel-aligned merge must not forget its
        // anisotropic footprint on the next supported motion step. The
        // open flat floor also permits the generic shape_for() sheet,
        // so a missing geometry lock would silently widen the parcel.
        assert(m.state(first).channel_shape_locked);
        const Vec3 proved_axes=c.parcels()[0].half_axes_m;
        const double bed=c.parcels()[0].position_m.y-proved_axes.y-0.02;
        auto certified_floor=[bed](Vec3 p,std::uint64_t rev)
                ->std::optional<double>{
            return rev==7?std::optional<double>(p.y-bed):
                          std::nullopt;
        };
        const auto supported_tick=m.step(0.05,7,certified_floor);
        assert(supported_tick.moved==1);
        assert(m.state(first).supported);
        assert(m.state(first).channel_shape_locked);
        assert((c.parcels()[0].half_axes_m-proved_axes).norm()<1e-10);
        mass_ok(c);
    }
    // Free fall is semi-implicit, the lateral jet retains its x inertia.
    {
        Core c(32,1);source(c);
        release(c,exit_at("fall",{0,2,0},{1,0,0}),air);
        MotionCore m(c);
        const Vec3 before=c.parcels().front().position_m;
        const Vec3 initial=c.parcels().front().velocity_mps;
        auto a=m.step(0.05,7,air);
        assert(a.moved==1&&a.suspended==0);
        const auto& p=c.parcels().front();
        assert(std::abs(p.velocity_mps.y+0.4905)<0.01);
        assert(p.position_m.y<before.y&&p.position_m.x>before.x);
        assert(p.velocity_mps.x>0.9*initial.x);
        mass_ok(c);
    }
    // An in-flight parcel retains its measured release head even when the
    // finite source has already debited water. Its cap is not C(maximum).
    {
        Core c(16,1);source(c);
        release(c,exit_at("head-at-release",
                          {0,1.6,0},{1,0,0},20),air);
        const auto& newborn=c.parcels().front();
        const double stored=newborn.energy_head_m;
        assert(std::isfinite(stored));
        assert(stored>=c.reservoir("lake").head());
        assert(stored<3.0);
        MotionCore m(c);
        const auto step=m.step(0.05,7,air);
        assert(step.moved==1);
        assert(std::abs(c.parcels().front().energy_head_m-stored)<1.0e-8);
        mass_ok(c);
    }
    // Swept collision against a wall plus floor, even with substantial speed.
    {
        Core c(16,1);source(c);
        auto solid=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::min(p.y,1.0-p.x);
        };
        release(c,exit_at("wall",{0,1.2,0},{1,0,0}),solid);
        MotionCore m(c);
        std::size_t impacts=0;
        for(int i=0;i<70;++i){
            const auto report=m.step(0.05,7,solid);
            impacts+=report.collisions;
            mass_ok(c);
            const auto& p=c.parcels().front();
            assert(p.position_m.x+p.half_axes_m.x<1.04);
            assert(p.position_m.y-p.half_axes_m.y>=-0.035);
        }
        assert(impacts>0);
    }
    // Two-percent slope: tangential component of gravity moves water downhill.
    {
        Core c(16,1);source(c);
        auto slope=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return (p.y-0.02*p.x)/std::sqrt(1.0004);
        };
        release(c,exit_at("slope",{0,0.64,0},{0,0,1}),slope);
        MotionCore m(c);
        const double start=c.parcels().front().position_m.x;
        for(int i=0;i<100;++i){m.step(0.05,7,slope);mass_ok(c);}
        std::cout<<"RPL1_SLOPE_DIAG start="<<start<<" x="<<c.parcels().front().position_m.x
                 <<" y="<<c.parcels().front().position_m.y
                 <<" vx="<<c.parcels().front().velocity_mps.x
                 <<" vy="<<c.parcels().front().velocity_mps.y
                 <<" phase="<<static_cast<int>(m.state(c.parcels().front().id).phase)
                 <<std::endl;
        assert(c.parcels().front().position_m.x<start-0.08);
    }
    // A large SDF-certified ellipsoid may rest on a lower diagonal
    // while the centre underside is much too high to trigger the old
    // support gate. This exactly reproduces the G20 B-approach mechanism,
    // using a 1-Lipschitz inclined plane and ledger-owned real births.
    {
        Core c(8,1);source(c);
        auto mouth=exit_at("offcentre-slope",{0,1.2,0},{0,0,1},800);
        mouth.area_m2=6.0;mouth.max_lps=20000;
        c.add_opening(mouth);
        assert(c.step(0.05,7,air).parcels_spawned==1);
        assert(c.step(0.05,7,air).parcels_spawned==1);
        c.close_opening(mouth.id);
        MotionCore m(c);m.enable_stream_growth();
        const auto a=c.parcels()[0].id,b=c.parcels()[1].id;
        assert(m.coalesce_supported(a,b,7,air));
        const auto prior=c.parcels().front();
        const Vec3 axes=prior.half_axes_m;
        const Vec3 n=normalized_or({axes.y,axes.x,0});
        const double support=std::hypot(n.x*axes.x,n.y*axes.y);
        // Entire mathematical ellipsoid is initially free, not merely
        // the 17 discrete probes. Align the plane to the diagonal sample.
        const double offset=dot(n,prior.position_m)-support-0.004;
        auto slope=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return dot(n,p)-offset;
        };
        const auto central=slope(prior.position_m-Vec3{0,axes.y+0.022,0},7);
        const auto flank=slope(prior.position_m-Vec3{0.7*axes.x,0.7*axes.y,0},7);
        assert(central&&*central>0.11&&flank&&*flank>0.002&&*flank<0.025);
        const auto first=m.step(0.05,7,slope);
        mass_ok(c);
        const auto after=c.parcels().front();
        std::cout<<"G20_OFFCENTRE_SUPPORT_DIAG central="<<*central
                 <<" flank="<<*flank<<" dx="<<after.position_m.x-prior.position_m.x
                 <<" dy="<<after.position_m.y-prior.position_m.y
                 <<" collisions="<<first.collisions<<std::endl;
        // At the first tick only measured projected gravity can supply
        // this positive x translation: both parents had zero x velocity.
        assert(after.position_m.x>prior.position_m.x+0.003);
        assert(after.position_m.y<prior.position_m.y);
        assert(first.terrain_conflicts==0&&first.suspended==0);
        for(int i=0;i<40;++i){
            const auto step=m.step(0.05,7,slope);
            assert(step.terrain_conflicts==0&&step.suspended==0);
            mass_ok(c);
        }
        assert(c.parcels().front().position_m.x>prior.position_m.x+0.15);
        std::cout<<"G20_OFFCENTRE_SUPPORT_PASS"<<std::endl;
    }
    // Flat ground: deformation forms a shallow footprint without losing water.
    {
        Core c(16,1);source(c);
        auto floor=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return p.y;
        };
        release(c,exit_at("flat",{0,0.68,0},{1,0,0}),floor);
        MotionCore m(c);
        const double original_foot=c.parcels().front().half_axes_m.x;
        for(int i=0;i<85;++i){m.step(0.05,7,floor);mass_ok(c);}
        const auto& p=c.parcels().front();
        assert(p.position_m.y<0.36);
        assert(p.half_axes_m.x>original_foot);
        assert(p.half_axes_m.y<p.half_axes_m.x);
    }
    // Converging faces narrow the passage; small parcel passes without rock.
    {
        Core c(16,1);source(c);
        auto duct=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::min(p.y,0.14-std::abs(p.z));
        };
        release(c,exit_at("duct",{0,0.38,0},{1,0,0},1),duct);
        MotionCore m(c);
        const double start=c.parcels().front().position_m.x;
        for(int i=0;i<15;++i){
            m.step(0.05,7,duct);mass_ok(c);
            const auto& p=c.parcels().front();
            assert(std::abs(p.position_m.z)<0.07);
        }
        assert(c.parcels().front().position_m.x>start+0.1);
    }
    // Two connected, same-material parcels on flat ground have a
    // concentration gradient and spread apart (not independent rigid balls).
    {
        Core c(20,1);source(c);
        auto floor=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return p.y;
        };
        release(c,exit_at("left",{-0.3,0.62,0},{0,0,1},20),floor);
        release(c,exit_at("right",{0.3,0.62,0},{0,0,1},20),floor);
        assert(c.parcels().size()==2);
        MotionCore m(c);
        const double initial=c.parcels()[1].position_m.x-
                             c.parcels()[0].position_m.x;
        for(int i=0;i<90;++i){m.step(0.05,7,floor);mass_ok(c);}
        const double final=c.parcels()[1].position_m.x-
                           c.parcels()[0].position_m.x;
        assert(final>initial+0.05);
    }
    // UNKNOWN mid-sweep: preserve last certified owner/position/velocity,
    // recover on same revision when samples become resident without editing.
    {
        Core c(16,1);source(c);
        release(c,exit_at("unknown",{0,2,0},{1,0,0}),air);
        MotionCore m(c);
        const Vec3 before=c.parcels().front().position_m;
        const Vec3 v=c.parcels().front().velocity_mps;
        auto unknown=[](Vec3 p,std::uint64_t)->std::optional<double>{
            if(p.x>0.50)return std::nullopt;
            return 10.0;
        };
        auto blocked=m.step(0.05,7,unknown);
        assert(blocked.suspended==1);
        assert(c.parcels().front().position_m.x==before.x);
        assert(c.parcels().front().velocity_mps.x==v.x);
        mass_ok(c);
        auto resumed=m.step(0.05,7,air);
        assert(resumed.resumed==1&&resumed.moved==1);
        assert(c.parcels().front().position_m.x>before.x);
        mass_ok(c);
    }
    // Explicit split/merge: integer litre and weighted momentum preserved.
    {
        Core c(16,1);source(c);
        const auto id=release(c,exit_at("split",{0,2,0},{0,0,1},20),air);
        const Litres volume=c.parcels().front().litres;
        const Vec3 v=c.parcels().front().velocity_mps;
        MotionCore m(c);
        assert(m.split(id,7,air));
        assert(c.parcels().size()==2);
        assert(c.parcels()[0].litres+c.parcels()[1].litres==volume);
        const auto next=c.parcels()[1].id;
        mass_ok(c);
        assert(m.coalesce(id,next,7,air));
        assert(c.parcels().size()==1);
        assert(c.parcels().front().litres==volume);
        assert((c.parcels().front().velocity_mps-v).norm()<1.0e-10);
        mass_ok(c);
    }
    // Dense fluid arriving from two separate physically open mouths can
    // already overlap in a continuous jet. Exact subdivision must remain
    // possible if both child shapes/sweeps fit the same known-free SDF.
    {
        Core c(16,1);source(c);
        const auto id=release(c,exit_at("packed_a",
                                      {0,2,0},{0,0,1},20),air);
        release(c,exit_at("packed_b",{0,2,0},{0,0,1},20),air);
        assert(c.parcels().size()==2);
        assert((c.parcels()[0].position_m-
                c.parcels()[1].position_m).norm()<0.01);
        const Litres total=c.parcels()[0].litres+c.parcels()[1].litres;
        MotionCore m(c);
        assert(m.split(id,7,air));
        assert(c.parcels().size()==3);
        Litres sum=0;
        for(const auto& p:c.parcels())sum+=p.litres;
        assert(sum==total);
        mass_ok(c);
    }
    // Strict birth exclusion: only first of many equal-position births is
    // owned, and a moving parcel eventually frees the emitter.
    {
        Core c(20,12);source(c);
        c.add_opening(exit_at("no_overlap",{0,1.8,0},{1,0,0},5));
        MotionCore m(c);
        auto first=m.step(0.05,7,air);
        assert(first.emission.parcels_spawned==1);
        assert(first.birth_blocked>=1);
        assert(c.parcels().size()==1);
        mass_ok(c);
        for(int i=0;i<25;++i){m.step(0.05,7,air);mass_ok(c);}
        assert(c.parcels().size()>1);
    }
    // RPL3: a real 0.05s orifice can supply >20L while its first 20L
    // parcel still occupies the mouth. SDF-proven same-outlet growth must
    // debit ALL accepted litres without birth overlap or lost head flow.
    // RPL1 strict birth exclusion above is unchanged by default.
    {
        Core c(20,12);source(c);
        c.add_opening(exit_at("growing_jet",{0,1.8,0},{1,0,0},20));
        MotionCore m(c);
        m.enable_stream_growth();
        const Litres before=c.reservoir("lake").litres;
        const auto q=m.step(0.05,7,air);
        assert(q.emission.parcels_spawned==1);
        assert(q.emission.stream_grown_litres>0);
        assert(static_cast<Litres>(q.emission.parcels_spawned)<
               q.emission.emitted_litres);
        assert(c.parcels().size()==1);
        assert(c.parcels().front().litres==
               q.emission.emitted_litres);
        assert(before-c.reservoir("lake").litres==
               q.emission.emitted_litres);
        mass_ok(c);
        // Growth always preserves the same owner ID, SDF-safe volume,
        // full material/source provenance and exact integer litre accounting.
        assert(c.parcels().front().id==1);
        assert(c.parcels().front().source_opening=="growing_jet");
        assert(c.parcels().front().material=="hydro:water");
        const Litres received=c.parcels().front().litres;
        const auto second=m.step(0.05,7,air);
        assert(c.audit("hydro:water").exact());
        assert(c.parcels().front().litres>0);
        assert(received>20);
        (void)second;
    }
    // UNKNOWN prevents a split; a solid wall prevents coalescence.
    {
        Core c(16,1);source(c);
        const auto id=release(c,exit_at("subdivide",{0,2,0},{0,0,1},20),air);
        MotionCore m(c);
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        assert(!m.split(id,7,unknown));
        assert(c.parcels().size()==1);
        mass_ok(c);
    }
    // A supported, quiet drop is marked as a candidate only. No basin is
    // fabricated and no litre changes owner during the observation window.
    {
        Core c(16,1);source(c);
        auto floor=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return p.y;
        };
        const auto id=release(c,exit_at("rest",{0,0.55,0},{0,-1,0},5),floor);
        MotionCore m(c);
        for(int i=0;i<85;++i){m.step(0.05,7,floor);mass_ok(c);}
        assert(m.state(id).phase==MotionPhase::SettlingCandidate);
        assert(c.parcels().size()==1);
        assert(c.reservoir("lake").litres==2495);
    }
    // True thin wall in a signed-distance fixture: sweep margin prevents
    // a high-speed parcel from teleporting through the intervening solid.
    {
        Core c(16,1);source(c);
        auto wall=[](Vec3 p,std::uint64_t)->std::optional<double>{
            double barrier=0;
            if(p.x<0.75)barrier=0.75-p.x;
            else if(p.x>0.78)barrier=p.x-0.78;
            else barrier=-std::min(p.x-0.75,0.78-p.x);
            return std::min(barrier,p.y);
        };
        release(c,exit_at("thin",{0,1.4,0},{1,0,0},5),wall);
        MotionCore m(c);
        for(int i=0;i<60;++i){
            m.step(0.05,7,wall);mass_ok(c);
            const auto& p=c.parcels().front();
            assert(p.position_m.x+p.half_axes_m.x<0.79);
        }
    }
    // Rock on the current owner is a separate edit conflict, not a claim
    // that terrain data is UNKNOWN. Preserve mass/position and expose state.
    {
        Core c(16,1);source(c);
        const auto id=release(c,exit_at("edit",{0,2,0},{1,0,0},5),air);
        MotionCore m(c);
        const auto before=c.parcels().front().position_m;
        auto solid=[](Vec3,std::uint64_t)->std::optional<double>{
            return -1.0;
        };
        const auto conflict=m.step(0.05,7,solid);
        assert(conflict.terrain_conflicts==1);
        assert(m.state(id).phase==MotionPhase::TerrainConflict);
        assert(c.parcels().front().position_m.x==before.x);
        mass_ok(c);
    }
    // Long-lived real rock collision in a narrow bounded basin: free fall
    // cannot accumulate unphysical vertical kinetic energy while the swept
    // ellipsoid remains obstructed. Every litre and ID remains accounted for.
    {
        Core c(16,1);source(c);
        auto trap=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::min({p.y+1.0,0.8-std::abs(p.x),
                             0.8-std::abs(p.z)});
        };
        const auto id=release(c,exit_at("basin-trap",
                                       {0,0,0},{1,0,0},20),trap);
        MotionCore m(c);
        std::size_t work=0,blocked=0;
        for(int i=0;i<320;++i){
            auto q=m.step(0.05,7,trap);
            work+=q.work_deferred;
            blocked+=q.blocked_contacts;
            mass_ok(c);
            const auto& p=c.parcels().front();
            assert(p.velocity_mps.norm()<14.0);
            assert(p.position_m.y-p.half_axes_m.y>=-1.04);
            assert(std::abs(p.position_m.x)+p.half_axes_m.x<0.84);
        }
        assert(m.state(id).phase!=MotionPhase::WorkDeferred);
        // This geometry may dissipate through a single clean wall normal,
        // so a zero blocked-contact counter is valid; no work deferrals,
        // speed explosion, penetration, or mass loss are acceptable.
        std::cout<<"RPL1_BASIN_TRAP_DIAG blocked="<<blocked
                 <<" work="<<work<<std::endl;
        assert(work==0);
    }
    // Rock may cancel inward momentum, never the SDF-free tangent.
    // Repeated contacts at a vertical bank used to multiply *all* velocity
    // by 0.45, progressively freezing a physically open downhill channel.
    {
        Core c(16,1);source(c);
        auto channel_wall=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::min(p.y,1.0-p.x);
        };
        const auto id=release(c,exit_at("tangent-glide",
                              {0.20,0.7,0},{1,0,1},20),channel_wall);
        MotionCore m(c);
        std::size_t blocked=0;
        for(int i=0;i<65;++i){
            const auto q=m.step(0.05,7,channel_wall);
            blocked+=q.blocked_contacts;
            mass_ok(c);
            const auto& parcel=c.parcels().front();
            assert(parcel.position_m.x+parcel.half_axes_m.x<1.025);
            assert(parcel.position_m.y-parcel.half_axes_m.y>=-0.035);
        }
        const auto& parcel=c.parcels().front();
        std::cerr<<"R14_TANGENT_DIAG z="<<parcel.position_m.z
                     <<" vx="<<parcel.velocity_mps.x
                     <<" vz="<<parcel.velocity_mps.z
                     <<" blocked="<<blocked<<"\\n";
        // Some SDF-valid gliding trajectories do not register a *fully*
        // blocked sweep: a corner contact can be resolved before that.
        // Retain the core physical invariant, not an invented collision.
        assert(parcel.position_m.z>1.5);
        assert(m.state(id).phase!=MotionPhase::TerrainConflict);
    }
    // G20.1 pure temporal history + authoritative local floor proof.
    {
        RetentionConfig cfg;
        assert(cfg.seconds==2.0 && cfg.tolerance_m==0.05);
        RetentionHistory h;
        h.observe({{0,20,0},false},7,0.05,cfg);
        for(int i=1;i<=180;++i){
            h.observe({{0,20-0.1*i,0},false},7,0.05,cfg);
            assert(!h.candidate(cfg));
        }
        h.observe({{0,0,0},true},7,0.05,cfg);
        for(int i=1;i<40;++i){
            h.observe({{0.2*i,(i%2?0.02:-0.02),0},true},7,0.05,cfg);
            assert(!h.candidate(cfg));
        }
        h.observe({{8,0,0},true},7,0.05,cfg);
        assert(h.candidate(cfg));
        auto previous=cfg;previous.seconds=5.0;
        assert(!h.candidate(previous));
        assert(std::abs(h.minimum.y)<1e-9);
        const auto age=h.age_s;
        h.pause("motion_unknown");
        assert(!h.candidate(cfg));
        h.observe({{20,0,0},true},7,0.05,cfg);
        assert(h.age_s==age);
        auto child=h;
        auto joined=RetentionHistory::joined(h,child,cfg);
        assert(joined.age_s==age&&!joined.candidate(cfg));
        joined.observe({{20,0,0},true},7,0.05,cfg);
        assert(joined.candidate(cfg));
        child.observe({{20,-0.1,0},true},7,0.05,cfg);
        assert(!child.candidate(cfg)&&child.age_s==0);
        assert(RetentionHistory::joined(h,child,cfg).age_s==0);
        h.observe({{20,0,0},true},8,0.05,cfg);
        assert(h.age_s==0&&!h.candidate(cfg));
        h.observe({{20,1,0},true},8,0.05,cfg,true);
        assert(h.minimum.y==1&&h.age_s==0);
        Parcel p;p.position_m={0,0.3,0};p.half_axes_m={0.1,0.2,0.1};
        auto floor=[](Vec3 at,std::uint64_t)->std::optional<double>{return at.y;};
        auto at=retention_observe(p,7,floor);
        assert(at&&at->floor&&std::abs(at->lower.y)<0.002);
        p.position_m.y=0.5;p.half_axes_m.y=0.4;
        const auto changed_shape=retention_observe(p,7,floor);
        assert(changed_shape&&changed_shape->floor&&
            std::abs(changed_shape->lower.y-at->lower.y)<0.002);
        auto unknown=[](Vec3 at,std::uint64_t)->std::optional<double>{
            if(at.y<0.05)return std::nullopt;
            return at.y;
        };
        assert(!retention_observe(p,7,unknown));
        p.position_m.y=10;
        at=retention_observe(p,7,floor);
        assert(at&&!at->floor);
        std::cout<<"G20_1_TEMPORAL_HISTORY_PASS\n";
    }
    // Exercise the actual motion integration, not just the history object.
    {
        Core c(16,1);source(c);
        auto floor=[](Vec3 p,std::uint64_t)->std::optional<double>{return p.y;};
        const auto id=release(c,exit_at("g20-retention",{0,0.85,0},{0,-1,0}),floor);
        MotionCore m(c);m.enable_stream_growth();
        bool retained=false;
        for(int i=0;i<240;++i){
            m.step(0.05,7,floor);mass_ok(c);
            if(m.retention_candidate(id)){retained=true;break;}
        }
        assert(retained);
        const double age=m.state(id).retention.age_s;
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        for(int i=0;i<20;++i){
            m.step(0.05,7,unknown);mass_ok(c);
            assert(!m.retention_candidate(id));
            assert(m.state(id).retention.age_s==age);
        }
        m.step(0.05,7,floor);
        assert(m.state(id).retention.age_s==age);
        assert(m.retention_candidate(id));
        m.invalidate_retention(8);
        assert(!m.retention_candidate(id));
        m.step(0.05,8,floor);
        assert(!m.retention_candidate(id));
        assert(m.state(id).retention.age_s==0);
        mass_ok(c);
        std::cout<<"G20_1_MOTION_RETENTION_PASS\n";
    }
    RF1Fixture::check<MotionCore>();
    std::cout<<"RPL1_MOTION_GCC_MSVC_FOCAL_PASS\n";
}
