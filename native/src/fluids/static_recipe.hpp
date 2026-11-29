#pragma once
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>
#include <limits>

namespace sandbox::fluids {
// Stateless procedural family. Only finite lakes own initial integer litres;
// the ocean has fixed head and no finite global mass representation.
struct StaticRecipe {
    std::uint64_t seed = 0;
    double period=256, center_x=45, center_z=20, radius=45, depth=9, head=5,
           island_radius=9, rim=8, coast_z=-160, ocean_head=0, ocean_depth=12;
    double center_shift_x() const { return static_cast<double>(seed % 17)-8.0; }
    double center_shift_z() const { return static_cast<double>((seed/97)%17)-8.0; }
    static std::int64_t cell(double coordinate,double period) {
        if (!std::isfinite(coordinate) || std::abs(coordinate)>1.0e9 || period<=0)
            throw std::invalid_argument("cell coordinate");
        return static_cast<std::int64_t>(std::floor((coordinate+period*0.5)/period));
    }
    std::string reservoir_id(double x,double z,std::string_view mod="hydro:static_water") const {
        // IDs are never allocated from traversal order or view position.
        if (mod.empty()) throw std::invalid_argument("mod id");
        return std::string(mod)+":"+std::to_string(seed)+":"+
               std::to_string(cell(x,period))+":"+std::to_string(cell(z,period));
    }
    double capacity_m3(double level) const {
        if (!std::isfinite(level)) throw std::invalid_argument("level");
        const double d=std::clamp(level-(head-depth),0.0,depth);
        const double r2=radius*radius, i2=island_radius*island_radius;
        const double wet2=r2*d/depth;
        if (wet2<=i2) return 0;
        constexpr double pi=3.14159265358979323846;
        return pi*((wet2-i2)*d-depth*(wet2*wet2-i2*i2)/(2.0*r2));
    }
    std::int64_t capacity_litres(double level) const {
        const double v=capacity_m3(level)*1000.0;
        if (v>static_cast<double>(std::numeric_limits<std::int64_t>::max())-4096)
            throw std::overflow_error("capacity overflow");
        return static_cast<std::int64_t>(std::llround(v));
    }
    int static_hydraulic_ticks() const {return 0;}
};
}