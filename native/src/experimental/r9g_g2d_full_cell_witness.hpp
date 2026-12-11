#pragma once
// R9-G2d-3 PREQUALIFICATION ONLY: analytic full-cell Free witnesses.
// NO Native integration, no terrain copy or cross-tick cache.
//
// Mathematical guarantee: a trilinear interpolation within a unit cell
// is a convex combination of its eight lattice corners. If EVERY lattice
// corner of EVERY unit cell covering the requested AABB is finite and
// strictly greater than (clearance + 0.002), the entire enclosed integer
// cell AABB is Free. This is intentionally stronger than clipped G2a
// and may fail near a solid face; the caller must then use original G2a.
//
// 'read' MUST be an authoritative revision-/stream-/residency-pinned
// lattice reader, not a center-point SDF probe or stale cached volume.
// This helper never performs or skips collision integration itself.
#include "fluids/r9g_g2d_corridor_cache.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>

namespace sandbox::rpl {
struct R9G2dFullCellWitness {
    using Box=R9G2dFreeCorridorCache::Box;
    using Read=std::function<std::optional<double>(int,int,int)>;
    static constexpr int kMaxCellsPerAxis=3;
    static constexpr std::size_t kMaxCornerReads=64;
    struct Result { Box box{}; std::size_t corners_read=0; };
    static std::optional<Result> prove(Box requested,double clearance,
                                       const Read& read) {
        if(!R9G2dFreeCorridorCache::valid(requested) || !read ||
           !std::isfinite(clearance) || clearance<0) return std::nullopt;
        const auto bounded=[](double x){
            return std::isfinite(x)&&std::abs(x)<100000.0;
        };
        const std::array<double,3> l={requested.lower.x,requested.lower.y,requested.lower.z};
        const std::array<double,3> h={requested.upper.x,requested.upper.y,requested.upper.z};
        std::array<int,3> lo{},hi{};
        for(int d=0;d<3;++d){
            if(!bounded(l[d])||!bounded(h[d]))return std::nullopt;
            lo[d]=static_cast<int>(std::floor(l[d]));
            hi[d]=static_cast<int>(std::ceil(h[d]));
            if(hi[d]==lo[d])++hi[d];
            if(hi[d]-lo[d]<1||hi[d]-lo[d]>kMaxCellsPerAxis)
                return std::nullopt;
        }
        const double limit=clearance+0.002;
        if(!std::isfinite(limit))return std::nullopt;
        Result r{{{static_cast<double>(lo[0]),static_cast<double>(lo[1]),
                   static_cast<double>(lo[2])},
                  {static_cast<double>(hi[0]),static_cast<double>(hi[1]),
                   static_cast<double>(hi[2])}},0};
        // Iterate every integer CORNER, not just AABB centers or a random
        // sample. kMaxCellsPerAxis=3 bounds the work at 4^3=64 reads.
        for(int z=lo[2];z<=hi[2];++z)
            for(int y=lo[1];y<=hi[1];++y)
                for(int x=lo[0];x<=hi[0];++x){
                    ++r.corners_read;
                    if(r.corners_read>kMaxCornerReads)return std::nullopt;
                    const auto v=read(x,y,z);
                    if(!v||!std::isfinite(*v)||*v<=limit)
                        return std::nullopt;
                }
        return R9G2dFreeCorridorCache::contains(r.box,requested)
            ? std::optional<Result>{r} : std::nullopt;
    }
};
} // namespace sandbox::rpl
