// RF22B causal diagnosis only. No change to production source or water.
#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
constexpr std::uint64_t rev=37;
constexpr double reserve=0.002001;
struct Region {
    Vec3 lo,hi;
    // Optional normalized half-space: n*p + offset > 0.
    Vec3 n{};double offset=100.;
    double clearance(Vec3 p)const{
        return std::min({p.x-lo.x,hi.x-p.x,p.y-lo.y,hi.y-p.y,p.z-lo.z,hi.z-p.z,
            dot(n,p)+offset});
    }
};
struct Scene {
    std::vector<Region> regions;
    bool missing=false;double unknown_lo=-.4,unknown_hi=-.3;
    std::uint64_t revision=rev;
    std::optional<double> operator()(Vec3 p,std::uint64_t r)const{
        if(r!=revision||(missing&&p.y>=unknown_lo&&p.y<=unknown_hi))return std::nullopt;
        double v=-1e9;
        for(const auto& box:regions)v=std::max(v,box.clearance(p));
        return v;
    }
};
// Independent continuous analytic witness: intersection of linear
// inequalities in t for each convex region eroded by the full AABB.
// Merge coverage intervals; no sampled-centre shortcut or assumption
// that endpoints imply path clearance. UNKNOWN vetoes the whole envelope.
// Only applies to these declared analytic fixtures, not arbitrary VoxelTool.
static bool segment(const Scene& s,Vec3 a,Vec3 b,Vec3 axes,std::uint64_t r){
    if(r!=s.revision||!a.finite()||!b.finite()||!axes.finite())return false;
    if(s.missing&&std::min(a.y,b.y)-axes.y<=s.unknown_hi&&
                 std::max(a.y,b.y)+axes.y>=s.unknown_lo)return false;
    const auto d=b-a;
    std::vector<std::pair<double,double>> ranges;
    for(const auto& box:s.regions){
        double lo=0.,hi=1.;bool valid=true;
        const auto constraint=[&](double c,double v){
            if(std::abs(v)<1e-12){if(c<0.)valid=false;}
            else if(v>0.)lo=std::max(lo,-c/v);
            else hi=std::min(hi,-c/v);
        };
        const Vec3 q=axes+Vec3{reserve,reserve,reserve};
        constraint(a.x-box.lo.x-q.x,d.x);constraint(box.hi.x-a.x-q.x,-d.x);
        constraint(a.y-box.lo.y-q.y,d.y);constraint(box.hi.y-a.y-q.y,-d.y);
        constraint(a.z-box.lo.z-q.z,d.z);constraint(box.hi.z-a.z-q.z,-d.z);
        const double extent=std::abs(box.n.x)*q.x+std::abs(box.n.y)*q.y+std::abs(box.n.z)*q.z;
        constraint(dot(box.n,a)+box.offset-extent,dot(box.n,d));
        if(valid&&lo<=hi)ranges.emplace_back(lo,hi);
    }
    std::sort(ranges.begin(),ranges.end());double end=0.;
    for(auto [a0,b0]:ranges){
        if(a0>end+1e-12)return false;
        end=std::max(end,b0);
        if(end>=1.-1e-12)return true;
    }
    return false;
}
static bool descending(const Scene& s,const std::vector<Vec3>& path,Vec3 axes,std::uint64_t r){
    if(path.size()<2)return false;
    for(std::size_t i=1;i<path.size();++i)
        if(path[i].y>path[i-1].y+1e-12||!segment(s,path[i-1],path[i],axes,r))return false;
    return true;
}
static Parcel parcel(Vec3 at){
    Parcel p;p.id=1;p.litres=3;p.material="hydro:water";p.position_m=at;p.terrain_revision=rev;
    double radius=std::cbrt(.003/(4*pi/3));p.half_axes_m={radius,radius,radius};
    return p;
}
static Scene shaft(double w){
    Scene s;
    s.regions={{{-.65,.20,-.65},{.65,1.5,.65}},
               {{-w,-.90,-w},{w,.55,w}},
               {{-.5625,-1.25,-.5625},{.5625,-.50,.5625}}};
    return s;
}
static std::optional<double> column(const Scene& s,Vec3 point,double depth,
                                   bool& unknown,bool& budget,std::uint64_t r=rev,
                                   std::size_t allowance=1800){
    RevisionCache cache(r);cache.next_frame(allowance);
    const auto v=g20_column_floor(point,r,s,cache,depth);
    unknown=cache.pending_unknown();budget=cache.pending_budget();return v;
}
static void deep_open_unknown(){
    auto p=parcel({0,.60,0});
    auto s=shaft(.30);
    auto ob=retention_observe(p,rev,s);assert(ob&&!ob->floor);
    bool u=false,b=false;
    auto local=column(s,p.position_m,.25,u,b);assert(!local&&!u&&!b);
    auto bed=column(s,p.position_m,14.,u,b);assert(bed&&std::abs(*bed+1.25)<.002&&!u&&!b);
    assert(descending(s,{p.position_m,{0,-1.10,0}},p.half_axes_m,rev));
    // Bounded open column: absence at 14m is NOT absence globally.
    Scene open;open.regions={{{-20,-40,-20},{20,3,20}}};
    auto none=column(open,p.position_m,14.,u,b);assert(!none&&!u&&!b);
    auto deeper=column(open,p.position_m,42.,u,b);assert(deeper&&std::abs(*deeper+40)<.002);
    // Above .25 SDF, retention observes lower position only, not the
    // entire .25m ray. Unknown can be latent past the early return.
    auto missing=open;missing.missing=true;missing.unknown_lo=.30;missing.unknown_hi=.49;
    const auto early=retention_observe(p,rev,missing);assert(early&&!early->floor);
    auto denied=column(missing,p.position_m,14.,u,b);assert(!denied&&u&&!b);
    assert(!descending(missing,{p.position_m,{0,-1.10,0}},p.half_axes_m,rev));
    auto limited=column(s,p.position_m,14.,u,b,rev,1);assert(!limited&&!u&&b);
    std::cout<<"RF22B_DEPTH floor25=0 bed14="<<*bed<<" bound14_open=1 floor_beyond_bound="<<*deeper
             <<" early_unknown_masked=1 explicit_unknown=1 budget_distinct=1\n";
}
static void offset_flank(){
    // A supporting plane with upward normal .2 is not a central floor.
    // The vertical shaft is displaced: initial direct column ends in
    // a shelf below the 25cm reach; the free monotone route turns first.
    const double nx=std::sqrt(.96),ny=.2;
    Scene s;
    s.regions={{{-.50,.15,-.30},{.85,1.50,.30},{nx,ny,0},.0},
               {{.40,-.90,-.30},{.85,.65,.30}},
               {{.1875,-1.25,-.5625},{1.3125,-.50,.5625}}};
    auto p=parcel({-.015,.60,0});
    const auto near=s(p.position_m-Vec3{p.half_axes_m.x,0,0},rev);
    assert(near&&*near>0.&&*near<.025&&ny>.15);
    const auto ob=retention_observe(p,rev,s);assert(ob&&!ob->floor);
    // Independent continuous AABB proof, not a claim that this is the
    // actual Motion trajectory or that quiet water should be absorbed.
    const std::vector<Vec3> path={p.position_m,{.625,.59,0},{.625,-1.10,0}};
    assert(descending(s,path,p.half_axes_m,rev));
    assert(!descending(s,{p.position_m,{p.position_m.x,-1.10,0}},p.half_axes_m,rev));
    bool u=false,b=false;
    auto bed=column(s,path[1],14.,u,b);assert(bed&&std::abs(*bed+1.25)<.002);
    std::cout<<"RF22B_OFFSET_FLANK normal_y="<<ny<<" central_floor25=0 monotone_offset_path=1 bed="<<*bed<<"\n";
}
static void capacity_and_fissure(){
    const auto p=parcel({0,.60,0});
    auto s=shaft(.30);
    G20Geometry g;g.initialize({0,-1.25,0},-1.25,rev);
    RevisionCache cache(rev);CutVerdict v=CutVerdict::CpuDebt;
    for(int i=0;i<240;++i){
        cache.next_frame(1800);v=g.advance(rev,s,cache);
        if(v==CutVerdict::Closed||v==CutVerdict::PhysicalOpen)break;
    }
    assert(v==CutVerdict::Closed&&g.retained.capacity.size()>=2);
    const auto cap=g.retained.capacity.back();
    // Only the first closed prefix, not a final crest or owner.
    const double max_l=(1.125*1.125)*(cap.head_m+1.25)*1000.;
    assert(cap.litres>=p.litres&&cap.litres<=std::ceil(max_l));
    const auto narrow=shaft(.03);
    bool u=false,b=false;
    const auto bed=column(narrow,p.position_m,14.,u,b);
    assert(bed&&std::abs(*bed+1.25)<.002&&!u&&!b);
    const std::vector<Vec3> path={p.position_m,{0,-1.10,0}};
    const double r1=std::cbrt(.001/(4*pi/3));
    assert(descending(narrow,path,{.01,.01,.01},rev));
    assert(!descending(narrow,path,p.half_axes_m,rev));
    assert(!descending(narrow,path,{r1,r1,r1},rev));
    // Finite roof/rock separator: a real vertical crossing is not
    // evidence of connection to the deeper physically valid bowl.
    auto sealed=s;sealed.regions[1].lo.y=-.40;
    auto stop=column(sealed,p.position_m,14.,u,b);assert(stop&&std::abs(*stop+.40)<.002);
    assert(!descending(sealed,path,{.01,.01,.01},rev));
    assert(!descending(sealed,path,p.half_axes_m,rev));
    auto missing=s;missing.missing=true;
    assert(!descending(missing,path,p.half_axes_m,rev));
    assert(!descending(s,path,p.half_axes_m,rev+1));
    // Production cache uses exact revision: same point must read new
    // geometry after revision changes, never reuse the old certificate.
    RevisionCache c(rev);c.next_frame();
    auto before=c.at({0,-.45,0},rev,s);assert(before&&*before>0);
    sealed.revision=rev+1;c.next_frame();
    auto after=c.at({0,-.45,0},rev+1,sealed);assert(after&&*after<0);
    assert(!descending(sealed,path,p.half_axes_m,rev+1));
    // Read-only: no new owner, no debit, no absorb, no motion.
    Core core(16,1);core.add_material({"hydro:water"});
    Reservoir source;source.id="source";source.material="hydro:water";
    source.capacity=Capacity({{0,0},{1,1000},{2,2000}});source.litres=1000;source.terrain_revision=rev;
    core.add_reservoir(source);
    const auto ledger=core.audit("hydro:water");
    assert(ledger.exact()&&ledger.initial==1000&&ledger.finite==1000&&ledger.parcels==0);
    std::cout<<"RF22B_CATCHMENT retained_prefix_L="<<cap.litres<<" head="<<cap.head_m<<" geometric_upper_L="<<max_l
             <<" narrow_section_positive=1 original_body=0 one_litre_sphere=0 separator_floor="<<*stop
             <<" stale_refused=1 new_sdf="<<*after<<" ledger_exact=1 owners_created=0\n";
}
int main(){
    std::cout<<std::setprecision(17);
    deep_open_unknown();offset_flank();capacity_and_fissure();
    std::cout<<"RF22B_CAUSAL_FOCALS_PASS\n";
}
