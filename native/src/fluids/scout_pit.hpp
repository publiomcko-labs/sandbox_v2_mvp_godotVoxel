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
}  // namespace sandbox::scout
