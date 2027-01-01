#pragma once
// SCOUT2 stage 4: a persistent "twin" graph that evolves next to the live RPL and is
// driven ONLY by the RPL's own external inflow into headwater basins. It never writes
// to the RPL. Purpose: compare the scout transfer physics (weir, no relay) against
// the RPL level behaviour over time. Option 2 of the design: keep weir physics.
#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <functional>
#include <set>
#include <unordered_set>
#include <sstream>
#include <string>
#include <vector>

#include "fluids/scout_pit.hpp"
#include "fluids/scout_rpl_shadow.hpp"

namespace sandbox::scout {

struct TwinBasinRow {
    std::string id;
    bool headwater = false;
    double twin_litres = 0, twin_excess = 0, twin_surface_y = 0, rpl_litres = 0, rpl_surface_y = 0;
};
// Plan area used above the certified maximum. The last knot segment of a growing RPL curve is
// short and noisy (a 3 m2 area against a ~40 m2 real surface made the in-flight back-pressure
// throttle a healthy link), so use the mean area over the upper half of the certified curve.
inline double robust_top_area(const std::vector<sandbox::rpl::CapacityPoint>& k) {
    if (k.size() < 2) return 10.0;
    const double hmax = k.back().head_m;
    if (hmax <= 1e-6) return 10.0;
    const double hmid = 0.5 * hmax;
    double vmid = 0;
    for (std::size_t i = 1; i < k.size(); ++i)
        if (k[i].head_m >= hmid) {
            const auto& a = k[i - 1];
            const auto& z = k[i];
            const double t = z.head_m > a.head_m ? std::clamp((hmid - a.head_m) / (z.head_m - a.head_m), 0.0, 1.0) : 1.0;
            vmid = static_cast<double>(a.litres) + t * static_cast<double>(z.litres - a.litres);
            break;
        }
    const double area = (static_cast<double>(k.back().litres) - vmid) / 1000.0 / hmid;
    return std::max(1.0, area);
}

struct TwinLinkRow {
    std::string mouth, receiver;
    double debited = 0, delivered = 0, in_transit = 0, transit_s = 0, channel_cap_lps = 0;
    double rate_lps = 0, length_m = 0, flight_lps = 0;  // flight_lps: water still falling along the ribbon
    double diag_h_m = 0, diag_sill_y = 0, diag_src_y = 0, diag_recv_y = 0;
    int state = 0;  // LinkState as int: 0 Active, 1 Draining, 2 Closed, 3 Unresolved
    std::vector<Vec3> polyline;
};
struct TwinReport {
    bool ok = false, rebuilt = false, ledger_exact = true;
    std::string error;
    double sim_s = 0, dt_s = 0, twin_now_s = 0, step_ms = 0;
    std::size_t sdf_queries = 0, mouths_loaded = 0, pending = 0, openings_total = 0;
    std::string rebuild_reason;
    double injected_total = 0;
    std::vector<TwinBasinRow> basins;
    std::vector<TwinLinkRow> links;
    std::vector<std::pair<std::string, Litres>> mirror_credits;  // litres to credit to the RPL (in-flight at rebuild)
    double lost_litres = 0;
    std::vector<std::string> pits;  // diagnostics: id|state|reason|spill_y|extra_l|cells
};

struct PitState {
    Litres base_max = 0;               // RPL capacity maximum this certification extends
    std::vector<PitKnot> knots;
    std::vector<std::vector<std::pair<double, double>>> layer_cells;
    double start_y = 0;  // origin_y of the layer grid
    double cell_m = 0.5;
    std::int64_t layer_min = 0;
    double floor_y = 0;
    PitExtension::State state = PitExtension::State::Inconclusive;
    std::string reason;
    double spill_y = 0;
    std::size_t cells = 0;
    double next_try_s = 0;
    bool mouth_added = false;
    bool spill_dir_valid = false;
    Vec3 spill_at{}, spill_dir{};
    Vec3 anchor{};  // first certification seed of the RPL basin (identifies it across rebuilds)
};
struct Twin {
    std::uint64_t revision = ~0ull;
    double last_sim_s = -1;
    std::unique_ptr<AuthorityTerrain> terrain;
    std::unique_ptr<Graph> graph;
    std::map<std::string, double> last_received;
    std::set<std::string> headwater;
    std::vector<std::string> basin_ids;
    double injected_total = 0;
    std::string signature;
    // Test aid (twin B only): terminal basins (receivers with no outgoing link) get a virtual
    // weir mouth at their full level that drains into one unbounded Sink.
    bool terminal_sink = false;
    bool include_fixed = false;  // substitute mode: fixed-head lakes become graph sources
    std::vector<std::string> fixed_ids;
    bool inject_all = false;  // substitute mode: inject RPL parcel arrivals into EVERY basin
    std::map<std::string, Litres> go;  // graph-only litres per basin (graph total - RPL litres), kept across rebuilds
    std::map<std::string, Litres> carry_inflight;  // in-flight litres landed at the receiver on rebuild
    std::map<std::string, std::pair<Litres, Litres>> synced;  // mouth -> (debited, delivered) already mirrored
    bool pits_enabled = false;  // R3: certify extra volume above full basins (substitute mode)
    std::map<std::string, PitState> pits;
    std::size_t pit_runs = 0;
    std::map<std::string, std::vector<Vec3>> scout_landings;  // every landing certified into a scout basin
    std::map<std::string, Vec3> scout_points;  // scout-discovered pit basins (graph-only): id -> landing point
    std::vector<std::pair<Vec3, Litres>> scout_saved;  // carried across a rebuild
    bool force_rebuild = false;                        // communicating scout pits must be certified as one
    // Ribbon of a link that was replaced by a rebuild while its water was still in flight: it keeps drawing
    // until that water would have landed (otherwise the pool looks emptied and the water reappears elsewhere).
    struct Ghost { std::vector<Vec3> poly; double sill_y = 0; double litres = 0; double start_s = 0, due_s = 0; };
    std::vector<Ghost> ghosts;
    struct Delayed { Vec3 pt; Litres litres = 0; double due_s = 0; };
    std::vector<Delayed> delayed;  // in-flight litres of a replaced graph, delivered when they would have arrived
    std::vector<std::string> rebuild_log;  // one entry per rebuild (+ an AFTER entry): why, litres before/after
    std::size_t rebuild_n = 0;
    double last_rebuild_s = -1e9;
    double last_block_s = -1e9;
    std::map<std::string, Vec3> absorbed;  // RPL basins that became part of a scout body: id -> anchor point
    std::vector<Vec3> breach_rims;                     // exits dug by edits (never walled as false rims)
    std::vector<Vec3> blocked_rims;                    // rims whose scout landed back in their own body
    std::vector<std::vector<Vec3>> merge_groups;       // landing points of pits that proved to be one basin
    std::size_t merges = 0;
    struct RplMerge { Vec3 anchor, landing; std::string rpl_id; };
    std::vector<RplMerge> rpl_merges;  // scout pits that proved to be part of an RPL basin's body
    std::size_t scout_seq = 0;
    std::vector<std::string> pit_log;  // last certifications (diagnostics)
    double pit_ms = 0;
    bool with_paths = false;  // copy link polylines into the report (ribbon / snapshot)
    std::vector<std::string> sink_basins;
    // (sim_s, cumulative RPL received litres) per headwater, since the last rebuild.
    std::map<std::string, std::vector<std::pair<double, double>>> hist;
    // Local re-certification: terrain edits (AABBs) fed by the session, and the water bodies they may touch.
    struct EditBox { Vec3 lo, hi; std::uint64_t rev = 0; };
    std::vector<EditBox> edits;
    std::uint64_t edits_rev = 0;  // highest revision covered by `edits` (the cache is trusted only when current)
    struct Body {                 // a certified water body: identity survives edits that touch it
        std::vector<Vec3> landings;
        Vec3 lo, hi;
        std::size_t edit_seq = 0;
        std::uint64_t rev = 0;
        PitExtension ext;
        double ref_y = 0;
    };
    std::vector<Body> bodies;
    std::size_t cache_hits = 0, local_recerts = 0, edit_absorbs = 0, fast_absorbs = 0;
    int fast_why = 0;
    std::string fast_info;  // which condition last refused the submerged-edit fast path
};

inline void twin_note_edit(Twin& tw, Vec3 lo, Vec3 hi, std::uint64_t rev) {
    if (rev <= tw.edits_rev && !tw.edits.empty()) return;  // already known (peek is polled repeatedly)
    tw.edits.push_back({lo, hi, rev});
    if (rev > tw.edits_rev) tw.edits_rev = rev;
    if (tw.edits.size() > 4096) tw.edits.erase(tw.edits.begin(), tw.edits.begin() + 1024);
}

inline bool box_hit(Vec3 alo, Vec3 ahi, Vec3 blo, Vec3 bhi, double m) {
    return alo.x - m <= bhi.x && ahi.x + m >= blo.x && alo.y - m <= bhi.y && ahi.y + m >= blo.y &&
           alo.z - m <= bhi.z && ahi.z + m >= blo.z;
}

// A rim next to a player edit is a real exit (the hole the edit dug), never a false rim to wall off.
inline bool near_edit(const Twin& tw, Vec3 p, double m = 2.5) {
    for (const Vec3& b : tw.breach_rims)
        if (std::abs(b.x - p.x) < m && std::abs(b.z - p.z) < m && std::abs(b.y - p.y) < 2.0) return true;
    return false;
}

inline void ext_bounds(const PitExtension& e, Vec3& lo, Vec3& hi) {
    lo = {1e30, e.floor_y, 1e30};
    hi = {-1e30, e.knots.empty() ? e.floor_y : e.knots.back().level_y, -1e30};
    for (const auto& layer : e.layer_cells)
        for (const auto& [x, z] : layer) {
            lo.x = std::min(lo.x, x); hi.x = std::max(hi.x, x);
            lo.z = std::min(lo.z, z); hi.z = std::max(hi.z, z);
        }
}

// A scout stopped in a pit nobody owns (a cave, a hollow below a rim): certify that pit from the terrain
// and hand the graph a new empty basin plus its spill mouth. The water that spilled in is NOT a
// continuation of the basin it came from; this basin fills, then spills onwards by the same rule.

// Width of the free passage at the lip of a spill/breach, measured across the exit direction at 0.5 m above the sill:
// the weir crest width. A 3 m hole discharges more than a 1 m notch (Q = Cw * w * h^1.5).
inline double crest_width(const Twin& tw, Vec3 at, Vec3 dir, double sill_y, double rise = 0.5) {
    if (!tw.terrain) return 1.0;
    const TerrainView tv = tw.terrain->view();
    const double n = std::sqrt(dir.x * dir.x + dir.z * dir.z);
    if (n < 1e-9) return 1.0;
    const Vec3 perp{-dir.z / n, 0, dir.x / n};
    const double y = sill_y + rise, step = 0.25, reach = 12.0;
    auto free_at = [&](double t) {
        const auto sd = tv.sdf({at.x + perp.x * t, y, at.z + perp.z * t});
        return sd && *sd > 0.0;
    };
    // The lip point may sit a few cells off the free run: search a short way for a free start.
    double t0 = 0;
    bool ok = free_at(0);
    for (double t = step; !ok && t <= 1.0; t += step) {
        if (free_at(t)) { t0 = t; ok = true; }
        else if (free_at(-t)) { t0 = -t; ok = true; }
    }
    if (!ok) return 1.0;
    double lo = t0, hi = t0;
    while (hi - t0 < reach && free_at(hi + step)) hi += step;
    while (t0 - lo < reach && free_at(lo - step)) lo -= step;
    return std::clamp(hi - lo + step, 0.5, 2.0 * reach);
}

// The section above the first lip opens up with the level: width measured at sill + h for a few heights.
inline std::vector<std::pair<double, double>> width_curve_for(const Twin& tw, Vec3 at, Vec3 dir, double sill_y) {
    std::vector<std::pair<double, double>> c;
    double prev = 0.5;
    for (const double h : {0.5, 1.0, 2.0, 4.0, 8.0, 16.0}) {
        prev = std::max(prev, crest_width(tw, at, dir, sill_y, h));
        c.emplace_back(h, prev);
    }
    return c;
}

inline std::optional<Certified> make_scout_basin(Twin& tw, Vec3 pit, const std::string& forced_id = "") {
    if (tw.scout_points.size() >= 48) return std::nullopt;
    PitParams pp;
    pp.cell_m = 0.5;
    pp.max_cells = 40000;
    pp.max_rise_m = 60.0;
    pp.blocked = tw.blocked_rims;
    std::vector<Vec3> landings{pit};
    for (const auto& g : tw.merge_groups) {  // pits that proved to be one basin are certified together
        bool hit = false;
        for (const Vec3& q : g)
            if (std::abs(q.x - pit.x) < 1.0 && std::abs(q.z - pit.z) < 1.0 && std::abs(q.y - pit.y) < 1.0) hit = true;
        if (hit && g.size() >= landings.size()) landings = g;
    }
    // Local re-certification: a landing that belongs to a known body re-uses that body's landings. If no edit
    // touched the body since, its certification is reused as is (stable identity, no flood). Otherwise the
    // edit centres that touch the body are added as seeds, so new dug space joins THIS body, not a new one.
    const bool trust = tw.edits_rev >= tw.terrain->revision();
    Twin::Body* body = nullptr;
    for (auto& bd : tw.bodies) {
        for (const Vec3& q : bd.landings)
            if (std::abs(q.x - pit.x) < 1.0 && std::abs(q.z - pit.z) < 1.0 && std::abs(q.y - pit.y) < 1.0) { body = &bd; break; }
        if (body) break;
    }
    bool reuse = false;
    std::optional<PitExtension> absorbed_ext;
    if (body) {
        if (body->landings.size() >= landings.size()) landings = body->landings;
        for (const Vec3& q : landings) {  // merge-group members that are not in the body yet
            bool known = false;
            for (const Vec3& r : body->landings) known = known || (std::abs(q.x - r.x) < 1.0 && std::abs(q.z - r.z) < 1.0 && std::abs(q.y - r.y) < 1.0);
            if (!known) { body = nullptr; break; }
        }
    }
    std::size_t dirty_seeds = 0;
    std::vector<Vec3> extra;
    if (body) {
        bool dirty = false;
        for (std::size_t i = body->edit_seq; i < tw.edits.size(); ++i) {
            const auto& e = tw.edits[i];
            if (!box_hit(e.lo, e.hi, body->lo, body->hi, 2.0)) continue;
            dirty = true;
            const Vec3 c{(e.lo.x + e.hi.x) * 0.5, 0, (e.lo.z + e.hi.z) * 0.5};
            const TerrainView tv = tw.terrain->view();
            for (double y = e.lo.y - 0.5; y <= e.hi.y + 2.0; y += 0.5) {  // lowest free cell of the edit column
                const auto sd = tv.sdf({c.x, y, c.z});
                if (sd && *sd > 0.0) { extra.push_back({c.x, y - 0.25, c.z}); break; }
            }
        }
        reuse = trust && !dirty && body->rev <= tw.terrain->revision() && !body->ext.knots.empty();
        dirty_seeds = extra.size();
        if (dirty && trust && body->rev <= tw.terrain->revision() && body->ext.knots.size() >= 2) {
            // The edit hands over the space it dug: add it to the body and rebuild only the capacity curve.
            std::vector<EditBoxIn> boxes;
            for (std::size_t i = body->edit_seq; i < tw.edits.size(); ++i)
                if (box_hit(tw.edits[i].lo, tw.edits[i].hi, body->lo, body->hi, 2.0)) boxes.push_back({tw.edits[i].lo, tw.edits[i].hi});
            absorbed_ext = absorb_edit_boxes(tw.terrain->view(), body->ext, body->ref_y, boxes, pp);
            if (absorbed_ext) { reuse = true; extra.clear(); dirty_seeds = 0; ++tw.edit_absorbs; }
        }
    }
    double ref_y = 1e30;
    std::vector<Vec3> seeds;
    for (const Vec3& q : landings) ref_y = std::min(ref_y, q.y + pp.cell_m);
    for (const Vec3& q : extra) ref_y = std::min(ref_y, q.y + pp.cell_m);
    for (const Vec3& q : landings) seeds.push_back({q.x, q.y + 0.25, q.z});
    for (const Vec3& q : extra) seeds.push_back({q.x, q.y + 0.25, q.z});
    PitExtension ext;
    if (reuse) {
        ext = absorbed_ext ? *absorbed_ext : body->ext;
        ref_y = body->ref_y;
        ++tw.cache_hits;
    } else {
        const auto t0 = std::chrono::steady_clock::now();
        ext = certify_basin(tw.terrain->view(), seeds, ref_y, pp);
        tw.pit_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        ++tw.pit_runs;
        if (body && dirty_seeds > 0) ++tw.local_recerts;
    }
    if (ext.knots.empty() && ext.reason == "no_free_seed") {  // rest point inside a freshly edited wall: lift it
        for (int k = 1; k <= 6 && ext.knots.empty(); ++k) {
            std::vector<Vec3> lifted = seeds;
            for (Vec3& q : lifted) q.y += 0.5 * k;
            ext = certify_basin(tw.terrain->view(), lifted, ref_y + 0.5 * k, pp);
            ++tw.pit_runs;
            if (!ext.knots.empty()) ref_y += 0.5 * k;
        }
    }
    if (ext.knots.empty() && ext.reason == "no_free_seed") {  // rest point in solid: nearest free cell within 4 m
        const TerrainView tv = tw.terrain->view();
        std::vector<Vec3> found;
        for (const Vec3& q : landings) {
            bool hit = false;
            for (double r = 0.5; r <= 4.0 && !hit; r += 0.5)
                for (int a = 0; a < 8 && !hit; ++a) {
                    const double ang = a * 0.7853981633974483;
                    const double px = q.x + r * std::cos(ang), pz = q.z + r * std::sin(ang);
                    for (double y = q.y - 1.5; y <= q.y + 3.0; y += 0.5) {
                        const auto sd = tv.sdf({px, y, pz});
                        if (sd && *sd > 0.0) { found.push_back({px, y, pz}); hit = true; break; }
                    }
                }
        }
        if (!found.empty()) {
            double ry = 1e30;
            for (const Vec3& q : found) ry = std::min(ry, q.y + pp.cell_m);
            ext = certify_basin(tw.terrain->view(), found, ry, pp);
            ++tw.pit_runs;
            if (!ext.knots.empty()) ref_y = ry;
        }
    }
    if (body && !extra.empty() && ext.knots.size() >= 2 && body->ext.knots.size() >= 2 && !body->ext.layer_cells.empty() &&
        body->ext.knots.back().extra_litres > 20000.0 && ext.knots.back().extra_litres < 0.3 * body->ext.knots.back().extra_litres) {
        // An edit dug through the floor/wall of a big pool and the re-certification only found a tiny cavity around the
        // hole: that is the pool draining through a breach, not a 13-cell pool holding its whole water.
        ext.knots.clear();
        ext.reason = "shrunk";
    }
    bool provisional = false;
    if ((ext.knots.size() < 2 || ext.layer_cells.empty()) && ext.reason != "max_rise" && ext.reason != "open_terrain") {
        // The scout rested somewhere the certifier cannot bound (huge or unloaded terrain). The water must not
        // stall at an unresolved link: it is held in a provisional basin at the landing (no footprint, no spill).
        const std::string why = ext.reason;
        if (body && !extra.empty() && body->ext.knots.size() >= 2 && !body->ext.layer_cells.empty()) {
            // A known body that an edit opened onto huge or unbounded terrain: it is not a new pit but a BREACH.
            // Keep its certified footprint, truncate its capacity at the breach floor and spill there; the scout
            // then finds where the water goes (the old basin keeps its identity and its water stays visible).
            Vec3 br = extra.front();
            for (const Vec3& q : extra) if (q.y < br.y) br = q;
            const PitExtension& old = body->ext;
            double sill = std::clamp(br.y + 0.25, old.floor_y + 0.5, old.knots.back().level_y);
            Vec3 cen{0, 0, 0};
            std::size_t cn = 0;
            for (const auto& [x, z] : old.layer_cells.front()) { cen.x += x; cen.z += z; ++cn; }
            if (cn) { cen.x /= static_cast<double>(cn); cen.z /= static_cast<double>(cn); }
            // The pool keeps its whole certified capacity above the breach floor: the level may rise above the
            // mouth when more water arrives than leaves, and the mouth law (head over the sill) drains it.
            ext = old;
            ext.state = PitExtension::State::Spill;
            ext.spill_y = sill;
            ext.spill_at = {br.x, sill, br.z};
            const double dx = br.x - cen.x, dz = br.z - cen.z, n = std::sqrt(dx * dx + dz * dz);
            ext.spill_dir = n > 1e-9 ? Vec3{dx / n, 0, dz / n} : Vec3{1, 0, 0};
            ext.reason = "breach:" + why;
            if (tw.breach_rims.size() < 32) tw.breach_rims.push_back(ext.spill_at);
        }
        if (ext.knots.size() < 2) {
        provisional = true;
        ext = PitExtension{};
        ext.state = PitExtension::State::Closed;
        ext.reason = "provisional:" + why;
        ext.floor_y = pit.y - 0.5;
        ext.origin_y = ext.floor_y;
        ext.knots = {{ext.floor_y, 0}, {ext.floor_y + 20.0, 4.0e6}};
        ext.cells = 0;
        // The water must stay visible: a 3 m disc around the landing on every layer (the renderer clips it by the SDF).
        {
            std::vector<std::pair<double, double>> disc;
            for (double dx = -3.0; dx <= 3.0; dx += pp.cell_m)
                for (double dz = -3.0; dz <= 3.0; dz += pp.cell_m)
                    if (dx * dx + dz * dz <= 9.0) disc.emplace_back(std::floor((pit.x + dx) / pp.cell_m) * pp.cell_m + 0.5 * pp.cell_m,
                                                                   std::floor((pit.z + dz) / pp.cell_m) * pp.cell_m + 0.5 * pp.cell_m);
            ext.layer_cells.assign(40, disc);
            ext.layer_min = 0;
        }
        }
    }
    if (!provisional && !ext.knots.empty() && !ext.layer_cells.empty()) {
        Twin::Body nb;
        nb.landings = landings;
        ext_bounds(ext, nb.lo, nb.hi);
        nb.edit_seq = tw.edits.size();
        nb.rev = tw.terrain->revision();
        nb.ext = ext;
        nb.ref_y = ref_y;
        if (body) *body = std::move(nb);
        else {
            for (std::size_t r = tw.bodies.size(); r-- > 0;) {  // stale copies of the same water
                bool same = false;
                for (const Vec3& a : tw.bodies[r].landings)
                    for (const Vec3& q : nb.landings)
                        same = same || (std::abs(q.x - a.x) < 1.0 && std::abs(q.z - a.z) < 1.0 && std::abs(q.y - a.y) < 1.0);
                if (same) tw.bodies.erase(tw.bodies.begin() + static_cast<std::ptrdiff_t>(r));
            }
            tw.bodies.push_back(std::move(nb));
            if (tw.bodies.size() > 96) tw.bodies.erase(tw.bodies.begin());
        }
    }
    if (ext.knots.size() < 2 || (ext.layer_cells.empty() && !provisional)) {
        std::ostringstream o;
        o << "SCOUT_PIT_FAIL|reason=" << ext.reason << "|state=" << static_cast<int>(ext.state) << "|cells=" << ext.cells
          << "|landings=" << landings.size() << "|at=" << pit.x << ',' << pit.y << ',' << pit.z;
        tw.pit_log.push_back(o.str());
        if (tw.pit_log.size() > 64) tw.pit_log.erase(tw.pit_log.begin());
        return std::nullopt;
    }
    // Stable identity: the id comes from the body's lowest landing, so a rebuild gives the same body the same id
    // (no mesh/visual churn). Only a clash inside one graph falls back to a counter.
    std::string id = forced_id;
    if (id.empty()) {
        Vec3 key = landings.front();
        for (const Vec3& q : landings)
            if (q.y < key.y - 1e-9 || (std::abs(q.y - key.y) <= 1e-9 && (q.x < key.x || (q.x == key.x && q.z < key.z)))) key = q;
        id = "scout:pit:" + std::to_string(static_cast<long long>(std::floor(key.x))) + "_" +
             std::to_string(static_cast<long long>(std::floor(key.y * 2.0))) + "_" + std::to_string(static_cast<long long>(std::floor(key.z)));
        if (tw.graph && tw.graph->has_basin(id) && forced_id.empty()) {
            // The spill of a basin landed inside that same basin's own hollow: the rim it spills over is false.
            // Wall it off and re-certify up to the next real exit instead of creating a twin body.
            const auto lit = tw.scout_landings.find(id);
            bool self = false;
            if (lit != tw.scout_landings.end())
                for (const Vec3& q : lit->second)
                    self = self || (std::abs(q.x - pit.x) < 1.5 && std::abs(q.z - pit.z) < 1.5 && std::abs(q.y - pit.y) < 1.5);
            const auto pst = tw.pits.find(id);
            const bool breach = pst != tw.pits.end() && pst->second.reason.rfind("breach", 0) == 0;  // an edit hole is a real exit
            if (self && !breach && tw.blocked_rims.size() < 16) {
                for (const auto& [mid, m] : tw.graph->mouths()) {
                    if (m.basin != id) continue;
                    bool dup = false;
                    for (const Vec3& b : tw.blocked_rims)
                        dup = dup || (std::abs(b.x - m.position.x) < 1.0 && std::abs(b.z - m.position.z) < 1.0 && std::abs(b.y - m.position.y) < 1.5);
                    if (dup || near_edit(tw, m.position)) continue;
                    tw.blocked_rims.push_back(m.position);
                    tw.bodies.clear();
                    tw.force_rebuild = true;
                    tw.pit_log.push_back("SELF_SPILL_BLOCK|" + id);
                    return std::nullopt;
                }
            }
            id = "scout:basin:" + std::to_string(++tw.scout_seq);
        }
    }
    Certified c;
    c.basin.id = id;
    std::vector<sandbox::rpl::CapacityPoint> pts;
    for (const PitKnot& k : ext.knots) pts.push_back({k.level_y, static_cast<Litres>(std::llround(k.extra_litres))});
    c.basin.capacity = Capacity(pts);
    c.basin.floor_y_m = 0;
    c.basin.top_area_m2 = robust_top_area(pts);
    c.basin.dmin = {pit.x - 1, ext.floor_y, pit.z - 1};
    c.basin.dmax = {pit.x + 1, ext.knots.back().level_y, pit.z + 1};
    if (ext.state == PitExtension::State::Spill) {
        Mouth m;
        m.id = id + ":spill";
        m.basin = id;
        m.position = ext.spill_at;
        m.outward = ext.spill_dir;
        m.sill_head_m = ext.spill_y;
        m.weir_width_m = crest_width(tw, ext.spill_at, ext.spill_dir, ext.spill_y);
        if (ext.reason.rfind("breach", 0) != 0) m.width_curve = width_curve_for(tw, ext.spill_at, ext.spill_dir, ext.spill_y);
        if (ext.reason.rfind("breach", 0) == 0) m.weir_width_m = std::min(m.weir_width_m, 3.5);  // an edit hole, not a crest
        c.mouths.push_back(std::move(m));
    }
    PitState st;
    st.knots = ext.knots;
    st.layer_cells = ext.layer_cells;
    st.start_y = ext.origin_y;
    st.cell_m = pp.cell_m;
    st.layer_min = ext.layer_min;
    st.floor_y = ext.floor_y;
    st.state = ext.state;
    st.reason = ext.reason;
    st.spill_y = ext.spill_y;
    st.cells = ext.cells;
    {
        std::ostringstream o;
        o << id << '|' << static_cast<int>(ext.state) << '|' << ext.reason << "|floor=" << ext.floor_y
          << "|top=" << ext.knots.back().level_y << "|V=" << ext.knots.back().extra_litres << "|cells=" << ext.cells
          << "|landing=" << pit.x << ',' << pit.y << ',' << pit.z << "|grp=" << landings.size() << "|body=" << (body ? 1 : 0)
          << "|reuse=" << (reuse ? 1 : 0) << "|abs=" << (absorbed_ext ? 1 : 0) << "|extra=" << extra.size() << "|NEW_SCOUT_BASIN";
        tw.pit_log.push_back("t=?|" + o.str());
        if (tw.pit_log.size() > 64) tw.pit_log.erase(tw.pit_log.begin());
    }
    // Membership: wet columns of the layer that holds the point.
    struct Cols {
        std::vector<std::unordered_set<std::uint64_t>> layers;
        double origin = 0, cell = 0.5;
        std::int64_t layer_min = 0;
    };
    auto cols = std::make_shared<Cols>();
    cols->origin = ext.origin_y;
    cols->cell = pp.cell_m;
    cols->layer_min = ext.layer_min;
    const auto col_key = [](std::int64_t x, std::int64_t z) {
        return (static_cast<std::uint64_t>(x + (1 << 30)) << 32) | static_cast<std::uint64_t>(z + (1 << 30));
    };
    for (const auto& layer : ext.layer_cells) {
        std::unordered_set<std::uint64_t> set;
        for (const auto& [x, z] : layer)
            set.insert(col_key(static_cast<std::int64_t>(std::floor(x / pp.cell_m)), static_cast<std::int64_t>(std::floor(z / pp.cell_m))));
        cols->layers.push_back(std::move(set));
    }
    tw.pits[id] = std::move(st);
    tw.scout_points[id] = pit;
    tw.scout_landings[id] = landings;
    c.contains = [cols, col_key, landings, provisional](Vec3 p) {
        // A landing that was certified into this body is inside it by definition.
        for (const Vec3& q : landings)
            if (std::abs(q.x - p.x) < 1.0 && std::abs(q.z - p.z) < 1.0 && std::abs(q.y - p.y) < (provisional ? 20.0 : 1.0))
                return true;
        if (cols->layers.empty()) return false;
        const std::int64_t last = static_cast<std::int64_t>(cols->layers.size()) - 1;
        const std::int64_t raw =
            static_cast<std::int64_t>(std::floor((p.y - cols->origin) / cols->cell)) - cols->layer_min;
        // A point far below the floor (a cave under the pool) or above the top is outside, whatever its column.
        if (raw < -1 || raw > last + 2) return false;
        const std::int64_t l0 = std::clamp<std::int64_t>(raw, 0, last);
        const std::uint64_t key = col_key(static_cast<std::int64_t>(std::floor(p.x / cols->cell)),
                                          static_cast<std::int64_t>(std::floor(p.z / cols->cell)));
        // A scout rests on the bed, up to one cell below the first wet layer of its column: look 1 m up.
        for (std::int64_t l = l0; l <= std::min<std::int64_t>(last, l0 + 2); ++l)
            if (cols->layers[static_cast<std::size_t>(l)].count(key) != 0) return true;
        return false;
    };
    return c;
}

// The certified rim is the truth for where a graph-owned basin spills: the RPL opening of that basin (found by
// the old outlet search) is retired and replaced by a mouth at the certified lowest rim cell. Re-applied after
// every rebuild because a rebuild reloads the RPL openings.
inline void apply_certified_mouths(Twin& tw) {
    if (!tw.graph) return;
    for (const auto& id : tw.basin_ids) {
        const auto it = tw.pits.find(id);
        if (it == tw.pits.end() || it->second.state != PitExtension::State::Spill || !tw.graph->has_basin(id)) continue;
        const Basin& b = tw.graph->basin(id);
        if (b.fixed) continue;
        PitState& st = it->second;
        const std::string mid = "pit:" + id + ":spill";
        std::vector<std::string> old;
        for (const auto& [m_id, m] : tw.graph->mouths())
            if (m.basin == id && m_id != mid) old.push_back(m_id);
        for (const auto& m_id : old) tw.graph->retire_mouth(m_id);
        if (!st.spill_dir_valid) continue;
        const double sill_head = st.spill_y - b.floor_y_m;
        const auto& ms = tw.graph->mouths();
        if (ms.count(mid)) continue;
        Mouth m;
        m.id = mid;
        m.basin = id;
        m.position = st.spill_at;
        m.outward = st.spill_dir;
        m.sill_head_m = sill_head;
        m.weir_width_m = crest_width(tw, st.spill_at, st.spill_dir, st.spill_y);
        if (st.reason.rfind("breach", 0) != 0) m.width_curve = width_curve_for(tw, st.spill_at, st.spill_dir, st.spill_y);
        if (st.reason.rfind("breach", 0) == 0) m.weir_width_m = std::min(m.weir_width_m, 3.5);
        tw.graph->add_mouth(std::move(m));
        st.mouth_added = true;
    }
}

// Graph-owned capacity: every basin that holds water gets its capacity curve certified from the terrain
// (floor to rim, scout_pit.hpp). The RPL certificate is only a hint for where the pit is; its (often partial)
// capacity no longer decides the water level. One certification per call; inconclusive ones are retried later.
inline void pit_extend(Twin& tw, const sandbox::rpl::ReservoirSystem& sim, double sim_s, TwinReport& rep) {
    for (const auto& id : tw.basin_ids) {
        const Basin& b = tw.graph->basin(id);
        if (b.fixed) continue;
        auto it = tw.pits.find(id);
        if (it != tw.pits.end() && (it->second.state != PitExtension::State::Inconclusive || sim_s < it->second.next_try_s))
            continue;
        if (b.total() < 2000) continue;
        const auto& geo = sim.basins().at(id).geometry;
        const sandbox::fluids::DomainFootprint* top = nullptr;
        for (const auto& layer : geo.slices)
            if (!top || layer.head > top->head) top = &layer;
        if (!top || top->centers_xz.empty()) continue;
        std::vector<Vec3> seeds;
        const std::size_t n = top->centers_xz.size(), step = std::max<std::size_t>(1, n / 8);
        // The RPL footprint is only a hint: its head may lie inside the bed after an edit, so lift each seed
        // to the first free cell above it.
        double ref_y = 1e30;
        const TerrainView tv = tw.terrain->view();
        for (std::size_t i = 0; i < n && seeds.size() < 8; i += step) {
            for (int k = 0; k <= 10; ++k) {
                const Vec3 q{top->centers_xz[i].first, top->head - 0.25 + 0.5 * k, top->centers_xz[i].second};
                const auto sd = tv.sdf(q);
                if (sd && *sd > 0.0) {
                    seeds.push_back(q);
                    ref_y = std::min(ref_y, q.y + 0.25);
                    break;
                }
            }
        }
        const Vec3 anchor = seeds.empty() ? Vec3{} : seeds.front();
        for (const auto& rm : tw.rpl_merges) {  // pits proven to belong to this body are certified with it
            bool mine = false;
            for (const Vec3& q : seeds) mine = mine || (std::abs(q.x - rm.anchor.x) < 0.75 && std::abs(q.z - rm.anchor.z) < 0.75);
            if (!mine) continue;
            seeds.push_back({rm.landing.x, rm.landing.y + 0.25, rm.landing.z});
            ref_y = std::min(ref_y, rm.landing.y + 0.5);
        }
        if (seeds.empty()) {
            PitState fail;
            fail.state = PitExtension::State::Inconclusive;
            fail.reason = "no_free_seed_lift";
            fail.next_try_s = sim_s + 30.0;
            fail.base_max = b.capacity.maximum();
            tw.pits[id] = std::move(fail);
            return;
        }
        PitParams pp;
        pp.cell_m = 0.5;
        pp.max_cells = 60000;
        pp.max_rise_m = 60.0;
        pp.blocked = tw.blocked_rims;
        const auto t0 = std::chrono::steady_clock::now();
        const PitExtension ext = certify_basin(tw.terrain->view(), seeds, ref_y, pp);
        tw.pit_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        ++tw.pit_runs;
        PitState st;
        PitExtension ext2 = ext;
        bool rpl_breach = false;
        if (ext.state == PitExtension::State::Inconclusive && ext.knots.empty() &&
            (ext.reason == "cell_budget_body" || ext.reason == "unknown_sdf_in_body" || ext.reason == "no_free_seed")) {
            // An edit opened this body onto unbounded terrain: the exit is the breach itself. Put the spill at the
            // lowest free cell of the edit (touching the footprint) so the pool drains by the weir law.
            Vec3 lo{1e30, 0, 1e30}, hi{-1e30, 0, -1e30}, cen{0, 0, 0};
            for (const auto& [x, z] : top->centers_xz) {
                lo.x = std::min(lo.x, x); hi.x = std::max(hi.x, x);
                lo.z = std::min(lo.z, z); hi.z = std::max(hi.z, z);
                cen.x += x; cen.z += z;
            }
            cen.x /= static_cast<double>(n); cen.z /= static_cast<double>(n);
            bool found = false;
            Vec3 best{0, 1e30, 0};
            for (std::size_t i = tw.edits.size() > 24 ? tw.edits.size() - 24 : 0; i < tw.edits.size(); ++i) {
                const auto& e = tw.edits[i];
                if (!box_hit(e.lo, e.hi, {lo.x, top->head - 3.0, lo.z}, {hi.x, top->head + 1.0, hi.z}, 2.0)) continue;
                const Vec3 c{(e.lo.x + e.hi.x) * 0.5, 0, (e.lo.z + e.hi.z) * 0.5};
                for (double y = e.lo.y - 0.5; y <= e.hi.y + 2.0; y += 0.5) {
                    const auto sd = tv.sdf({c.x, y, c.z});
                    if (sd && *sd > 0.0) {
                        if (y < best.y) { best = {c.x, y, c.z}; found = true; }
                        break;
                    }
                }
            }
            if (found) {
                rpl_breach = true;
                ext2.state = PitExtension::State::Spill;
                ext2.reason = "breach_rpl:" + ext.reason;
                ext2.spill_y = std::max(best.y, b.floor_y_m + 0.1);
                ext2.spill_at = {best.x, ext2.spill_y, best.z};
                if (tw.breach_rims.size() < 32) tw.breach_rims.push_back(ext2.spill_at);
                const double dx = best.x - cen.x, dz = best.z - cen.z, nn = std::sqrt(dx * dx + dz * dz);
                ext2.spill_dir = nn > 1e-9 ? Vec3{dx / nn, 0, dz / nn} : Vec3{1, 0, 0};
            }
        }
        (void)rpl_breach;
        st.base_max = b.capacity.maximum();
        st.knots = ext.knots;
        st.layer_cells = ext.layer_cells;
        st.start_y = ext.origin_y;
        st.cell_m = pp.cell_m;
        st.layer_min = ext.layer_min;
        st.floor_y = ext.floor_y;
        st.state = ext2.state;
        st.reason = ext2.reason;
        st.spill_y = ext2.spill_y;
        st.cells = ext.cells;
        st.next_try_s = sim_s + 30.0;
        st.spill_at = ext2.spill_at;
        st.spill_dir = ext2.spill_dir;
        st.spill_dir_valid = ext2.state == PitExtension::State::Spill;
        st.anchor = anchor;
        {
            std::ostringstream o;
            o << id << '|' << static_cast<int>(ext.state) << '|' << ext.reason << "|floor=" << ext.floor_y
              << "|top=" << (ext.knots.empty() ? 0.0 : ext.knots.back().level_y) << "|V="
              << (ext.knots.empty() ? 0.0 : ext.knots.back().extra_litres) << "|rpl_cap=" << st.base_max
              << "|cells=" << ext.cells << "|spill_at=" << ext.spill_at.x << ',' << ext.spill_at.y << ',' << ext.spill_at.z;
            rep.pits.push_back(o.str());
            tw.pit_log.push_back("t=" + std::to_string(sim_s) + "|" + o.str());
            if (tw.pit_log.size() > 64) tw.pit_log.erase(tw.pit_log.begin());
        }
        tw.pits[id] = std::move(st);
        apply_certified_mouths(tw);
        return;  // one certification per call
    }
}

// Visual authority (graph mode): when the graph surface of a basin is above the RPL certified top,
// return the water head and the wet footprint (from the pit certification) at that head.
struct VisualOverride {
    double head_m = 0;
    double spacing_m = 0.5;
    std::vector<std::pair<double, double>> cells;
};
// Why a basin has (or has not) a graph-drawn surface this frame: the visual-session witness.
inline std::string visual_why(const Twin& tw, const std::string& id) {
    if (!tw.graph || !tw.graph->has_basin(id)) return "no_graph";
    const Basin& b = tw.graph->basin(id);
    if (b.fixed) return "fixed";
    const auto pit = tw.pits.find(id);
    if (pit == tw.pits.end()) return "no_pit";
    const PitState& st = pit->second;
    if (st.layer_cells.empty() || st.knots.size() < 2) return "no_layers";
    double level_y = std::min(b.surface_y(), st.knots.back().level_y - 1e-6);
    if (level_y <= st.floor_y && b.total() > 100.0) level_y = st.floor_y + 0.05;
    if (level_y <= st.floor_y) return "below_floor";
    const std::int64_t l = static_cast<std::int64_t>(std::floor((level_y - st.start_y) / st.cell_m)) - st.layer_min;
    if (l < 0 || l >= static_cast<std::int64_t>(st.layer_cells.size())) return "no_layer";
    if (st.layer_cells[static_cast<std::size_t>(l)].empty()) return "empty";
    char buf[64];
    std::snprintf(buf, sizeof buf, "ok:y=%.2f:c=%zu", level_y, st.layer_cells[static_cast<std::size_t>(l)].size());
    return buf;
}
inline std::optional<VisualOverride> visual_override(const Twin& tw, const std::string& id, double /*rpl_head_m*/) {
    if (!tw.graph || !tw.graph->has_basin(id)) return std::nullopt;
    const Basin& b = tw.graph->basin(id);
    if (b.fixed) return std::nullopt;
    const auto pit = tw.pits.find(id);
    if (pit == tw.pits.end() || pit->second.layer_cells.empty() || pit->second.knots.size() < 2) return std::nullopt;
    const PitState& st = pit->second;
    // Water may only be drawn where the certified footprint is complete: up to the rim, or the last explored level.
    const double valid_top = st.knots.back().level_y;  // a breach keeps capacity above its sill
    double level_y = std::min(b.surface_y(), valid_top - 1e-6);
    if (level_y <= st.floor_y && b.total() > 100.0) level_y = st.floor_y + 0.05;  // a degenerate pit still shows its water
    if (level_y <= st.floor_y) return std::nullopt;
    const std::int64_t l = static_cast<std::int64_t>(std::floor((level_y - st.start_y) / st.cell_m)) - st.layer_min;
    if (l < 0 || l >= static_cast<std::int64_t>(st.layer_cells.size())) return std::nullopt;
    VisualOverride o;
    o.head_m = level_y - b.floor_y_m;
    o.spacing_m = st.cell_m;
    o.cells = st.layer_cells[static_cast<std::size_t>(l)];
    if (o.cells.empty()) return std::nullopt;
    return o;
}

// Scout pits whose spills end in each other's water level are communicating vessels: one basin that was
// certified as several. Union them (surface of the receiver at the source level while the source is above
// its own sill) and ask for a rebuild that certifies each group together.
// A certified RPL basin whose spill lands in a scout pit that spills straight back is one body: the ridge
// between them is as low as the floor (an edit, or cell quantisation). Record the pit as part of the basin.
inline void detect_rpl_merges(Twin& tw) {
    if (!tw.graph || tw.force_rebuild) return;
    const auto same = [](const Vec3& a, const Vec3& b) {
        return std::abs(a.x - b.x) < 1.0 && std::abs(a.z - b.z) < 1.0 && std::abs(a.y - b.y) < 1.0;
    };
    const auto basin_of = [&](const Link& l) -> std::string {
        const auto m = tw.graph->mouths().find(l.mouth);
        return m == tw.graph->mouths().end() ? std::string() : m->second.basin;
    };
    for (const auto& [lid, l] : tw.graph->links()) {
        if (l.sink || l.state != LinkState::Active) continue;
        const std::string src = basin_of(l);
        if (src.empty() || !tw.scout_points.count(l.receiver)) continue;
        if (std::find(tw.basin_ids.begin(), tw.basin_ids.end(), src) == tw.basin_ids.end()) continue;
        const auto pit = tw.pits.find(src);
        if (pit == tw.pits.end() || pit->second.state != PitExtension::State::Spill) continue;
        bool back = false;
        for (const auto& [lid2, l2] : tw.graph->links())
            if (!l2.sink && l2.state == LinkState::Active && l2.receiver == src && basin_of(l2) == l.receiver) back = true;
        if (!back) continue;
        const Vec3 landing = tw.scout_points.at(l.receiver);
        bool known = false;
        for (const auto& rm : tw.rpl_merges) known = known || same(rm.landing, landing);
        if (known) continue;
        tw.rpl_merges.push_back({pit->second.anchor, landing, src});
        tw.force_rebuild = true;
        ++tw.merges;
        return;
    }
}

// Graph-owned water: an RPL basin whose water stands together with another basin over their shared rim is not a
// separate vessel. It is absorbed: its anchor becomes a landing of one scout body (certified from all the points,
// water summed) and the RPL basin leaves the graph. Rings of mutually spilling basins end here.
inline void detect_rpl_absorb(Twin& tw) {
    if (!tw.graph || tw.force_rebuild) return;
    const auto is_rpl = [&](const std::string& id) {
        return std::find(tw.basin_ids.begin(), tw.basin_ids.end(), id) != tw.basin_ids.end();
    };
    const auto point_of = [&](const std::string& id, Vec3& p) {
        if (const auto it = tw.scout_points.find(id); it != tw.scout_points.end()) { p = it->second; return true; }
        if (is_rpl(id)) if (const auto pit = tw.pits.find(id); pit != tw.pits.end()) { p = pit->second.anchor; return true; }
        return false;
    };
    std::map<std::string, std::string> parent;
    const std::function<std::string(const std::string&)> find = [&](const std::string& x) {
        auto it = parent.find(x);
        if (it == parent.end() || it->second == x) return x;
        return it->second = find(it->second);
    };
    bool any = false;
    // Same cavity: a scout body and an RPL basin whose landing/anchor coincide are one vessel drawn twice
    // ("two layers of water"). The RPL basin is absorbed into the scout body.
    for (const auto& [sid, sp] : tw.scout_points) {
        if (is_rpl(sid) || !tw.graph->has_basin(sid)) continue;
        for (const std::string& rid : tw.basin_ids) {
            if (!tw.graph->has_basin(rid)) continue;
            const auto pit = tw.pits.find(rid);
            if (pit == tw.pits.end()) continue;
            const Vec3& ra = pit->second.anchor;
            const double dx = ra.x - sp.x, dz = ra.z - sp.z;
            if (dx * dx + dz * dz > 6.0 * 6.0 || std::abs(ra.y - sp.y) > 2.5) continue;
            parent.emplace(sid, sid);
            parent.emplace(rid, rid);
            parent[find(sid)] = find(rid);
            any = true;
        }
    }
    for (const auto& [lid, l] : tw.graph->links()) {
        if (l.sink || l.state != LinkState::Active) continue;
        const auto m = tw.graph->mouths().find(l.mouth);
        if (m == tw.graph->mouths().end()) continue;
        const std::string& src = m->second.basin;
        if (src == l.receiver || !tw.graph->has_basin(src) || !tw.graph->has_basin(l.receiver)) continue;
        if (!is_rpl(src) && !is_rpl(l.receiver)) continue;  // scout<->scout is detect_merges
        Vec3 a{}, b{};
        if (!point_of(src, a) || !point_of(l.receiver, b)) continue;
        if (tw.graph->basin(src).surface_y() > l.diag_sill_y + 0.05 && tw.graph->basin(l.receiver).surface_y() > l.diag_sill_y + 0.05) {
            parent.emplace(src, src);
            parent.emplace(l.receiver, l.receiver);
            parent[find(src)] = find(l.receiver);
            any = true;
        }
    }
    if (!any) return;
    const auto same = [](const Vec3& a, const Vec3& b) {
        return std::abs(a.x - b.x) < 1.0 && std::abs(a.z - b.z) < 1.0 && std::abs(a.y - b.y) < 1.0;
    };
    std::map<std::string, std::vector<std::string>> members;
    for (const auto& [id, par] : parent) members[find(id)].push_back(id);
    for (const auto& [root, ids] : members) {
        if (ids.size() < 2) continue;
        std::vector<Vec3> pts;
        for (const std::string& id : ids) {
            std::vector<Vec3> mine;
            if (const auto lit = tw.scout_landings.find(id); lit != tw.scout_landings.end()) mine = lit->second;
            else { Vec3 q{}; if (point_of(id, q)) mine.push_back(q); }
            for (const Vec3& q : mine) {
                bool dup = false;
                for (const Vec3& e : pts) dup = dup || same(e, q);
                if (!dup) pts.push_back(q);
            }
        }
        for (const std::string& id : ids)
            if (is_rpl(id)) { Vec3 q{}; if (point_of(id, q)) tw.absorbed[id] = q; }
        bool known = false;
        for (const auto& old_g : tw.merge_groups) {
            bool all = true;
            for (const Vec3& q : pts) {
                bool in = false;
                for (const Vec3& e : old_g) in = in || same(e, q);
                all = all && in;
            }
            known = known || all;
        }
        if (!known) tw.merge_groups.push_back(pts);
        tw.force_rebuild = true;
        ++tw.merges;
        tw.pit_log.push_back("ABSORB_RPL|" + std::to_string(ids.size()) + " basins");
        return;
    }
}

inline void detect_merges(Twin& tw) {
    detect_rpl_absorb(tw);
    if (tw.force_rebuild) return;
    detect_rpl_merges(tw);
    if (!tw.graph || tw.scout_points.size() < 2 || tw.force_rebuild) return;
    std::map<std::string, std::string> parent;
    const std::function<std::string(const std::string&)> find = [&](const std::string& x) {
        auto it = parent.find(x);
        if (it == parent.end() || it->second == x) return x;
        return it->second = find(it->second);
    };
    bool any = false;
    for (const auto& [lid, l] : tw.graph->links()) {
        if (l.sink || l.state != LinkState::Active) continue;
        const auto m = tw.graph->mouths().find(l.mouth);
        if (m == tw.graph->mouths().end()) continue;
        const std::string& src = m->second.basin;
        if (!tw.scout_points.count(src) || !tw.scout_points.count(l.receiver) || src == l.receiver) continue;
        const Basin& a = tw.graph->basin(src);
        const Basin& r = tw.graph->basin(l.receiver);
        // Communicating pits are overfull together (their shared level is above each own rim), so excess is
        // expected here; a group already certified together is never requested again (loop guard).
        if (a.surface_y() > l.diag_sill_y + 0.05 && r.surface_y() > l.diag_sill_y + 0.05) {  // both over the shared rim: one body
            parent.emplace(src, src);
            parent.emplace(l.receiver, l.receiver);
            parent[find(src)] = find(l.receiver);
            any = true;
        }
    }
    if (!any) return;
    std::map<std::string, std::vector<Vec3>> groups;
    const auto same = [](const Vec3& a, const Vec3& b) {
        return std::abs(a.x - b.x) < 1.0 && std::abs(a.z - b.z) < 1.0 && std::abs(a.y - b.y) < 1.0;
    };
    for (const auto& [id, par] : parent) {
        auto& g = groups[find(id)];
        const auto lit = tw.scout_landings.find(id);
        const std::vector<Vec3> mine = lit != tw.scout_landings.end() ? lit->second : std::vector<Vec3>{tw.scout_points.at(id)};
        for (const Vec3& q : mine) {
            bool dup = false;
            for (const Vec3& e : g) dup = dup || same(e, q);
            if (!dup) g.push_back(q);
        }
    }
    for (auto& [root, pts] : groups) {
        if (pts.size() < 2) continue;
        bool known = false;  // a group already certified together (or a subset of one) is not asked for again
        for (const auto& old_g : tw.merge_groups) {
            bool all = true;
            for (const Vec3& q : pts) {
                bool in = false;
                for (const Vec3& e : old_g) in = in || same(e, q);
                all = all && in;
            }
            known = known || all;
        }
        if (known) {
            const double blk0 = tw.last_block_s;  // false-rim walls are rate-limited to one batch per 8 s
            // Already certified together yet still two basins spilling into each other: the rim between them is
            // false (it only separates parts of one body). Wall it off and re-certify up to the next real exit.
            for (const auto& [lid, l] : tw.graph->links()) {
                if (l.sink || l.state != LinkState::Active || tw.blocked_rims.size() >= 16 || tw.last_sim_s - blk0 < 8.0) continue;
                const auto m = tw.graph->mouths().find(l.mouth);
                if (m == tw.graph->mouths().end()) continue;
                if (!tw.scout_points.count(m->second.basin) || !tw.scout_points.count(l.receiver) || m->second.basin == l.receiver) continue;
                bool dup = false;
                for (const Vec3& b : tw.blocked_rims)
                    dup = dup || (std::abs(b.x - m->second.position.x) < 1.0 && std::abs(b.z - m->second.position.z) < 1.0 && std::abs(b.y - m->second.position.y) < 1.5);
                if (dup || near_edit(tw, m->second.position)) continue;
                tw.blocked_rims.push_back(m->second.position);
                tw.last_block_s = tw.last_sim_s;
                tw.bodies.clear();
                tw.force_rebuild = true;
                ++tw.merges;
                tw.pit_log.push_back("BLOCK_FALSE_RIM|" + m->second.basin);
            }
            continue;
        }
        tw.merge_groups.push_back(pts);
        tw.force_rebuild = true;
        ++tw.merges;
        tw.pit_log.push_back("MERGE_GROUP|" + std::to_string(pts.size()) + " landings");
    }
}


// Fast path for edits fully inside the water of a scout reservoir (stage 2): the edit hands its dug space to that body
// (capacity curve rebuilt, litres kept, level recomputed) and nothing else moves: no graph rebuild, no re-scout, no
// delayed or in-flight water. Anything uncertain (edit not fully submerged, touching a mouth, a breach, several bodies,
// an RPL basin) returns false and the normal rebuild runs.
inline bool absorb_submerged_edits(Twin& tw, sandbox::fluids::SdfAuthority& authority, std::uint64_t revision) {
    tw.fast_why = 0;
    if (!tw.graph || tw.revision == ~0ull || tw.edits_rev < revision || !tw.terrain) { tw.fast_why = 1; return false; }
    std::vector<const Twin::EditBox*> fresh;
    for (const auto& e : tw.edits) if (e.rev > tw.revision && e.rev <= revision) fresh.push_back(&e);
    if (fresh.empty() || fresh.size() > 8) { tw.fast_why = 2; return false; }
    tw.terrain->bind(&authority, revision);
    struct Job { std::string id; std::size_t body; std::vector<EditBoxIn> boxes; };
    std::vector<Job> jobs;
    for (const auto* e : fresh) {
        int owner = -1;
        std::string oid;
        const Vec3 ec{(e->lo.x + e->hi.x) * 0.5, (e->lo.y + e->hi.y) * 0.5, (e->lo.z + e->hi.z) * 0.5};
        const auto contains = [&](const Twin::Body& bd) {  // does the edit box overlap or touch this body's certified cells?
            const double cell = 0.5;
            const std::int64_t l0 = static_cast<std::int64_t>(std::floor((e->lo.y - cell - bd.ext.origin_y) / cell)) - bd.ext.layer_min;
            const std::int64_t l1 = static_cast<std::int64_t>(std::floor((e->hi.y + cell - bd.ext.origin_y) / cell)) - bd.ext.layer_min;
            for (std::int64_t li = std::max<std::int64_t>(0, l0); li <= l1 && li < static_cast<std::int64_t>(bd.ext.layer_cells.size()); ++li)
                for (const auto& [x, z] : bd.ext.layer_cells[static_cast<std::size_t>(li)])
                    if (x >= e->lo.x - cell && x <= e->hi.x + cell && z >= e->lo.z - cell && z <= e->hi.z + cell) return true;
            return false;
        };
        for (const auto& [id, pt] : tw.scout_points) {
            if (!tw.graph->has_basin(id) || !tw.pits.count(id)) continue;
            // the newest body certified for this basin's landing (older ones are stale copies of the same water)
            for (std::size_t r = tw.bodies.size(); r-- > 0;) {
                const auto& bd = tw.bodies[r];
                bool mine = false;
                for (const Vec3& q : bd.landings) mine = mine || (std::abs(q.x - pt.x) < 1.0 && std::abs(q.z - pt.z) < 1.0 && std::abs(q.y - pt.y) < 1.0);
                if (!mine) continue;
                if (box_hit(e->lo, e->hi, bd.lo, bd.hi, 0.0) && contains(bd)) {
                    if (owner >= 0 && static_cast<std::size_t>(owner) != r) { tw.fast_why = 3; return false; }  // two bodies
                    owner = static_cast<int>(r);
                    oid = id;
                }
                break;
            }
        }
        if (owner < 0) { tw.fast_why = 4; return false; }
        const Basin& b = tw.graph->basin(oid);
        const double surf = b.surface_y();
        if (b.fixed || e->lo.y >= surf - 0.15 || b.total() < 50) { tw.fast_why = 5; tw.fast_info = oid + ":hi=" + std::to_string(e->hi.y) + ":surf=" + std::to_string(surf) + ":L=" + std::to_string(static_cast<long long>(b.total())); return false; }  // not fully under water
        const Vec3 m{0.75, 0.75, 0.75};
        const Vec3 lo{e->lo.x - m.x, e->lo.y - m.y, e->lo.z - m.z}, hi{e->hi.x + m.x, e->hi.y + m.y, e->hi.z + m.z};
        for (const auto& [mid, mo] : tw.graph->mouths())
            if (mo.position.x >= lo.x && mo.position.x <= hi.x && mo.position.y >= lo.y && mo.position.y <= hi.y &&
                mo.position.z >= lo.z && mo.position.z <= hi.z)
                { tw.fast_why = 6; return false; }
        for (const auto& [lid, l] : tw.graph->links())  // a ribbon is cosmetic where it runs under water; elsewhere re-scout
            for (const Vec3& q : l.path.polyline)
                if (q.x >= lo.x && q.x <= hi.x && q.y >= lo.y && q.y <= hi.y && q.z >= lo.z && q.z <= hi.z && q.y > surf - 0.1)
                    { tw.fast_why = 7; return false; }
        std::size_t ji = 0;
        for (; ji < jobs.size(); ++ji) if (jobs[ji].id == oid) break;
        if (ji == jobs.size()) jobs.push_back({oid, static_cast<std::size_t>(owner), {}});
        jobs[ji].boxes.push_back({e->lo, e->hi});
    }
    PitParams pp;
    pp.cell_m = 0.5;
    pp.max_cells = 40000;
    pp.max_rise_m = 60.0;
    pp.blocked = tw.blocked_rims;
    std::vector<std::optional<PitExtension>> out;
    for (const Job& j : jobs) {
        const Twin::Body& bd = tw.bodies[j.body];
        if (bd.ext.knots.size() < 2 || bd.ext.layer_cells.empty()) { tw.fast_why = 8; return false; }
        auto ex = absorb_edit_boxes(tw.terrain->view(), bd.ext, bd.ref_y, j.boxes, pp);
        if (!ex || ex->knots.size() < 2 || ex->state != bd.ext.state || std::abs(ex->spill_y - bd.ext.spill_y) > 1e-9) { tw.fast_why = 100 + (ex ? 99 : g_absorb_fail); tw.fast_info = g_absorb_info; return false; }
        out.push_back(std::move(ex));
    }
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        const std::string& id = jobs[i].id;
        Twin::Body& bd = tw.bodies[jobs[i].body];
        bd.ext = *out[i];
        ext_bounds(bd.ext, bd.lo, bd.hi);
        bd.rev = revision;
        bd.edit_seq = tw.edits.size();
        std::vector<sandbox::rpl::CapacityPoint> pts;
        for (const PitKnot& k : bd.ext.knots) pts.push_back({k.level_y, static_cast<Litres>(std::llround(k.extra_litres))});
        tw.graph->set_capacity(id, Capacity(pts), robust_top_area(pts));
        PitState& st = tw.pits[id];
        st.knots = bd.ext.knots;
        st.layer_cells = bd.ext.layer_cells;
        st.layer_min = bd.ext.layer_min;
        st.floor_y = bd.ext.floor_y;
        st.cells = bd.ext.cells;
        ++tw.edit_absorbs;
        ++tw.fast_absorbs;
    }
    tw.revision = revision;
    return true;
}

inline TwinReport twin_step(Twin& tw, const sandbox::rpl::ReservoirSystem& sim,
                            sandbox::fluids::SdfAuthority& authority, std::uint64_t revision) {
    TwinReport rep;
    const auto t0 = std::chrono::steady_clock::now();
    try {
        const auto& core = sim.core();
        const double sim_s = sim.simulated_seconds();
        rep.sim_s = sim_s;
        std::string sig;
        for (const auto& [id, b] : sim.basins()) sig += id + ";";
        sig += "|";
        for (const auto& [oid, o] : core.openings()) sig += oid + ";";
        std::string why;
        if (!tw.graph) why = "first";
        else if (tw.revision != revision) why = "revision";
        else if (sim_s < tw.last_sim_s) why = "time_back";
        else if (sim_s - tw.last_sim_s > 30.0) why = "time_gap";
        else if (tw.signature != sig) why = "topology";
        else if (tw.force_rebuild && sim_s - tw.last_rebuild_s >= 3.0) why = "merge";  // coalesce chained merges
        if (why == "revision" && sim_s >= tw.last_sim_s && sim_s - tw.last_sim_s <= 30.0 && tw.signature == sig && absorb_submerged_edits(tw, authority, revision)) {
            why.clear();
            tw.rebuild_log.push_back("FAST|t=" + std::to_string(sim_s) + "|rev=" + std::to_string(revision) + "|submerged edit absorbed|fast=" + std::to_string(tw.fast_absorbs));
            if (tw.rebuild_log.size() > 120) tw.rebuild_log.erase(tw.rebuild_log.begin());
        }
        if (why == "first" || why == "time_back") tw.absorbed.clear();
        const bool stale = !why.empty();
        if (stale) tw.last_rebuild_s = sim_s;
        rep.rebuild_reason = why;
        if (!why.empty() && why != "first") {
            tw.pit_log.push_back("t=" + std::to_string(sim_s) + "|REBUILD " + why + " rev=" + std::to_string(revision));
            if (tw.pit_log.size() > 64) tw.pit_log.erase(tw.pit_log.begin());
            double before = 0, flying = 0;
            std::size_t nb = 0;
            if (tw.graph) {
                for (const auto& id : tw.basin_ids) if (tw.graph->has_basin(id)) { before += static_cast<double>(tw.graph->basin(id).total()); ++nb; }
                for (const auto& [sid, pt] : tw.scout_points) if (tw.graph->has_basin(sid)) { before += static_cast<double>(tw.graph->basin(sid).total()); ++nb; }
                for (const auto& [lid, l] : tw.graph->links()) if (!l.sink) for (const auto& pk : l.queue) flying += static_cast<double>(pk.litres);
            }
            ++tw.rebuild_n;
            tw.rebuild_log.push_back(std::to_string(tw.rebuild_n) + "|t=" + std::to_string(sim_s) + "|" + why + "|rev=" + std::to_string(revision) + "|fw=" + std::to_string(tw.fast_why) + "|fi=" + tw.fast_info +
                "|basins=" + std::to_string(nb) + "|before_L=" + std::to_string(static_cast<long long>(before)) + "|flying_L=" +
                std::to_string(static_cast<long long>(flying)) + "|merges=" + std::to_string(tw.merges) + "|blocked=" +
                std::to_string(tw.blocked_rims.size()) + "|bodies=" + std::to_string(tw.bodies.size()) + "|hits=" + std::to_string(tw.cache_hits) +
                "|runs=" + std::to_string(tw.pit_runs) + "|absorbs=" + std::to_string(tw.edit_absorbs));
            if (tw.rebuild_log.size() > 120) tw.rebuild_log.erase(tw.rebuild_log.begin());
        }
        rep.openings_total = core.openings().size();
        if (!tw.terrain) tw.terrain = std::make_unique<AuthorityTerrain>();
        tw.terrain->bind(&authority, revision);
        if (stale) {
            rep.rebuilt = true;
            tw.carry_inflight.clear();
            if (tw.graph) {  // ribbons of links whose water is still falling keep drawing until it lands
                for (const auto& [lid, l] : tw.graph->links()) {
                    if (l.queue.empty() || l.path.polyline.size() < 2) continue;
                    Twin::Ghost g;
                    g.poly = l.path.polyline;
                    g.sill_y = l.diag_sill_y;
                    double last = 0;
                    for (const auto& pk : l.queue) { g.litres += static_cast<double>(pk.litres); last = std::max(last, pk.arrive_s); }
                    g.start_s = sim_s;
                    g.due_s = sim_s + std::max(0.3, last - tw.graph->now());
                    tw.ghosts.push_back(std::move(g));
                    if (tw.ghosts.size() > 24) tw.ghosts.erase(tw.ghosts.begin());
                }
            }
            if (tw.graph) {  // in-flight litres of the old graph land at their receivers
                for (const auto& [lid, l] : tw.graph->links()) {
                    if (l.sink) continue;
                    for (const auto& pk : l.queue) tw.carry_inflight[l.receiver] += pk.litres;
                }
            }
            tw.force_rebuild = false;
            tw.scout_saved.clear();
            if (tw.graph) {  // scout-discovered pits are graph-only: carry their water to the rebuilt graph
                for (const auto& [sid, pt] : tw.scout_points) {
                    if (!tw.graph->has_basin(sid)) continue;
                    Litres n = tw.graph->basin(sid).total();
                    // Packets in transit keep flying: they land at the same receiver when they would have
                    // (dumping them at once overfilled the pool for a moment and gave a huge weir head).
                    for (const auto& [lid, l] : tw.graph->links())
                        if (!l.sink && l.receiver == sid)
                            for (const auto& pk : l.queue)
                                tw.delayed.push_back({pt, pk.litres, sim_s + std::max(0.0, pk.arrive_s - tw.graph->now())});
                    tw.scout_saved.emplace_back(pt, n);
                }
                for (auto it2 = tw.carry_inflight.begin(); it2 != tw.carry_inflight.end();)
                    it2 = it2->first.rfind("scout:", 0) == 0 ? tw.carry_inflight.erase(it2) : std::next(it2);
            }
            if (tw.graph) {  // absorbed RPL basins: their water (and packets in transit) joins the scout body at the anchor
                for (const auto& [rid, anchor] : tw.absorbed) {
                    if (!tw.graph->has_basin(rid)) continue;
                    const Litres n = tw.graph->basin(rid).total();
                    for (const auto& [lid, l] : tw.graph->links())
                        if (!l.sink && l.receiver == rid)
                            for (const auto& pk : l.queue)
                                tw.delayed.push_back({anchor, pk.litres, sim_s + std::max(0.0, pk.arrive_s - tw.graph->now())});
                    tw.scout_saved.emplace_back(anchor, n);
                    tw.go.erase(rid);
                    tw.carry_inflight.erase(rid);
                }
            }
            tw.scout_points.clear();
            tw.scout_landings.clear();
            tw.synced.clear();
            tw.pits.clear();
            std::vector<RplBasinIn> basins;
            tw.basin_ids.clear();
            for (const auto& [id, b] : sim.basins()) {
                const auto& res = core.reservoir(id);
                if (res.kind != sandbox::rpl::ReservoirKind::Finite || b.geometry.capacity.size() < 2) continue;
                if (tw.absorbed.count(id)) continue;  // graph-owned now: part of a scout body
                RplBasinIn in;
                in.id = id;
                for (const auto& cp : b.geometry.capacity) in.capacity.push_back({cp.head_m, cp.litres});
                in.bottom_y_m = 0;
                in.top_area_m2 = robust_top_area(in.capacity);
                in.litres = std::min<Litres>(res.litres, in.capacity.back().litres);
                in.excess = 0;
                in.contains = make_domain_test(b.geometry, res.head());
                basins.push_back(std::move(in));
                tw.basin_ids.push_back(id);
            }
            tw.fixed_ids.clear();
            if (tw.include_fixed) {
                for (const auto& [oid, o] : core.openings()) {
                    const auto& src = o.geometry.source;
                    if (std::find(tw.fixed_ids.begin(), tw.fixed_ids.end(), src) != tw.fixed_ids.end()) continue;
                    if (sim.basins().count(src)) continue;  // a pit: already a graph basin
                    const auto& res = core.reservoir(src);
                    RplBasinIn in;
                    in.id = src;
                    in.capacity = {{0.0, 0}, {1.0, 1}};
                    in.bottom_y_m = 0;
                    in.fixed = true;
                    // Lakes are huge finite reservoirs (or fixed-head boundaries): constant surface.
                    in.fixed_y_m = res.kind == sandbox::rpl::ReservoirKind::FixedHead ? res.boundary_head_m : res.head();
                    basins.push_back(std::move(in));
                    tw.fixed_ids.push_back(src);
                }
            }
            std::vector<RplOpeningIn> openings;
            for (const auto& [oid, o] : core.openings()) {
                if (tw.absorbed.count(o.geometry.source)) continue;
                RplOpeningIn in;
                in.id = oid;
                in.source = o.geometry.source;
                in.throat = o.geometry.throat;
                in.outward = o.geometry.outward;
                in.sill_y_m = o.geometry.sill_m;
                in.weir_width_m = std::max(0.1, o.geometry.weir_width_m);
                // Fixed-surface (lake) sources: follow the opening's own law/limit, otherwise the
                // generic weir on a huge head over-delivers by orders of magnitude.
                if (std::find(tw.fixed_ids.begin(), tw.fixed_ids.end(), in.source) != tw.fixed_ids.end()) {
                    in.orifice = o.geometry.kind == sandbox::rpl::OpeningKind::Orifice;
                    in.area_m2 = o.geometry.area_m2;
                    in.coefficient = o.geometry.coefficient;
                    in.max_lps = o.geometry.max_lps;
                }
                openings.push_back(std::move(in));
            }
            GraphParams gp;
            gp.channel_cap_enabled = false;  // twin: mouth weir law only, no placeholder cap
            BasinFactory factory;
            if (tw.pits_enabled) factory = [&tw](Vec3 pit) { return make_scout_basin(tw, pit); };
            tw.graph = std::make_unique<Graph>(tw.terrain->view(), gp, factory);
            tw.graph->set_self_policy([&tw](const std::string& mid) {
                const auto m = tw.graph->mouths().find(mid);
                if (m == tw.graph->mouths().end() || tw.blocked_rims.size() >= 16) return false;
                if (near_edit(tw, m->second.position)) return false;  // an edit hole is a real exit
                for (const Vec3& b : tw.blocked_rims)
                    if (std::abs(b.x - m->second.position.x) < 1.0 && std::abs(b.z - m->second.position.z) < 1.0 &&
                        std::abs(b.y - m->second.position.y) < 1.5)
                        return false;  // already walled once and still self-landing: let it fall to a normal exit
                return true;
            });
            const BridgeReport br = load_rpl(*tw.graph, basins, openings, true);
            {
                std::vector<std::pair<std::string, std::function<bool(Vec3)>>> made;
                for (const auto& [pt, n] : tw.scout_saved) {  // restore carried scout pits with their water
                    bool in_rpl = false;  // a pit that is part of an RPL basin: its water joins that basin
                    for (const auto& rm : tw.rpl_merges) {
                        if (!(std::abs(rm.landing.x - pt.x) < 1.0 && std::abs(rm.landing.z - pt.z) < 1.0 && std::abs(rm.landing.y - pt.y) < 1.0)) continue;
                        in_rpl = true;
                        if (std::find(tw.basin_ids.begin(), tw.basin_ids.end(), rm.rpl_id) != tw.basin_ids.end())
                            tw.go[rm.rpl_id] += n;
                        else
                            rep.lost_litres += static_cast<double>(n);
                        break;
                    }
                    if (in_rpl) continue;
                    bool merged = false;
                    for (const auto& [mid, test] : made)
                        if (test(pt)) {
                            if (n > 0) tw.graph->inject(mid, n);
                            merged = true;
                            break;
                        }
                    if (merged) continue;
                    auto c = make_scout_basin(tw, pt);
                    if (!c) {  // no body yet (e.g. a rim was just walled off): the water waits, delivered after the re-certification
                        if (n > 0) tw.delayed.push_back({pt, n, sim_s + 1.0});
                        continue;
                    }
                    const std::string sid = c->basin.id;
                    made.emplace_back(sid, c->contains);
                    tw.graph->add_basin(std::move(c->basin));
                    if (c->contains) tw.graph->set_basin_test(sid, std::move(c->contains));
                    for (Mouth& m : c->mouths) tw.graph->add_mouth(std::move(m));
                    if (n > 0) tw.graph->inject(sid, n);
                }
            }
            tw.scout_saved.clear();
            apply_certified_mouths(tw);
            rep.mouths_loaded = br.mouths;
            {
                double after = 0;
                std::size_t na = 0;
                for (const auto& id : tw.basin_ids) if (tw.graph->has_basin(id)) { after += static_cast<double>(tw.graph->basin(id).total()); ++na; }
                for (const auto& [sid, pt] : tw.scout_points) if (tw.graph->has_basin(sid)) { after += static_cast<double>(tw.graph->basin(sid).total()); ++na; }
                double delayed = 0;
                for (const auto& d : tw.delayed) delayed += static_cast<double>(d.litres);
                if (why != "first")
                    tw.rebuild_log.push_back(std::to_string(tw.rebuild_n) + "|AFTER|basins=" + std::to_string(na) + "|after_L=" +
                        std::to_string(static_cast<long long>(after)) + "|delayed_L=" + std::to_string(static_cast<long long>(delayed)) +
                        "|lost=" + std::to_string(static_cast<long long>(rep.lost_litres)) + "|scout_pts=" + std::to_string(tw.scout_points.size()));
            }
            tw.signature = sig;
            for (std::size_t i = 0; i < 600; ++i) {
                tw.graph->step(0.05);
                if (tw.graph->pending_scouts() == 0) break;
            }
            // Headwaters: basins no resolved link delivers into.
            std::set<std::string> receivers;
            for (const auto& [lid, l] : tw.graph->links())
                if (!l.sink) receivers.insert(l.receiver);
            {  // carried water goes back in; in-flight litres also need an RPL credit
                for (auto it = tw.go.begin(); it != tw.go.end();) {
                    if (std::find(tw.basin_ids.begin(), tw.basin_ids.end(), it->first) == tw.basin_ids.end()) {
                        rep.lost_litres += static_cast<double>(it->second);
                        it = tw.go.erase(it);
                    } else {
                        if (it->second > 0) tw.graph->inject(it->first, it->second);
                        ++it;
                    }
                }
                for (const auto& [id, n] : tw.carry_inflight) {
                    if (std::find(tw.basin_ids.begin(), tw.basin_ids.end(), id) == tw.basin_ids.end())
                        rep.lost_litres += static_cast<double>(n);
                    else {
                        tw.graph->inject(id, n);
                        rep.mirror_credits.emplace_back(id, n);
                    }
                }
            }
            tw.sink_basins.clear();
            if (tw.terminal_sink) {
                bool added = false;
                for (const auto& id : tw.basin_ids) {
                    if (!receivers.count(id)) continue;
                    bool owns = false;
                    for (const auto& [lid, l] : tw.graph->links())
                        if (l.mouth.rfind(id + ":", 0) == 0) owns = true;
                    if (owns) continue;
                    if (!added) {
                        Sink sk;
                        sk.id = "twin:sink";
                        tw.graph->add_sink(std::move(sk));
                        added = true;
                    }
                    Mouth m;
                    m.id = "twin:sinkmouth:" + id;
                    m.basin = id;
                    m.sill_head_m = tw.graph->basin(id).max_head_m();
                    m.weir_width_m = 0.75;
                    m.cw = 1.7;
                    tw.graph->add_mouth(std::move(m));
                    tw.graph->connect("twin:sinkmouth:" + id, "twin:sink", true, 5.0,
                                      std::numeric_limits<double>::infinity());
                    tw.sink_basins.push_back(id);
                }
            }
            tw.headwater.clear();
            for (const auto& id : tw.basin_ids)
                if (!receivers.count(id)) tw.headwater.insert(id);
            tw.last_received.clear();
            for (const auto& id : tw.basin_ids) {
                const auto r = sim.received_litres().find(id);
                tw.last_received[id] = r == sim.received_litres().end() ? 0.0 : static_cast<double>(r->second);
            }
            tw.revision = revision;
            tw.last_sim_s = sim_s;
            tw.injected_total = 0;
        } else {
            rep.dt_s = sim_s - tw.last_sim_s;
            // Follow capacity growth/shrink of the RPL basins (extension, edits) without a rebuild.
            for (const auto& id : tw.basin_ids) {
                const auto& geo = sim.basins().at(id).geometry.capacity;
                if (geo.size() < 2) continue;
                std::vector<sandbox::rpl::CapacityPoint> k;
                for (const auto& cp : geo) k.push_back({cp.head_m, cp.litres});
                const Litres rpl_max = k.back().litres;
                (void)rpl_max;
                auto want = k;
                const auto pit = tw.pits.find(id);
                if (pit != tw.pits.end() && pit->second.knots.size() >= 2) {
                    // The certified curve (floor to rim/explored level) replaces the RPL certificate.
                    want.clear();
                    for (const PitKnot& pk : pit->second.knots)
                        want.push_back({pk.level_y - tw.graph->basin(id).floor_y_m,
                                        static_cast<Litres>(std::llround(pk.extra_litres))});
                }
                if (want.back().litres != tw.graph->basin(id).capacity.maximum())
                    tw.graph->set_capacity(id, Capacity(want), robust_top_area(want));
            }
            if (tw.pits_enabled) pit_extend(tw, sim, sim_s, rep);
            // Inject exactly the litres the RPL says each headwater received since last call.
            for (const auto& id : (tw.inject_all ? tw.basin_ids : std::vector<std::string>(tw.headwater.begin(), tw.headwater.end()))) {
                const auto r = sim.received_litres().find(id);
                const double now_r = r == sim.received_litres().end() ? 0.0 : static_cast<double>(r->second);
                const double d = now_r - tw.last_received[id];
                if (d > 0) {
                    tw.graph->inject(id, static_cast<Litres>(d));
                    tw.injected_total += d;
                }
                tw.last_received[id] = now_r;
            }
            for (auto it = tw.delayed.begin(); it != tw.delayed.end();) {  // deliver carried in-flight water on time
                if (it->due_s > sim_s && it->due_s < sim_s + 120.0) { ++it; continue; }  // (a time reset delivers at once)
                std::string target;
                for (const auto& [sid, pt] : tw.scout_points) {
                    bool hit = std::abs(pt.x - it->pt.x) < 1.0 && std::abs(pt.z - it->pt.z) < 1.0 && std::abs(pt.y - it->pt.y) < 1.0;
                    if (const auto lit = tw.scout_landings.find(sid); lit != tw.scout_landings.end())
                        for (const Vec3& q : lit->second)
                            hit = hit || (std::abs(q.x - it->pt.x) < 1.0 && std::abs(q.z - it->pt.z) < 1.0 && std::abs(q.y - it->pt.y) < 1.0);
                    if (hit && tw.graph->has_basin(sid)) { target = sid; break; }
                }
                if (target.empty())  // the pit is no longer a basin of its own: nearest scout basin, else lost
                    for (const auto& [sid, pt] : tw.scout_points)
                        if (tw.graph->has_basin(sid) && std::abs(pt.x - it->pt.x) < 6.0 && std::abs(pt.z - it->pt.z) < 6.0) { target = sid; break; }
                if (target.empty()) {  // last resort: the nearest scout basin anywhere, else the nearest RPL basin
                    double best = 1e30;
                    for (const auto& [sid, pt] : tw.scout_points) {
                        if (!tw.graph->has_basin(sid)) continue;
                        const double dd = (pt.x - it->pt.x) * (pt.x - it->pt.x) + (pt.z - it->pt.z) * (pt.z - it->pt.z);
                        if (dd < best) { best = dd; target = sid; }
                    }
                    if (target.empty() && !tw.basin_ids.empty()) target = tw.basin_ids.front();
                    if (!target.empty() && !tw.graph->has_basin(target)) target.clear();
                }
                if (target.empty()) rep.lost_litres += static_cast<double>(it->litres);
                else if (it->litres > 0) tw.graph->inject(target, it->litres);
                it = tw.delayed.erase(it);
            }
            double left = rep.dt_s;
            while (left > 1e-9) {
                const double h = std::min(0.1, left);
                tw.graph->step(h);
                for (const std::string& mid : tw.graph->take_self_spills()) {  // exit leads back into the same body
                    const auto m = tw.graph->mouths().find(mid);
                    if (m == tw.graph->mouths().end() || tw.blocked_rims.size() >= 16) continue;
                    bool dup = near_edit(tw, m->second.position);
                    for (const Vec3& b : tw.blocked_rims)
                        dup = dup || (std::abs(b.x - m->second.position.x) < 1.0 && std::abs(b.z - m->second.position.z) < 1.0 &&
                                      std::abs(b.y - m->second.position.y) < 1.5);
                    if (dup) continue;
                    tw.blocked_rims.push_back(m->second.position);
                    tw.bodies.clear();
                    tw.force_rebuild = true;
                    tw.pit_log.push_back("SELF_SPILL_BLOCK|" + m->second.basin);
                }
                detect_merges(tw);
                left -= h;
            }
            tw.last_sim_s = sim_s;
        }
        // Inflow history for every basin (kept across rebuilds; only a time reset clears it), so
        // the offline extrapolation still has a rate when a rebuild happens right before it.
        if (why == "first" || why == "time_back") tw.hist.clear();
        for (const auto& id : tw.basin_ids) {
            const auto r = sim.received_litres().find(id);
            tw.hist[id].emplace_back(sim_s, r == sim.received_litres().end() ? 0.0 : static_cast<double>(r->second));
        }
        rep.sdf_queries = tw.graph->sdf_queries();
        rep.pending = tw.graph->pending_scouts();
        rep.twin_now_s = tw.graph->now();
        rep.injected_total = tw.injected_total;
        rep.ledger_exact = tw.graph->audit().exact();
        for (const auto& id : tw.basin_ids) {
            const auto& b = tw.graph->basin(id);
            const auto& res = core.reservoir(id);
            TwinBasinRow row;
            row.id = id;
            row.headwater = tw.headwater.count(id) != 0;
            row.twin_litres = static_cast<double>(b.litres);
            row.twin_excess = static_cast<double>(b.excess);
            row.twin_surface_y = b.surface_y();
            row.rpl_litres = static_cast<double>(res.litres);
            row.rpl_surface_y = res.head();
            rep.basins.push_back(row);
        }
        for (const auto& [sid, pt] : tw.scout_points) {
            if (!tw.graph->has_basin(sid)) continue;
            const auto& b = tw.graph->basin(sid);
            TwinBasinRow row;
            row.id = sid;
            row.twin_litres = static_cast<double>(b.litres);
            row.twin_excess = static_cast<double>(b.excess);
            row.twin_surface_y = b.surface_y();
            rep.basins.push_back(row);
        }
        for (const auto& [lid, l] : tw.graph->links()) {
            TwinLinkRow row;
            row.mouth = l.mouth;
            row.receiver = l.receiver;
            row.debited = static_cast<double>(l.debited);
            row.delivered = static_cast<double>(l.delivered);
            for (const auto& p : l.queue) row.in_transit += static_cast<double>(p.litres);
            row.flight_lps = row.in_transit > 0 ? row.in_transit / std::max(0.5, l.transit_s) : 0.0;
            row.transit_s = l.transit_s;
            row.channel_cap_lps = std::isfinite(l.channel_cap_lps) ? l.channel_cap_lps : -1;
            row.rate_lps = l.rate_lps;
            row.diag_h_m = l.diag_h_m;
            row.diag_sill_y = l.diag_sill_y;
            row.diag_src_y = l.diag_src_y;
            row.diag_recv_y = l.diag_recv_y;
            row.length_m = l.path.length_m;
            row.state = static_cast<int>(l.state);
            if (tw.with_paths) row.polyline = l.path.polyline;
            rep.links.push_back(row);
        }
        for (auto it = tw.ghosts.begin(); it != tw.ghosts.end();) it = it->due_s <= sim_s ? tw.ghosts.erase(it) : std::next(it);
        if (tw.with_paths) {
            std::size_t gi = 0;
            for (const auto& g : tw.ghosts) {
                TwinLinkRow row;
                row.mouth = "ghost:" + std::to_string(gi++);
                row.in_transit = g.litres;
                row.flight_lps = g.litres / std::max(0.5, g.due_s - sim_s);
                row.diag_sill_y = g.sill_y;
                row.state = 0;
                row.polyline = g.poly;
                rep.links.push_back(std::move(row));
            }
        }
        rep.ok = true;
        tw.terrain->unbind();
    } catch (const std::exception& e) {
        rep.error = e.what();
        if (tw.terrain) tw.terrain->unbind();
        tw.graph.reset();
    }
    rep.step_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return rep;
}

// Offline extrapolation (shadow only): keep stepping the twin AFTER the RPL fixture ended,
// feeding every headwater with its own recent mean inflow (last `window_s` seconds), so we
// can see whether levels converge. Mutates the twin only; never touches the RPL.
struct ExtrapRow {
    double t_s = 0;
    bool ledger_exact = true;
    std::vector<TwinBasinRow> basins;
    double delivered_total = 0, in_transit_total = 0, sink_received = 0;
};
struct ExtrapReport {
    bool ok = false;
    std::string error;
    std::map<std::string, double> rate_lps;
    std::vector<ExtrapRow> rows;
};
inline ExtrapReport twin_extrapolate(Twin& tw, sandbox::fluids::SdfAuthority& authority,
                                     std::uint64_t revision, double seconds, double report_every_s,
                                     double window_s = 30.0) {
    ExtrapReport rep;
    try {
        if (!tw.graph) { rep.error = "no_graph"; return rep; }
        tw.terrain->bind(&authority, revision);
        for (const auto& id : tw.headwater) {
            const auto& h = tw.hist[id];
            // Peak sustained inflow: the largest mean rate over any window of >= window_s seconds
            // since the last rebuild (a trailing window can be 0 when the source just stopped).
            double r = 0;
            for (std::size_t j = 0; j < h.size(); ++j) {
                std::size_t i = j;
                while (i > 0 && h[j].first - h[i - 1].first <= window_s) --i;
                const double dtw = h[j].first - h[i].first;
                if (dtw >= window_s * 0.5) r = std::max(r, (h[j].second - h[i].second) / dtw);
            }
            rep.rate_lps[id] = std::max(0.0, r);
        }
        std::map<std::string, double> carry;
        double t = 0, next_report = 0;
        const double dt = 0.1;
        while (t < seconds + 1e-9) {
            if (t >= next_report - 1e-9) {
                ExtrapRow row;
                row.t_s = t;
                row.ledger_exact = tw.graph->audit().exact();
                for (const auto& id : tw.basin_ids) {
                    const auto& b = tw.graph->basin(id);
                    TwinBasinRow br;
                    br.id = id;
                    br.headwater = tw.headwater.count(id) != 0;
                    br.twin_litres = static_cast<double>(b.litres);
                    br.twin_excess = static_cast<double>(b.excess);
                    br.twin_surface_y = b.surface_y();
                    row.basins.push_back(br);
                }
                if (!tw.sink_basins.empty())
                    row.sink_received = static_cast<double>(tw.graph->sink("twin:sink").received);
                for (const auto& [lid, l] : tw.graph->links()) {
                    row.delivered_total += static_cast<double>(l.delivered);
                    for (const auto& p : l.queue) row.in_transit_total += static_cast<double>(p.litres);
                }
                rep.rows.push_back(std::move(row));
                next_report += report_every_s;
            }
            if (t >= seconds) break;
            for (const auto& [id, r] : rep.rate_lps) {
                carry[id] += r * dt;
                const double whole = std::floor(carry[id]);
                if (whole >= 1) {
                    tw.graph->inject(id, static_cast<Litres>(whole));
                    carry[id] -= whole;
                }
            }
            tw.graph->step(dt);
            t += dt;
        }
        rep.ok = true;
        tw.terrain->unbind();
    } catch (const std::exception& e) {
        rep.error = e.what();
        if (tw.terrain) tw.terrain->unbind();
    }
    return rep;
}

// ---- R1 substitute tick (experimental, off by default): the scout graph owns the transfer
// at every resolved mouth. The RPL stops emitting/relaying there and its reservoirs mirror the
// graph's debits (drained) and deliveries (injected); the RPL ledger stays exact.
struct SubstituteStats {
    std::uint64_t ticks = 0;
    std::size_t managed = 0, unmanaged = 0;
    Litres debit_req = 0, debit_ok = 0, credit_req = 0, credit_ok = 0, flushed_credit = 0;
    Litres inbox_litres = 0, go_debit = 0, fixed_draw = 0;
    double go_total = 0;
    double lost_litres = 0, mismatch_max_l = 0, mismatch_sum_l = 0;
    std::string error;
    bool ledger_exact = true, rpl_ledger_exact = true;
};
inline void scout_substitute_tick(Twin& tw, sandbox::rpl::ReservoirSystem& sim,
                                  sandbox::fluids::SdfAuthority& authority, std::uint64_t revision,
                                  SubstituteStats& st) {
    tw.inject_all = true;
    tw.pits_enabled = true;
    tw.include_fixed = true;
    const TwinReport r = twin_step(tw, sim, authority, revision);
    ++st.ticks;
    if (!r.ok) {
        st.error = r.error;
        return;
    }
    st.lost_litres += r.lost_litres;
    for (const auto& [id, n] : sim.scout_take_inbox()) {  // parcels a full managed basin handed over
        tw.go[id] += n;
        st.inbox_litres += n;
    }
    for (const auto& [id, n] : r.mirror_credits) {  // in-flight litres landed at a rebuild
        const Litres a = sim.scout_credit(id, n);
        st.flushed_credit += a;
        tw.go[id] += n - a;
    }
    st.managed = st.unmanaged = 0;
    for (const auto& [lid, l] : tw.graph->links()) {
        const auto& ops = sim.core().openings();
        const auto oit = ops.find(l.mouth);
        if (oit == ops.end()) continue;  // virtual / twin-only mouth
        // The graph owns every opening's water: an opening without an active link (retired, unresolved,
        // draining) must not fall back to RPL parcels, so it stays managed (the RPL hands its water over).
        sim.scout_set_managed(l.mouth, true);
        ++st.managed;
        auto& sy = tw.synced[l.mouth];
        const Litres dd = l.debited - sy.first, dv = l.delivered - sy.second;
        sy = {l.debited, l.delivered};
        if (dd > 0) {
            const auto& g = oit->second.geometry;
            if (std::find(tw.fixed_ids.begin(), tw.fixed_ids.end(), g.source) != tw.fixed_ids.end()) {
                st.fixed_draw += sim.core().reservoir(g.source).kind == sandbox::rpl::ReservoirKind::FixedHead
                                     ? sim.scout_debit_fixed(g.source, dd)
                                     : sim.scout_debit(g.source, dd, g.sill_m);
            } else {
                Litres& go = tw.go[g.source];
                const Litres from_go = std::min(dd, go);  // graph-only litres leave first
                go -= from_go;
                const Litres need = dd - from_go;
                st.debit_req += need;
                const Litres got = need > 0 ? sim.scout_debit(g.source, need, g.sill_m) : 0;
                st.debit_ok += got;
                st.go_debit += from_go;
            }
        }
        if (dv > 0 && !l.sink && !sim.basins().count(l.receiver)) {
            // receiver is a scout-discovered pit (graph-only): the water simply stays in the graph basin
        } else if (dv > 0 && !l.sink) {
            st.credit_req += dv;
            const Litres a = sim.scout_credit(l.receiver, dv);
            st.credit_ok += a;
            tw.go[l.receiver] += dv - a;
        }
    }
    for (const auto& [oid, o] : sim.core().openings()) {
        if (sim.core().scout_managed(oid)) continue;
        sim.scout_set_managed(oid, true);
        ++st.managed;
    }
    st.mismatch_max_l = st.mismatch_sum_l = 0;
    st.go_total = 0;
    for (const auto& id : tw.basin_ids) {
        const auto& b = tw.graph->basin(id);
        const double expect = static_cast<double>(sim.core().reservoir(id).litres) +
                              static_cast<double>(tw.go[id]);
        const double d = std::abs(static_cast<double>(b.total()) - expect);
        st.mismatch_max_l = std::max(st.mismatch_max_l, d);
        st.mismatch_sum_l += d;
        st.go_total += static_cast<double>(tw.go[id]);
    }
    st.ledger_exact = tw.graph->audit().exact();
    st.rpl_ledger_exact = sim.core().audit("hydro:water").exact();
}

}  // namespace sandbox::scout
