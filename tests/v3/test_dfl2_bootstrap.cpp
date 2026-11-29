#include "fluids/static_adapter.hpp"
#include <cassert>
#include <iostream>
#include <string>
using namespace sandbox::fluids;
int main() {
    StaticRecipe r;r.seed=20261119;
    Core core;
    core.register_material({"hydro:water",1000,1});
    add_pristine_lake(core,r,45,20);
    const auto id=r.reservoir_id(45,20);
    assert(id==r.reservoir_id(30,30));
    assert(id!=r.reservoir_id(45+256,20));
    const auto& basin=core.reservoir(id);
    assert(basin.litres==r.capacity_litres(r.head));
    assert(basin.capacity.maximum()==basin.litres);
    assert(basin.head()==r.head);
    assert(basin.activity==Activity::Stable);
    assert(core.tick().processed_link_ticks==0);
    core.audit();
    assert(core.ledger("hydro:water").finite_reservoirs==basin.litres);
    bool collision=false;
    try {add_pristine_lake(core,r,45,20);}catch(const std::invalid_argument&){collision=true;}
    assert(collision && core.reservoir_count()==1);
    add_pristine_lake(core,r,45+256,20);
    assert(core.reservoir_count()==2);
    assert(core.ledger("hydro:water").initial==2*basin.litres);
    assert(core.active_link_count()==0);
    core.audit();
    std::cout<<"DFL2_DFL1_PRISTINE_BOOTSTRAP_PASS litres="<<basin.litres
             <<" basins="<<core.reservoir_count()<<"\n";
}
