#pragma once
// SCOUT2 phase 2b: pure bridge from RPL-shaped data to scout::Graph inputs.
// No dependency on rpl2_basins.hpp: the Godot-side shim (phase 2c) fills the
// plain structs below from rpl2 Basin / opening data. Shadow use only.
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "fluids/scout_link.hpp"

namespace sandbox::scout {

struct RplBasinIn {
    Id id;
    std::vector<rpl::CapacityPoint> capacity;  // head_m / litres knots
    double bottom_y_m = 0;                     // absolute y of head 0
    double top_area_m2 = 1;
    Litres litres = 0, excess = 0;
    Vec3 dmin{}, dmax{};                       // coarse box (fallback only)
    std::function<bool(Vec3)> contains;        // exact wet-domain test, may be empty
    bool fixed = false;                        // fixed-head source (lake/ocean)
    double fixed_y_m = 0;
};
struct RplOpeningIn {
    Id id, source;
    Vec3 throat{}, outward{};
    double sill_y_m = 0, weir_width_m = 1;
    bool orifice = false;                      // RPL OpeningKind::Orifice
    double area_m2 = 0, coefficient = 0.62, max_lps = 1.0e30;
    bool has_live_receiver = false;            // RPL already resolved a receiver
    Id rpl_receiver;                           // its downstream_owner, for comparison
};

struct BridgeReport {
    std::size_t basins = 0, mouths = 0, skipped_resolved = 0, skipped_invalid = 0;
};

inline double outward_norm(Vec3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

// Loads every basin and every opening WITHOUT a live receiver (those are the
// ones that need a scout). Resolved openings are counted, not loaded; the
// shadow comparison runs them separately. Invalid openings are skipped, never fatal.
inline BridgeReport load_rpl(Graph& g, const std::vector<RplBasinIn>& basins,
                             const std::vector<RplOpeningIn>& openings,
                             bool include_resolved = false) {
    BridgeReport r;
    std::map<Id, std::function<bool(Vec3)>> tests;
    std::map<Id, Basin> loaded;
    for (const RplBasinIn& in : basins) {
        std::vector<rpl::CapacityPoint> k = in.capacity;
        Basin b;
        b.id = in.id;
        b.capacity = Capacity(k);
        b.floor_y_m = in.bottom_y_m;
        b.top_area_m2 = in.top_area_m2;
        b.dmin = in.dmin;
        b.dmax = in.dmax;
        b.litres = in.litres;
        b.excess = in.excess;
        b.fixed = in.fixed;
        b.fixed_y_m = in.fixed_y_m;
        loaded.emplace(in.id, b);
        if (in.contains) tests[in.id] = in.contains;
        g.add_basin(b);
        ++r.basins;
    }
    for (const RplOpeningIn& o : openings) {
        const auto it = loaded.find(o.source);
        const double n = outward_norm(o.outward);
        if (it == loaded.end() || !(n > 1e-9) || !(o.weir_width_m > 0)) {
            ++r.skipped_invalid;
            continue;
        }
        if (o.has_live_receiver && !include_resolved) {
            ++r.skipped_resolved;
            continue;
        }
        Mouth m;
        m.id = o.id;
        m.basin = o.source;
        m.position = o.throat;
        m.outward = Vec3{o.outward.x / n, o.outward.y / n, o.outward.z / n};
        m.sill_head_m = o.sill_y_m - it->second.floor_y_m;
        m.weir_width_m = o.weir_width_m;
        m.orifice = o.orifice;
        m.area_m2 = o.area_m2;
        m.coefficient = o.coefficient;
        m.max_lps = o.max_lps;
        g.add_mouth(m);
        ++r.mouths;
    }
    if (!tests.empty())
        g.set_domain_test([tests](const Id& id, Vec3 p) {
            const auto t = tests.find(id);
            return t != tests.end() && t->second(p);
        });
    return r;
}

}  // namespace sandbox::scout
