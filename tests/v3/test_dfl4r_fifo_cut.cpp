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
    catch(const std::runtime_error&) {rejected=true;}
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
    catch(const std::runtime_error&){gate_reject=true;}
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
}
