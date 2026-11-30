#include "fluids/dfl3_flow.hpp"
#include "fluids/dfl4_spill.hpp"
#define DFL4R_NATURAL_FIXTURE_ONLY
#include "test_dfl4r_autonomous_spill.cpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace sandbox::fluids;
struct IndependentTerrain final : SdfAuthority {
    struct Brush {WorldPoint center;double radius;};
    StaticRecipe recipe;
    std::vector<Brush> brushes;
    std::uint64_t revision=0;
    bool sample(WorldPoint p,std::uint64_t rev,double& value) override {
        if(rev!=revision)return false;
        const auto r=std::hypot(p.x-recipe.center_x,p.z-recipe.center_z);
        value=(r<recipe.radius-1.45 && p.y<recipe.head-0.08)?2.5:-2.5;
        for(const auto& b:brushes)
            value=std::max(value,b.radius-length(p-b.center));
        return true;
    }
    void carve(WorldPoint p) {brushes.push_back({p,1.5});++revision;}
};
template<class Terrain>
static void stroke(FlowRuntime& fluid,Terrain& terrain,
                   WorldPoint p) {
    const auto plan=fluid.preflight(p,1.5,false,terrain.revision,terrain);
    assert(plan.allowed);
    terrain.carve(p);
    fluid.on_edit(plan,terrain.revision);
    for(int i=0;i<8;++i) {
        fluid.step(50000000,2,terrain,terrain.revision);
        fluid.audit();
    }
}

// Independent physical two-cavity corridor: player-size excavations must
// prove every air half-edge before a finite-to-finite spill is permitted.
static void spill_real_csg_gate() {
    struct CarvedAir {
        std::vector<SpillPoint> brushes={{2.5,0.4,0},{6.5,0.4,0}};
        bool sample(double x,double y,double z,double& v) const {
            const auto sphere=[&](SpillPoint p,double radius){
                return radius-std::sqrt((x-p.x)*(x-p.x)+
                                        (y-p.y)*(y-p.y)+
                                        (z-p.z)*(z-p.z));
            };
            v=std::max(sphere({0,0.5,0},2.3),
                       sphere({8,0.1,0},2.3));
            for(const auto& p:brushes)v=std::max(v,sphere(p,1.5));
            return true;
        }
    } terrain;
    const auto sample=[&](double x,double y,double z,double& v){
        return terrain.sample(x,y,z,v);
    };
    const auto closed=certify_spill_corridor({0,0.5,0},
        {8,0.1,0},1.55,sample);
    assert(!closed.certified());
    terrain.brushes.push_back({4.5,0.4,0});
    const auto open=certify_spill_corridor({0,0.5,0},
        {8,0.1,0},1.55,sample);
    assert(open.certified() && open.path.size()>2);
    // The VoxelTool SDF also proves each simplified diagonal interior,
    // so a visual shortcut cannot jump through a real rock sheet.
    for(std::size_t i=1;i<open.path.size();++i) {
        const auto a=open.path[i-1],b=open.path[i];
        const double dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
        const auto len=std::sqrt(dx*dx+dy*dy+dz*dz);
        assert(len<=2.25+1e-6);
        const int n=std::max(2,static_cast<int>(std::ceil(len/0.125)));
        for(int s=1;s<n;++s){
            double value=0;
            const double f=static_cast<double>(s)/n;
            assert(sample(a.x+dx*f,a.y+dy*f,a.z+dz*f,value));
            assert(value>0.16);
        }
    }
    assert(open.sill_m<1.55);
    for(std::size_t i=1;i<open.path.size();++i){
        const auto a=open.path[i-1],b=open.path[i];
        double middle=0;
        assert(sample((a.x+b.x)*0.5,(a.y+b.y)*0.5,
                      (a.z+b.z)*0.5,middle) && middle>0.16);
    }
    struct Segments:GeometryProvider {
        std::vector<SegmentGeometry> g;
        std::vector<SegmentGeometry> describe(const Id&) const override {
            return g;
        }
    } geometry;
    for(std::size_t i=1;i<open.path.size();++i){
        const auto a=open.path[i-1],b=open.path[i];
        geometry.g.push_back({std::sqrt((a.x-b.x)*(a.x-b.x)+
                                        (a.y-b.y)*(a.y-b.y)+
                                        (a.z-b.z)*(a.z-b.z)),
                              0.24,std::max(0.0,a.y-b.y)});
    }
    Core core(8);
    core.register_material({"hydro:water",1000,1});
    core.add_finite("upstream","hydro:water",
        CapacityCurve({{-1,0},{2,50000}}),44000);
    core.add_finite("downstream","hydro:water",
        CapacityCurve({{-2,0},{1.5,80000}}),0);
    core.add_link("spill",{"spill","upstream","downstream",
        "hydro:water",open.sill_m,0.24,0.62,12000,true},geometry);
    for(int i=0;i<400;++i){core.tick();core.audit();}
    assert(core.reservoir("downstream").litres>0);
    assert(core.ledger("hydro:water").exact());
    std::cout<<"DFL4_C_CAUSAL_FINITE_SPILL_PASS recipient_litres="
             <<core.reservoir("downstream").litres
             <<" segments="<<open.path.size()-1<<"\\n";
}


static void sdf_boundary_must_have_real_crossing_and_filled_lip() {
    constexpr double spacing=0.75;
    const auto cut=[](double,double,double){return false;};
    const auto roof=[](double x,double y,double z,double& value) {
        // Only the upward right-hand arm can leave the 3-cell
        // local horizon. No other side is an open boundary.
        const bool bounded=std::abs(z)<=1.65 && x>=-2.4 && x<2.5;
        const bool outer=y>0.40 && x>=2.5 && x<=3.3 &&
                         std::abs(z)<=0.80;
        value=(y>=-1.0 && y<=2.0 && (bounded||outer))?2.5:-2.5;
        return true;
    };
    auto known=survey_local_domain(0.0,0.0,-1.0,2.0,spacing,
                                  3,1024,roof,cut);
    assert(known.certified());
    assert(known.open_boundary);
    assert(!known.spill_frontier.empty());
    assert(known.capacity.back().head_m>known.spill_head_m+0.16);
    assert(known.spill_head_m>0.40);
    const auto wall=[](double x,double y,double z,double& value) {
        // Centres x=2.25 and x=3.0 are in different air bodies;
        // the solid sheet between 2.5 and 2.75 forbids a spill.
        const bool inside=x>=-2.4 && x<2.50 &&
                          std::abs(z)<=1.65;
        const bool separated=x>2.75 && x<=3.3 &&
                             std::abs(z)<=0.80;
        value=(y>=-1.0 && y<=2.0 && (inside||separated))?2.5:-2.5;
        return true;
    };
    known=survey_local_domain(0.0,0.0,-1.0,2.0,spacing,
                              3,1024,wall,cut);
    assert(known.certified());
    assert(!known.open_boundary);
    assert(known.spill_frontier.empty());
    std::cout<<"DFL4_C_SPILL_BOUNDARY_MIDPOINT_AND_LIP_PASS"<<"\\n";
}

int main() {
    // DFL4-R G3: the previous synthetic terrain had an infinite
    // vertical void (no floor) and a procedural radial exit, so it could
    // never satisfy a physically bounded receiver certificate.
    // Exercise the same domain resize/solid edit contract on a real
    // independent rock-floored natural depression and proven spill lip.
    NaturalDepressions terrain;
    terrain.recipe.seed=20261130;
    FlowRuntime fluid(terrain.recipe);
    fluid.add_material({"hydro:water",1000,1});
    fluid.set_domain_survey_mode(true);
    const auto x=terrain.recipe.center_x;
    const auto z=terrain.recipe.center_z;
    const WorldPoint brush{89.9,4.5,20.0};
    stroke(fluid,terrain,brush);
    const auto lake=terrain.recipe.reservoir_id(x,z);
    for(int i=0;i<1800;++i) {
        fluid.step(50000000,24,terrain,terrain.revision);
        fluid.audit();
        if(fluid.routes().contains(lake) &&
           fluid.routes().at(lake).certified)break;
    }
    assert(fluid.outlet_count(lake)==1);
    const auto& route=fluid.routes().at(lake);
    if(!route.certified)
        std::cerr<<"DFL4_C_DOMAIN_DIAGNOSTIC state="<<
            route.certificate_state<<" end=("<<route.points.back().x<<
            ","<<route.points.back().y<<","<<route.points.back().z<<
            ") probes="<<route.discovery_probes<<"\n";
    assert(route.certified);
    assert(!route.domain_slices.empty());
    const auto& receiver=fluid.core().reservoir(
        fluid.core().link(route.id).portal.destination);
    assert(receiver.capacity.maximum()>0);
    const auto previous=receiver.capacity.maximum();
    auto wet=fluid.preflight(route.receiver,1.5,false,
                             terrain.revision,terrain);
    assert(wet.allowed && wet.carving);
    stroke(fluid,terrain,route.receiver);
    for(int i=0;i<100;++i) {
        fluid.step(50000000,2,terrain,terrain.revision);
        fluid.audit();
    }
    const auto& revised=fluid.core().reservoir(
        fluid.core().link(route.id).portal.destination);
    assert(revised.capacity.maximum()>=previous);
    assert(fluid.core().ledger("hydro:water").exact());
    std::cout<<"DFL4_C_REAL_WET_DOMAIN_PASS volume="<<
        revised.capacity.maximum()<<" slices="<<
        fluid.routes().at(lake).domain_slices.size()<<"\\n";
    spill_real_csg_gate();
    sdf_boundary_must_have_real_crossing_and_filled_lip();
}
