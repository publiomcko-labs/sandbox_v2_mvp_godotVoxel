#pragma once
// SCOUT1 phase 1: adapter from an SDF authority to the scout's TerrainView.
// Independent of Godot, Voxel Tools and of the heavy DFL headers: it is a
// template over any Authority with `bool sample(Point, std::uint64_t, double&)`.
// The binding to the project's real sandbox::fluids::SdfAuthority lives in
// scout_terrain_fluids.hpp (include that one from the Godot side only).
//
// Contract preserved from SdfAuthority: sample()==false means UNKNOWN, never
// air. That covers unloaded tiles, a revision that no longer matches, non-finite
// input and non-finite output. An unbound adapter answers UNKNOWN everywhere.
#include "fluids/scout_link.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace sandbox::scout {

// Same tiling as RevisionedVoxelProbe (v3_world_session.cpp: kTile = 8).
// A tile is read with a 1-voxel halo and positions are trilinearly interpolated
// from voxel corners floor(p)..floor(p)+1, so a voxel edit can change samples
// in the tile that owns it and in neighbours across the halo.
constexpr int kProbeTile = 8;

inline int tile_axis(double coordinate) {
    return static_cast<int>(std::floor(std::floor(coordinate) / kProbeTile));
}
inline std::uint64_t pack_tile_key(int tx, int ty, int tz) {
    constexpr std::int64_t off = 1 << 20;  // 21 bits per axis
    const auto f = [](int v) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(v) + off) & 0x1FFFFF; };
    return (f(tx) << 42) | (f(ty) << 21) | f(tz);
}
inline std::uint64_t tile_key_of(Vec3 p) {
    return pack_tile_key(tile_axis(p.x), tile_axis(p.y), tile_axis(p.z));
}
// Keys of every tile whose samples can change when voxels inside [lo, hi]
// (world units) are edited. margin_voxels widens the box for the halo and the
// trilinear footprint; 1 is the minimum that is correct for the probe above.
inline std::vector<std::uint64_t> tile_keys_for_edit(Vec3 lo, Vec3 hi, int margin_voxels = 1) {
    require(lo.finite() && hi.finite() && margin_voxels >= 0, "invalid edit box");
    const auto lo_t = [&](double v) { return tile_axis(v - margin_voxels); };
    const auto hi_t = [&](double v) { return tile_axis(v + margin_voxels); };
    std::vector<std::uint64_t> keys;
    for (int x = lo_t(lo.x); x <= hi_t(hi.x); ++x)
        for (int y = lo_t(lo.y); y <= hi_t(hi.y); ++y)
            for (int z = lo_t(lo.z); z <= hi_t(hi.z); ++z) keys.push_back(pack_tile_key(x, y, z));
    return keys;
}

// Binds a (short-lived, main-thread) authority and the terrain revision it was
// built for. Call bind() again whenever the probe or the revision changes; the
// TerrainView returned by view() stays valid across rebinds, so it can be given
// to Graph once. The adapter must outlive every Graph that uses its view and
// must not be moved after view() was taken.
template <class Authority, class Point>
class BasicAuthorityTerrain {
public:
    void bind(Authority* authority, std::uint64_t revision) {
        authority_ = authority;
        revision_ = revision;
    }
    void unbind() { authority_ = nullptr; }
    std::uint64_t revision() const { return revision_; }
    std::size_t forwarded() const { return forwarded_; }
    std::size_t unknown_answers() const { return unknown_; }

    std::optional<double> sample(Vec3 p) {
        if (authority_ == nullptr || !p.finite()) return unknown();
        ++forwarded_;
        double value = 0;
        if (!authority_->sample(Point{p.x, p.y, p.z}, revision_, value) || !std::isfinite(value))
            return unknown();
        return value;
    }
    TerrainView view() {
        return {[this](Vec3 p) { return sample(p); }, [](Vec3 p) { return tile_key_of(p); }};
    }

private:
    std::optional<double> unknown() {
        ++unknown_;
        return std::nullopt;
    }
    Authority* authority_ = nullptr;
    std::uint64_t revision_ = 0;
    std::size_t forwarded_ = 0, unknown_ = 0;
};
}  // namespace sandbox::scout
