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
    std::string note, law_kind;
    double law_area_m2 = 0, law_coefficient = 0, law_max_lps = 0, pred_law_lps = 0;
    double rpl_head_above_sill_m = 0, pred_weir_lps = 0, pred_channel_lps = 0, pred_rate_lps = 0,
           weir_width_m = 0;
    double rpl_len_m = 0, end_dist_m = -1, scout_to_rpl_mean = -1, scout_to_rpl_max = -1,
           rpl_to_scout_mean = -1, rpl_to_scout_max = -1;
    Vec3 rpl_end{}, scout_end{};
    double basin_top_y = 0, shadow_surface_y = 0, throat_y = 0, outward_norm = 0;
    Vec3 throat{}, outward{};
};
struct SweepMouth {
    std::string id, receiver;
    double transit_s = 0, length_m = 0;
};
struct SweepRow {
    double friction = 0, retention = 0;
    std::vector<SweepMouth> mouths;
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
    std::vector<SweepRow> sweep;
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


inline double point_seg_dist(Vec3 p, Vec3 a, Vec3 b) {
    const Vec3 ab{b.x - a.x, b.y - a.y, b.z - a.z}, ap{p.x - a.x, p.y - a.y, p.z - a.z};
    const double L2 = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z;
    double t = L2 > 0 ? (ap.x * ab.x + ap.y * ab.y + ap.z * ab.z) / L2 : 0;
    t = std::min(1.0, std::max(0.0, t));
    const double dx = p.x - (a.x + ab.x * t), dy = p.y - (a.y + ab.y * t), dz = p.z - (a.z + ab.z * t);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}
// Mean and max distance of every point in `from` to the polyline `to`.
inline void polyline_dist(const std::vector<Vec3>& from, const std::vector<Vec3>& to, double& mean, double& mx) {
    mean = mx = -1;
    if (from.empty() || to.size() < 2) return;
    double sum = 0;
    mx = 0;
    for (const Vec3& p : from) {
        double d = 1e18;
        for (std::size_t i = 0; i + 1 < to.size(); ++i) d = std::min(d, point_seg_dist(p, to[i], to[i + 1]));
        sum += d;
        mx = std::max(mx, d);
    }
    mean = sum / static_cast<double>(from.size());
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
        std::map<Id, double> real_head;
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
            real_head[id] = res.head();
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
            in.orifice = o.geometry.kind == sandbox::rpl::OpeningKind::Orifice;
            in.area_m2 = o.geometry.area_m2;
            in.coefficient = o.geometry.coefficient;
            in.max_lps = o.geometry.max_lps;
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
        {
            const double frictions[] = {1.5, 0.5, 0.2, 0.05, 0.05, 0.0};
            const double retentions[] = {0.5, 0.5, 0.5, 0.5, 0.9, 0.9};
            for (int k = 0; k < 6; ++k) {
                GraphParams g2 = gp;
                g2.scout.slide_friction_per_s = frictions[k];
                g2.scout.impact_retention = retentions[k];
                Graph gr(terrain.view(), g2, nullptr);
                load_rpl(gr, basins, openings, true);
                for (std::size_t i = 0; i < max_steps; ++i) {
                    gr.step(0.05);
                    if (gr.pending_scouts() == 0) break;
                }
                SweepRow row;
                row.friction = frictions[k];
                row.retention = retentions[k];
                for (const RplOpeningIn& o : openings)
                    if (const Link* l = gr.link_for_mouth(o.id))
                        row.mouths.push_back({o.id, l->receiver, l->transit_s, l->path.length_m});
                rep.sweep.push_back(std::move(row));
            }
        }
        terrain.unbind();
        rep.total_steps = graph.scout_steps();
        for (const RplOpeningIn& o : openings) {
            ShadowMouth m;
            m.id = o.id;
            m.source = o.source;
            m.rpl_receiver = o.rpl_receiver;
            m.sill_m = o.sill_y_m;
            m.weir_width_m = o.weir_width_m;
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
            std::vector<Vec3> rpl_poly;
            if (const auto p = sim.spill_paths().find(o.id); p != sim.spill_paths().end()) {
                m.rpl_path_points = p->second.size();
                for (const auto& a : p->second) rpl_poly.push_back(Vec3{a[0], a[1], a[2]});
                for (std::size_t i = 0; i + 1 < rpl_poly.size(); ++i) {
                    const Vec3 d{rpl_poly[i + 1].x - rpl_poly[i].x, rpl_poly[i + 1].y - rpl_poly[i].y,
                                 rpl_poly[i + 1].z - rpl_poly[i].z};
                    m.rpl_len_m += std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                }
                if (!rpl_poly.empty()) m.rpl_end = rpl_poly.back();
            }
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
                if (const auto rh = real_head.find(o.source); rh != real_head.end()) {
                    m.rpl_head_above_sill_m = rh->second - o.sill_y_m;
                    const double h = std::max(0.0, m.rpl_head_above_sill_m);
                    m.pred_weir_lps = 1000.0 * Mouth{}.cw * o.weir_width_m * std::pow(h, 1.5);
                    Mouth law;
                    law.weir_width_m = o.weir_width_m;
                    law.orifice = o.orifice;
                    law.area_m2 = o.area_m2;
                    law.coefficient = o.coefficient;
                    law.max_lps = o.max_lps;
                    m.pred_law_lps = law.law_lps(h);
                    m.pred_channel_lps = l->channel_cap_lps;
                    m.pred_rate_lps = std::min(m.pred_law_lps, m.pred_channel_lps);
                    m.law_kind = o.orifice ? "orifice" : "weir";
                    m.law_area_m2 = o.area_m2;
                    m.law_coefficient = o.coefficient;
                    m.law_max_lps = o.max_lps;
                }
                if (!m.polyline.empty()) m.scout_end = m.polyline.back();
                if (!rpl_poly.empty() && !m.polyline.empty()) {
                    const Vec3 e{m.scout_end.x - m.rpl_end.x, m.scout_end.y - m.rpl_end.y,
                                 m.scout_end.z - m.rpl_end.z};
                    m.end_dist_m = std::sqrt(e.x * e.x + e.y * e.y + e.z * e.z);
                    polyline_dist(m.polyline, rpl_poly, m.scout_to_rpl_mean, m.scout_to_rpl_max);
                    polyline_dist(rpl_poly, m.polyline, m.rpl_to_scout_mean, m.rpl_to_scout_max);
                }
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
