#pragma once
// ED-DFL's deterministic static recipe, without historical transit mechanics.
#include "rpl0_core.hpp"
#include "static_recipe.hpp"

namespace sandbox::rpl {
inline Capacity from_static_recipe(const sandbox::fluids::StaticRecipe& r,
                                    unsigned samples=64) {
    require(samples>=8 && samples<=256 && r.depth>0 &&
            r.radius>r.island_radius,"invalid static reservoir recipe");
    std::vector<CapacityPoint> knots{{r.head-r.depth,0}};
    for(unsigned i=1;i<=samples;++i) {
        const double h=r.head-r.depth+r.depth*static_cast<double>(i)/samples;
        const Litres volume=r.capacity_litres(h);
        if(volume>knots.back().litres)knots.push_back({h,volume});
    }
    return Capacity(std::move(knots));
}
inline Reservoir pristine_lake(const sandbox::fluids::StaticRecipe& r,
                               double x,double z,const Id& material,
                               std::uint64_t revision) {
    Reservoir out;
    out.id=r.reservoir_id(x,z);
    out.material=material;
    out.capacity=from_static_recipe(r);
    out.litres=r.capacity_litres(r.head);
    out.terrain_revision=revision;
    return out;
}
} // namespace sandbox::rpl
