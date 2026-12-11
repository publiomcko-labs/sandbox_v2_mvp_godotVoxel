// G2d-3 analytic opportunity PREQUALIFICATION, not a Native GPU pass.
// 512 separate non-overlapping particle trajectories (0.2 m grid spacing):
// exact G2a box reuse vs full-cell Free witnesses, identical original
// positive proof assumptions and unchanged MotionCore/solver.
#include "experimental/r9g_g2d_full_cell_witness.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>

using namespace sandbox::rpl;
using Cache=R9G2dFreeCorridorCache;
using Witness=R9G2dFullCellWitness;
static void req(bool condition,const char* msg){
    if(!condition)throw std::runtime_error(msg);
}
static Cache::Box footprint(double x,double y,double z){
    constexpr double half=.045,step=.075,outward=1e-6;
    const Cache::Box b{
        {x-half-outward,y-step-half-outward,z-half-outward},
        {x+half+outward,y+half+outward,z+half+outward}};
    req(Cache::valid(b),"invalid real-axes swept footprint");
    return b;
}
static void adversarial(){
    Cache::Box box=footprint(.31,4.5,.42);
    auto free=[](int,int,int)->std::optional<double>{return 3.;};
    const auto proof=Witness::prove(box,.012,free);
    req(proof.has_value(),"fully free 3D cell could not be certified");
    req(Cache::contains(proof->box,box),"certificate does not contain request");
    req(proof->corners_read>=8&&proof->corners_read<=64,"unbounded vertex reads");
    const auto domain=Witness::enclosing_cells(box);
    req(domain.has_value()&&Cache::contains(*domain,box),
        "Native domain cannot contain original certified request");
    req(domain->lower.x==proof->box.lower.x&&
        domain->lower.y==proof->box.lower.y&&
        domain->lower.z==proof->box.lower.z&&
        domain->upper.x==proof->box.upper.x&&
        domain->upper.y==proof->box.upper.y&&
        domain->upper.z==proof->box.upper.z,
        "Native residency domain differs from full-cell proof");
    req(!Witness::enclosing_cells({{0,0,0},{4,1,1}}),
        "oversized Native residency domain created");
    auto floor=[](int,int y,int)->std::optional<double>{
        return static_cast<double>(y);
    };
    req(!Witness::prove(footprint(.3,.055,.4),.01,floor),
        "near-floor partial Free falsely promoted to whole Free cell");
    auto unknown=[](int,int,int z)->std::optional<double>{
        if(z==1)return std::nullopt;
        return 3.;
    };
    req(!Witness::prove(box,.01,unknown),"UNKNOWN corner certified Free");
    auto rock=[](int x,int,int)->std::optional<double>{
        return x==0 ? -.05:4.;
    };
    req(!Witness::prove(box,.01,rock),"solid corner certified Free");
    auto margin=[](int,int,int)->std::optional<double>{return .01;};
    req(!Witness::prove(box,.008,margin),"clearance/error not enforced");
    auto nan=[](int,int,int)->std::optional<double>{
        return std::numeric_limits<double>::quiet_NaN();
    };
    req(!Witness::prove(box,0,nan),"nonfinite raw SDF certified Free");
    auto seam=[](int x,int,int)->std::optional<double>{
        return x>=1?std::optional<double>{}:std::optional<double>{2.};
    };
    req(!Witness::prove(box,.01,seam),"missing tile/seam certified Free");
    req(!Witness::prove(box,-.001,free),"invalid margin certified Free");
    req(!Witness::prove({{0,0,0},{6,1,1}},.01,free),
        "unbounded multi-tile ROI certified Free");
    const Cache::Context ctx{1,7,1,1,2};
    Cache c(2);c.bind(ctx);
    Cache::Residency resident=[&](Cache::Box,const Cache::Context& v){
        return v==ctx;
    };
    c.remember_positive(proof->box,.012,7,resident);
    req(c.try_reuse_positive(box,.012,7,resident),"same margin positive not reused");
    req(!c.try_reuse_positive(box,.013,7,resident),
        "higher clearance borrowed smaller full-cell witness");
    req(!c.try_reuse_positive(box,.012,8,resident),
        "revision mismatch borrowed stale full-cell witness");
    c.invalidate_region({{0,4,0},{1,5,1}},0.);
    req(c.active_entries()==0,"edit failed to invalidate full-cell witness");
    c.remember_positive(proof->box,.012,7,resident);
    c.bind({1,7,1,2,2});
    req(c.active_entries()==0,"streaming epoch failed to invalidate cell witness");
    std::cout<<"R9G_G2D_FULL_CELL_ADVERSARIAL_PASS\n";
}
struct Observation{
    std::size_t exact_hits=0,cell_hits=0,cell_misses=0;
    std::size_t original_exact_proofs=0,original_cell_proofs=0;
    std::size_t raw_corner_reads=0,negative_fullcell=0;
};
static Observation compare512(){
    Cache exact(64),cells(64);
    Cache::Context ctx{41,9,3,11,7};exact.bind(ctx);cells.bind(ctx);
    auto read=[](int,int,int)->std::optional<double>{return 2.;};
    Cache::Residency resident=[&](Cache::Box b,const Cache::Context& c){
        return c==ctx&&Cache::valid(b);
    };
    Observation s;
    // Interleave 32 adjacent 1m cell groups (4 x 4 x 2), with 16
    // distinct trajectories per group. Particles have disjoint 0.2m
    // horizontal centers and 0.045m half-axes; no duplicate boxes.
    for(int slot=0;slot<16;++slot){
        for(int group=0;group<32;++group){
            const int xx=group%4,zz=(group/4)%4,layer=group/16;
            const double x=xx+.15+.20*(slot%4);
            const double z=zz+.15+.20*(slot/4);
            const double y=4.35+layer*2.;
            const auto b=footprint(x,y,z);
            if(exact.try_reuse_positive(b,.01,9,resident))++s.exact_hits;
            else{
                ++s.original_exact_proofs;
                // Independent original positive G2a AABB proof (on this
                // certified-constant analytic Free field). Cache only
                // the narrow bbox, never a speculative wider claim.
                exact.remember_positive(b,.01,9,resident);
            }
            if(cells.try_reuse_positive(b,.01,9,resident))++s.cell_hits;
            else{
                ++s.cell_misses;
                ++s.original_cell_proofs;
                // Original G2a Free decision is identical in both arms.
                // Only then may one attempt the stronger shared-cell
                // witness, with independently checked lattice corners.
                const auto proof=Witness::prove(b,.01,read);
                req(proof.has_value(),"open-cell grid proof unexpectedly failed");
                s.raw_corner_reads+=proof->corners_read;
                cells.remember_positive(proof->box,.01,9,resident);
            }
        }
    }
    req(s.exact_hits==0&&s.original_exact_proofs==512,
        "non-overlapping narrow boxes unexpectedly reused");
    req(s.cell_hits>=400&&s.original_cell_proofs<=112,
        "shared full-cell certificate has no 512-load opportunity");
    req(s.cell_hits+s.original_cell_proofs==512,
        "missing one of 512 real-axes trial decisions");
    req(s.raw_corner_reads<=s.original_cell_proofs*Witness::kMaxCornerReads,
        "unbounded full-cell extra sampling");
    req(cells.counters().stale_rejections==0,"stale cell witness observed");
    return s;
}
int main(){
    adversarial();
    const auto s=compare512();
    std::cout<<"R9G_G2D_FULL_CELL_512_ANALYTIC_OPPORTUNITY_PASS"
             <<" distinct_parcels=512 exact_hits="<<s.exact_hits
             <<" shared_cell_hits="<<s.cell_hits
             <<" g2a_calls_exact="<<s.original_exact_proofs
             <<" g2a_calls_shared="<<s.original_cell_proofs
             <<" raw_corner_reads="<<s.raw_corner_reads
             <<" native_status=NOT_TESTED\n";
}
