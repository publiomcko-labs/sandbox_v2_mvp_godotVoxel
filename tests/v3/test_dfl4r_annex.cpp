#include "fluids/transport_core.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::fluids;
struct Line final:GeometryProvider {
    std::vector<SegmentGeometry> describe(const Id&)const override {
        return {{3.0,0.6,0.0}};
    }
};
int main(){
    Core core;
    core.register_material({"hydro:water",1000,1});
    core.add_finite("lake","hydro:water",
        CapacityCurve({{0,0},{4,30000}}),15000);
    core.add_fixed_head("tip","hydro:water",0.2);
    Portal gate;
    gate.id="reach";gate.source="lake";gate.destination="tip";
    gate.material_id="hydro:water";gate.sill_m=0.1;gate.area_m2=0.3;
    core.add_link("reach",gate,Line{},false);
    for(int i=0;i<10;++i){core.tick();core.audit();}
    const auto a=core.ledger("hydro:water");
    assert(a.in_flight>0 && a.exact());
    const Litres old=core.reservoir("lake").litres;
    const auto epoch=core.topology_epoch();
    bool refused=false;
    try {core.absorb_provisional_annex("reach",
        CapacityCurve({{0,0},{4,old}}),3);
    }catch(const std::exception&){refused=true;}
    assert(refused && core.topology_epoch()==epoch);
    assert(core.reservoir("lake").litres==old &&
           core.ledger("hydro:water").in_flight==a.in_flight);
    const auto transferred=core.absorb_provisional_annex("reach",
        CapacityCurve({{0,0},{4,50000}}),3);
    assert(transferred==a.in_flight);
    assert(core.reservoir("lake").litres==old+transferred);
    const auto b=core.ledger("hydro:water");
    assert(b.exact() && b.in_flight==0 &&
           b.finite_reservoirs==a.finite_reservoirs+transferred);
    assert(core.active_link_count()==0 && core.reservoir_count()==1);
    core.tick();core.audit();
    std::cout<<"DFL4R_ANNEX_REABSORPTION_PASS litres="<<transferred<<"\n";
}
