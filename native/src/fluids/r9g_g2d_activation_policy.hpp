#pragma once
// R9-G2d-2 negative real Native 49-parcel focal: prevent needless cache
// lookup/residency work when there is insufficient spatial concurrency.
// A 128-parcel floor is a screening heuristic, NEVER a performance gate.
// Physics/G2a MUST be executed normally whenever this predicate is false.
#include <cstddef>

namespace sandbox::rpl {
struct R9G2dActivationPolicy {
    static constexpr std::size_t kMinParcels=128;
    static constexpr bool enabled(bool g2a_on,bool g2d_requested,
                                  std::size_t active_parcels) noexcept {
        return g2a_on && g2d_requested &&
               active_parcels>=kMinParcels;
    }
};
static_assert(!R9G2dActivationPolicy::enabled(true,true,49));
static_assert(!R9G2dActivationPolicy::enabled(true,true,127));
static_assert(R9G2dActivationPolicy::enabled(true,true,128));
static_assert(R9G2dActivationPolicy::enabled(true,true,512));
static_assert(!R9G2dActivationPolicy::enabled(false,true,512));
static_assert(!R9G2dActivationPolicy::enabled(true,false,512));
} // namespace sandbox::rpl
