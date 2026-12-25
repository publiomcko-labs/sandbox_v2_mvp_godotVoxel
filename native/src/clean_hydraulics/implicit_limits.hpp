#pragma once
#include <cstddef>
#include <cstdint>

namespace sandbox::clean_hydraulics {
// Each native root is one cubic metre, partitioned into disjoint pieces.
// This capacity bound follows the existing capture/work budget, not a
// legacy microcell volume ceiling.
inline constexpr std::size_t implicit_root_limit=262144;
inline constexpr std::int64_t implicit_capacity_limit_ml=std::int64_t(implicit_root_limit)*1000000;
}
