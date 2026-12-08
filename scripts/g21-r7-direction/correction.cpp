#include "fluids/rpl2_basins.hpp"
#include "captured_paths.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static void run(int scenario){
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
        rc.capacity=Capacity({{-2.2,0},{-1.9383025966201586,16153},{0.,50000}});
        w.core_.add_reservoir(rc);
        // Controlled C footprint around the terminal continuation; no
        // reconstruction of actual terrain outside the captured chain.
        Basin c;c.id="C";c.anchor={113.95509262998975,-2.2,46.092944036512726};
        c.bottom_m=-2.2;c.revision=37;c.spacing_m=.375;c.g20.initialized=true;
        c.geometry.state="closed";c.geometry.bottom_m=c.bottom_m;c.geometry.top_m=0;
        c.geometry.capacity={{-2.2,0},{-1.9383025966201586,16153},{0.,50000}};
        for(double y:{-2.05,-1.94,-1.85,-1.6,-1.4,0.}){
            sandbox::fluids::DomainFootprint slice;slice.head=y;
            for(int x=-2;x<=3;++x)for(int z=-1;z<=5;++z)
                slice.centers_xz.emplace_back(c.anchor.x+.375*x,c.anchor.z+.375*z);
            c.geometry.slices.push_back(std::move(slice));
        }
        index_certified_basin(c);
        b.r14_outlets.front().receiving_generation=c.surface_generation;
        b.r14_outlets.front().receiving_head_m=rc.head();
        w.basins_.emplace("C",std::move(c));w.g21_update_owner_index("C");
        // Keep B's retained footprint separate from the terminal pose.
        sandbox::fluids::DomainFootprint source_slice;source_slice.head=-1.4713237172732403;
        source_slice.centers_xz={{b.anchor.x,b.anchor.z}};g.slices.push_back(source_slice);
        index_certified_basin(b);
        auto& owner=w.basins_.emplace("B",std::move(b)).first->second;
        assert(w.install_g20_lips(owner,37)==1);
        const auto id=owner.outlets.front();
        assert(g21_retention_limit(owner,w.core_.reservoir("B"))==123458);
        assert(w.core_.opening(id).geometry.wet_connection_certified);
        assert(!w.core_.opening(id).geometry.particle_route_certified);
        assert(w.survey_reasons_["g21_particle_route_pending_terminal_direction:"+id]==1);
        w.g21_schedule_remap("B");Rpl2Report before;G21CycleOccupancy empty;
        std::size_t probes=0;
        auto sdf=[&](Vec3 at,std::uint64_t rev)->std::optional<double>{
            ++probes;
            if(rev!=37)return std::nullopt;
            // Plane below the crest, explicitly controlled. For the
            // negative real route, no authoritative SDF is available.
            if(scenario==0)return std::nullopt;
            if(at.z>negative_path.back()[2]+.001){
                if(scenario==2)return -.1;
                if(scenario==3)return std::nullopt;
            }
            return at.y+2.2;
        };
        w.g21_remap_excess(37,sdf,before,empty);
        assert(before.remap_visits==1&&before.relay_attempts==0&&empty.builds()==0&&probes==0);
        assert(w.core_.reservoir("B").litres==153852&&w.g21_pending_remaps()==1);
        // Actual update path; if the terrain proof is absent or solid the
        // physical mouth remains, and no particle route can be promoted.
        w.g21_refresh_downstream(37,sdf);
        const auto& o=w.core_.opening(id).geometry;
        assert(o.wet_connection_certified&&o.sill_m==-1.6622133763940752&&o.area_m2==.0128);
        assert(g21_retention_limit(owner,w.core_.reservoir("B"))==123458);
        assert(owner.geometry.capacity.back().litres==162299);
        const auto& chain=w.spill_outlet_paths_.at(id);
        if(scenario!=1){
            assert(!o.particle_route_certified&&chain==negative_path);
            Rpl2Report no;G21CycleOccupancy no_index;
            w.g21_remap_excess(37,sdf,no,no_index);
            assert(no.relay_attempts==0&&no.topology_remap_litres==0&&no_index.builds()==0);
            assert(w.core_.reservoir("B").litres==153852&&w.core_.reservoir("C").litres==16153);
            assert(w.core_.parcels().empty()&&w.core_.audit("hydro:water").exact());
            std::cout<<"G21_DIRECTION_PENDING scenario="<<scenario<<" retained=123458 excess=30394 attempts=0 probes_repair="<<probes<<" ledger=1\n";
            return;
        }
        assert(o.particle_route_certified&&chain.size()>negative_path.size()&&g21_exterior_direction(chain));
        assert(std::equal(negative_path.begin(),negative_path.end(),chain.begin()));
        assert(chain.size()<=negative_path.size()+6);
        const auto k=chain.size();const auto& u=chain[k-2];const auto& v=chain.back();
        const Vec3 edge{v[0]-u[0],v[1]-u[1],v[2]-u[2]};
        assert(edge.norm()<.10); // no artificial shortcut
        Rpl2Report released;G21CycleOccupancy occupied;
        w.g21_remap_excess(37,sdf,released,occupied);
        const Litres volume=released.topology_remap_litres;
        assert(volume>0&&w.core_.reservoir("B").litres==153852-volume);
        assert(w.core_.parcels().size()==1&&w.core_.parcels().front().litres==volume);
        assert(w.core_.reservoir("C").litres==16153&&w.core_.audit("hydro:water").exact());
        // Full production contact predicate followed by exact Core intake.
        // This isolates the native transactions, not the full gameplay step.
        const Parcel receipt=w.core_.parcels().front();
        assert(g20_parcel_contact(w.basins_.at("C"),receipt,w.core_.reservoir("C").head(),37,sdf));
        const auto accepted=w.core_.absorb_at(0,"C",volume);
        assert(accepted==volume);w.record_arrival("C",receipt);
        assert(w.core_.reservoir("C").litres==16153+volume&&w.core_.parcels().empty());
        assert(w.core_.audit("hydro:water").exact());
        std::cout<<"G21_DIRECTION_CONTROLLED_RELEASE appended="<<chain.size()-negative_path.size()
                 <<" debit="<<volume<<" mobile_credit="<<volume<<" receiver_credit="<<accepted<<" ledger=1\n";
    }
};
}
int main(){
    assert(negative_path.size()==261&&!g21_exterior_direction(negative_path));
    assert(positive_path.size()==473&&g21_exterior_direction(positive_path));
    std::cout<<"CAPTURED_DIRECTION_NEGATIVE_FAIL_POSITIVE_PASS\n";
    G21RuntimeFixture::run(0);G21RuntimeFixture::run(1);G21RuntimeFixture::run(2);G21RuntimeFixture::run(3);
    std::cout<<"G21_DIRECTION_CORRECTION_PASS\n";
}
