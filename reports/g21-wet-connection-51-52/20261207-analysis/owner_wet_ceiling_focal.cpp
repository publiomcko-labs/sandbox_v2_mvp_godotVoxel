#include "fluids/g21_wet_route.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <optional>

using sandbox::rpl::Vec3;

namespace {
const char* edge_name(sandbox::rpl::r14::G21WetEdgeState state) {
    using State = sandbox::rpl::r14::G21WetEdgeState;
    switch (state) {
        case State::Pending: return "PENDING";
        case State::Unknown: return "UNKNOWN";
        case State::Blocked: return "BLOCKED";
        case State::Free: return "FREE";
    }
    return "UNKNOWN";
}
}

int main() {
    using sandbox::rpl::r14::G21WetEdgeState;
    using sandbox::rpl::r14::G21WetSegment;
    using sandbox::rpl::r14::RevisionCache;

    constexpr std::uint64_t revision = 37;
    constexpr double margin = 0.001;
    constexpr double old_ceiling = -1.93939811814561;
    constexpr double current_ceiling = -1.94132284450419;
    constexpr double recorded_passage = -1.94090401242428;
    const Vec3 from{103.9799, recorded_passage, 44.13719};
    const Vec3 to{103.4551, recorded_passage, 43.46794};

    std::size_t sdf_calls = 0;
    const auto known_air = [&sdf_calls](Vec3, std::uint64_t) -> std::optional<double> {
        ++sdf_calls;
        return 0.1;
    };

    RevisionCache old_cache(revision);
    old_cache.next_frame(1600);
    G21WetSegment old_segment;
    std::size_t old_work = 1600;
    const auto old_result = old_segment.advance(
        from, to, old_ceiling, revision, known_air, old_cache, old_work);
    const auto old_sdf_calls = sdf_calls;
    const double recorded_radius = (old_ceiling - recorded_passage - margin) * 0.2;

    RevisionCache current_cache(revision);
    current_cache.next_frame(1600);
    G21WetSegment current_segment;
    std::size_t current_work = 1600;
    const auto current_result = current_segment.advance(
        from, to, current_ceiling, revision, known_air, current_cache, current_work);
    const auto current_sdf_calls = sdf_calls - old_sdf_calls;
    const double current_margin_violation =
        recorded_passage - (current_ceiling - margin);

    assert(old_result == G21WetEdgeState::Free);
    assert(std::abs(old_segment.clearance - recorded_radius) < 1e-10);
    assert(current_result == G21WetEdgeState::Blocked);
    assert(current_sdf_calls == 0);
    assert(current_margin_violation > 0.0014 && current_margin_violation < 0.0015);

    std::cout << std::setprecision(17)
              << "G21_OWNER_WET_CEILING_FOCAL_PASS"
              << " old_state=" << edge_name(old_result)
              << " old_ceiling_m=" << old_ceiling
              << " old_passage_m=" << recorded_passage
              << " old_clearance_m=" << old_segment.clearance
              << " old_sdf_calls=" << old_sdf_calls
              << " current_state=" << edge_name(current_result)
              << " current_ceiling_m=" << current_ceiling
              << " required_below_m=" << (current_ceiling - margin)
              << " violation_m=" << current_margin_violation
              << " current_sdf_calls=" << current_sdf_calls
              << "\n";
}
