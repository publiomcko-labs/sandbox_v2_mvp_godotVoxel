#pragma once
// Bounded pit extension certifier (R3 proper) for the scout/transfer-link graph.
//
// A basin whose certified capacity is full but keeps receiving water must grow: this
// computes, from the terrain SDF only, how much extra volume exists above the current
// top and where the pit finally spills. Priority flood on a regular grid:
//   phase 0: plain flood of the known wet body (cells at or below `start_y`);
//   phase 1: lowest-first expansion; the level is the highest cell popped so far.
//            An unvisited FREE neighbour lower than the current level can only be reached
//            through the rim, so the pit spills there (sill = bottom of the rim layer).
// Unknown SDF, exhausted cell budget or exceeded rise are INCONCLUSIVE, never a proof.
#include "scout_link.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <cmath>
#include <cstdint>
#include <queue>
#include <unordered_set>
#include <vector>

namespace sandbox::scout {

struct PitParams {
    double cell_m = 0.5;
    std::size_t max_cells = 200000;
    double max_rise_m = 8.0;
    std::size_t max_layer_cells = 4096;  // a wetted layer larger than this is open terrain, not a pit
    // Rims proven false (their scout landed back in the same body): treated as wall so the body is certified up
    // to its next real exit (open-reservoir search). Cells within block_r horizontally, y in [b.y-1.5, b.y+0.6].
    std::vector<Vec3> blocked;
    double block_r = 1.0;
};
struct PitKnot {
    double level_y = 0;      // absolute y of the water surface
    double extra_litres = 0; // volume added above the body flooded at start_y
};
struct PitExtension {
    enum class State { Closed, Spill, Inconclusive } state = State::Inconclusive;
    std::vector<std::vector<std::pair<double, double>>> layer_cells;  // wet (x,z) per layer above start_y
    std::vector<PitKnot> knots;  // level_y ascending, first knot = start_y with 0 extra
    double spill_y = 0;          // sill of the rim (State::Spill)
    Vec3 spill_at{};             // rim cell centre
    Vec3 spill_dir{};            // horizontal direction towards the lower neighbour
    std::size_t cells = 0;
    std::string reason;
    // certify_basin only: absolute layer index of layer_cells[0] relative to origin_y, and the pit floor.
    std::int64_t layer_min = 0;
    double origin_y = 0;
    double floor_y = 0;
};

inline PitExtension certify_pit(const TerrainView& t, const std::vector<Vec3>& seeds, double start_y,
                                const PitParams& p = {}) {
    PitExtension out;
    const double c = p.cell_m;
    struct Key { std::int64_t x, y, z; };
    const auto pack = [](std::int64_t x, std::int64_t y, std::int64_t z) {
        return (static_cast<std::uint64_t>(x + (1 << 20)) << 42) | (static_cast<std::uint64_t>(y + (1 << 20)) << 21) |
               static_cast<std::uint64_t>(z + (1 << 20));
    };
    const auto centre = [&](std::int64_t x, std::int64_t y, std::int64_t z) {
        return Vec3{(static_cast<double>(x) + 0.5) * c, start_y + (static_cast<double>(y) + 0.5) * c,
                    (static_cast<double>(z) + 0.5) * c};
    };
    std::unordered_set<std::uint64_t> seen;
    bool unknown = false;
    const auto free_at = [&](std::int64_t x, std::int64_t y, std::int64_t z) {
        const auto s = t.sdf(centre(x, y, z));
        if (!s) {
            unknown = true;
            return false;
        }
        return *s > 0.0;
    };
    // y index: layer 0 is the first layer above start_y; layers < 0 are the known body.
    struct Cell { std::int64_t x, y, z; };
    std::vector<Cell> stack;
    for (const Vec3& s : seeds) {
        const std::int64_t x = static_cast<std::int64_t>(std::floor(s.x / c));
        const std::int64_t z = static_cast<std::int64_t>(std::floor(s.z / c));
        const std::int64_t y = -1;  // top layer of the body
        if (!free_at(x, y, z)) continue;
        if (seen.insert(pack(x, y, z)).second) stack.push_back({x, y, z});
    }
    if (unknown) { out.reason = "unknown_sdf_in_seed"; return out; }
    if (stack.empty()) { out.reason = "no_free_seed"; return out; }
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    // Phase 0: body (layers <= -1).
    std::int64_t body = 0;
    while (!stack.empty()) {
        const Cell a = stack.back();
        stack.pop_back();
        ++body;
        if (body + static_cast<std::int64_t>(seen.size()) > static_cast<std::int64_t>(p.max_cells)) {
            out.reason = "cell_budget_body";
            return out;
        }
        for (const auto& d : D) {
            const std::int64_t x = a.x + d[0], y = a.y + d[1], z = a.z + d[2];
            if (y > -1) continue;  // phase 1 handles the layers above
            if (seen.count(pack(x, y, z))) continue;
            if (!free_at(x, y, z)) {
                if (unknown) { out.reason = "unknown_sdf_in_body"; return out; }
                continue;
            }
            seen.insert(pack(x, y, z));
            stack.push_back({x, y, z});
        }
    }
    // Phase 1: lowest-first. Heap ordered by layer.
    struct Item { std::int64_t y, x, z; bool operator>(const Item& o) const { return y > o.y; } };
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
    // Re-collect the top body layer as frontier: every body cell at layer -1 pushes its upper neighbour.
    {
        std::vector<std::uint64_t> body_keys(seen.begin(), seen.end());
        for (const std::uint64_t k : body_keys) {
            const std::int64_t y = static_cast<std::int64_t>((k >> 21) & ((1u << 21) - 1)) - (1 << 20);
            if (y != -1) continue;
            const std::int64_t x = static_cast<std::int64_t>(k >> 42) - (1 << 20);
            const std::int64_t z = static_cast<std::int64_t>(k & ((1u << 21) - 1)) - (1 << 20);
            if (!seen.count(pack(x, 0, z)) && free_at(x, 0, z)) {
                seen.insert(pack(x, 0, z));
                heap.push({0, x, z});
            }
            if (unknown) { out.reason = "unknown_sdf_in_frontier"; return out; }
        }
    }
    const double cell_l = c * c * c * 1000.0;
    std::int64_t level = -1;  // highest layer popped so far
    double extra = 0;         // litres in layers 0..level
    out.knots.push_back({start_y, 0});
    const std::int64_t max_layers = static_cast<std::int64_t>(std::ceil(p.max_rise_m / c));
    while (!heap.empty()) {
        const Item it = heap.top();
        heap.pop();
        if (it.y > level) {
            // The level rises to layer it.y: everything lower is flooded already.
            for (std::int64_t l = level + 1; l <= it.y; ++l)
                out.knots.push_back({start_y + static_cast<double>(l) * c, extra});
            level = it.y;
            if (level >= max_layers) { out.reason = "max_rise"; out.cells = seen.size(); return out; }
        }
        extra += cell_l;
        if (it.y >= 0 && static_cast<std::size_t>(it.y) < out.layer_cells.size() &&
            out.layer_cells[static_cast<std::size_t>(it.y)].size() >= p.max_layer_cells) {
            out.reason = "open_terrain";
            out.cells = seen.size();
            return out;
        }
        if (static_cast<std::int64_t>(out.layer_cells.size()) <= it.y) out.layer_cells.resize(static_cast<std::size_t>(it.y) + 1);
        out.layer_cells[static_cast<std::size_t>(it.y)].emplace_back((static_cast<double>(it.x) + 0.5) * c,
                                                                     (static_cast<double>(it.z) + 0.5) * c);
        if (seen.size() > p.max_cells) { out.reason = "cell_budget"; out.cells = seen.size(); return out; }
        for (const auto& d : D) {
            const std::int64_t x = it.x + d[0], y = it.y + d[1], z = it.z + d[2];
            if (y < 0) continue;  // the body below is the known water
            if (seen.count(pack(x, y, z))) continue;
            if (!free_at(x, y, z)) {
                if (unknown) { out.reason = "unknown_sdf"; return out; }
                continue;
            }
            if (y < level) {  // free and lower than the water level, reachable only past the rim
                out.state = PitExtension::State::Spill;
                out.spill_y = start_y + static_cast<double>(level) * c;
                out.spill_at = centre(it.x, it.y, it.z);
                {
                    // Outward = from the seed centroid to the rim cell (the lower neighbour may be vertical).
                    double sx = 0, sz = 0;
                    for (const Vec3& s : seeds) { sx += s.x; sz += s.z; }
                    sx /= static_cast<double>(seeds.size());
                    sz /= static_cast<double>(seeds.size());
                    const double dx = out.spill_at.x - sx, dz = out.spill_at.z - sz;
                    const double n = std::sqrt(dx * dx + dz * dz);
                    out.spill_dir = n > 1e-9 ? Vec3{dx / n, 0, dz / n} : Vec3{static_cast<double>(d[0]), 0, static_cast<double>(d[2])};
                }
                out.cells = seen.size();
                return out;
            }
            seen.insert(pack(x, y, z));
            heap.push({y, x, z});
        }
    }
    out.state = PitExtension::State::Closed;  // no spill within the explored volume
    out.cells = seen.size();
    return out;
}

// Full capacity curve of the pit that contains `seeds`, from its lowest point up to the rim.
// knots[i] = {level_y, TOTAL litres below that level}; layer_cells[l - layer_min] = wet (x,z) at layer l
// (layer l spans origin_y + l*cell .. +cell). Phase A finds the water body below `ref_y` and its lowest
// cell; phase B is the lowest-first flood from that cell, so the volume at each level counts only cells
// connected to the pit floor at that level. Knots are valid up to the last explored level even when the
// budget stops the flood (state Inconclusive).
inline PitExtension certify_basin(const TerrainView& t, const std::vector<Vec3>& seeds, double ref_y,
                                  const PitParams& p = {}) {
    PitExtension out;
    const double c = p.cell_m;
    out.origin_y = ref_y;
    const auto pack = [](std::int64_t x, std::int64_t y, std::int64_t z) {
        return (static_cast<std::uint64_t>(x + (1 << 20)) << 42) | (static_cast<std::uint64_t>(y + (1 << 20)) << 21) |
               static_cast<std::uint64_t>(z + (1 << 20));
    };
    const auto centre = [&](std::int64_t x, std::int64_t y, std::int64_t z) {
        return Vec3{(static_cast<double>(x) + 0.5) * c, ref_y + (static_cast<double>(y) + 0.5) * c,
                    (static_cast<double>(z) + 0.5) * c};
    };
    bool unknown = false;
    const auto free_at = [&](std::int64_t x, std::int64_t y, std::int64_t z) {
        if (!p.blocked.empty()) {
            const Vec3 cc = centre(x, y, z);
            for (const Vec3& b : p.blocked)
                if (std::abs(cc.x - b.x) <= p.block_r && std::abs(cc.z - b.z) <= p.block_r && cc.y >= b.y - 1.5 && cc.y <= b.y + 0.6)
                    return false;
        }
        const auto sd = t.sdf(centre(x, y, z));
        if (!sd) {
            unknown = true;
            return false;
        }
        return *sd > 0.0;
    };
    struct Cell { std::int64_t x, y, z; };
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    // Phase A: for each seed, the water body at or below that seed's own level (its y, one cell above the
    // landing) and its lowest cell. Several seeds describe pits that are one basin (communicating vessels).
    std::unordered_set<std::uint64_t> seen;
    std::vector<Cell> lows;
    for (const Vec3& sd : seeds) {
        const std::int64_t cap = static_cast<std::int64_t>(std::floor((sd.y - ref_y) / c));
        const std::int64_t x = static_cast<std::int64_t>(std::floor(sd.x / c));
        const std::int64_t z = static_cast<std::int64_t>(std::floor(sd.z / c));
        if (seen.count(pack(x, cap, z))) continue;
        if (!free_at(x, cap, z)) {
            if (unknown) { out.reason = "unknown_sdf_in_seed"; return out; }
            continue;
        }
        std::vector<Cell> stack;
        seen.insert(pack(x, cap, z));
        stack.push_back({x, cap, z});
        Cell low = stack.front();
        while (!stack.empty()) {
            const Cell a2 = stack.back();
            stack.pop_back();
            if (a2.y < low.y) low = a2;
            if (seen.size() > p.max_cells) { out.reason = "cell_budget_body"; return out; }
            for (const auto& d : D) {
                const std::int64_t nx = a2.x + d[0], ny = a2.y + d[1], nz = a2.z + d[2];
                if (ny > cap || seen.count(pack(nx, ny, nz))) continue;
                if (!free_at(nx, ny, nz)) {
                    if (unknown) { out.reason = "unknown_sdf_in_body"; return out; }
                    continue;
                }
                seen.insert(pack(nx, ny, nz));
                stack.push_back({nx, ny, nz});
            }
        }
        lows.push_back(low);
    }
    if (lows.empty()) { out.reason = "no_free_seed"; return out; }
    Cell low = lows.front();
    for (const Cell& l : lows)
        if (l.y < low.y) low = l;
    // Phase B: lowest-first flood from the lowest cell.
    seen.clear();
    struct Item { std::int64_t y, x, z; bool operator>(const Item& o) const { return y > o.y; } };
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
    for (const Cell& l : lows)
        if (seen.insert(pack(l.x, l.y, l.z)).second) heap.push({l.y, l.x, l.z});
    out.layer_min = low.y;
    out.floor_y = ref_y + static_cast<double>(low.y) * c;
    const double cell_l = c * c * c * 1000.0;
    std::int64_t level = low.y - 1;
    double total = 0;
    out.knots.push_back({out.floor_y, 0});
    const std::int64_t max_level = low.y + static_cast<std::int64_t>(std::ceil(p.max_rise_m / c));
    while (!heap.empty()) {
        const Item it = heap.top();
        heap.pop();
        if (it.y > level) {
            for (std::int64_t l = std::max(level + 1, low.y + 1); l <= it.y; ++l)
                out.knots.push_back({ref_y + static_cast<double>(l) * c, total});
            level = it.y;
            if (level >= max_level) { out.reason = "max_rise"; out.cells = seen.size(); return out; }
        }
        total += cell_l;
        const std::size_t li = static_cast<std::size_t>(it.y - low.y);
        if (out.layer_cells.size() <= li) out.layer_cells.resize(li + 1);
        out.layer_cells[li].emplace_back((static_cast<double>(it.x) + 0.5) * c, (static_cast<double>(it.z) + 0.5) * c);
        if (out.layer_cells[li].size() >= p.max_layer_cells) {
            out.reason = "open_terrain";
            out.cells = seen.size();
            return out;
        }
        if (seen.size() > p.max_cells) { out.reason = "cell_budget"; out.cells = seen.size(); return out; }
        for (const auto& d : D) {
            const std::int64_t x = it.x + d[0], y = it.y + d[1], z = it.z + d[2];
            if (seen.count(pack(x, y, z))) continue;
            if (!free_at(x, y, z)) {
                if (unknown) { out.reason = "unknown_sdf"; return out; }
                continue;
            }
            if (y < level) {
                out.state = PitExtension::State::Spill;
                out.spill_y = ref_y + static_cast<double>(level) * c;
                out.spill_at = centre(it.x, it.y, it.z);
                // Exit direction: towards the lower neighbour when that step is horizontal, otherwise away from the
                // water immediately around the rim cell. (The centroid of all seeds is wrong for a body that
                // spans several pits: the scout would leave the lip towards the other pit and land in its own body.)
                double dx = 0, dz = 0;
                if (d[1] == 0) {
                    dx = static_cast<double>(d[0]);
                    dz = static_cast<double>(d[2]);
                } else {
                    double sx = 0, sz = 0;
                    std::size_t cnt = 0;
                    for (const auto& layer : out.layer_cells)
                        for (const auto& [lx, lz] : layer)
                            if (std::abs(lx - out.spill_at.x) <= 3.0 && std::abs(lz - out.spill_at.z) <= 3.0) {
                                sx += lx; sz += lz; ++cnt;
                            }
                    if (cnt) { sx /= static_cast<double>(cnt); sz /= static_cast<double>(cnt); }
                    else {
                        for (const Vec3& s : seeds) { sx += s.x; sz += s.z; }
                        sx /= static_cast<double>(seeds.size());
                        sz /= static_cast<double>(seeds.size());
                    }
                    dx = out.spill_at.x - sx;
                    dz = out.spill_at.z - sz;
                }
                const double n = std::sqrt(dx * dx + dz * dz);
                out.spill_dir = n > 1e-9 ? Vec3{dx / n, 0, dz / n} : Vec3{1, 0, 0};
                out.cells = seen.size();
                return out;
            }
            seen.insert(pack(x, y, z));
            heap.push({y, x, z});
        }
    }
    out.state = PitExtension::State::Closed;
    out.cells = seen.size();
    return out;
}

// Incremental edit absorption. An edit that carves INSIDE a certified body hands over the space it dug:
// the new free cells joined to the body are added to its layers and only the capacity curve (volume per level)
// is rebuilt - no flood. Returns nullopt when the edit is not a closed inner carve (it filled body cells, it
// opened onto free space outside the edit box below the rim = a breach, unknown terrain, a lowered floor beyond
// the layer window...), and the caller recertifies as before.
struct EditBoxIn {
    Vec3 lo, hi;
};
inline thread_local std::string g_absorb_info;  // where the last refusal happened
inline thread_local int g_absorb_fail = 0;  // which condition refused the last absorb_edit_boxes call
inline std::optional<PitExtension> absorb_edit_boxes(const TerrainView& t, const PitExtension& old, double ref_y,
                                                     const std::vector<EditBoxIn>& boxes, const PitParams& p = {}) {
    g_absorb_info.clear();
    if (old.knots.size() < 2 || old.layer_cells.empty() || boxes.empty()) { g_absorb_fail = 1; return std::nullopt; }
    const double c = p.cell_m;
    const auto pack = [](std::int64_t x, std::int64_t y, std::int64_t z) {
        return (static_cast<std::uint64_t>(x + (1 << 20)) << 42) | (static_cast<std::uint64_t>(y + (1 << 20)) << 21) |
               static_cast<std::uint64_t>(z + (1 << 20));
    };
    const auto centre = [&](std::int64_t x, std::int64_t y, std::int64_t z) {
        return Vec3{(static_cast<double>(x) + 0.5) * c, ref_y + (static_cast<double>(y) + 0.5) * c, (static_cast<double>(z) + 0.5) * c};
    };
    const std::int64_t top = old.layer_min + static_cast<std::int64_t>(old.layer_cells.size());  // exclusive
    std::unordered_set<std::uint64_t> body;
    for (std::size_t li = 0; li < old.layer_cells.size(); ++li)
        for (const auto& [cx, cz] : old.layer_cells[li])
            body.insert(pack(static_cast<std::int64_t>(std::floor(cx / c)), old.layer_min + static_cast<std::int64_t>(li),
                             static_cast<std::int64_t>(std::floor(cz / c))));
    const auto in_boxes = [&](const Vec3& q) {
        for (const EditBoxIn& b : boxes)
            if (q.x >= b.lo.x - 0.5 * c && q.x <= b.hi.x + 0.5 * c && q.y >= b.lo.y - 0.5 * c && q.y <= b.hi.y + 0.5 * c &&
                q.z >= b.lo.z - 0.5 * c && q.z <= b.hi.z + 0.5 * c)
                return true;
        return false;
    };
    // 1. body cells under the edit must still be free (an edit that filled the body is not handled here).
    for (const EditBoxIn& b : boxes) {
        const std::int64_t x0 = static_cast<std::int64_t>(std::floor((b.lo.x - c) / c)), x1 = static_cast<std::int64_t>(std::floor((b.hi.x + c) / c));
        const std::int64_t z0 = static_cast<std::int64_t>(std::floor((b.lo.z - c) / c)), z1 = static_cast<std::int64_t>(std::floor((b.hi.z + c) / c));
        for (std::int64_t y = old.layer_min; y < top; ++y)
            for (std::int64_t x = x0; x <= x1; ++x)
                for (std::int64_t z = z0; z <= z1; ++z) {
                    if (!body.count(pack(x, y, z))) continue;
                    const auto sd = t.sdf(centre(x, y, z));
                    if (!sd || *sd <= 0.0) { g_absorb_fail = 2; return std::nullopt; }
                }
    }
    // 2. candidate free cells inside the boxes that are not body yet (layers up to the rim layer).
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    std::unordered_set<std::uint64_t> cand;
    std::vector<std::array<std::int64_t, 3>> cand_list;
    std::int64_t lowest = old.layer_min;
    for (const EditBoxIn& b : boxes) {
        const std::int64_t x0 = static_cast<std::int64_t>(std::floor((b.lo.x - c) / c)), x1 = static_cast<std::int64_t>(std::floor((b.hi.x + c) / c));
        const std::int64_t z0 = static_cast<std::int64_t>(std::floor((b.lo.z - c) / c)), z1 = static_cast<std::int64_t>(std::floor((b.hi.z + c) / c));
        const std::int64_t y0 = static_cast<std::int64_t>(std::floor((b.lo.y - c - ref_y) / c)), y1 = static_cast<std::int64_t>(std::floor((b.hi.y + c - ref_y) / c));
        if ((x1 - x0 + 1) * (z1 - z0 + 1) * (y1 - y0 + 1) > 20000) { g_absorb_fail = 3; return std::nullopt; }  // not a local edit
        for (std::int64_t y = y0; y <= y1 && y < top; ++y)
            for (std::int64_t x = x0; x <= x1; ++x)
                for (std::int64_t z = z0; z <= z1; ++z) {
                    if (!in_boxes(centre(x, y, z)) || body.count(pack(x, y, z)) || cand.count(pack(x, y, z))) continue;
                    const auto sd = t.sdf(centre(x, y, z));
                    if (!sd) { g_absorb_fail = 4; return std::nullopt; }
                    if (*sd <= 0.0) continue;
                    cand.insert(pack(x, y, z));
                    cand_list.push_back({x, y, z});
                }
    }
    // 3. the candidates joined to the body (flood through candidates only). A free neighbour outside the boxes
    //    and not in the body, below the rim layer, means the carve opens onto other space: not an inner carve.
    std::unordered_set<std::uint64_t> added;
    std::vector<std::array<std::int64_t, 3>> stack;
    for (const auto& q : cand_list)
        for (const auto& d : D)
            if (body.count(pack(q[0] + d[0], q[1] + d[1], q[2] + d[2]))) {
                if (added.insert(pack(q[0], q[1], q[2])).second) stack.push_back(q);
                break;
            }
    std::vector<std::array<std::int64_t, 3>> add_list;
    std::size_t flooded = 0, rim_cells = 0;  // a handful of rim-layer cells is grid noise along the shore; a real opening is wide
    std::unordered_set<std::uint64_t> flood_cells;  // cells reached through space outside the edit boxes
    while (!stack.empty()) {
        const auto q = stack.back();
        stack.pop_back();
        if (q[1] >= top - 1 && flood_cells.count(pack(q[0], q[1], q[2])) && ++rim_cells > 24) { const Vec3 w = centre(q[0], q[1], q[2]); g_absorb_info = "c=" + std::to_string(w.x) + "," + std::to_string(w.y) + "," + std::to_string(w.z) + " top_y=" + std::to_string(ref_y + static_cast<double>(top) * c) + " flooded=" + std::to_string(flooded) + " boxes=" + std::to_string(boxes.size()); g_absorb_fail = 12; return std::nullopt; }  // outside space reaching the rim height: opens to the outside
        add_list.push_back(q);
        lowest = std::min(lowest, q[1]);
        for (const auto& d : D) {
            const std::int64_t nx = q[0] + d[0], ny = q[1] + d[1], nz = q[2] + d[2];
            const std::uint64_t k = pack(nx, ny, nz);
            if (body.count(k) || added.count(k)) continue;
            if (ny >= top) continue;  // above the rim: air over the body, same as for existing body cells
            if (cand.count(k)) {
                added.insert(k);
                stack.push_back({nx, ny, nz});
                continue;
            }
            const auto sd = t.sdf(centre(nx, ny, nz));
            if (!sd) { g_absorb_fail = 5; return std::nullopt; }
            if (*sd > 0.0) {  // free space outside the edit box below the rim: water-connected pocket, flood it into the pool
                if (++flooded > 1500) { g_absorb_fail = 11; return std::nullopt; }  // a big space (cave): a real breach
                flood_cells.insert(k);
                added.insert(k);
                stack.push_back({nx, ny, nz});
                continue;
            }
        }
    }
    if (add_list.empty()) { g_absorb_fail = 7; return std::nullopt; }  // nothing joined the body (unchanged or unrelated)
    // 4. rebuild layers and the capacity curve.
    PitExtension out = old;
    if (lowest < old.layer_min) {
        const std::size_t shift = static_cast<std::size_t>(old.layer_min - lowest);
        out.layer_cells.insert(out.layer_cells.begin(), shift, {});
        out.layer_min = lowest;
        out.floor_y = ref_y + static_cast<double>(lowest) * c;
    }
    for (const auto& q : add_list) {
        const std::size_t li = static_cast<std::size_t>(q[1] - out.layer_min);
        if (li >= out.layer_cells.size()) { g_absorb_fail = 8; return std::nullopt; }
        out.layer_cells[li].emplace_back((static_cast<double>(q[0]) + 0.5) * c, (static_cast<double>(q[2]) + 0.5) * c);
        if (out.layer_cells[li].size() >= p.max_layer_cells) { g_absorb_fail = 9; return std::nullopt; }
    }
    const double cell_l = c * c * c * 1000.0;
    out.knots.clear();
    out.knots.push_back({out.floor_y, 0});
    double total = 0;
    for (std::size_t k = 1; k < out.layer_cells.size(); ++k) {
        total += cell_l * static_cast<double>(out.layer_cells[k - 1].size());
        out.knots.push_back({ref_y + static_cast<double>(out.layer_min + static_cast<std::int64_t>(k)) * c, total});
    }
    out.cells = old.cells + add_list.size();
    return out;
}
}  // namespace sandbox::scout
