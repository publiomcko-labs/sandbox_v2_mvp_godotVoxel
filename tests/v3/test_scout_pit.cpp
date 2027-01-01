#include "fluids/scout_pit.hpp"

#include <iostream>

using namespace sandbox::scout;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { ++failures; std::cout << "FAIL line " << __LINE__ << ": " #c "\n"; } } while (0)

// Pit x,z in (0,4) floor y=0; rim wall at x in [4,4.5] up to y=2; terrace beyond (floor y=0.5);
// everything else solid below y=3.
static std::optional<double> world(Vec3 p, bool with_terrace, bool unknown_zone) {
    if (unknown_zone && p.x > 1.9 && p.x < 2.6 && p.z > 1.9 && p.z < 2.6 && p.y > 1.4) return std::nullopt;
    const bool in_z = p.z > 0 && p.z < 4;
    double floor_y = 3.0;
    if (p.x > 0 && p.x < 4 && in_z) floor_y = 0.0;
    else if (p.x >= 4 && p.x <= 4.5 && in_z) floor_y = 2.0;
    else if (with_terrace && p.x > 4.5 && p.x < 10 && in_z) floor_y = 0.5;
    return p.y > floor_y ? 1.0 : -1.0;
}

int main() {
    {
        TerrainView t{[](Vec3 p) { return world(p, true, false); }, [](Vec3) { return std::uint64_t{0}; }};
        const PitExtension e = certify_pit(t, {{2.0, 1.0, 2.0}}, 1.0);
        CHECK(e.state == PitExtension::State::Spill);
        CHECK(std::abs(e.spill_y - 2.0) < 1e-9);
        CHECK(e.spill_dir.x > 0.5);
        CHECK(e.spill_at.x > 3.9 && e.spill_at.x < 5.1);
        // volume from level 1.0 to 2.0 over 4x4 m = 16 m3 = 16000 L
        CHECK(!e.knots.empty());
        CHECK(std::abs(e.knots.back().level_y - 2.0) < 1e-9);
        CHECK(std::abs(e.knots.back().extra_litres - 16000.0) < 1.0);
        CHECK(e.layer_cells.size() >= 2 && e.layer_cells[0].size() == 64);  // 4 m x 4 m at 0.5 m cells
        std::cout << "pit spill: y=" << e.spill_y << " at x=" << e.spill_at.x << " extra=" << e.knots.back().extra_litres
                  << " cells=" << e.cells << "\n";
    }
    {   // edit carve inside a certified body: the edit hands over its space, no flood
        const auto carved = [](Vec3 p) -> std::optional<double> {
            if (p.x > -1 && p.x <= 0 && p.z > 1 && p.z < 2 && p.y > 0.0 && p.y <= 1.0) return 1.0;  // a niche in the pit wall
            return world(p, true, false);
        };
        TerrainView before{[](Vec3 p) { return world(p, true, false); }, [](Vec3) { return std::uint64_t{0}; }};
        TerrainView after{carved, [](Vec3) { return std::uint64_t{0}; }};
        const PitExtension e0 = certify_basin(before, {{2.0, 0.25, 2.0}}, 0.5);
        CHECK(e0.state == PitExtension::State::Spill);
        const auto up = absorb_edit_boxes(after, e0, 0.5, {{{-1.0, 0.0, 1.0}, {0.0, 1.0, 2.0}}});
        CHECK(up.has_value());
        const PitExtension full = certify_basin(after, {{2.0, 0.25, 2.0}}, 0.5);
        if (up) {
            CHECK(up->knots.size() == full.knots.size());
            CHECK(!up->knots.empty() && !full.knots.empty());
            if (!up->knots.empty() && !full.knots.empty())
                CHECK(std::abs(up->knots.back().extra_litres - full.knots.back().extra_litres) < 1.0);
            CHECK(std::abs(up->spill_y - e0.spill_y) < 1e-9);
            std::cout << "absorb: " << e0.knots.back().extra_litres << " -> " << up->knots.back().extra_litres << " (full " << full.knots.back().extra_litres << ")\n";
        }
        // an edit that opens the wall to the outside is not an inner carve
        const auto opened = [](Vec3 p) -> std::optional<double> {
            if (p.x > -1 && p.x <= 0 && p.z > 1 && p.z < 2 && p.y > 0.0 && p.y <= 1.0) return 1.0;
            if (p.x > -3 && p.x <= -1 && p.z > 1 && p.z < 2 && p.y > 0.0 && p.y <= 1.0) return 1.0;  // tunnel beyond the box
            return world(p, true, false);
        };
        TerrainView after2{opened, [](Vec3) { return std::uint64_t{0}; }};
        // a small pocket beyond the box, below the rim, is water-connected: it is flooded into the pool
        const auto small = absorb_edit_boxes(after2, e0, 0.5, {{{-1.0, 0.0, 1.0}, {0.0, 1.0, 2.0}}});
        CHECK(small.has_value());
        if (small) CHECK(small->knots.back().extra_litres > 33000.0 + 100.0);
        // a big space beyond the box (a cave) is a real breach, not an inner carve
        const auto cave = [](Vec3 p) -> std::optional<double> {
            if (p.x > -1 && p.x <= 0 && p.z > 1 && p.z < 2 && p.y > 0.0 && p.y <= 1.0) return 1.0;
            if (p.x > -40 && p.x <= -1 && p.z > 1 && p.z < 12 && p.y > 0.0 && p.y <= 1.0) return 1.0;
            return world(p, true, false);
        };
        TerrainView after3{cave, [](Vec3) { return std::uint64_t{0}; }};
        CHECK(!absorb_edit_boxes(after3, e0, 0.5, {{{-1.0, 0.0, 1.0}, {0.0, 1.0, 2.0}}}).has_value());
    }
    {
        TerrainView t{[](Vec3 p) { return world(p, false, false); }, [](Vec3) { return std::uint64_t{0}; }};
        PitParams pp;
        pp.max_cells = 30000;
        const PitExtension e = certify_pit(t, {{2.0, 1.0, 2.0}}, 1.0, pp);
        CHECK(e.state == PitExtension::State::Inconclusive);  // never "closed" without proof
        CHECK(!e.knots.empty() && e.knots.back().level_y >= 2.0);
        std::cout << "pit no-terrace: reason=" << e.reason << " knots=" << e.knots.size() << "\n";
    }
    {
        TerrainView t{[](Vec3 p) { return world(p, true, true); }, [](Vec3) { return std::uint64_t{0}; }};
        const PitExtension e = certify_pit(t, {{2.0, 1.0, 2.0}}, 1.0);
        CHECK(e.state == PitExtension::State::Inconclusive);
        CHECK(e.reason.find("unknown") == 0);
        std::cout << "pit unknown: reason=" << e.reason << "\n";
    }
    {
        TerrainView t{[](Vec3 p) { return world(p, true, false); }, [](Vec3) { return std::uint64_t{0}; }};
        const PitExtension e = certify_pit(t, {{20.0, 1.0, 20.0}}, 1.0);  // seed in rock
        CHECK(e.state == PitExtension::State::Inconclusive && e.reason == "no_free_seed");
    }
    {
        TerrainView t{[](Vec3 p) { return world(p, true, false); }, [](Vec3) { return std::uint64_t{0}; }};
        PitParams pp;
        pp.max_layer_cells = 50;  // the 64-cell layer counts as open terrain
        const PitExtension e = certify_pit(t, {{2.0, 1.0, 2.0}}, 1.0, pp);
        CHECK(e.state == PitExtension::State::Inconclusive && e.reason == "open_terrain");
    }
    {
        // Full curve from the pit floor: floor y=0, rim 2.0 (spill), 4x4 m => 32000 L at the rim; the seed sits at 1.0.
        TerrainView t{[](Vec3 p) { return world(p, true, false); }, [](Vec3) { return std::uint64_t{0}; }};
        const PitExtension e = certify_basin(t, {{2.0, 0.75, 2.0}}, 1.0);
        CHECK(e.state == PitExtension::State::Spill);
        CHECK(std::abs(e.floor_y - 0.0) < 1e-9);
        CHECK(std::abs(e.spill_y - 2.0) < 1e-9);
        CHECK(!e.knots.empty() && std::abs(e.knots.back().level_y - 2.0) < 1e-9);
        CHECK(std::abs(e.knots.back().extra_litres - 32000.0) < 1.0);
        // volume at level 1.0 = 16000 L
        double v1 = -1;
        for (const auto& k : e.knots) if (std::abs(k.level_y - 1.0) < 1e-9) v1 = k.extra_litres;
        CHECK(std::abs(v1 - 16000.0) < 1.0);
        CHECK(e.layer_cells.size() >= 4 && e.layer_cells[0].size() == 64);
        std::cout << "basin curve: floor=" << e.floor_y << " spill=" << e.spill_y << " V=" << e.knots.back().extra_litres << "\n";
    }
    {
        // Deep shaft: the certificate from the top of a 30 m deep hole must see the volume below.
        TerrainView t{[](Vec3 p) -> std::optional<double> {
            const bool shaft = p.x > 0 && p.x < 2 && p.z > 0 && p.z < 2;
            if (shaft) return p.y > -30.0 ? 1.0 : -1.0;
            return p.y > 2.0 ? 1.0 : -1.0;
        }, [](Vec3) { return std::uint64_t{0}; }};
        const PitExtension e = certify_basin(t, {{1.0, -0.25, 1.0}}, 0.0);
        CHECK(std::abs(e.floor_y - (-30.0)) < 1e-9);
        CHECK(e.knots.size() > 10);
        std::cout << "deep shaft: floor=" << e.floor_y << " state=" << static_cast<int>(e.state) << " V_top=" << e.knots.back().extra_litres
                  << " level_top=" << e.knots.back().level_y << "\n";
    }
    {
        // Two pits A (floor 0) and B (floor -1) sharing a saddle at 1.5; B's east rim at 2.5 spills.
        const auto sdf = [](Vec3 p) -> std::optional<double> {
            const bool zin = p.z > 0 && p.z < 4;
            double floor_y = 3.0;
            if (p.x > 0 && p.x < 4 && zin) floor_y = 0.0;
            else if (p.x >= 4 && p.x <= 4.5 && zin) floor_y = 1.5;
            else if (p.x > 4.5 && p.x < 8.5 && zin) floor_y = -1.0;
            else if (p.x >= 8.5 && p.x <= 9.0 && zin) floor_y = 2.5;
            else if (p.x > 9.0 && p.x < 14 && zin) floor_y = 0.0;
            return p.y > floor_y ? 1.0 : -1.0;
        };
        TerrainView t{sdf, [](Vec3) { return std::uint64_t{0}; }};
        const PitExtension a = certify_basin(t, {{2.0, 0.25, 2.0}}, 0.5);
        const PitExtension b = certify_basin(t, {{6.5, -0.75, 2.0}}, -0.5);
        CHECK(a.state == PitExtension::State::Spill && std::abs(a.spill_y - 1.5) < 1e-9);  // A alone spills into B
        CHECK(b.state == PitExtension::State::Spill && std::abs(b.spill_y - 1.5) < 1e-9);  // B alone spills into A
        const PitExtension m = certify_basin(t, {{2.0, 0.25, 2.0}, {6.5, -0.75, 2.0}}, -0.5);
        CHECK(m.state == PitExtension::State::Spill);
        CHECK(std::abs(m.floor_y - (-1.0)) < 1e-9);
        CHECK(std::abs(m.spill_y - 2.5) < 1e-9);
        CHECK(std::abs(m.knots.back().extra_litres - 98000.0) < 100.0);
        std::cout << "merge: A spill=" << a.spill_y << " B spill=" << b.spill_y << " merged spill=" << m.spill_y
                  << " V=" << m.knots.back().extra_litres << "\n";
    }
    if (failures == 0) std::cout << "SCOUT_PIT_CORE_PASS\n";
    return failures == 0 ? 0 : 1;
}
