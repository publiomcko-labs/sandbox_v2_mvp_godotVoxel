#include "fluids/dfl3_flow.hpp"
#include <cassert>
#include <iostream>
#include <stdexcept>
using namespace sandbox::fluids;
int main() {
    Core core(8);
    core.register_material({"hydro:water",1000,1});
    core.add_finite("A","hydro:water",
                    CapacityCurve({{0,0},{10,200000}}),160000);
    core.add_finite("B","hydro:water",
                    CapacityCurve({{0,0},{10,100000}}),1000);
    Portal portal;
    portal.id="L";portal.source="A";portal.destination="B";
    portal.material_id="hydro:water";portal.sill_m=2;
    portal.area_m2=0.4;portal.max_lps=30000;
    OneSegment first({2,0.4,0});
    core.add_link("L",portal,first,false);
    core.append_segment("L",{2,0.4,0});
    core.append_segment("L",{2,0.4,0});
    core.certify_endpoint("L","B");
    for(int i=0;i<35;++i){core.tick();core.audit();}
    const Litres wet=core.link("L").volume_litres;
    assert(wet>0 &&core.link("L").segments.size()==3);
    const auto before=core.ledger("hydro:water");
    const auto epoch=core.topology_epoch();
    const auto preA=core.reservoir("A").litres;
    const auto preB=core.reservoir("B").litres;
    TopologyPatch cut;
    cut.expected_epoch=epoch;
    cut.terrain_revision=9;
    cut.link_seals.push_back({"L",1,1,0.5,"A","B"});
    auto ready=core.prepare_topology(cut);
    assert(ready.changed_links.at("L").sealed_by_terrain);
    assert(ready.changed_links.at("L").volume_litres==0);
    // Forced rejection must leave all physical and integer state intact.
    auto injected=cut;injected.fail_before_commit=true;
    bool rejected=false;
    try {core.apply_topology(injected);}
    catch(const std::exception&) {rejected=true;}
    assert(rejected &&core.topology_epoch()==epoch);
    assert(core.link("L").volume_litres==wet);
    assert(core.reservoir("A").litres==preA &&
           core.reservoir("B").litres==preB);
    core.apply_topology(cut);
    core.audit();
    assert(core.topology_epoch()==epoch+1);
    assert(core.link("L").sealed_by_terrain &&
           !core.link("L").portal.open &&
           core.link("L").volume_litres==0);
    const auto after=core.ledger("hydro:water");
    assert(after.exact() &&after.initial==before.initial);
    assert(checked_sum(core.reservoir("A").litres,
                       core.reservoir("B").litres)==
           checked_sum(checked_sum(preA,preB),wet));
    assert(core.active_link_count()==0);
    bool gate_reject=false;
    try {core.set_portal_open("L",true);}
    catch(const std::exception&){gate_reject=true;}
    assert(gate_reject);
    for(int i=0;i<50;++i){core.tick();core.audit();}
    assert(core.link("L").volume_litres==0);
    TopologyPatch reopen;
    reopen.expected_epoch=core.topology_epoch();
    reopen.terrain_revision=10;
    reopen.reopen_links.push_back("L");
    core.validate_topology(reopen);
    core.apply_topology(reopen);
    assert(core.link("L").portal.open &&
           !core.link("L").sealed_by_terrain);
    core.tick();core.audit();
    assert(core.link("L").volume_litres>0);
    assert(core.ledger("hydro:water").exact());
    std::cout<<"DFL4R_FIFO_FULL_CUT_ATOMIC_AND_REOPEN_PASS cut_litres="
             <<wet<<" epoch="<<core.topology_epoch()<<"\n";
    // T4: a partially narrowed SDF-certified segment must displace its
    // owned FIFO parcels into an actual adjacent finite refuge. Unlike
    // rejecting every link edit, this is a positive partial-cut commit.
    for(int t=0;t<8;++t){core.tick();core.audit();}
    const auto& existing=core.link("L");
    std::size_t occupied=0;
    while(occupied<existing.segments.size() &&
          existing.segments[occupied].litres<=1)++occupied;
    assert(occupied<existing.segments.size());
    const Litres old_segment=existing.segments[occupied].litres;
    const Litres smaller_capacity=std::max<Litres>(1,old_segment/2);
    const Litres to_refuge=old_segment-smaller_capacity;
    assert(to_refuge>0);
    const Litres source_before=core.reservoir("A").litres;
    const Litres old_link=existing.volume_litres;
    const auto partial_epoch=core.topology_epoch();
    TopologyPatch partial;
    partial.expected_epoch=partial_epoch;
    partial.terrain_revision=11;
    partial.segment_resizes.push_back({
        "L",occupied,smaller_capacity,"A"});
    auto orphan=partial;
    orphan.segment_resizes.front().refuge="NO_REFUGE";
    bool refused=false;
    try {core.apply_topology(orphan);}
    catch(const std::exception&) {refused=true;}
    assert(refused &&core.topology_epoch()==partial_epoch &&
           core.link("L").volume_litres==old_link &&
           core.reservoir("A").litres==source_before);
    core.validate_topology(partial);
    core.apply_topology(partial);
    core.audit();
    assert(core.link("L").segments[occupied].maximum==smaller_capacity);
    assert(core.link("L").segments[occupied].litres==smaller_capacity);
    assert(core.link("L").volume_litres==old_link-to_refuge);
    assert(core.reservoir("A").litres==source_before+to_refuge);
    assert(core.ledger("hydro:water").exact());
    std::cout<<"DFL4R_FIFO_PARTIAL_SDF_REFUGE_ATOMIC_PASS litres="
             <<to_refuge<<" epoch="<<core.topology_epoch()<<"\n";

    // Closing the same source gate must drain the existing downstream
    // water without erasing the still-owned receiving basin.
    core.set_portal_open("L",false);
    for(int t=0;t<160;++t){core.tick();core.audit();}
    assert(core.link("L").volume_litres==0);
    assert(core.ledger("hydro:water").exact());
    std::cout<<"DFL4R_FIFO_CLOSED_SOURCE_DRAINS_PASS\n";

}
