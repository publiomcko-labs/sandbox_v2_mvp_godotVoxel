#pragma once
// SCOUT2 phase 2c: read-only shadow run. Reads the live RPL system, replays its
// basins and openings through a scout::Graph against the real SDF authority and
// reports what the scout would have decided. It never mutates the RPL system.
#include <chrono>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "fluids/rpl2_basins.hpp"
#include "fluids/scout_rpl_bridge.hpp"
#include "fluids/scout_terrain_fluids.hpp"

namespace sandbox::scout {

struct ShadowMouth {
    std::string id, source, rpl_receiver, scout_receiver, scout_state;
    bool linked = false, scout_sink = false, receiver_match = false;
    double transit_s = 0, length_m = 0, min_width_m = 0, sill_m = 0;
    std::size_t sdf_queries = 0, steps = 0;
    std::vector<Vec3> polyline;
    std::size_t rpl_path_points = 0;
    std::string note;
    double basin_top_y = 0, shadow_surface_y = 0, throat_y = 0, outward_norm = 0;
    Vec3 throat{}, outward{};
};
struct ShadowReport {
    bool ok = false;
    std::string error;
    std::uint64_t revision = 0;
    std::size_t basins = 0, skipped_fixed_head = 0, mouths_total = 0, mouths_loaded = 0,
                skipped_invalid = 0, unresolved_scouts = 0, forwarded_queries = 0,
                unknown_answers = 0, total_steps = 0;
    double elapsed_ms = 0;
    std::vector<ShadowMouth> mouths;
};

// Wet-domain membership from the RPL certificate: nearest slice at or above the
// current head, cell size inferred from the grid spacing of its centres.
inline std::function<bool(Vec3)> make_domain_test(const sandbox::fluids::DomainCertificate& c,
                                                  double head_y) {
    const sandbox::fluids::DomainFootprint* fp = nullptr;
    for (const auto& layer : c.slices) {
        fp = &layer;
        if (layer.head + 1e-6 >= head_y) break;
    }
    if (!fp || fp->centers_xz.empty()) return {};
    double cell = 0;
    {
        std::set<double> xs, zs;
        for (const auto& [x, z] : fp->centers_xz) {
            xs.insert(std::round(x * 1e4) / 1e4);
            zs.insert(std::round(z * 1e4) / 1e4);
        }
        const auto spacing = [](const std::set<double>& v) {
            double m = 0;
            double prev = 0;
            bool first = true;
            for (const double d : v) {
                if (!first && d - prev > 1e-6 && (m == 0 || d - prev < m)) m = d - prev;
                prev = d;
                first = false;
            }
            return m;
        };
        const double sx = spacing(xs), sz = spacing(zs);
        cell = sx > 0 && sz > 0 ? std::min(sx, sz) : std::max(sx, sz);
    }
    if (!(cell > 0)) cell = 1.0;
    std::set<std::pair<long long, long long>> cells;
    for (const auto& [x, z] : fp->centers_xz)
        cells.insert({std::llround(x / cell), std::llround(z / cell)});
    const double lo = c.bottom_m;
    return [cells, cell, lo](Vec3 p) {
        return p.y >= lo - 1e-6 && cells.count({std::llround(p.x / cell), std::llround(p.z / cell)}) != 0;
    };
}

inline ShadowReport run_shadow(const sandbox::rpl::ReservoirSystem& sim,
                               sandbox::fluids::SdfAuthority& authority, std::uint64_t revision,
                               std::size_t max_steps = 600) {
    ShadowReport rep;
    rep.revision = revision;
    const auto t0 = std::chrono::steady_clock::now();
    try {
        const auto& core = sim.core();
        std::vector<RplBasinIn> basins;
        for (const auto& [id, b] : sim.basins()) {
            const auto& res = core.reservoir(id);
            if (res.kind != sandbox::rpl::ReservoirKind::Finite || b.geometry.capacity.size() < 2) {
                ++rep.skipped_fixed_head;
                continue;
            }
            RplBasinIn in;
            in.id = id;
            for (const auto& cp : b.geometry.capacity) in.capacity.push_back({cp.head_m, cp.litres});
            in.bottom_y_m = 0;  // capacity heads are absolute y in the RPL
            in.top_area_m2 = 10.0;
            // Shadow state: every basin is full plus a small surplus so every
            // mouth below the rim is above its sill and gets a scout.
            in.litres = in.capacity.back().litres;
            in.excess = 2000;
            in.contains = make_domain_test(b.geometry, res.head());
            basins.push_back(std::move(in));
        }
        std::vector<RplOpeningIn> openings;
        for (const auto& [oid, o] : core.openings()) {
            RplOpeningIn in;
            in.id = oid;
            in.source = o.geometry.source;
            in.throat = o.geometry.throat;
            in.outward = o.geometry.outward;
            in.sill_y_m = o.geometry.sill_m;
            in.weir_width_m = std::max(0.1, o.geometry.weir_width_m);
            in.has_live_receiver = !o.geometry.downstream_owner.empty();
            in.rpl_receiver = o.geometry.downstream_owner;
            openings.push_back(std::move(in));
        }
        rep.mouths_total = openings.size();
        AuthorityTerrain terrain;
        GraphParams gp;
        Graph graph(terrain.view(), gp, nullptr);
        const BridgeReport br = load_rpl(graph, basins, openings, true);
        rep.basins = br.basins;
        rep.mouths_loaded = br.mouths;
        rep.skipped_invalid = br.skipped_invalid;
        terrain.bind(&authority, revision);
        // pending scouts are created inside step(), so always take the first step.
        for (std::size_t i = 0; i < max_steps; ++i) {
            graph.step(0.05);
            if (graph.pending_scouts() == 0) break;
        }
        rep.unresolved_scouts = graph.pending_scouts();
        rep.forwarded_queries = terrain.forwarded();
        rep.unknown_answers = terrain.unknown_answers();
        terrain.unbind();
        rep.total_steps = graph.scout_steps();
        for (const RplOpeningIn& o : openings) {
            ShadowMouth m;
            m.id = o.id;
            m.source = o.source;
            m.rpl_receiver = o.rpl_receiver;
            m.sill_m = o.sill_y_m;
            m.throat = o.throat;
            m.outward = o.outward;
            m.throat_y = o.throat.y;
            m.outward_norm = outward_norm(o.outward);
            {
                bool found = false;
                for (const RplBasinIn& b : basins)
                    if (b.id == o.source) {
                        found = true;
                        m.basin_top_y = b.capacity.back().head_m;
                        m.shadow_surface_y = graph.basin(b.id).surface_y();
                    }
                if (!found) m.note = "SOURCE_NOT_FINITE_BASIN";
                else if (!(m.outward_norm > 1e-9)) m.note = "ZERO_OUTWARD";
                else if (m.shadow_surface_y <= o.sill_y_m) m.note = "SHADOW_SURFACE_BELOW_SILL";
            }
            if (const auto p = sim.spill_paths().find(o.id); p != sim.spill_paths().end())
                m.rpl_path_points = p->second.size();
            if (const Link* l = graph.link_for_mouth(o.id)) {
                m.linked = true;
                m.scout_receiver = l->receiver;
                m.scout_sink = l->sink;
                m.scout_state = l->state == LinkState::Active ? "ACTIVE" : "OTHER";
                m.transit_s = l->transit_s;
                m.length_m = l->path.length_m;
                m.min_width_m = std::isfinite(l->path.min_width_m) ? l->path.min_width_m : 0;
                m.sdf_queries = l->path.sdf_queries;
                m.steps = l->path.steps;
                m.polyline = l->path.polyline;
                m.receiver_match = !m.rpl_receiver.empty() && m.rpl_receiver == m.scout_receiver;
            } else {
                m.scout_state = "NOT_LINKED";
            }
            rep.mouths.push_back(std::move(m));
        }
        rep.ok = true;
    } catch (const std::exception& e) {
        rep.error = e.what();
    }
    rep.elapsed_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return rep;
}

}  // namespace sandbox::scout
