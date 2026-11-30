#include "fluids/transport_core.hpp"
#include <cassert>
#include <iostream>
#include <stdexcept>
using namespace sandbox::fluids;

struct One final:GeometryProvider {
    std::vector<SegmentGeometry> describe(const Id&) const override {
        return {{2.0,0.8,0.0}};
    }
};
static CapacityCurve curve(Litres maximum) {
    return CapacityCurve({{0.0,0},{10.0,maximum}});
}
static void expect_fail(Core& core, const TopologyPatch& p) {
    const auto epoch=core.topology_epoch();
    const auto before=core.ledger("hydro:water");
    bool preflight_rejected=false;
    try {core.validate_topology(p);}catch(const std::exception&){
        preflight_rejected=true;
    }
    assert(preflight_rejected);
    bool rejected=false;
    try {core.apply_topology(p);}catch(const std::exception&){rejected=true;}
    assert(rejected && core.topology_epoch()==epoch);
    const auto after=core.ledger("hydro:water");
    assert(before.initial==after.initial);
    assert(before.finite_reservoirs==after.finite_reservoirs);
    assert(before.in_flight==after.in_flight);
}
static void test_empty_bridge_equilibrium_merge() {
    Core fluid(8);
    fluid.register_material({"hydro:water",1000,1});
    fluid.add_finite("left","hydro:water",curve(10000),5000,1);
    fluid.add_finite("right","hydro:water",curve(10000),5000,1);
    One geometry;
    fluid.add_link("bridge",{"bridge","left","right","hydro:water",
                   2.0,0.5,0.62,9000,false},geometry);
    fluid.audit();
    auto transaction=plan_equilibrated_merge(
        fluid,"left","right","bridge",{},2);
    transaction.fail_before_commit=true;
    expect_fail(fluid,transaction);
    assert(fluid.reservoir("right").litres==5000);
    transaction.fail_before_commit=false;
    fluid.apply_topology(transaction);
    fluid.audit();
    assert(fluid.reservoir("left").litres==10000);
    assert(fluid.reservoir("left").capacity.maximum()==20000);
    assert(fluid.ledger("hydro:water").initial==10000);
    bool removed=false;
    try{(void)fluid.reservoir("right");}catch(const std::out_of_range&){removed=true;}
    assert(removed);
    removed=false;
    try{(void)fluid.link("bridge");}catch(const std::out_of_range&){removed=true;}
    assert(removed);
    assert(fluid.active_link_count()==0);
    std::cout<<"DFL4_C_EMPTY_BRIDGE_EQUIBRIUM_MERGE_PASS head="
             <<fluid.reservoir("left").head()<<"\\n";

    Core live(8);
    live.register_material({"hydro:water",1000,1});
    live.add_finite("a","hydro:water",curve(10000),9000,1);
    live.add_finite("b","hydro:water",curve(10000),2000,1);
    live.add_link("link",{"link","a","b","hydro:water",
                  1.0,0.5,0.62,9000,true},geometry);
    for(int i=0;i<3;++i)live.tick();
    assert(live.link("link").volume_litres>0);
    TopologyPatch invalid;
    invalid.expected_epoch=live.topology_epoch();
    invalid.terrain_revision=2;
    invalid.retire_links.push_back("link");
    expect_fail(live,invalid);
    live.audit();
    std::cout<<"DFL4_C_OCCUPIED_LINK_CANNOT_RETIRE_PASS\n";
}

static void test_sdf_bounded_segment_shrink_preserves_fifo() {
    Core model(8);
    model.register_material({"hydro:water",1000,1});
    model.add_finite("source","hydro:water",curve(60000),34000,1);
    model.add_finite("receiver","hydro:water",curve(40000),1000,1);
    One path;
    model.add_link("wet",{"wet","source","receiver","hydro:water",
        0.5,0.7,0.62,9000,true},path);
    bool filled=false;
    for(int i=0;i<15;++i) {
        model.tick();model.audit();
        if(model.link("wet").segments[0].litres>4) {
            filled=true;break;
        }
    }
    assert(filled);
    const auto before=model.ledger("hydro:water");
    const auto segment_before=model.link("wet").segments[0].litres;
    const auto receiver_before=model.reservoir("receiver").litres;
    const Litres new_cap=segment_before/2;
    assert(new_cap>0 && new_cap<segment_before);
    TopologyPatch patch;
    patch.expected_epoch=model.topology_epoch();
    patch.terrain_revision=2;
    patch.segment_resizes.push_back({"wet",0,new_cap,"receiver"});
    patch.fail_before_commit=true;
    expect_fail(model,patch);
    assert(model.link("wet").segments[0].litres==segment_before);
    assert(model.reservoir("receiver").litres==receiver_before);
    patch.fail_before_commit=false;
    model.apply_topology(patch);
    model.audit();
    assert(model.link("wet").segments[0].maximum==new_cap);
    assert(model.link("wet").segments[0].litres==new_cap);
    assert(model.reservoir("receiver").litres==
           receiver_before+segment_before-new_cap);
    auto after=model.ledger("hydro:water");
    assert(after.exact() && after.initial==before.initial);
    assert(after.in_flight==before.in_flight-segment_before+new_cap);
    // Incompatible destination or non-physical segment index never mutates.
    TopologyPatch bad;
    bad.expected_epoch=model.topology_epoch();
    bad.terrain_revision=3;
    bad.segment_resizes.push_back({"wet",3,100,"receiver"});
    expect_fail(model,bad);
    bad.segment_resizes.clear();
    bad.segment_resizes.push_back({"wet",0,1,"missing-refuge"});
    expect_fail(model,bad);
    for(int i=0;i<20;++i){model.tick();model.audit();}
    assert(model.ledger("hydro:water").exact());
    std::cout<<"DFL4_B_LINK_FIFO_RESIZE_CONSERVATIVE_PASS moved="
             <<segment_before-new_cap<<"\\n";
}

// DFL4-B: a constriction in the middle of a still-open SDF corridor
// can push its youngest FIFO mass back to a finite connected upstream owner.
static void test_midlink_partial_displacement() {
    struct LongPath final:GeometryProvider {
        std::vector<SegmentGeometry> describe(const Id&) const override {
            return std::vector<SegmentGeometry>(12,{0.5,0.8,0.0});
        }
    } geometry;
    Core core(8);
    core.register_material({"hydro:water",1000,1});
    core.add_finite("source","hydro:water",curve(150000),100000);
    core.add_finite("receiver","hydro:water",curve(30000),0);
    core.add_link("long",{"long","source","receiver","hydro:water",
                          0.1,0.8,0.62,10000,true},geometry);
    for(int i=0;i<35;++i)core.tick();
    core.audit();
    const auto& edge=core.link("long");
    assert(edge.segments.size()==12);
    assert(edge.segments[6].litres>100);
    const auto original=edge.segments[6].litres;
    const Litres reduced=original-50;
    const auto previous=core.ledger("hydro:water");
    const auto src=core.reservoir("source").litres;
    TopologyPatch patch;
    patch.expected_epoch=core.topology_epoch();
    patch.terrain_revision=2;
    patch.segment_resizes.push_back({"long",6,reduced,"source"});
    patch.fail_before_commit=true;
    expect_fail(core,patch);
    assert(core.link("long").segments[6].litres==original);
    patch.fail_before_commit=false;
    core.apply_topology(patch);
    assert(core.link("long").segments[6].maximum==reduced);
    assert(core.link("long").segments[6].litres==reduced);
    assert(core.reservoir("source").litres==src+50);
    assert(core.ledger("hydro:water").in_flight==previous.in_flight-50);
    assert(core.ledger("hydro:water").initial==previous.initial);
    for(int i=0;i<45;++i){core.tick();core.audit();}
    assert(core.ledger("hydro:water").exact());
    std::cout<<"DFL4_B_MIDLINK_PARTIAL_DISPLACEMENT_FIFO_PASS moved=50\\n";
}

int main() {
    Core core(8);
    core.register_material({"hydro:water",1000,1});
    core.register_material({"hydro:oil",800,1});
    core.add_finite("lake","hydro:water",curve(60000),30000);
    core.add_finite("pit-a","hydro:water",curve(60000),0);
    core.add_finite("pit-b","hydro:water",curve(60000),0);
    core.add_finite("oil","hydro:oil",curve(1000),0);
    One geometry;
    for(const auto& id:{Id("outlet-a"),Id("outlet-b")}) {
        const Id dest=id=="outlet-a"?"pit-a":"pit-b";
        core.add_link(id,{id,"lake",dest,"hydro:water",2.0,0.8,0.62,9000,true},geometry);
    }
    for(int i=0;i<35;++i){core.tick();core.audit();}
    assert(core.link("outlet-a").lifetime_admitted>0);
    assert(core.link("outlet-b").lifetime_admitted>0);
    const auto total=core.ledger("hydro:water");
    assert(total.initial==30000 && total.exact());

    TopologyPatch tx;
    tx.expected_epoch=0;
    tx.terrain_revision=1;
    tx.creates.push_back({"lake-child","hydro:water",curve(30000)});
    tx.resizes.push_back({"lake",curve(70000)});
    tx.transfers.push_back({"lake","lake-child",1500});
    tx.redirects.push_back({"outlet-b","lake-child","pit-b"});
    tx.fail_before_commit=false;
    const auto preview_volume=core.ledger("hydro:water");
    core.validate_topology(tx);
    assert(core.topology_epoch()==0);
    assert(core.ledger("hydro:water").finite_reservoirs==
           preview_volume.finite_reservoirs);
    tx.fail_before_commit=true;
    expect_fail(core,tx);
    assert(core.reservoir("lake").capacity.maximum()==60000);
    assert(core.link("outlet-b").portal.source=="lake");

    tx.fail_before_commit=false;
    core.apply_topology(tx);
    core.audit();
    assert(core.topology_epoch()==1);
    assert(core.reservoir("lake").capacity.maximum()==70000);
    assert(core.reservoir("lake-child").litres==1500);
    assert(core.link("outlet-b").portal.source=="lake-child");
    assert(core.ledger("hydro:water").initial==30000);

    TopologyPatch bad;
    bad.expected_epoch=1;
    bad.terrain_revision=2;
    bad.resizes.push_back({"lake-child",curve(2)});
    expect_fail(core,bad); // wet capacity cannot be truncated

    bad=TopologyPatch{};
    bad.expected_epoch=1;
    bad.terrain_revision=2;
    bad.redirects.push_back({"outlet-b","oil","pit-b"});
    expect_fail(core,bad); // incompatible material

    bad=TopologyPatch{};
    bad.expected_epoch=0;
    bad.terrain_revision=2;
    expect_fail(core,bad); // stale epoch

    TopologyPatch merged;
    merged.expected_epoch=1;
    merged.terrain_revision=2;
    merged.transfers.push_back({"lake-child","lake",1500});
    merged.redirects.push_back({"outlet-b","lake","pit-b"});
    merged.retires.push_back("lake-child");
    core.apply_topology(merged);
    core.audit();
    assert(core.topology_epoch()==2);
    assert(core.link("outlet-b").portal.source=="lake");
    bool retired=false;
    try {(void)core.reservoir("lake-child");}catch(const std::out_of_range&){retired=true;}
    assert(retired);
    for(int i=0;i<25;++i){core.tick();core.audit();}
    assert(core.ledger("hydro:water").exact());
    test_empty_bridge_equilibrium_merge();
    test_sdf_bounded_segment_shrink_preserves_fifo();
    test_midlink_partial_displacement();
    std::cout<<"DFL4_A_ATOMIC_SPLIT_MERGE_MULTIOUTLET_PASS initial=30000 epoch="
             <<core.topology_epoch()<<"\n";
}
