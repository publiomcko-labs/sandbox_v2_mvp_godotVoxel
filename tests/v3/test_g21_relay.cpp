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
static void exact_geometry_cache(){
    G21RelayGeometryCache cache;Parcel parcel;
    parcel.position_m={1.0,2.0,3.0};parcel.half_axes_m={.4,.5,.6};
    parcel.forward={1,0,0};
    const Vec3 from{0,1,0},to{0,1,1};
    std::size_t calls=0;
    auto free_proof=[&](){++calls;return GeometryState::Free;};
    assert(cache.trial(parcel,from,to,7,free_proof)==GeometryState::Free);
    assert(cache.trial(parcel,from,to,7,free_proof)==GeometryState::Free);
    assert(calls==1&&cache.hits()==1);
    parcel.position_m.x+=0.0004; // submillimetre changes must not alias
    assert(cache.trial(parcel,from,to,7,free_proof)==GeometryState::Free);
    assert(calls==2);
    parcel.position_m.z+=1.0;
    auto unknown_proof=[&](){++calls;return GeometryState::Unknown;};
    assert(cache.trial(parcel,from,to,7,unknown_proof)==GeometryState::Unknown);
    assert(cache.trial(parcel,from,to,7,unknown_proof)==GeometryState::Unknown);
    assert(calls==4);
    parcel.position_m.x-=0.0004;
    assert(cache.trial(parcel,from,to,8,free_proof)==GeometryState::Free);
    assert(calls==5&&cache.hits()==0);
    std::size_t exterior_calls=0;
    auto clear_exterior=[&](){++exterior_calls;return G21RelayGeometryCache::ExternalProof{true,false};};
    assert(cache.external("basin",1,from,to,parcel,2.0,8,clear_exterior).clear);
    assert(cache.external("basin",1,from,to,parcel,2.0,8,clear_exterior).clear);
    assert(exterior_calls==1&&cache.external_hits()==1);
    parcel.position_m.x+=0.0004;
    assert(cache.external("basin",1,from,to,parcel,2.0,8,clear_exterior).clear);
    assert(exterior_calls==2);
    parcel.position_m.z+=1.0;
    auto unknown_exterior=[&](){++exterior_calls;return G21RelayGeometryCache::ExternalProof{false,true};};
    assert(!cache.external("basin",1,from,to,parcel,2.0,8,unknown_exterior).clear);
    assert(!cache.external("basin",1,from,to,parcel,2.0,8,unknown_exterior).clear);
    assert(exterior_calls==4);
    std::cout<<"G21_RELAY_EXACT_REVISION_CACHE_PASS\n";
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
}
static void concurrent_local_exit(){
    auto east=mouth("east","B",{10,.3,0},{1,0,0},.16);
    Parcel p;p.id=101;p.litres=14;p.material="water";p.source_opening="feed";
    p.position_m={0,1,0};p.half_axes_m={.15,.15,.15};p.terrain_revision=7;
    Parcel blocker=p;blocker.id=999;blocker.position_m={11.1,.3,0};
    blocker.half_axes_m={2.0,.5,.15};
    SpatialIndex occupied;occupied.insert(blocker);
    auto outside=[](const Parcel& q){return q.position_m.x>10&&std::abs(q.position_m.z)<=.75+1e-9;};
    Parcel out;
    assert(MotionCore::prepare_relay(p,east,east.throat,east.exit,.16,7,
        occupied,air,outside,out)==RelayState::Accepted);
    assert(std::abs(out.position_m.z)>=.45-1e-9&&out.id==p.id&&out.litres==p.litres);
    // Two same-volume incoming parcels use independent proven poses;
    // the accepted first body is immediately indexed.
    occupied.insert(out);
    auto other=p;other.id=102;
    Parcel next;
    assert(MotionCore::prepare_relay(other,east,east.throat,east.exit,.16,7,
        occupied,air,outside,next)==RelayState::Accepted);
    assert(occupied.clear_for_ellipsoid(next)&&next.id==other.id&&next.litres==other.litres);
    assert(occupied.relay_cache_hits()>0);
    // Cache belongs to actual blocker: self exemption, unrelated birth,
    // then vacancy must all be handled without a cooldown.
    Parcel probe=p;probe.position_m=blocker.position_m;
    assert(!occupied.relay_clear_for_ellipsoid(probe));
    auto hits=occupied.relay_cache_hits();
    assert(!occupied.relay_clear_for_ellipsoid(probe)&&occupied.relay_cache_hits()==hits+1);
    auto self=probe;self.id=blocker.id;
    assert(occupied.relay_clear_for_ellipsoid(self));
    occupied.erase(blocker);
    assert(occupied.relay_clear_for_ellipsoid(probe));
    auto side_rock=[](Vec3 q,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return .25-std::abs(q.z);
    };
    occupied.insert(blocker);
    assert(MotionCore::prepare_relay(p,east,east.throat,east.exit,.16,7,
        occupied,side_rock,outside,next)!=RelayState::Accepted);
    auto side_unknown=[](Vec3 q,std::uint64_t rev)->std::optional<double>{
        if(rev!=7||std::abs(q.z)>.25)return std::nullopt;
        return 100.;
    };
    assert(MotionCore::prepare_relay(p,east,east.throat,east.exit,.16,7,
        occupied,side_unknown,outside,next)!=RelayState::Accepted);
    std::cout<<"G21_CONCURRENT_LOCAL_EXIT_AND_VACANCY_PASS\n";
}
static void local_exit_placement(){
    auto east=mouth("east","B",{10,.30,0},{1,0,0},.16);
    east.area_m2=.06;east.weir_width_m=.75;
    Parcel input;input.id=123;input.material="water";input.litres=80;
    input.source_opening="feed";input.position_m={0,1,0};
    input.half_axes_m={.40,.12,.40};input.terrain_revision=7;
    auto outside=[](const Parcel& p){return p.position_m.x>10;};
    SpatialIndex occupied;Parcel blocker=input;blocker.id=999;
    blocker.position_m={10.55,.30,0};occupied.insert(blocker);
    Parcel out;
    assert(MotionCore::prepare_relay(input,east,east.throat,east.exit,.16,7,
        occupied,air,outside,out)==RelayState::Accepted);
    assert(out.id==input.id&&out.litres==80&&out.half_axes_m.x==input.half_axes_m.x);
    assert(out.position_m.x>10.55&&out.position_m.x<=12.05);
    occupied.erase(blocker);
    // A coalesced body in the shallow physical outlet: exact mass and ID,
    // only deformation, no volume target or forced pressure.
    input.litres=2180;input.half_axes_m={.895,.65,.895};
    auto floor=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return p.y-.05;
    };
    assert(MotionCore::prepare_relay(input,east,east.throat,east.exit,.16,7,
        occupied,floor,outside,out)==RelayState::Accepted);
    assert(out.id==input.id&&out.litres==input.litres&&out.half_axes_m.y<input.half_axes_m.y);
    assert(std::abs(out.half_axes_m.x*out.half_axes_m.y*out.half_axes_m.z-
        input.half_axes_m.x*input.half_axes_m.y*input.half_axes_m.z)<1e-10);
    auto barrier=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return std::min(p.y-.05,10.15-p.x);
    };
    assert(MotionCore::prepare_relay(input,east,east.throat,east.exit,.16,7,
        occupied,barrier,outside,out)!=RelayState::Accepted);
    auto unknown=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7||p.x>10.15)return std::nullopt;
        return p.y-.05;
    };
    assert(MotionCore::prepare_relay(input,east,east.throat,east.exit,.16,7,
        occupied,unknown,outside,out)!=RelayState::Accepted);
    std::cout<<"G21_LOCAL_EXIT_OCCUPANCY_AND_SHALLOW_BODY_PASS\n";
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
}
static void scheduling_and_index(){
    G21RemapQueue queue;
    assert(!queue.next());
    queue.set("a",true);queue.set("a",true);queue.set("b",true);queue.set("c",true);
    assert(queue.size()==3&&queue.next().value()=="a");
    // a stays pending (blocked), yet the other owners make progress.
    assert(queue.next().value()=="b");queue.set("b",false);
    assert(queue.next().value()=="c");queue.set("c",false);
    assert(queue.next().value()=="a");queue.set("a",false);
    assert(queue.size()==0&&!queue.next());
    queue.set("b",true);assert(queue.next().value()=="b");
    Core c(4,1);c.add_material({"water"});
    c.add_reservoir(owner("A",2500));c.add_reservoir(owner("B",1000));
    auto feed=mouth("feed","A",{0,.5,0},{1,0,0},.1);feed.max_lps=4000;
    c.add_opening(feed);assert(c.step(.05,7,air).parcels_spawned==1);c.close_opening("feed");
    G21CycleOccupancy cycle;
    assert(cycle.builds()==0);
    const auto before=c.parcels().front();
    auto& idx=cycle.get(c);
    assert(!idx.clear_for_ellipsoid(before)&&cycle.builds()==1);
    const auto retained=c.absorb_at(0,"B",7);
    assert(retained==7);
    cycle.intake(c,before,0,retained);
    const auto remaining=c.parcels().front();
    assert(!idx.clear_for_ellipsoid(remaining));
    assert(&cycle.get(c)==&idx&&cycle.builds()==1);
    auto east=mouth("east","B",{10,1,0},{1,0,0},1);c.add_opening(east);
    MotionCore motion(c);auto outside=[](const Parcel& p){return p.position_m.x>10;};
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,idx,air,outside)==RelayState::Accepted);
    assert(idx.clear_for_ellipsoid(before));
    assert(!idx.clear_for_ellipsoid(c.parcels().front()));
    const auto moved=c.parcels().front();
    assert(c.absorb_at(0,"B",moved.litres)==moved.litres);
    cycle.intake(c,moved,0,moved.litres);
    assert(idx.clear_for_ellipsoid(moved));
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,cycle.get(c),air,outside,"A",50)==RelayState::Accepted);
    assert(!idx.clear_for_ellipsoid(c.parcels().front()));
    assert(cycle.builds()==1&&c.audit("water").exact());
    std::cout<<"G21_FAIR_QUEUE_AND_SHARED_INDEX_PASS\n";
}
// Focused scheduler integration with pre-certified synthetic patch
// geometry. Real SDF certificate formation remains covered by the G20
// natural fixtures; this fixture isolates interface/merge/relay ordering.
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
    static void stale_exterior_remap(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem world(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto b=patch("b",.1875,.4,false);
        b.geometry.virtual_partition=false;b.geometry.virtual_faces.clear();
        // A previously certified local frontier is covered by the larger
        // connected domain. The internal veto must stay intact.
        for(auto& slice:b.geometry.slices)
            for(int x=1;x<=13;++x)slice.centers_xz.emplace_back(.1875+x*.375,0.);
        index_certified_basin(b);
        insert(world,std::move(b),168);
        Rpl2Report refused;G21CycleOccupancy occupied;
        // Preserve the negative geometric guard independently of the
        // normal-storage contract. A stale interior is not an exit.
        assert(world.g21_static_outflow(world.basins_.at("b"),"b",112,7,air,refused,occupied)==0);
        world.g21_remap_excess(7,air,refused,occupied);
        assert(refused.topology_remap_litres==0&&world.core().parcels().empty());
        assert(world.basins_.at("b").g21_full_storage_reserved);
        assert(world.core().reservoir("b").litres==168&&world.g21_pending_remaps()==0);
        assert(world.core().audit("hydro:water").exact());
        // Replace the stale geometry with an exterior receipt of the
        // enlarged domain, then retry the same original static mass.
        auto& owner=world.basins_.at("b");
        owner.geometry.spill_edges[0]={5.4375,.6,0,5.8125,.6,0};
        owner.geometry.spill_exits[0]={5.8125,.6,0,6.1875,.6,0};
        owner.geometry.spill_paths[0]={{{5.4375,.6,0}},{{5.8125,.6,0}},{{6.1875,.6,0}}};
        world.rebuild_basin_outlets(owner,7,air);
        world.g20_queue_interfaces("b");
        Rpl2Report released;G21CycleOccupancy next;
        world.g21_remap_excess(7,air,released,next);
        assert(released.topology_remap_litres==0&&released.relayed_litres==0);
        assert(world.core().reservoir("b").litres==168&&world.g21_pending_remaps()==0);
        assert(world.core().parcels().empty()&&world.core().audit("hydro:water").exact());
        // The repaired exterior is eligible for ordinary head-driven
        // discharge, not instantaneous release of all 112 L above crest.
        const auto emitted=world.core_.step(.05,7,air).emitted_litres;
        assert(emitted>0&&emitted<=112);
        assert(world.core().reservoir("b").litres==168-emitted);
        assert(world.core().audit("hydro:water").exact());
        Rpl2Report cold;G21CycleOccupancy unused;
        world.g21_remap_excess(7,air,cold,unused);
        assert(cold.remap_visits==0&&unused.builds()==0);
        std::cout<<"G21_STALE_EXTERIOR_GUARD_AND_NORMAL_FLOW_PASS emitted="<<emitted<<" remap=0\n";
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
    }
    static void cache_after_edit(ReservoirSystem& world,const Basin& b,std::uint64_t rev){
        r14::SurveyResult survey;survey.domain=b.geometry;survey.candidates=b.r14_outlets;
        survey.status="SPILL_CERTIFIED";survey.spacing_m=b.spacing_m;survey.revision=rev;
        auto& progress=world.r14_basin_incremental_[b.id];
        progress.geometry.initialize(b.anchor,b.bottom_m,rev,b.spacing_m);
        progress.geometry.retained=b.geometry;
        progress.geometry.search.closed_cm=static_cast<int>(std::floor(b.geometry.spill_head_m*100));
        progress.geometry.search.open_cm=progress.geometry.search.closed_cm+1;
        world.g20_remap_ready_.insert_or_assign(b.id,std::move(survey));
    }
    static void split_with_reduced_capacity(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem world(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(world,patch("a",-.1875,1.2,true),140);
        insert(world,patch("b",.1875,1.2,false),140);
        assert(world.step(.05,7,air).ledger_exact&&world.basins().size()==1);
        assert(world.core().reservoir("a").litres==280&&world.core().parcels().empty());
        auto left=patch("a",-.1875,.85,false);
        left.geometry.capacity.resize(5);left.geometry.slices.resize(4);left.geometry.top_m=.9;
        // New physical exit goes left, away from the now closed interface.
        left.geometry.spill_edges[0]={-2.,.87,0,-2.375,.87,0};
        left.geometry.spill_exits[0]={-2.,.87,0,-2.75,.87,0};
        left.geometry.spill_paths[0]={{{-2.,.87,0}},{{-2.375,.87,0}},{{-2.75,.87,0}}};
        left.r14_outlets[0].flow_y=.87;
        auto right=patch("b",.1875,1.2,false);
        auto blocked=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=8||p.x<-1.5)return std::nullopt;
            if(std::abs(p.x)<.08)return -1.;
            return 100.;
        };
        auto reopened=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=8)return std::nullopt;
            if(std::abs(p.x)<.08)return -1.;
            return 100.;
        };
        world.on_edit({0,.5,0},1.5,true,8,blocked);
        // Inject only the completed geometry receipts; drive the actual
        // edit scheduler, interface proof, allocation and transaction.
        cache_after_edit(world,left,8);cache_after_edit(world,right,8);
        for(int n=0;n<30;++n)assert(world.step(.05,8,blocked).ledger_exact);
        assert(world.basins().size()==1&&world.basin_dirty("a"));
        assert(world.core().reservoir("a").litres==280&&world.core().parcels().empty());
        Litres displaced=0;
        for(int n=0;n<20&&world.basins().size()!=2;++n){
            const auto q=world.step(.05,8,reopened);
            assert(q.ledger_exact&&q.topology_index_builds<=1&&q.relay_index_builds<=1);
            displaced=add_exact(displaced,q.topology_remap_litres);
        }
        assert(world.basins().size()==2&&displaced>=14);
        assert(world.core().reservoir("b").litres==140);
        assert(world.core().reservoir("a").litres<=126);
        assert(world.core().reservoir("a").litres+world.core().reservoir("b").litres+
               world.core().audit("hydro:water").parcels==280);
        assert(!world.basin_dirty("a")&&!world.basin_dirty("b"));
        assert(world.g20_virtual_splits()==1);
        std::cout<<"G21_RUNTIME_SPLIT_REDUCED_CAPACITY_PASS displaced="<<displaced<<"\n";
    }
    static void merge_with_reduced_geometric_capacity(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem world(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto left=patch("a",-.1875,.6,true);
        left.geometry.capacity.resize(4);left.geometry.slices.resize(3);
        left.geometry.top_m=.6;left.geometry.virtual_faces.front().high_m=.6;
        left.geometry.spill_edges[0]={-.1875,.6,0,.1875,.6,0};
        left.geometry.spill_exits[0]=left.geometry.spill_edges[0];
        left.geometry.spill_paths[0]={{{-.1875,.6,0}},{{.1875,.6,0}}};
        left.r14_outlets[0].flow_y=.6;
        insert(world,std::move(left),84);
        insert(world,patch("b",.1875,.6,false),86);
        const auto sections=r14::g20_match_virtual_faces(world.basins().at("a").geometry,
            world.basins().at("b").geometry,r14::g20_horizontal_spacing);
        const auto proof=r14::g20_wet_section_area(sections,world.core().reservoir("a").head(),
            world.core().reservoir("b").head(),7,air);
        assert(proof.state==GeometryState::Free&&proof.area_m2>0);
        auto unknown=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||p.x>1.5)return std::nullopt;
            return 100.;
        };
        Rpl2Report report;G21CycleOccupancy occupied;
        assert(!world.g20_merge_virtual_pair({"a","b"},7,proof,sections.size(),unknown,report,occupied));
        assert(world.basins().size()==2&&world.core().reservoir("a").litres==84&&
            world.core().reservoir("b").litres==86&&world.core().parcels().empty());
        assert(report.topology_remap_litres==0&&world.core().audit("hydro:water").exact());
        assert(world.g20_merge_virtual_pair({"a","b"},7,proof,sections.size(),air,report,occupied));
        assert(world.basins().size()==1&&world.basins().at("a").outlets.size()==1);
        assert(world.core().reservoir("a").capacity.maximum()==168&&world.core().reservoir("a").litres==168);
        assert(world.core().parcels().size()==1&&world.core().parcels().front().litres==2);
        assert(world.g20_last_merge()->displaced_litres==2&&report.topology_remap_litres==2);
        assert(world.core().audit("hydro:water").exact()&&occupied.builds()==1);
        std::cout<<"G21_RUNTIME_MERGE_REDUCED_GEOMETRY_PASS displaced=2\\n";
    }
    static void integrated(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem world(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(world,patch("a",-.1875,.45,true),63);
        insert(world,patch("b",.1875,.4,false),56);
        const auto a_mouth=world.basins().at("a").outlets.front();
        const auto b_mouth=world.basins().at("b").outlets.front();
        const auto previous_a=world.core().opening(a_mouth).geometry;
        const auto previous_b=world.core().opening(b_mouth).geometry;
        auto unknown=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||p.x>1.5)return std::nullopt;
            return 100.;
        };
        // Both exclusive domains have free certified storage above their
        // crests. A wet interface can equalize without relying on the
        // unknown external corridor and without relay/remap substitution.
        Litres remapped=0,relayed=0;
        bool merged=false;
        for(int n=0;n<100;++n){
            const auto q=n<4?world.step(.05,7,unknown):world.step(.05,7,air);
            assert(q.ledger_exact&&q.relay_index_builds<=1&&q.remap_visits<=1);
            remapped=add_exact(remapped,q.topology_remap_litres);
            relayed=add_exact(relayed,q.relayed_litres);
            for(const auto& p:world.core().parcels())
                assert(world.core().openings().contains(p.source_opening));
            if(world.basins().size()==1){merged=true;break;}
        }
        assert(merged&&world.g20_direct_litres()>0);
        assert(relayed==0&&remapped==0&&world.g21_interface_relay_litres()==0);
        const auto& merged_basin=world.basins().at("a");
        assert(merged_basin.geometry.physical_sill&&merged_basin.outlets.size()==1);
        assert(merged_basin.geometry.spill_head_m==.4);
        const auto& merged_owner=world.core().reservoir("a");
        assert(g21_retention_limit(merged_basin,merged_owner)==112);
        assert(merged_basin.g21_full_storage_reserved&&g21_storage_limit(merged_basin,merged_owner)>112);
        assert(world.g20_last_merge()->merged_litres==119&&world.g20_last_merge()->displaced_litres==0);
        assert(merged_owner.litres==119&&world.g21_pending_remaps()==0);
        assert(world.core().audit("hydro:water").exact());
        assert(world.core().opening(a_mouth).state==OutletState::Sealed);
        assert(world.core().opening(b_mouth).state==OutletState::Sealed);
        assert(world.core().opening(a_mouth).geometry.exit.x==previous_a.exit.x);
        assert(world.core().opening(b_mouth).geometry.exit.x==previous_b.exit.x);
        assert(merged_basin.outlets.front()!=a_mouth&&merged_basin.outlets.front()!=b_mouth);
        std::cout<<"G21_RUNTIME_INTERFACE_MERGE_PASS direct="<<world.g20_direct_litres()
                 <<" remapped="<<remapped<<" storage="<<merged_owner.litres<<"\n";
    }
};
}
int main(){
    exact_geometry_cache();
    local_exit_placement();concurrent_local_exit();narrow_outlet_partition();
    exercise(false);exercise(true);static_relay();scheduling_and_index();
    G21RuntimeFixture::integrated();G21RuntimeFixture::topology_capacity_release();
    G21RuntimeFixture::stale_exterior_remap();
    G21RuntimeFixture::split_with_reduced_capacity();
    G21RuntimeFixture::merge_with_reduced_geometric_capacity();
    Basin b;b.geometry.physical_sill=true;b.geometry.spill_head_m=1;
    const auto r=owner("B",1000);
    assert(g21_retention_limit(b,r)==1000 && r.capacity.maximum()==3000);
    b.geometry.physical_sill=false;b.geometry.virtual_partition=true;
    assert(g21_retention_limit(b,r)==3000);
    std::cout<<"G21_RELAY_CORE_PASS\n";
}
