#pragma once
#include <cmath>
namespace sandbox::clean_hydraulics {
// Preserve existing mod schema bounds. No inferred mapping from viscosity
// to scout contact friction: those are distinct quantities.
struct FluidProperties {
    double density=0,viscosity=0;
    bool valid() const {
        return std::isfinite(density)&&density>0&&density<=100000
            &&std::isfinite(viscosity)&&viscosity>0&&viscosity<=100000;
    }
};
}
