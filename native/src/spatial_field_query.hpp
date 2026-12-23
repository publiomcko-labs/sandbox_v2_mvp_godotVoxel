#pragma once

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3i.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace godot {

class SpatialFieldQuery : public RefCounted {
    GDCLASS(SpatialFieldQuery, RefCounted)

protected:
    static void _bind_methods();

public:
    Dictionary inspect_scout_swept(const PackedByteArray& bytes, Vector3i origin, Vector3i size, Vector3 lower, Vector3 upper, Vector3 endpoint, bool contact, bool possible_recovery, int64_t revision, int64_t budget) const;
    PackedFloat32Array scout_root_corners(const PackedByteArray& bytes, Vector3i origin, Vector3i root, int64_t revision, int64_t current, bool available) const;
    PackedFloat32Array interpolate_sdf16_batch(
        const PackedByteArray &bytes,
        const Vector3i &size,
        const PackedVector3Array &points
    ) const;

    PackedFloat32Array interpolate_batch(
        const PackedFloat32Array &values,
        const Vector3i &size,
        const PackedVector3Array &points
    ) const;

    PackedFloat32Array interpolate_sdf16_grid(
        const PackedByteArray &bytes,
        const Vector3i &size,
        const Vector3i &grid_size,
        const Vector3 &origin,
        const Vector3 &step
    ) const;
};

}
