// SCOUT1 phase 1 focal Core test: SdfAuthority-style terrain adapter.
// Fake authority with the same contract as sandbox::fluids::SdfAuthority:
// false = UNKNOWN (never air), revision-pinned, any non-finite value is UNKNOWN.
// Not an integration proof: no Godot, no Voxel Tools.
#include "fluids/scout_terrain_adapter.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <set>
using namespace sandbox::scout;

#define CHECK(c)                                                                  \
    do {                                                                          \
        if (!(c)) {                                                               \
            std::cerr << "CHECK FAILED line " << __LINE__ << ": " #c << "\n";     \
            std::exit(1);                                                         \
        }                                                                         \
    } while (0)

struct Pt { double x, y, z; };
struct Box { Vec3 lo, hi; };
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
// Upper terrace (top y=10, x<=0) and a flat ground (top y=0, x>=0).
static double analytic_sdf(Vec3 p) {
    return std::min(sd_box(p, Box{{-20, 0, -10}, {0, 10, 10}}),
                    sd_box(p, Box{{0, -5, -10}, {60, 0, 10}}));
}
struct FakeAuthority {
    std::uint64_t revision = 7;
    std::vector<Box> unknown;
    std::vector<Box> nan_region;
    std::size_t calls = 0;
    bool sample(Pt p, std::uint64_t rev, double& out) {
        ++calls;
        if (rev != revision) return false;
        const Vec3 q{p.x, p.y, p.z};
        for (const Box& b : unknown)
            if (inside(q, b)) return false;
        for (const Box& b : nan_region)
            if (inside(q, b)) {
                out = std::nan("");
                return true;
            }
        out = analytic_sdf(q);
        return true;
    }
};
using Adapter = BasicAuthorityTerrain<FakeAuthority, Pt>;

static bool same_path(const ScoutResult& a, const ScoutResult& b) {
    if (a.polyline.size() != b.polyline.size() || a.state != b.state) return false;
    for (std::size_t i = 0; i < a.polyline.size(); ++i)
        if (a.polyline[i].x != b.polyline[i].x || a.polyline[i].y != b.polyline[i].y ||
            a.polyline[i].z != b.polyline[i].z)
            return false;
    return a.length_m == b.length_m && a.transit_s == b.transit_s && a.blocks == b.blocks;
}
static ScoutResult run_scout(const TerrainView& t, Vec3 start, double v0) {
    Scout s(start, {1, 0, 0}, v0);
    const ReceiverQuery none = [](Vec3) -> std::optional<Hit> { return std::nullopt; };
    int guard = 0;
    while (s.result().state == ScoutState::Running && ++guard < 100000) s.advance(t, none, 100000);
    return s.result();
}
static Basin basin(const Id& id, double floor_y, Vec3 dmin, Vec3 dmax, Litres l) {
    Basin b;
    b.id = id;
    b.capacity = Capacity({{0, 0}, {1, 2000}, {2, 4000}, {3, 6000}});
    b.floor_y_m = floor_y;
    b.dmin = dmin;
    b.dmax = dmax;
    b.litres = l;
    return b;
}
static Mouth mouth_a() {
    Mouth m;
    m.id = "MA";
    m.basin = "A";
    m.position = {0.05, 10.02, 0};
    m.outward = {1, 0, 0};
    m.sill_head_m = 2.0;
    return m;
}
static BasinFactory pit_factory() {
    return [](Vec3) -> std::optional<Certified> {
        return Certified{basin("B", 0, {0, 0, -10}, {30, 2, 10}, 0), {}};
    };
}

int main() {
    // 1. Contract: unbound, matching revision, stale revision, non-finite in/out.
    {
        FakeAuthority auth;
        Adapter a;
        CHECK(!a.sample({1, 5, 0}).has_value() && a.forwarded() == 0 && a.unknown_answers() == 1);
        a.bind(&auth, 7);
        const auto v = a.sample({1, 5, 0});
        CHECK(v && *v == analytic_sdf({1, 5, 0}) && *v > 0);
        CHECK(a.sample({-5, 5, 0}).value() < 0);                 // inside the terrace
        CHECK(!a.sample({std::nan(""), 0, 0}).has_value());       // non-finite input
        CHECK(!a.sample({0, std::numeric_limits<double>::infinity(), 0}).has_value());
        const std::size_t forwarded = a.forwarded();
        CHECK(forwarded == 2);                                    // bad input never forwarded
        a.bind(&auth, 8);                                         // revision no longer matches
        CHECK(!a.sample({1, 5, 0}).has_value());
        a.bind(&auth, 7);
        auth.nan_region = {{{0, 3, -1}, {3, 4, 1}}};
        CHECK(!a.sample({1, 3.5, 0}).has_value());                // NaN output is UNKNOWN, not air
        auth.nan_region.clear();
        a.unbind();
        CHECK(!a.sample({1, 5, 0}).has_value());
    }
    // 2. Tile keys: same tile same key, neighbour differs, negatives floor, all unique.
    {
        CHECK(tile_key_of({0.1, 0.1, 0.1}) == tile_key_of({7.9, 7.9, 7.9}));
        CHECK(tile_key_of({7.9, 1, 1}) != tile_key_of({8.0, 1, 1}));
        CHECK(tile_key_of({-0.1, 1, 1}) != tile_key_of({0.1, 1, 1}));
        CHECK(tile_key_of({-0.1, 1, 1}) == tile_key_of({-7.9, 1, 1}));
        CHECK(tile_key_of({-8.1, 1, 1}) != tile_key_of({-7.9, 1, 1}));
        std::set<std::uint64_t> keys;
        for (int x = -3; x <= 3; ++x)
            for (int y = -3; y <= 3; ++y)
                for (int z = -3; z <= 3; ++z) keys.insert(pack_tile_key(x, y, z));
        CHECK(keys.size() == 343);
        CHECK(tile_key_of({4000.5, -1200.2, 9000.9}) != tile_key_of({4000.5, -1200.2, 8990.9}));
    }
    // 3. Edit keys include the neighbour across the 1-voxel halo, and nothing else.
    {
        auto keys = tile_keys_for_edit({7.5, 3, 3}, {7.6, 4, 4});
        CHECK(keys.size() == 2);
        CHECK(std::set<std::uint64_t>(keys.begin(), keys.end()).count(tile_key_of({1, 3, 3})) == 1);
        CHECK(std::set<std::uint64_t>(keys.begin(), keys.end()).count(tile_key_of({9, 3, 3})) == 1);
        CHECK(tile_keys_for_edit({3, 3, 3}, {4, 4, 4}).size() == 1);
        keys = tile_keys_for_edit({-0.5, 3, 3}, {-0.4, 4, 4});
        const std::set<std::uint64_t> s(keys.begin(), keys.end());
        CHECK(s.size() == 2 && s.count(tile_key_of({-1, 3, 3})) == 1 && s.count(tile_key_of({1, 3, 3})) == 1);
        CHECK(tile_keys_for_edit({3, 3, 3}, {4, 4, 4}, 0).size() == 1);
        // A voxel edit at v changes samples with floor(p) in [v-1, v]: the margin must cover it.
        const auto edit = tile_keys_for_edit({8, 3, 3}, {8, 3, 3});
        const std::set<std::uint64_t> e(edit.begin(), edit.end());
        CHECK(e.count(tile_key_of({7.5, 3, 3})) == 1 && e.count(tile_key_of({8.5, 3, 3})) == 1);
    }
    // 4. The scout gives the same path through the adapter as through a direct view.
    {
        FakeAuthority auth;
        Adapter a;
        a.bind(&auth, 7);
        const TerrainView direct{[](Vec3 p) { return std::optional<double>(analytic_sdf(p)); },
                                 [](Vec3 p) { return tile_key_of(p); }};
        const ScoutResult via = run_scout(a.view(), {0.05, 10.02, 0}, 2.0);
        const ScoutResult ref = run_scout(direct, {0.05, 10.02, 0}, 2.0);
        CHECK(via.state == ScoutState::Pit && same_path(via, ref));
        CHECK(a.forwarded() == via.sdf_queries && a.unknown_answers() == 0);
        // End-to-end edit detection: an edit at the landing point touches the path blocks,
        // a far edit does not.
        const Vec3 land = via.polyline[via.polyline.size() / 2];
        const auto near_keys = tile_keys_for_edit(land, land);
        bool near_hit = false, far_hit = false;
        for (const auto k : near_keys) near_hit = near_hit || via.blocks.count(k) != 0;
        for (const auto k : tile_keys_for_edit({500, 0, 500}, {501, 1, 501}))
            far_hit = far_hit || via.blocks.count(k) != 0;
        CHECK(near_hit && !far_hit);
    }
    // 5. Graph over the adapter: UNKNOWN pauses without debit and resumes on the event;
    //    a stale revision is UNKNOWN too and resumes after rebinding the new revision.
    {
        const auto run = [](bool stale_revision) {
            FakeAuthority auth;
            Adapter terrain;
            terrain.bind(&auth, 7);
            Box region{{0.1, 3, -1}, {2.0, 6, 1}};
            if (stale_revision) auth.revision = 8;  // world moved on, binding still says 7
            else auth.unknown = {region};
            Graph g(terrain.view(), GraphParams{}, pit_factory());
            g.add_basin(basin("A", 8, {-18, 8, -10}, {-2, 12, 10}, 4000));
            g.add_mouth(mouth_a());
            g.add_sink(Sink{"OCEAN", {60, -5, -10}, {80, 0, 10}, 0});
            g.inject("A", 10);
            const Litres before = g.basin("A").total();
            for (int i = 0; i < 40; ++i) {
                g.step(0.05);
                CHECK(g.audit().exact());
            }
            CHECK(g.pending_scouts() == 1 && g.link_for_mouth("MA") == nullptr);
            CHECK(g.basin("A").total() == before);  // nothing debited while the path is unknown
            if (stale_revision) {
                terrain.bind(&auth, 8);
                g.on_region_known(tile_keys_for_edit({-30, -10, -15}, {70, 20, 15}, 0));
            } else {
                auth.unknown.clear();
                g.on_region_known(tile_keys_for_edit(region.lo, region.hi, 0));
            }
            for (int i = 0; i < 40; ++i) {
                g.step(0.05);
                CHECK(g.audit().exact());
            }
            const Link* l = g.link_for_mouth("MA");
            CHECK(l && l->state == LinkState::Active && l->receiver == "B" && g.has_basin("B"));
            CHECK(terrain.unknown_answers() > 0);
        };
        run(false);
        run(true);
    }
    std::cout << "SCOUT1_ADAPTER_CORE_PASS\n";
    return 0;
}
