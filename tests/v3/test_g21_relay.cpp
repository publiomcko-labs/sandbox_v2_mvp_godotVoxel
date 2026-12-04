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
    occupied.insert(blocker);
    assert(motion.relay_at(0,"east",east.throat,east.exit,7,occupied,air,outside)==RelayState::Occupied);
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
int main(){
    exercise(false);exercise(true);static_relay();scheduling_and_index();
    Basin b;b.geometry.physical_sill=true;b.geometry.spill_head_m=1;
    const auto r=owner("B",1000);
    assert(g21_retention_limit(b,r)==1000 && r.capacity.maximum()==3000);
    b.geometry.physical_sill=false;b.geometry.virtual_partition=true;
    assert(g21_retention_limit(b,r)==3000);
    std::cout<<"G21_RELAY_CORE_PASS\n";
}
