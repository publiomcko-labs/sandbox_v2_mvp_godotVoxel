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
    if (failures == 0) std::cout << "SCOUT_PIT_CORE_PASS\n";
    return failures == 0 ? 0 : 1;
}
