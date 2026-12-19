// SCOUT2 phase 2b: RPL-shaped data -> scout::Graph bridge, pure C++ (no Godot).
// Synthetic structures only; proves the wiring, not agreement with real RPL.
#include "fluids/scout_rpl_bridge.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
using namespace sandbox::scout;

#define CHECK(c)                                                              \
    do {                                                                      \
        if (!(c)) {                                                           \
            std::cerr << "CHECK FAILED line " << __LINE__ << ": " #c << "\n"; \
            std::exit(1);                                                     \
        }                                                                     \
    } while (0)

struct Box { Vec3 lo, hi; };
static double sd_box(Vec3 p, const Box& b) {
    const Vec3 c = (b.lo + b.hi) * 0.5, h = (b.hi - b.lo) * 0.5;
    const double qx = std::abs(p.x - c.x) - h.x, qy = std::abs(p.y - c.y) - h.y,
                 qz = std::abs(p.z - c.z) - h.z;
    const double ox = std::max(qx, 0.0), oy = std::max(qy, 0.0), oz = std::max(qz, 0.0);
    return std::sqrt(ox * ox + oy * oy + oz * oz) + std::min(std::max(qx, std::max(qy, qz)), 0.0);
}
static const std::vector<Box> kSolids = {{{-20, 0, -10}, {0, 10, 10}}, {{0, 0, -10}, {8, 6, 10}},
                                         {{7, 6, -10}, {8, 7.5, 10}}, {{8, 0, -10}, {30, 2, 10}}};
static TerrainView terrain() {
    return {[](Vec3 p) {
                double d = 1e9;
                for (const Box& b : kSolids) d = std::min(d, sd_box(p, b));
                return std::optional<double>(d);
            },
            [](Vec3 p) {
                const auto c = [](double v) {
                    return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::floor(v / 8.0)) + 1024);
                };
                return (c(p.x) << 40) | (c(p.y) << 20) | c(p.z);
            }};
}
static RplBasinIn basin_in(const Id& id, double floor_y, Vec3 lo, Vec3 hi, Litres l, bool exact) {
    RplBasinIn b;
    b.id = id;
    b.capacity = {{0, 0}, {1, 2000}, {2, 4000}, {3, 6000}};
    b.bottom_y_m = floor_y;
    b.litres = l;
    // Deliberately wrong coarse box: only the exact domain test can find the receiver.
    b.dmin = {1000, 1000, 1000};
    b.dmax = {1001, 1001, 1001};
    if (exact) b.contains = [lo, hi](Vec3 p) {
        return p.x >= lo.x && p.x <= hi.x && p.z >= lo.z && p.z <= hi.z && p.y >= lo.y;
    };
    return b;
}
static RplOpeningIn opening(const Id& id, const Id& src, Vec3 throat, Vec3 out, double sill_y) {
    RplOpeningIn o;
    o.id = id; o.source = src; o.throat = throat; o.outward = out; o.sill_y_m = sill_y;
    return o;
}

int main() {
    GraphParams gp;
    // 1. Exact domain test finds B although the coarse box is wrong; resolved and
    //    invalid openings are not scouted; counts are reported.
    {
        Graph g(terrain(), gp, nullptr);
        std::vector<RplBasinIn> bs = {
            basin_in("A", 8, {-18, 8, -10}, {-2, 12, 10}, 4500, true),
            basin_in("B", 6, {0, 6, -10}, {7, 9, 10}, 0, true)};
        std::vector<RplOpeningIn> os = {
            opening("MA", "A", {0.05, 10.02, 0}, {2, 0, 0}, 10.0),
            opening("MX", "A", {0.05, 10.02, 3}, {0, 0, 0}, 10.0),   // invalid direction
            opening("MY", "Z", {0, 0, 0}, {1, 0, 0}, 0),              // unknown source
            opening("MR", "A", {0.05, 10.02, -3}, {1, 0, 0}, 10.0)};  // RPL already resolved
        os[3].has_live_receiver = true;
        const BridgeReport r = load_rpl(g, bs, os);
        CHECK(r.basins == 2 && r.mouths == 1 && r.skipped_invalid == 2 && r.skipped_resolved == 1);
        for (int i = 0; i < 400; ++i) {
            g.step(0.05);
            CHECK(g.audit().exact());
        }
        const Link* l = g.link_for_mouth("MA");
        CHECK(l && l->receiver == "B" && !l->sink);
        CHECK(g.basin("B").total() > 0);
        std::cout << "bridge: link MA->" << l->receiver << " transit=" << l->transit_s
                  << " queries=" << g.sdf_queries() << " B=" << g.basin("B").total() << "\n";
    }
    // 2. Control: same data without the exact test falls back to the wrong box and
    //    cannot resolve B (proves the injected test is what is used).
    {
        Graph g(terrain(), gp, nullptr);
        std::vector<RplBasinIn> bs = {
            basin_in("A", 8, {-18, 8, -10}, {-2, 12, 10}, 4500, false),
            basin_in("B", 6, {0, 6, -10}, {7, 9, 10}, 0, false)};
        load_rpl(g, bs, {opening("MA", "A", {0.05, 10.02, 0}, {1, 0, 0}, 10.0)});
        for (int i = 0; i < 400; ++i) g.step(0.05);
        const Link* l = g.link_for_mouth("MA");
        CHECK(!l || l->receiver != "B");
    }
    // 3. Domain test must not make the source its own receiver.
    {
        Graph g(terrain(), gp, nullptr);
        std::vector<RplBasinIn> bs = {basin_in("A", 8, {-18, 8, -10}, {20, 12, 10}, 4500, true)};
        load_rpl(g, bs, {opening("MA", "A", {0.05, 10.02, 0}, {1, 0, 0}, 10.0)});
        for (int i = 0; i < 400; ++i) g.step(0.05);
        const Link* l = g.link_for_mouth("MA");
        CHECK(!l || l->receiver != "A");
    }
    // 4. RPL-parity orifice law: Q = min(max_lps, coef*A*sqrt(2 g h)); weir law kept as default.
    {
        Mouth w;
        w.weir_width_m = 0.75;
        CHECK(std::abs(w.law_lps(0.165) - 1000.0 * 1.7 * 0.75 * std::pow(0.165, 1.5)) < 1e-9);
        Mouth o;
        o.orifice = true;
        o.area_m2 = 0.358;
        o.coefficient = 0.62;
        const double expect = 1000.0 * 0.62 * 0.358 * std::sqrt(2.0 * 9.81 * 0.165);
        CHECK(std::abs(o.law_lps(0.165) - expect) < 1e-9);
        CHECK(expect > 395.0 && expect < 405.0);
        o.max_lps = 100.0;
        CHECK(o.law_lps(0.165) == 100.0);
        CHECK(o.law_lps(0.0) == 0.0 && o.law_lps(-1.0) == 0.0);
        // The bridge copies the RPL law parameters onto the mouth.
        Graph g(terrain(), gp, nullptr);
        std::vector<RplBasinIn> bs = {basin_in("A", 8, {-18, 8, -10}, {-2, 12, 10}, 4500, true),
                                      basin_in("B", 6, {0, 6, -10}, {7, 9, 10}, 0, true)};
        RplOpeningIn oi = opening("MA", "A", {0.05, 10.02, 0}, {2, 0, 0}, 10.0);
        oi.orifice = true;
        oi.area_m2 = 0.358;
        oi.max_lps = 1400.0;
        load_rpl(g, bs, {oi});
        for (int i = 0; i < 400; ++i) {
            g.step(0.05);
            CHECK(g.audit().exact());
        }
        const Link* l = g.link_for_mouth("MA");
        CHECK(l && l->receiver == "B" && l->debited > 0);
    }
    std::cout << "SCOUT2_BRIDGE_CORE_PASS\n";
}
