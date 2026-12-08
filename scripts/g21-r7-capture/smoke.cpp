#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iomanip>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static constexpr double sill=-1.76022324531988, head=-1.6793954932493;
    static constexpr double mouth_y=-1.62022324531988;
    static const std::vector<std::array<double,3>>& suffix(){
        static const std::vector<std::array<double,3>> path={
            {108.4799,-1.670395,44.88719},{108.4585,-1.670395,44.89873},
            {108.4371,-1.670395,44.91026},{108.4157,-1.670395,44.9218},
            {108.3943,-1.670395,44.93333},{108.3729,-1.670395,44.94487},
            {108.3515,-1.670395,44.95641},{108.3301,-1.670395,44.96794}};
        return path;
    }
    static void insert(ReservoirSystem& w,Basin b,Litres mass){
        Reservoir r;r.id=b.id;r.material="hydro:water";r.terrain_revision=37;r.litres=mass;
        std::vector<CapacityPoint> knots;
        for(const auto& p:b.geometry.capacity)knots.push_back({p.head_m,p.litres});
        r.capacity=Capacity(std::move(knots));w.core_.add_reservoir(std::move(r));
        const Id id=b.id;index_certified_basin(b);
        assert(w.basins_.emplace(id,std::move(b)).second);
        w.g21_update_owner_index(id);
    }
    static Basin fixture_b(bool clearance_index){
        Basin b;b.id="B";b.anchor={114.1049,-3.6993954932493,50.88719};
        b.bottom_m=b.anchor.y;b.spill_m=head;b.revision=37;b.spacing_m=.375;
        b.g20.initialized=true;b.g20.certified_top_m=head;b.g20.capacity_litres=120810;
        auto& g=b.geometry;g.state="r14_retained_pending";g.bottom_m=b.bottom_m;
        g.top_m=head;g.spill_head_m=head;
        // These are constructed knots, not recovered historical samples.
        g.capacity={{b.bottom_m,0},{sill,109027},{head,120810}};
        // Deliberately invented occupied geometry index: same scalar curve
        // in both cases, vary only the membership at prospective birth poses.
        sandbox::fluids::DomainFootprint lower;lower.head=-2.5;
        lower.connected_volume=1000;lower.centers_xz={{b.anchor.x,b.anchor.z}};
        g.slices.push_back(lower);
        if(clearance_index){
            for(double y:{-1.85,-1.75,-1.65,-1.55}){
                sandbox::fluids::DomainFootprint layer;layer.head=y;
                for(int x=-30;x<=-8;++x)for(int z=-24;z<=-5;++z)
                    layer.centers_xz.emplace_back(b.anchor.x+.375*x,b.anchor.z+.375*z);
                g.slices.push_back(std::move(layer));
            }
        }
        return b;
    }
    static Basin fixture_c(){
        Basin b;b.id="C";b.anchor={104.2051,-4.655422,41.96794};b.bottom_m=b.anchor.y;
        b.revision=37;b.spacing_m=.375;b.g20.initialized=true;
        auto& g=b.geometry;g.state="r14_retained_pending";g.bottom_m=b.bottom_m;
        g.top_m=-1.0;g.spill_head_m=g.top_m;
        g.capacity={{b.bottom_m,0},{-1.9376765972211,16153},{-1.0,34817}};
        return b;
    }
    static void run(bool clearance_index){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=20261119;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,fixture_b(clearance_index),120810);insert(w,fixture_c(),16153);
        w.revision_=37;w.tick_=100;w.simulated_seconds_=5;
        Opening feed;feed.id="C:feed";feed.source="C";feed.throat={104,0,42};feed.exit={104,0,43};feed.outward={0,0,1};feed.terrain_revision=37;feed.wet_connection_certified=true;
        w.core_.add_opening(feed);w.received_from_outlet_["B"][feed.id]=100;
        auto& b=w.basins_.at("B");const auto& owner=w.core_.reservoir("B");
        Opening o;o.id="B:overflow:0";o.source="B";o.downstream_owner="C";
        o.kind=OpeningKind::Overflow;o.terrain_revision=37;o.sill_m=sill;
        o.throat={108.4799,mouth_y,44.98719};o.exit={108.4799,mouth_y,44.88719};
        o.outward={0,0,-1};o.area_m2=.06;o.weir_width_m=.75;o.wet_connection_certified=true;
        w.core_.add_opening(o);b.outlets.push_back(o.id);
        w.spill_outlet_paths_[o.id]=suffix();b.conditional_mouths.insert(o.id);
        std::size_t probes=0;
        const auto unknown=[&](Vec3,std::uint64_t)->std::optional<double>{++probes;return std::nullopt;};
        assert(g21_retention_limit(b,owner)==120810);
        std::cout<<"SYNTHETIC_BEFORE wide="<<clearance_index<<" mass="<<owner.litres
            <<" limit="<<g21_retention_limit(b,owner)<<" head="<<owner.head()<<"\n";
        w.g21_refresh_conditional_sills(37,unknown);
        assert(g21_retention_limit(b,owner)==109027);
        assert(w.g21_remap_queue_.size()==1);
        std::cout<<"SYNTHETIC_AFTER wide="<<clearance_index<<" mass="<<owner.litres
            <<" limit="<<g21_retention_limit(b,owner)<<" head="<<owner.head()
            <<" Chead="<<w.core_.reservoir("C").head()
            <<" mouth_height_delta="<<o.throat.y-owner.head()
            <<" downstream_block="<<w.core_.downstream_particle_blocks(o,owner.head())
            <<" state="<<g21_capacity_state_name(b,owner,false)<<"\n";
        assert(probes==0);
        // Actual native fair queue, native static outflow and native relay.
        G21CycleOccupancy cycle;Rpl2Report report;
        w.g21_remap_excess(37,unknown,report,cycle);
        std::cout<<"SYNTHETIC_NATIVE wide="<<clearance_index<<" visits="<<report.remap_visits
            <<" attempts="<<b.relay_attempts<<" SDF="<<b.relay_sdf_queries
            <<" remap_litres="<<report.topology_remap_litres
            <<" B="<<owner.litres<<" C="<<w.core_.reservoir("C").litres
            <<" mobile_count="<<w.core_.parcels().size()<<" ledger="<<w.core_.audit("hydro:water").exact()<<"\n";
        for(const auto& [reason,count]:w.survey_reasons_)
            if(reason.find("g21_relay")!=std::string::npos)
                std::cout<<"SYNTHETIC_COUNTER "<<reason<<" "<<count<<"\n";
        assert(report.remap_visits==1&&b.relay_attempts>0);
        assert(owner.litres==120810&&w.core_.reservoir("C").litres==16153);
        assert(w.core_.parcels().empty()&&w.core_.audit("hydro:water").exact());
        assert(clearance_index?b.relay_sdf_queries==0:b.relay_sdf_queries>0);
        // Separate cold, empty-occupancy position trace of the first 500 L
        // body via production prepare_relay; not a historical attempt receipt.
        const auto& p=suffix();const auto& a=p[p.size()-2];const auto& z=p.back();
        Vec3 from{a[0],mouth_y,a[2]},to{z[0],mouth_y,z[2]};
        Parcel original,placed;original.litres=500;original.material="hydro:water";
        const double radius=std::cbrt(3.0*500.0/(4000.0*pi));
        original.half_axes_m={radius,radius,radius};original.terrain_revision=37;
        SpatialIndex empty;int position=0;
        auto exterior=[&](const Parcel& candidate){
            const bool crossed=ReservoirSystem::crossed_exterior_witness(p,candidate.position_m,candidate.half_axes_m);
            const bool owned=crossed&&ReservoirSystem::inside_connected(b,candidate.position_m,.8);
            std::cout<<"SYNTHETIC_POSITION wide="<<clearance_index<<" i="<<++position
                <<" xyz="<<candidate.position_m.x<<","<<candidate.position_m.y<<","<<candidate.position_m.z
                <<" occupied=false crossing="<<crossed;
            if(crossed)std::cout<<" owned="<<owned;
            else std::cout<<" owned=NOT_EVALUATED";
            std::cout<<" first_veto="<<(!crossed?"EXTERIOR_CROSSING":owned?"OWNED_INTERIOR":"NONE_BEFORE_SDF")<<"\n";
            return crossed&&!owned;
        };
        const auto result=MotionCore::prepare_relay(original,o,from,to,head,37,empty,unknown,exterior,placed);
        std::cout<<"SYNTHETIC_POSITION_END wide="<<clearance_index<<" verdict="<<static_cast<int>(result)<<"\n";
    }
};
}
int main(){
    std::cout<<std::setprecision(15);
    G21RuntimeFixture::run(true);assert(sandbox::rpl::r7trace::state.done);
    std::cout<<"G21_R7_SYNTHETIC_DISCRIMINANT_PASS (not Human37 replay)\n";
}
