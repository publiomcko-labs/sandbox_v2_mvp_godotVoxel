#pragma once
// Explicit DFL1 -> DFL2 bootstrap adapter; still pure C++20.
// DFL3 will decide when local materialization is safe; no world scan here.
#include "static_recipe.hpp"
#include "transport_core.hpp"
namespace sandbox::fluids {
inline CapacityCurve sampled_curve(const StaticRecipe& recipe,
                                   unsigned samples=64) {
    ensure(samples>=8 && samples<=256,"bounded static curve sampling");
    ensure(recipe.depth>0 && recipe.radius>recipe.island_radius,
           "invalid static basin dimensions");
    std::vector<CapacityPoint> points;
    const auto bottom=recipe.head-recipe.depth;
    points.push_back({bottom,0});
    for(unsigned i=1;i<=samples;++i) {
        const auto h=bottom+recipe.depth*(static_cast<double>(i)/samples);
        const auto v=recipe.capacity_litres(h);
        // The island makes near-bottom equal-volume samples normal; discard
        // duplicate plateaus while preserving top and strictly ordered knots.
        if(v>points.back().litres)points.push_back({h,v});
    }
    ensure(points.size()>=2 &&
           points.back().litres==recipe.capacity_litres(recipe.head),
           "static capacity mismatch");
    return CapacityCurve(std::move(points));
}
inline void add_pristine_lake(Core& core,const StaticRecipe& recipe,
                              double center_x,double center_z,
                              const Id& material_id="hydro:water") {
    const auto id=recipe.reservoir_id(center_x,center_z);
    auto curve=sampled_curve(recipe);
    core.add_finite(id,material_id,std::move(curve),
                    recipe.capacity_litres(recipe.head));
}
}
