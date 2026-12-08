#include "fluids/rpl2_basins.hpp"
#include "captured_paths.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static void run(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=20261119;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        Basin b;b.id="B";b.anchor={113.93210656597951,-3.7013237172732403,50.84744131446658};
        b.bottom_m=b.anchor.y;b.revision=37;b.spacing_m=.375;b.g20.initialized=true;b.g20.refined=true;
        auto& g=b.geometry;g.state="r14_spill_bounded";g.bottom_m=b.bottom_m;g.top_m=-1.40132371727324;
        g.physical_sill=true;g.open_boundary=true;g.spill_head_m=-1.6622133763940752;
        g.capacity={{b.bottom_m,0},{-1.7013237172732403,117412},{-1.6013237172732402,132870},
                    {-1.4713237172732403,153852},{g.top_m,162299}};
        g.spill_edges.push_back({113.80710656597951,-1.5222133763940753,45.97244131446658,113.93210656597951,-1.5222133763940753,45.97244131446658});
        g.spill_paths.push_back(negative_path);
        r14::SillProof p;p.accepted=true;p.candidate=0;p.sill_m=g.spill_head_m;p.flow_y=-1.5222133763940753;
        p.flow_area_m2=.0128;p.flow_width_m=.16;p.receiving_owner="C";p.receiving_revision=37;
        p.minimum_birth_certified=false;b.r14_outlets.push_back(p);
        Reservoir rb;rb.id="B";rb.material="hydro:water";rb.terrain_revision=37;rb.litres=153852;
        std::vector<CapacityPoint> knots;for(const auto& q:g.capacity)knots.push_back({q.head_m,q.litres});
        rb.capacity=Capacity(std::move(knots));w.core_.add_reservoir(rb);
        Reservoir rc;rc.id="C";rc.material="hydro:water";rc.terrain_revision=37;rc.litres=16153;
        rc.capacity=Capacity({{-4.65541971373728,0},{-1.9383025966201586,16153},{0.,50000}});
        w.core_.add_reservoir(rc);
        auto& owner=w.basins_.emplace("B",std::move(b)).first->second;
        assert(w.install_g20_lips(owner,37)==1);
        const auto id=owner.outlets.front();
        assert(g21_retention_limit(owner,w.core_.reservoir("B"))==123458);
        assert(w.core_.opening(id).geometry.wet_connection_certified);
        assert(w.core_.opening(id).geometry.particle_route_certified);
        w.g21_schedule_remap("B");Rpl2Report report;G21CycleOccupancy cycle;
        std::size_t probes=0;
        auto unknown=[&](Vec3,std::uint64_t)->std::optional<double>{++probes;return std::nullopt;};
        w.g21_remap_excess(37,unknown,report,cycle);
        const auto count=w.survey_reasons_["g21_relay_guard_terminal_direction:"+id];
        std::cout<<"BASELINE_MISMATCH particle=1 min_birth=0 limit="<<g21_retention_limit(owner,w.core_.reservoir("B"))
                 <<" attempts="<<report.relay_attempts<<" terminal_veto="<<count<<" sdf="<<probes<<" remap="<<report.topology_remap_litres<<"\n";
        assert(report.relay_attempts==9&&count==36&&probes==0&&report.topology_remap_litres==0);
        assert(w.core_.reservoir("B").litres==153852&&w.core_.audit("hydro:water").exact());
    }
};
}
int main(){
    assert(negative_path.size()==261&&!g21_exterior_direction(negative_path));
    assert(positive_path.size()==473&&g21_exterior_direction(positive_path));
    std::cout<<"CAPTURED_DIRECTION_NEGATIVE_FAIL_POSITIVE_PASS\n";
    G21RuntimeFixture::run();
    std::cout<<"G21_DIRECTION_BASELINE_PASS\n";
}
