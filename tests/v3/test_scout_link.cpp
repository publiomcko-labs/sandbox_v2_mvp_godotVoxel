// SCOUT0 focal Core test: gravitational scout, basin-owned water, transfer
// links and integer-litre transit queue, on analytic SDF fixtures.
// Prototype for docs/V3_4_DFL_SCOUT_TRANSFER_PROPOSAL.md; not an integration proof.
#include "fluids/scout_link.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
using namespace sandbox::scout;

#define CHECK(c)                                                                  \
    do {                                                                          \
        if (!(c)) {                                                               \
            std::cerr << "CHECK FAILED line " << __LINE__ << ": " #c << "\n";     \
            std::exit(1);                                                         \
        }                                                                         \
    } while (0)

// ---------------------------------------------------------------- fixtures
struct Box { Vec3 lo, hi; };
struct Ramp { double x0, x1, y0, slope, zlo, zhi; };  // solid below y0-slope*(x-x0)

static double sd_box(Vec3 p, const Box& b) {
    const Vec3 c = (b.lo + b.hi) * 0.5, h = (b.hi - b.lo) * 0.5;
    const double qx = std::abs(p.x - c.x) - h.x, qy = std::abs(p.y - c.y) - h.y,
                 qz = std::abs(p.z - c.z) - h.z;
    const double ox = std::max(qx, 0.0), oy = std::max(qy, 0.0), oz = std::max(qz, 0.0);
    return std::sqrt(ox * ox + oy * oy + oz * oz) + std::min(std::max(qx, std::max(qy, qz)), 0.0);
}
static bool inside(Vec3 p, const Box& b) {
    return p.x >= b.lo.x && p.x <= b.hi.x && p.y >= b.lo.y && p.y <= b.hi.y &&
           p.z >= b.lo.z && p.z <= b.hi.z;
}
struct World {
    std::vector<Box> solids, unknown;
    std::vector<Ramp> ramps;
    std::optional<double> sdf(Vec3 p) const {
        for (const Box& u : unknown)
            if (inside(p, u)) return std::nullopt;
        double d = inf;
        for (const Box& b : solids) d = std::min(d, sd_box(p, b));
        for (const Ramp& r : ramps) {
            const double plane = (p.y - (r.y0 - r.slope * (p.x - r.x0))) / std::sqrt(1 + r.slope * r.slope);
            d = std::min(d, std::max(plane, sd_box(p, Box{{r.x0, -100, r.zlo}, {r.x1, 100, r.zhi}})));
        }
        return d;
    }
    static std::uint64_t key(Vec3 p) {
        const auto c = [](double v) {
            return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::floor(v / 8.0)) + 1024);
        };
        return (c(p.x) << 40) | (c(p.y) << 20) | c(p.z);
    }
    static std::vector<std::uint64_t> keys_of(const Box& b) {
        std::vector<std::uint64_t> k;
        for (double x = b.lo.x; x <= b.hi.x + 8; x += 8)
            for (double y = b.lo.y; y <= b.hi.y + 8; y += 8)
                for (double z = b.lo.z; z <= b.hi.z + 8; z += 8)
                    k.push_back(key({std::min(x, b.hi.x), std::min(y, b.hi.y), std::min(z, b.hi.z)}));
        return k;
    }
};
static TerrainView view(const World& w) {
    return {[&w](Vec3 p) { return w.sdf(p); }, [](Vec3 p) { return World::key(p); }};
}
// Three terraces: upper (top y=10), middle pit (floor y=6, lip y=7.5 at x=8),
// lower pit (floor y=2, lip y=3.5 at x=30) and an ocean to the east.
static World cascade_world() {
    World w;
    w.solids = {{{-20, 0, -10}, {0, 10, 10}},  {{0, 0, -10}, {8, 6, 10}},
                {{7, 6, -10}, {8, 7.5, 10}},   {{8, 0, -10}, {30, 2, 10}},
                {{29, 2, -10}, {30, 3.5, 10}}, {{30, -10, -10}, {60, -3, 10}}};
    return w;
}
static Basin make_basin(const Id& id, double floor_y, Vec3 dmin, Vec3 dmax, Litres l = 0) {
    Basin b;
    b.id = id;
    b.capacity = Capacity({{0, 0}, {0.5, 500}, {1.0, 1000}, {1.5, 1500}});
    b.floor_y_m = floor_y;
    b.dmin = dmin;
    b.dmax = dmax;
    b.litres = l;
    return b;
}
static Basin lake_a(Litres l) {
    Basin b = make_basin("A", 8, {-18, 8, -10}, {-2, 12, 10}, l);
    b.capacity = Capacity({{0, 0}, {1, 2000}, {2, 4000}, {3, 6000}});
    return b;
}
static Mouth mouth(const Id& id, const Id& basin, Vec3 pos, double sill) {
    Mouth m;
    m.id = id;
    m.basin = basin;
    m.position = pos;
    m.outward = {1, 0, 0};
    m.sill_head_m = sill;
    return m;
}
static BasinFactory cascade_factory() {
    return [](Vec3 end) -> std::optional<Certified> {
        if (end.x < 8) return Certified{make_basin("B", 6, {0, 6, -10}, {7, 9, 10}),
                                        {mouth("MB", "B", {8.05, 7.52, 0}, 1.5)}};
        if (end.x < 29) return Certified{make_basin("C", 2, {8, 2, -10}, {29, 5, 10}),
                                         {mouth("MC", "C", {30.05, 3.52, 0}, 1.5)}};
        return std::nullopt;
    };
}
static Sink ocean() { return Sink{"OCEAN", {30, -3, -10}, {60, 0, 10}, 0}; }
static void build_cascade(Graph& g, Litres a0) {
    g.add_basin(lake_a(a0));
    g.add_mouth(mouth("MA", "A", {0.05, 10.02, 0}, 2.0));
    g.add_sink(ocean());
}
static ReceiverQuery no_receivers() {
    return [](Vec3) -> std::optional<Hit> { return std::nullopt; };
}
static ScoutResult run_scout(const World& w, Vec3 start, double v0, const ReceiverQuery& rq,
                             std::size_t chunk = 100000) {
    Scout s(start, {1, 0, 0}, v0);
    const TerrainView t = view(w);
    int guard = 0;
    while (s.result().state == ScoutState::Running && ++guard < 100000) s.advance(t, rq, chunk);
    return s.result();
}
static bool same_path(const ScoutResult& a, const ScoutResult& b) {
    if (a.polyline.size() != b.polyline.size() || a.state != b.state) return false;
    for (std::size_t i = 0; i < a.polyline.size(); ++i)
        if (a.polyline[i].x != b.polyline[i].x || a.polyline[i].y != b.polyline[i].y ||
            a.polyline[i].z != b.polyline[i].z)
            return false;
    return a.length_m == b.length_m && a.transit_s == b.transit_s;
}

int main() {
    // 1. Fall from the upper lip to the middle floor: analytic landing point.
    {
        const World w = cascade_world();
        const double v0 = 0.97 * std::sqrt(2 * g_mps2 * 0.3);
        const ScoutResult r = run_scout(w, {0.05, 10.02, 0}, v0, no_receivers());
        CHECK(r.state == ScoutState::Pit);
        const double t_fall = std::sqrt(2 * 4.02 / g_mps2), x_land = 0.05 + v0 * t_fall;
        double first_x = -1;
        for (const Vec3& p : r.polyline)
            if (p.y <= 6.06) { first_x = p.x; break; }
        CHECK(first_x > x_land - 0.3 && first_x < x_land + 0.3);
        CHECK(std::abs(r.end.y - 6.0) < 0.1 && r.end.x >= first_x && r.end.x < 7.0);
        for (std::size_t i = 1; i < r.polyline.size(); ++i) CHECK(r.polyline[i].y <= r.polyline[i - 1].y + 1e-9);
        CHECK(r.sdf_queries < 1500 && r.length_m > 4.0 && r.length_m < 12.0);
        CHECK(r.transit_s > t_fall * 0.95 && r.transit_s < 5.0);
        std::cout << "fall: end=(" << r.end.x << "," << r.end.y << ") queries=" << r.sdf_queries
                  << " steps=" << r.steps << "\n";
    }
    // 2. Determinism, and independence from the per-call step budget.
    {
        const World w = cascade_world();
        const ScoutResult a = run_scout(w, {0.05, 10.02, 0}, 2.0, no_receivers());
        const ScoutResult b = run_scout(w, {0.05, 10.02, 0}, 2.0, no_receivers());
        const ScoutResult c = run_scout(w, {0.05, 10.02, 0}, 2.0, no_receivers(), 7);
        CHECK(same_path(a, b) && same_path(a, c) && a.sdf_queries == b.sdf_queries);
    }
    // 3. Entering a known water body ends the scout with that receiver.
    {
        const World w = cascade_world();
        const ReceiverQuery rq = [](Vec3 p) -> std::optional<Hit> {
            if (p.x >= 0 && p.x <= 7 && p.y >= 6 && p.y <= 6.8) return Hit{"B", false};
            return std::nullopt;
        };
        const ScoutResult r = run_scout(w, {0.05, 10.02, 0}, 2.0, rq);
        CHECK(r.state == ScoutState::Receiver && r.receiver == "B" && r.end.y <= 6.8);
        const ReceiverQuery ocean_q = [](Vec3 p) -> std::optional<Hit> {
            if (p.y <= 0 && p.x > 30) return Hit{"OCEAN", true};
            return std::nullopt;
        };
        World w2 = cascade_world();
        const ScoutResult s = run_scout(w2, {30.05, 3.52, 0}, 0.4, ocean_q);
        CHECK(s.state == ScoutState::Sink && s.receiver == "OCEAN");
    }
    // 4. UNKNOWN terrain pauses the scout without debit; resuming reproduces the full path.
    {
        World w = cascade_world();
        const ScoutResult full = run_scout(w, {0.05, 10.02, 0}, 2.0, no_receivers());
        w.unknown = {{{1.0, 5.0, -10}, {6.0, 9.0, 10}}};
        Scout s({0.05, 10.02, 0}, {1, 0, 0}, 2.0);
        const TerrainView t = view(w);
        CHECK(s.advance(t, no_receivers(), 100000) == ScoutState::PendingUnknown);
        const std::uint64_t k = s.result().unknown_key;
        CHECK(s.advance(t, no_receivers(), 100000) == ScoutState::PendingUnknown);  // still unknown
        CHECK(k == s.result().unknown_key);
        w.unknown.clear();
        CHECK(s.advance(t, no_receivers(), 100000) == ScoutState::Pit);
        CHECK(same_path(full, s.result()));
    }
    // 5. A mouth inside solid terrain is closed, not invented.
    {
        World w = cascade_world();
        w.solids.push_back({{0, 10, -10}, {0.3, 12, 10}});
        const ScoutResult r = run_scout(w, {0.05, 10.02, 0}, 2.0, no_receivers());
        CHECK(r.state == ScoutState::ClosedMouth && r.length_m == 0);
    }
    // 6. Channel width is measured along a ramp: 0.5 m walls vs open ground.
    {
        const auto ramp_world = [](bool walls) {
            World w;
            w.ramps = {{0, 40, 8, 0.2, -5, 5}};
            if (walls) w.solids = {{{0, 0, 0.25}, {40, 20, 2}}, {{0, 0, -2}, {40, 20, -0.25}}};
            return w;
        };
        const ReceiverQuery sea = [](Vec3 p) -> std::optional<Hit> {
            if (p.x >= 40 && p.y <= 0) return Hit{"OCEAN", true};
            return std::nullopt;
        };
        const World narrow = ramp_world(true), wide = ramp_world(false);
        const ScoutResult n = run_scout(narrow, {0.05, 8.05, 0}, 0.5, sea);
        const ScoutResult o = run_scout(wide, {0.05, 8.05, 0}, 0.5, sea);
        CHECK(n.state == ScoutState::Sink && o.state == ScoutState::Sink);
        CHECK(n.min_width_m > 0.45 && n.min_width_m < 0.56);
        CHECK(o.min_width_m > 5.9);
        const double slope_len = 40.0 * std::sqrt(1 + 0.04);
        CHECK(n.length_m > slope_len * 0.97 && n.length_m < slope_len * 1.08);
        std::cout << "ramp: width=" << n.min_width_m << " len=" << n.length_m
                  << " queries=" << n.sdf_queries << " transit=" << n.transit_s << "\n";
    }
    // 7. Cascade A -> B(pit) -> C(pit) -> ocean: exact ledger, no debit before a link,
    //    new basins from pits, zero terrain work at rest.
    {
        const World w = cascade_world();
        GraphParams gp;
        Graph g(view(w), gp, cascade_factory());
        build_cascade(g, 4000);  // exactly at the sill volume (2 m = 4000 L)
        const double dt = 0.05;
        std::size_t rest_start = 0, steps = 0, queries_at_rest_start = 0;
        for (; steps < 2000; ++steps) {
            if (g.now() < 40.0) g.inject("A", 10);  // 200 L/s
            g.step(dt);
            CHECK(g.audit().exact());
            if (steps == 1600) {
                rest_start = steps;
                queries_at_rest_start = g.sdf_queries();
            }
        }
        CHECK(rest_start == 1600 && g.pending_scouts() == 0);
        CHECK(g.sdf_queries() == queries_at_rest_start);  // no terrain work at rest
        CHECK(g.has_basin("B") && g.has_basin("C"));
        CHECK(g.sink("OCEAN").received > 3000);
        CHECK(g.basin("B").head() <= g.basin("B").max_head_m() + 0.4);
        const Ledger a = g.audit();
        std::cout << "cascade: queries=" << g.sdf_queries() << " scout_steps=" << g.scout_steps()
                  << " ocean=" << g.sink("OCEAN").received << " A=" << g.basin("A").total()
                  << " B=" << g.basin("B").total() << " C=" << g.basin("C").total()
                  << " transit=" << a.in_transit << " injected=" << a.injected << "\n";
        CHECK(g.sdf_queries() < 20000);
    }
    // 8. With a small scout budget the link is pending: water is kept, never debited.
    {
        const World w = cascade_world();
        GraphParams gp;
        gp.scout_budget_steps = 8;
        Graph g(view(w), gp, cascade_factory());
        build_cascade(g, 4500);
        bool saw_pending = false;
        Litres before = g.basin("A").total();
        for (int i = 0; i < 400 && !g.link_for_mouth("MA"); ++i) {
            g.step(0.05);
            CHECK(g.audit().exact());
            if (g.pending_scouts() > 0 && !g.link_for_mouth("MA")) {
                saw_pending = true;
                CHECK(g.basin("A").total() == before);  // no debit while pending
            }
        }
        CHECK(saw_pending && g.link_for_mouth("MA") != nullptr);
    }
    // 9. Edits: unrelated edit does nothing; an edit on the path re-scouts while
    //    in-flight litres still land; a closing edit keeps all water in the basin.
    {
        World w = cascade_world();
        GraphParams gp;
        Graph g(view(w), gp, cascade_factory());
        build_cascade(g, 4000);
        for (int i = 0; i < 1200 && !(g.has_basin("B") && g.basin("B").head() > 0.5); ++i) {
            g.inject("A", 10);
            g.step(0.05);
        }
        CHECK(g.has_basin("B") && g.basin("B").head() > 0.5);
        const Link* before = g.link_for_mouth("MA");
        CHECK(before != nullptr && before->state == LinkState::Active);
        const Id old_id = before->id;
        const double old_len = before->path.length_m;
        const std::size_t q0 = g.sdf_queries();
        // unrelated edit far from the path
        const Box far{{50, 0, 5}, {52, 1, 6}};
        w.solids.push_back(far);
        g.on_terrain_edit(World::keys_of(far));
        g.step(0.05);
        CHECK(g.link_for_mouth("MA") && g.link_for_mouth("MA")->id == old_id && g.sdf_queries() == q0);
        // edit under the landing point: a bump, path becomes shorter but still lands in B
        const Box bump{{2.0, 6.0, -10}, {3.0, 6.3, 10}};
        w.solids.push_back(bump);
        g.on_terrain_edit(World::keys_of(bump));
        bool draining = false;
        for (const auto& [id, l] : g.links())
            if (l.state == LinkState::Draining) draining = true;
        CHECK(draining && g.link_for_mouth("MA") == nullptr);
        for (int i = 0; i < 40; ++i) {
            g.inject("A", 10);
            g.step(0.05);
            CHECK(g.audit().exact());
        }
        const Link* after = g.link_for_mouth("MA");
        CHECK(after && after->id != old_id && after->state == LinkState::Active && after->receiver == "B");
        CHECK(after->path.length_m < old_len);
        // closing edit: a wall on the lip
        const Box wall{{0, 10, -10}, {0.3, 12, 10}};
        w.solids.push_back(wall);
        g.on_terrain_edit(World::keys_of(wall));
        for (int i = 0; i < 4000; ++i) {
            g.inject("A", 10);
            g.step(0.05);
            CHECK(g.audit().exact());
        }
        const Link* closed = g.link_for_mouth("MA");
        CHECK(closed && closed->state == LinkState::Closed);
        const Basin& a = g.basin("A");
        CHECK(a.excess > 0 && a.head() > a.max_head_m());  // nothing discarded at capacity
        for (const auto& [id, l] : g.links())
            if (l.mouth == "MA") CHECK(l.queue.empty() || l.state == LinkState::Draining);
    }
    // 10. The narrow channel limits the transfer rate; the excess stays in the source.
    {
        const auto run = [](bool walls, Litres& debited, double& channel_cap) {
            World w;
            w.ramps = {{0, 40, 8, 0.2, -5, 5}};
            if (walls) w.solids = {{{0, 0, 0.25}, {40, 20, 2}}, {{0, 0, -2}, {40, 20, -0.25}}};
            Basin s;
            s.id = "S";
            s.capacity = Capacity({{0, 0}, {1, 2000}, {2, 4000}, {3, 6000}});
            s.floor_y_m = 6;
            s.litres = 5000;
            GraphParams gp;
            Graph g(view(w), gp, nullptr);
            g.add_basin(s);
            g.add_mouth(mouth("MS", "S", {0.05, 8.05, 0}, 2.0));
            Sink sea{"SEA", {40, -3, -10}, {70, 0, 10}, 0};
            g.add_sink(sea);
            for (int i = 0; i < 200; ++i) {
                g.step(0.05);
                CHECK(g.audit().exact());
            }
            const Link* l = g.link_for_mouth("MS");
            CHECK(l && l->state == LinkState::Active);
            debited = l->debited;
            channel_cap = l->channel_cap_lps;
        };
        Litres dn = 0, dw = 0;
        double cn = 0, cw = 0;
        run(true, dn, cn);
        run(false, dw, cw);
        const double expect_cap = 1000.0 * 1.7 * 0.5 * std::pow(0.15, 1.5);
        CHECK(cn > expect_cap * 0.9 && cn < expect_cap * 1.15);
        CHECK(static_cast<double>(dn) <= cn * 10.0 + 1.0);  // 10 s simulated
        std::cout << "channel: narrow cap=" << cn << " debited=" << dn << " wide cap=" << cw
                  << " wide debited=" << dw << "\n";
        // Wide is bounded by the ~1000 L above the sill, narrow by its channel cap.
        CHECK(dw > dn * 3 / 2 && dw <= 1000);
    }
    // 11. Receiver rises to the source sill: flow stops hydraulically, merge is flagged,
    //     nothing is discarded even above the certified capacity.
    {
        World w;
        Basin s;
        s.id = "S";
        s.capacity = Capacity({{0, 0}, {1, 1000}, {2, 2000}});
        s.floor_y_m = 0;
        s.litres = 2000;  // certified maximum
        s.excess = 1000;  // water above it, held as PENDING_EXTENSION
        Basin r;
        r.id = "R";
        r.capacity = Capacity({{0, 0}, {0.5, 100}, {1.0, 200}});
        r.floor_y_m = 0.5;
        GraphParams gp;
        gp.inflight_backpressure = true;  // this case is about transit overshoot
        Graph g(view(w), gp, nullptr);
        g.add_basin(s);
        g.add_basin(r);
        g.add_mouth(mouth("M", "S", {0, 1.0, 0}, 1.0));
        g.connect("M", "R", false, 0.5, inf);
        CHECK(g.basin("S").excess == 1000);
        bool flagged = false;
        for (int i = 0; i < 12000; ++i) {
            g.step(0.05);
            CHECK(g.audit().exact());
            flagged = flagged || g.link_for_mouth("M")->merge_candidate;
            // Back-pressure uses in-flight litres, so the 0.5 s transit never overshoots.
            CHECK(g.basin("R").surface_y() <= g.basin("S").surface_y() + 0.05);
        }
        CHECK(flagged);
        // Analytic equilibrium: V_S = 1000 s, V_R = 1000 s - 1300, total 3000 -> s = 2.15 m.
        CHECK(std::abs(g.basin("S").surface_y() - 2.15) < 0.02);
        CHECK(std::abs(g.basin("R").surface_y() - 2.15) < 0.02);
        CHECK(g.basin("R").excess > 0);
    }
    // 12. Terminal sink: a full basin with a virtual weir mouth at its full level, linked to an
    // unbounded sink, converges where Q_law(h) = inflow; the ledger stays exact.
    {
        World w;
        Basin s;
        s.id = "S";
        s.capacity = Capacity({{0, 0}, {1, 2000}, {2, 4000}, {3, 6000}});
        s.floor_y_m = 6;
        s.litres = 6000;
        s.top_area_m2 = 100;  // wide lake: injection sawtooth stays far below the tolerance
        GraphParams gp;
        Graph g(view(w), gp, nullptr);
        g.add_basin(s);
        Mouth m;
        m.id = "OUT";
        m.basin = "S";
        m.sill_head_m = g.basin("S").max_head_m();
        m.weir_width_m = 0.75;
        g.add_mouth(m);
        g.add_sink(Sink{"SEA", {0, 0, 0}, {1, 1, 1}, 0});
        g.connect("OUT", "SEA", true, 5.0, inf);
        double carry = 0;
        for (int i = 0; i < 6000; ++i) {  // 600 s at 400 L/s
            carry += 400.0 * 0.1;
            const Litres whole = static_cast<Litres>(std::floor(carry));
            carry -= static_cast<double>(whole);
            if (whole > 0) g.inject("S", whole);
            g.step(0.1);
            CHECK(g.audit().exact());
        }
        const double h_eq = std::pow(400.0 / (1000.0 * 1.7 * 0.75), 2.0 / 3.0);
        const double h = g.basin("S").surface_y() - (6 + g.basin("S").max_head_m());
        CHECK(std::abs(h - h_eq) < 0.01);
        CHECK(g.sink("SEA").received > 150000);
        std::cout << "terminal sink: h=" << h << " h_eq=" << h_eq << " sink=" << g.sink("SEA").received
                  << "\n";
    }
    // 13. Three-basin chain A -> B -> C -> ocean under constant inflow: steady state.
    // Every mouth passes the inflow (weir law, no channel cap), levels settle at the analytic
    // head h_eq = (Q/(1000*cw*W))^(2/3) above each sill, the ledger stays exact.
    {
        const World w = cascade_world();
        GraphParams gp;
        gp.channel_cap_enabled = false;
        BasinFactory base = cascade_factory();
        BasinFactory wide = [base](Vec3 end) -> std::optional<Certified> {
            auto c = base(end);
            if (c) c->basin.top_area_m2 = 100;
            return c;
        };
        Graph g(view(w), gp, wide);
        Basin a = lake_a(6000);
        a.top_area_m2 = 100;
        g.add_basin(a);
        g.add_mouth(mouth("MA", "A", {0.05, 10.02, 0}, 2.0));
        g.add_sink(ocean());
        const double q = 400.0, dt = 0.1;
        double carry = 0;
        Litres sink_mark = 0;
        for (int i = 0; i < 12000; ++i) {  // 1200 s
            if (i == 9000) sink_mark = g.sink("OCEAN").received;
            carry += q * dt;
            const Litres whole = static_cast<Litres>(std::floor(carry));
            carry -= static_cast<double>(whole);
            if (whole > 0) g.inject("A", whole);
            g.step(dt);
            CHECK(g.audit().exact());
        }
        const double rate = static_cast<double>(g.sink("OCEAN").received - sink_mark) / 300.0;
        const double h_eq = std::pow(q / (1000.0 * 1.7 * 1.0), 2.0 / 3.0);
        CHECK(std::abs(rate - q) < 4.0);  // last 300 s: ocean receives the inflow (1 %)
        CHECK(std::abs(g.basin("A").surface_y() - (8 + 2.0 + h_eq)) < 0.05);  // A sits on the certified curve (2 m2): 0.02 m injection sawtooth
        CHECK(std::abs(g.basin("B").surface_y() - (6 + 1.5 + h_eq)) < 0.02);
        CHECK(std::abs(g.basin("C").surface_y() - (2 + 1.5 + h_eq)) < 0.02);
        std::cout << "chain steady: rate=" << rate << " yA=" << g.basin("A").surface_y()
                  << " yB=" << g.basin("B").surface_y() << " yC=" << g.basin("C").surface_y()
                  << " h_eq=" << h_eq << "\n";
    }
    // 14. An Unresolved link is re-scouted once the head above the sill has grown: a slow exit
    // falls at the foot of the wall (no basin certified there), a fast one clears it.
    {
        const World w = cascade_world();
        GraphParams gp;
        BasinFactory base = cascade_factory();
        BasinFactory far_only = [base](Vec3 end) -> std::optional<Certified> {
            if (end.x < 1.0) return std::nullopt;  // nothing certifiable at the foot of the wall
            return base(end);
        };
        Graph g(view(w), gp, far_only);
        g.add_basin(lake_a(4000));  // full to head 2.0 m = the sill
        g.add_mouth(mouth("MA", "A", {0.05, 10.02, 0}, 2.0));
        g.add_sink(ocean());
        g.inject("A", 1);  // head just above the sill: exit speed = min_exit (0.3 m/s)
        for (int i = 0; i < 100; ++i) g.step(0.05);
        const Link* l = g.link_for_mouth("MA");
        CHECK(l && l->state == LinkState::Unresolved);
        g.inject("A", 1000);  // head ~0.5 m above the sill
        for (int i = 0; i < 400; ++i) {
            g.step(0.05);
            CHECK(g.audit().exact());
        }
        l = g.link_for_mouth("MA");
        CHECK(l && l->state == LinkState::Active && l->receiver == "B");
        std::cout << "retry: unresolved -> Active receiver=" << l->receiver << "\n";
    }
    // 15. set_capacity keeps total litres and the ledger while re-splitting curve/excess.
    {
        World w;
        GraphParams gp;
        Graph g(view(w), gp, nullptr);
        Basin b = lake_a(6000);
        b.litres = 2000;
        g.add_basin(b);
        g.inject("A", 5000);  // 6000 on the curve, 1000 in excess
        CHECK(g.basin("A").litres == 6000 && g.basin("A").excess == 1000);
        g.set_capacity("A", Capacity({{0, 0}, {1, 2000}, {2, 4000}, {3, 6000}, {4, 8000}}));
        CHECK(g.basin("A").litres == 7000 && g.basin("A").excess == 0);
        g.set_capacity("A", Capacity({{0, 0}, {1, 2000}, {2, 4000}}));
        CHECK(g.basin("A").litres == 4000 && g.basin("A").excess == 3000);
        CHECK(g.audit().exact());
    }
    // 16. Fixed-head source (lake): constant surface, unlimited, drawn litres are external
    // injection. Lake -> pit -> sink reaches the analytic steady state with an exact ledger.
    {
        World w;
        GraphParams gp;
        gp.channel_cap_enabled = false;
        Graph g(view(w), gp, nullptr);
        Basin lake;
        lake.id = "LAKE";
        lake.fixed = true;
        lake.fixed_y_m = 10.0;
        g.add_basin(lake);
        Basin pit;
        pit.id = "PIT";
        pit.capacity = Capacity({{0, 0}, {1, 2000}, {2, 4000}, {3, 6000}});
        pit.floor_y_m = 2;
        pit.top_area_m2 = 100;
        g.add_basin(pit);
        Mouth in_m;
        in_m.id = "LAKE_OUT";
        in_m.basin = "LAKE";
        in_m.sill_head_m = 9.5;  // lake level 10.0: head 0.5 m over the sill
        in_m.weir_width_m = 1.0;
        g.add_mouth(in_m);
        g.connect("LAKE_OUT", "PIT", false, 2.0, inf);
        Mouth out_m;
        out_m.id = "PIT_OUT";
        out_m.basin = "PIT";
        out_m.sill_head_m = 3.0;  // pit full at 3 m
        out_m.weir_width_m = 1.0;
        g.add_mouth(out_m);
        g.add_sink(Sink{"SEA", {0, 0, 0}, {1, 1, 1}, 0});
        g.connect("PIT_OUT", "SEA", true, 2.0, inf);
        Litres mark = 0;
        for (int i = 0; i < 6000; ++i) {
            if (i == 4000) mark = g.sink("SEA").received;
            g.step(0.1);
            CHECK(g.audit().exact());
        }
        const double q = 1000.0 * 1.7 * 1.0 * std::pow(0.5 - 0.0, 1.5);  // pit is below the sill: free
        const double rate = static_cast<double>(g.sink("SEA").received - mark) / 200.0;
        CHECK(std::abs(rate - q) < 0.02 * q);
        const double h_eq = std::pow(q / (1000.0 * 1.7 * 1.0), 2.0 / 3.0);
        CHECK(std::abs(g.basin("PIT").surface_y() - (2 + 3.0 + h_eq)) < 0.05);
        std::cout << "fixed source: rate=" << rate << " q=" << q << " pitY=" << g.basin("PIT").surface_y() << "\n";
    }
    // 17. Lake (orifice-limited, 1242 L/s) -> small pit (top area 66 m2) -> overflow (0.75 m weir,
    // 30 s transit) -> big pit. The overflow rate must settle (no bang-bang from the in-flight
    // back-pressure) at the analytic head and the ledger stays exact.
    {
        World w;
        GraphParams gp;
        gp.channel_cap_enabled = false;
        Graph g(view(w), gp, nullptr);
        Basin lake;
        lake.id = "LAKE";
        lake.fixed = true;
        lake.fixed_y_m = 10.0;
        g.add_basin(lake);
        Basin pit;
        pit.id = "PIT";
        pit.capacity = Capacity({{0, 0}, {0.5, 40000}, {1, 80000}});
        pit.floor_y_m = 2;
        pit.top_area_m2 = 66;
        g.add_basin(pit);
        Basin big;
        big.id = "BIG";
        big.capacity = Capacity({{0, 0}, {1, 100000}, {2, 200000}, {3, 300000}});
        big.floor_y_m = -2;
        big.top_area_m2 = 200;
        g.add_basin(big);
        Mouth in_m;
        in_m.id = "LAKE_OUT";
        in_m.basin = "LAKE";
        in_m.sill_head_m = 7.0;
        in_m.weir_width_m = 1.0;
        in_m.max_lps = 1242.0;
        g.add_mouth(in_m);
        g.connect("LAKE_OUT", "PIT", false, 2.0, inf);
        Mouth out_m;
        out_m.id = "PIT_OUT";
        out_m.basin = "PIT";
        out_m.sill_head_m = 1.0;
        out_m.weir_width_m = 0.75;
        g.add_mouth(out_m);
        g.connect("PIT_OUT", "BIG", false, 30.0, inf);
        double rmin = 1e30, rmax = 0;
        for (int i = 0; i < 6000; ++i) {  // 600 s
            g.step(0.1);
            CHECK(g.audit().exact());
            if (i % 100 == 99) {
                const auto& l = g.links().at("L2");
                if (i >= 3000) {
                    rmin = std::min(rmin, l.rate_lps);
                    rmax = std::max(rmax, l.rate_lps);
                }
                if (i % 300 == 299)
                    std::cout << "t=" << (i + 1) * 0.1 << " rate=" << l.rate_lps << " pitY=" << g.basin("PIT").surface_y()
                              << " bigY=" << g.basin("BIG").surface_y() << " transit=" << l.queue.size() << "\n";
            }
        }
        std::cout << "overflow rate window [" << rmin << "," << rmax << "]\n";
        CHECK(rmax - rmin < 0.1 * 1242.0);
    }
    std::cout << "SCOUT0_CORE_PASS\n";
    return 0;
}
