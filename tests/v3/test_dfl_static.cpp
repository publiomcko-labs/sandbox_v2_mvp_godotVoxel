#include "fluids/static_recipe.hpp"
#include <cassert>
#include <iostream>
int main() {
    sandbox::fluids::StaticRecipe r;
    r.seed=20261119;
    assert(r.capacity_litres(r.head)>0);
    assert(r.capacity_litres(r.head-r.depth)==0);
    assert(r.capacity_litres(r.head-3)<r.capacity_litres(r.head));
    assert(r.reservoir_id(0,10)==r.reservoir_id(120,10));
    assert(r.reservoir_id(0,10)!=r.reservoir_id(256,10));
    assert(r.reservoir_id(-129,10)!=r.reservoir_id(0,10));
    assert(r.static_hydraulic_ticks()==0);
    auto another=r;
    another.seed=20261120;
    assert(another.reservoir_id(10,10)!=r.reservoir_id(10,10));
    std::cout<<"DFL_STATIC_CORE_PASS volume_l="<<r.capacity_litres(r.head)<<"\n";
}
