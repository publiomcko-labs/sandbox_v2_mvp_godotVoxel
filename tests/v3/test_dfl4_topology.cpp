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
    bool rejected=false;
    try {core.apply_topology(p);}catch(const std::exception&){rejected=true;}
    assert(rejected && core.topology_epoch()==epoch);
    const auto after=core.ledger("hydro:water");
    assert(before.initial==after.initial);
    assert(before.finite_reservoirs==after.finite_reservoirs);
    assert(before.in_flight==after.in_flight);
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
    std::cout<<"DFL4_A_ATOMIC_SPLIT_MERGE_MULTIOUTLET_PASS initial=30000 epoch="
             <<core.topology_epoch()<<"\n";
}
