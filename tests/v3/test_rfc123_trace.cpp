#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::rpl;
static auto air=[](Vec3,std::uint64_t revision)->std::optional<double>{
    return revision==7?std::optional<double>(100.0):std::nullopt;
};
static Reservoir owner(Id id,Litres litres){
    Reservoir r;r.id=std::move(id);r.material="water";
    r.capacity=Capacity({{0,0},{1,1000},{2,2000},{3,3000}});
    r.litres=litres;r.terrain_revision=7;return r;
}
static Opening mouth(Id id,Id source,Vec3 exit,Vec3 n,double sill){
    Opening o;o.id=std::move(id);o.source=std::move(source);
    o.terrain_revision=7;o.throat=exit;o.exit=exit;o.outward=n;
    o.sill_m=sill;o.kind=OpeningKind::Overflow;o.area_m2=.5;
    o.max_lps=.001;o.target_parcel_litres=20;o.wet_connection_certified=true;
    return o;
}
#include <iomanip>
static void rf_check(Core& c,const std::vector<Id>& materials,const std::vector<Id>& ids){
    c.rf_census(true);
    std::cout<<std::setprecision(17)<<"RF_STATE";
    for(const auto& mat:materials){const auto l=c.audit(mat);assert(l.exact());std::cout<<'|'<<mat<<','<<l.initial<<','<<l.injected<<','<<l.drained<<','<<l.finite<<','<<l.parcels;}
    for(const auto& id:ids)rf::owner(std::cout,'C',c.reservoir(id));
    for(const auto& p:c.parcels())rf::parcel(std::cout,'C',p);
    for(const auto& [id,o]:c.openings())std::cout<<'|'<<id<<','<<static_cast<int>(o.state)<<','<<o.emitted_litres<<','<<o.emitted_parcels<<','<<o.relay_litres<<','<<o.relayed_parcels<<','<<o.topology_remap_litres;
    std::cout<<'\n';
}
static void exercise(bool partial){
    Core c(1,1);c.add_material({"water"});
    c.add_reservoir(owner("A",2500));
    c.add_reservoir(owner("B",partial?993:1000));
    auto feed=mouth("feed","A",{0,.5,0},{1,0,0},.1);
    feed.max_lps=4000;
    c.add_opening(feed);
    assert(c.step(.05,7,air).parcels_spawned==1);
    c.close_opening("feed");
    const auto initial=c.parcels().front();
    assert(initial.litres==20);
    auto east=mouth("east","B",{10,1,0},{1,0,0},1);
    auto west=mouth("west","B",{-10,1,0},{-1,0,0},1);
    c.add_opening(east);c.add_opening(west);
    const Litres retained=c.absorb_at(0,"B",1000-c.reservoir("B").litres);
    assert(retained==(partial?7:0));
    const auto before=c.parcels().front();
    assert(before.id==initial.id && before.litres==20-retained);
    assert(c.reservoir("B").litres==1000);
    if(partial)assert(std::abs(before.half_axes_m.x/initial.half_axes_m.x-
                                      std::cbrt(13.0/20.0))<1e-10);
    MotionCore motion(c);SpatialIndex occupied;occupied.insert(before);
    auto outside=[](const Parcel& p){return std::abs(p.position_m.x)>10;};
    auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
    auto rock=[](Vec3,std::uint64_t)->std::optional<double>{return -1.;};
    auto internal=[](const Parcel&){return false;};
    assert(motion.relay_at(0,"east",east.throat,east.exit,8,occupied,air,outside)==RelayState::Unknown);
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,unknown,outside)==RelayState::Unknown);
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,rock,outside)==RelayState::Solid);
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,air,internal)==RelayState::Internal);
    assert(c.parcels().front().id==before.id && c.parcels().front().position_m.x==before.position_m.x);
    assert(c.parcels().front().litres==before.litres && c.opening("east").relay_litres==0);
    auto blocker=before;blocker.id=999;blocker.position_m={10+before.half_axes_m.x+.15,1,0};
    // Block every local outlet pose, not merely the first one.
    blocker.position_m={11.0,1,0};
    blocker.half_axes_m={3.0,1.0,1.0};
    occupied.insert(blocker);
    std::size_t queries=0;
    auto counted=[&](Vec3 p,std::uint64_t revision){++queries;return air(p,revision);};
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,counted,outside)==RelayState::Occupied);
    assert(queries==0); // occupancy refusal never repeats a terrain sweep
    occupied.erase(blocker);
    assert(motion.relay_at(0,"west",west.throat,west.exit,7,occupied,air,outside)==RelayState::Accepted);
    const auto after=c.parcels().front();
    assert(c.parcels().size()==1 && after.id==before.id && after.litres==before.litres);
    assert(after.material==before.material && after.half_axes_m.x==before.half_axes_m.x &&
           after.half_axes_m.y==before.half_axes_m.y && after.half_axes_m.z==before.half_axes_m.z);
    assert(after.source_opening=="west"&&after.relay_origin_opening=="feed"&&after.relay_hops==1);
    assert(c.opening("west").relay_litres==after.litres && c.opening("west").emitted_litres==0);
    assert(c.reservoir("B").litres==1000 && c.reservoir("B").head()==1.0);
    assert(c.audit("water").exact());
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,air,outside)==RelayState::Invalid);
    assert(c.step(.05,7,air).emitted_litres==0);
    std::cout<<"G21_RELAY_ID_PASS partial="<<partial<<" litres="<<after.litres
             <<" cap=1 max_lps=.001 static="<<c.reservoir("B").litres<<"\n";
    assert(c.absorb_at(0,"A")==after.litres);
    rf_check(c,{"water"},{"A","B"});
}
static void narrow_outlet_partition(){
    Core c(8,1);c.add_material({"water"});
    c.add_reservoir(owner("A",2500));c.add_reservoir(owner("B",1000));
    auto feed=mouth("feed","A",{0,.5,0},{1,0,0},.1);
    feed.area_m2=100;feed.weir_width_m=1000;feed.max_lps=1e6;
    feed.target_parcel_litres=1800;c.add_opening(feed);
    assert(c.step(.05,7,air).parcels_spawned==1);c.close_opening("feed");
    const auto initial=c.parcels().front();assert(initial.litres==1800);
    auto east=mouth("east","B",{10,1.18,0},{1,0,0},1);
    east.area_m2=.06;east.weir_width_m=.36;c.add_opening(east);
    auto narrow=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        if(p.x<8)return 100.;
        return std::min(p.y-1.0,.25-std::abs(p.z));
    };
    auto outside=[](const Parcel& p){return p.position_m.x>10;};
    auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
    MotionCore motion(c);SpatialIndex occupied;occupied.insert(initial);
    Parcel full;
    assert(MotionCore::prepare_relay(initial,east,east.throat,east.exit,1,7,
        occupied,narrow,outside,full)==RelayState::Solid);
    RelayReceipt receipt;
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,unknown,
        outside,{},0,&receipt)==RelayState::Unknown);
    assert(receipt.litres==0&&c.parcels().size()==1);
    auto blocker=initial;blocker.id=999;blocker.position_m={11,1.18,0};
    blocker.half_axes_m={4,2,4};occupied.insert(blocker);
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,air,
        outside,{},0,&receipt)==RelayState::Occupied);
    assert(receipt.litres==0&&c.parcels().size()==1);
    occupied.erase(blocker);
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,narrow,
        outside,{},0,&receipt)==RelayState::Accepted);
    assert(receipt.litres>0&&receipt.litres<initial.litres);
    const auto rest=c.parcels().front(),out=c.parcels().back();
    assert(c.parcels().size()==2&&rest.id==initial.id&&out.id==receipt.departure_id&&out.id!=rest.id);
    assert(rest.litres+out.litres==initial.litres&&out.litres==receipt.litres);
    assert(rest.position_m.x==initial.position_m.x&&rest.source_opening=="feed");
    assert(out.source_opening=="east"&&out.relay_origin_opening=="feed"&&out.relay_hops==1);
    assert(motion.relayed_this_tick(rest.id)&&motion.relayed_this_tick(out.id));
    assert(!occupied.clear_for_ellipsoid(rest)&&!occupied.clear_for_ellipsoid(out));
    assert(c.reservoir("B").litres==1000&&c.opening("east").relay_litres==receipt.litres);
    assert(c.audit("water").exact());
    std::cout<<"G21_GEOMETRY_ONLY_PARTITION_PASS moved="<<receipt.litres<<" remainder="<<rest.litres<<"\\n";
    rf_check(c,{"water"},{"A","B"});
}
static void static_relay(){
    Core c(4,4);c.add_material({"water"});
    c.add_reservoir(owner("A",2500));c.add_reservoir(owner("B",1000));
    auto east=mouth("east","B",{10,1,0},{1,0,0},1);c.add_opening(east);
    MotionCore motion(c);SpatialIndex occupied;
    auto outside=[](const Parcel& p){return p.position_m.x>10;};
    auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,unknown,outside,"A",50)==RelayState::Unknown);
    assert(c.reservoir("A").litres==2500&&c.parcels().empty()&&c.audit("water").exact());
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,air,outside,"A",50)==RelayState::Accepted);
    assert(c.reservoir("A").litres==2450&&c.reservoir("B").litres==1000);
    assert(c.parcels().front().relay_origin_owner=="A"&&c.parcels().front().source_opening=="east");
    assert(c.opening("east").relay_litres==50&&c.audit("water").exact());
    // Reclassified mass is NOT a fictitious new arrival.
    assert(c.transfer_finite_owners("A","B",100,7)==100);
    auto west=mouth("west","B",{-10,1,0},{-1,0,0},1);c.add_opening(west);
    auto outside_w=[](const Parcel& p){return p.position_m.x<-10;};
    assert(motion.relay_at(1,"west",west.throat,west.exit,7,occupied,air,outside_w,"B",101)==RelayState::Invalid);
    assert(motion.relay_at(1,"west",west.throat,west.exit,7,occupied,air,outside_w,"B",100)==RelayState::Accepted);
    assert(c.reservoir("B").litres==1000&&c.opening("west").topology_remap_litres==100);
    assert(c.opening("west").relay_litres==0&&c.parcels().size()==2&&c.audit("water").exact());
    std::cout<<"G21_STATIC_INTERFACE_AND_REMAP_PASS\n";
    rf_check(c,{"water"},{"A","B"});
}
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
static void split_merge(){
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
    rf_check(c,{"hydro:water"},{"lake"});
}
static void grow(){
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
    rf_check(c,{"hydro:water"},{"lake"});
}
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static Basin patch(const Id& id,double x,double sill,bool internal){
        Basin b;b.id=id;b.anchor={x,0,0};b.revision=7;
        b.spacing_m=r14::g20_horizontal_spacing;b.g20.initialized=true;b.g20.refined=true;
        auto& g=b.geometry;g.state="r14_spill_bounded";g.virtual_partition=true;
        g.physical_sill=true;g.open_boundary=true;g.spill_head_m=sill;g.top_m=1.5;
        g.capacity.push_back({0,0});
        for(double y:{.4,.45,.6,.9,1.5}){
            const auto litres=static_cast<Litres>(std::llround(y*140));
            g.capacity.push_back({y,litres});
            sandbox::fluids::DomainFootprint slice;
            slice.head=y;slice.connected_volume=litres;slice.centers_xz={{x,0}};
            g.slices.push_back(slice);
        }
        g.virtual_faces.push_back({{x,.1,0},{-x,.1,0},0,1.5});
        const double throat=internal?x:2.0;
        const double exit=internal?-x:2.375;
        const double end=internal?exit:2.75;
        const double y=internal?.9:.6;
        g.spill_edges.push_back({throat,y,0,exit,y,0});
        g.spill_exits.push_back({throat,y,0,end,y,0});
        g.spill_paths.push_back({{{throat,y,0}},{{exit,y,0}}});
        if(!internal)g.spill_paths.back().push_back({end,y,0});
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;
        proof.sill_m=sill;proof.flow_y=y;proof.flow_area_m2=.3;proof.flow_width_m=.5;
        b.r14_outlets.push_back(proof);
        index_certified_basin(b);
        return b;
    }
    static void insert(ReservoirSystem& world,Basin b,Litres volume){
        Reservoir r;r.id=b.id;r.material="hydro:water";r.terrain_revision=7;r.litres=volume;
        std::vector<CapacityPoint> knots;
        for(const auto& p:b.geometry.capacity)knots.push_back({p.head_m,p.litres});
        r.capacity=Capacity(std::move(knots));
        world.core_.add_reservoir(r);
        const auto id=b.id;
        auto [it,ok]=world.basins_.emplace(id,std::move(b));assert(ok);
        assert(world.install_g20_lips(it->second,7)==1);
        world.g20_queue_interfaces(id);
    }
    static void topology_capacity_release(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem world(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(world,patch("b",.1875,.4,false),168);
        auto smaller=patch("b",.1875,.4,false);
        smaller.geometry.capacity.resize(5);smaller.geometry.slices.resize(4);
        smaller.geometry.top_m=.9;index_certified_basin(smaller);
        const Capacity reduced({{0,0},{.4,56},{.45,63},{.6,84},{.9,126}});
        G21CycleOccupancy occupied;std::vector<TopologyRelease> plan;
        auto missing=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||p.x>1.5)return std::nullopt;
            return 100.;
        };
        assert(!world.g21_stage_excess(smaller,reduced,168,"b",42,7,missing,occupied,plan));
        world.g21_cancel_releases(occupied,plan);
        assert(world.core().reservoir("b").litres==168&&world.core().parcels().empty());
        assert(world.core().audit("hydro:water").exact());
        assert(world.g21_stage_excess(smaller,reduced,168,"b",42,7,air,occupied,plan));
        assert(plan.size()==1&&world.core().reservoir("b").litres==168&&world.core().parcels().empty());
        Rpl2Report report;world.g21_commit_releases(plan,report);
        world.core_.revise_capacity("b",reduced,7);
        world.basins_.at("b").geometry=smaller.geometry;
        assert(world.core().reservoir("b").litres==126&&report.topology_remap_litres==42);
        assert(world.core().parcels().size()==1&&world.core().parcels().front().litres==42);
        assert(world.core().parcels().front().relay_origin_owner=="b"&&world.core().audit("hydro:water").exact());
        assert(occupied.builds()==1);
        std::cout<<"G21_TOPOLOGY_CAPACITY_RELEASE_PASS litres=42\n";
            rf_check(world.core(),{"hydro:water","hydro:lava"},{world.primary_id(),"b"});
}
};
}

static void owner_repartition(){
    Core c(8,1);c.add_material({"water"});
    c.add_reservoir(owner("A",1000));c.add_reservoir(owner("B",1000));c.add_reservoir(owner("C",0));
    c.merge_finite_owners("A","B",Capacity({{0,0},{1,2000},{2,4000}}),7);
    c.repartition_finite_owners("A","B",Capacity({{0,0},{1,1000},{3,3000}}),
        Capacity({{0,0},{1,1000},{3,3000}}),1000,7);
    assert(c.repartition_live_pair("A","B",Capacity({{0,0},{1,1200},{3,3600}}),
        Capacity({{0,0},{1,800},{3,2400}}),1200,800,7));
    c.repartition_finite_components("A",{{"A",Capacity({{0,0},{1,900},{3,2700}})},
        {"C",Capacity({{0,0},{1,300},{3,900}})}},{900,300},7);
    assert(c.reservoir("A").litres==900&&c.reservoir("B").litres==800&&c.reservoir("C").litres==300);
    rf_check(c,{"water"},{"A","B","C"});
}
static void integrated(){
    sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
    ReservoirSystem model(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
    Opening o;o.id="focal:rf";o.source=model.primary_id();o.terrain_revision=7;
    o.throat={0,.85,0};o.exit=o.throat;o.outward={0,-1,0};
    o.sill_m=.25;o.area_m2=.09;o.max_lps=20;o.target_parcel_litres=3;o.wet_connection_certified=true;
    auto flat=[](Vec3 p,std::uint64_t)->std::optional<double>{return p.y;};
    model.core().add_opening(o);
    assert(model.step(.05,7,flat).ledger_exact);model.core().close_opening(o.id);
    for(int i=0;i<59;++i)assert(model.step(.05,7,flat).ledger_exact);
    assert(model.basins().empty());
    rf_check(model.core(),{"hydro:water","hydro:lava"},{model.primary_id()});
}
int main(int argc,char** argv){
    assert(argc==2);const std::string mode=argv[1];
    if(mode=="truncated"){if(auto* t=rf::trace())t->budget=512;grow();}
    else if(mode=="whole")exercise(false);
    else if(mode=="partial")exercise(true);
    else if(mode=="partition")narrow_outlet_partition();
    else if(mode=="static")static_relay();
    else if(mode=="split_merge")split_merge();
    else if(mode=="grow")grow();
    else if(mode=="topology")G21RuntimeFixture::topology_capacity_release();
    else if(mode=="owners")owner_repartition();
    else if(mode=="integrated")integrated();
    else return 2;
    if(auto* t=rf::trace()){t->finish();assert(mode=="truncated"?t->failed:!t->failed);}
}
