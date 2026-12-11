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
    // Exact integer enclosure of the G2a-certified swept AABB. This
    // conversion MUST be shared with Native before residency is checked.
    static std::optional<Box> enclosing_cells(Box requested) {
        if(!R9G2dFreeCorridorCache::valid(requested))
            return std::nullopt;
        const std::array<double,3> l={requested.lower.x,requested.lower.y,
                                      requested.lower.z};
        const std::array<double,3> h={requested.upper.x,requested.upper.y,
                                      requested.upper.z};
        std::array<int,3> lo{},hi{};
        for(int d=0;d<3;++d) {
            if(!std::isfinite(l[d])||!std::isfinite(h[d])||
               std::abs(l[d])>=100000.||std::abs(h[d])>=100000.)
                return std::nullopt;
            lo[d]=static_cast<int>(std::floor(l[d]));
            hi[d]=static_cast<int>(std::ceil(h[d]));
            if(hi[d]==lo[d])++hi[d];
            if(hi[d]-lo[d]<1 || hi[d]-lo[d]>kMaxCellsPerAxis)
                return std::nullopt;
        }
        const Box b{{static_cast<double>(lo[0]),static_cast<double>(lo[1]),
                     static_cast<double>(lo[2])},
                    {static_cast<double>(hi[0]),static_cast<double>(hi[1]),
                     static_cast<double>(hi[2])}};
        return R9G2dFreeCorridorCache::contains(b,requested)
            ? std::optional<Box>{b} : std::nullopt;
    }
    static std::optional<Result> prove(Box requested,double clearance,
                                       const Read& read) {
        if(!read||!std::isfinite(clearance)||clearance<0)
            return std::nullopt;
        const auto whole=enclosing_cells(requested);
        if(!whole)return std::nullopt;
        const double limit=clearance+0.002;
        if(!std::isfinite(limit))return std::nullopt;
        Result r{*whole,0};
        const auto lo=r.box.lower,hi=r.box.upper;
        // Every integer corner of every covered cell. A missing/negative
        // corner fails closed, including streaming gaps and tile seams.
        for(int z=static_cast<int>(lo.z);z<=static_cast<int>(hi.z);++z)
            for(int y=static_cast<int>(lo.y);y<=static_cast<int>(hi.y);++y)
                for(int x=static_cast<int>(lo.x);x<=static_cast<int>(hi.x);++x){
                    ++r.corners_read;
                    if(r.corners_read>kMaxCornerReads)return std::nullopt;
                    const auto v=read(x,y,z);
                    if(!v||!std::isfinite(*v)||*v<=limit)
                        return std::nullopt;
                }
        return r;
    }
};
} // namespace sandbox::rpl
