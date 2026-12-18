extends RefCounted

enum State {
    UNKNOWN,
    SOLID,
    FREE
}

var _terrain: VoxelLodTerrain
var _tool: VoxelToolLodTerrain
var revision: int = 0

var total_queries: int = 0
var unknown_queries: int = 0
var solid_queries: int = 0
var free_queries: int = 0


func configure(terrain: VoxelLodTerrain, initial_revision: int) -> bool:
    _terrain = terrain
    revision = initial_revision

    if not is_instance_valid(_terrain):
        return false

    _tool = _terrain.get_voxel_tool() as VoxelToolLodTerrain

    if _tool == null:
        return false

    _tool.channel = VoxelBuffer.CHANNEL_SDF
    return true


func sample(world_position: Vector3) -> Dictionary:
    total_queries += 1

    if not is_instance_valid(_terrain) or _tool == null:
        return _unknown()

    if not world_position.is_finite():
        return _unknown()

    var local_position := _terrain.to_local(world_position)
    var base := local_position.floor()

    # Conservative region covering interpolation samples.
    var bounds := AABB(base, Vector3(2, 2, 2))

    if not _tool.is_area_editable(bounds):
        return _unknown()

    var sdf := _tool.get_voxel_f_interpolated(local_position)

    if not is_finite(sdf):
        return _unknown()

    var state: int

    if sdf <= 0.0:
        state = State.SOLID
        solid_queries += 1
    else:
        state = State.FREE
        free_queries += 1

    return {
        "state": state,
        "sdf": sdf,
        "revision": revision
    }


func _unknown() -> Dictionary:
    unknown_queries += 1

    return {
        "state": State.UNKNOWN,
        "sdf": null,
        "revision": revision
    }


func on_terrain_edited(
    _bounds: AABB,
    new_revision: int,
    _command: int
) -> void:
    revision = new_revision


func get_statistics() -> Dictionary:
    return {
        "total": total_queries,
        "unknown": unknown_queries,
        "solid": solid_queries,
        "free": free_queries,
        "revision": revision
    }

func benchmark_components(origin: Vector3) -> void:
    var points := PackedVector3Array()

    for x in range(20):
        for y in range(20):
            for z in range(25):
                points.append(
                    _terrain.to_local(
                        origin + Vector3(x, y - 10, z)
                    )
                )

    var start := Time.get_ticks_usec()
    var available := 0

    for point in points:
        var bounds := AABB(point.floor(), Vector3(2, 2, 2))
        if _tool.is_area_editable(bounds):
            available += 1

    var availability_us := Time.get_ticks_usec() - start

    if available != points.size():
        print("HYD_COMPONENTS_ABORT unavailable=",
            points.size() - available)
        return

    start = Time.get_ticks_usec()
    var checksum := 0.0

    for point in points:
        checksum += _tool.get_voxel_f_interpolated(point)

    var interpolation_us := Time.get_ticks_usec() - start

    print("HYD_COMPONENTS queries=", points.size(),
        " availability_ms=", availability_us / 1000.0,
        " interpolation_ms=", interpolation_us / 1000.0,
        " checksum=", checksum)

func _interpolate_buffer(
    buffer: VoxelBuffer,
    position: Vector3
) -> float:
    var base := Vector3i(position.floor())
    var f := position - Vector3(base)
    var x := base.x
    var y := base.y
    var z := base.z
    var c := VoxelBuffer.CHANNEL_SDF

    var v000 := buffer.get_voxel_f(x, y, z, c)
    var v100 := buffer.get_voxel_f(x + 1, y, z, c)
    var v010 := buffer.get_voxel_f(x, y + 1, z, c)
    var v110 := buffer.get_voxel_f(x + 1, y + 1, z, c)
    var v001 := buffer.get_voxel_f(x, y, z + 1, c)
    var v101 := buffer.get_voxel_f(x + 1, y, z + 1, c)
    var v011 := buffer.get_voxel_f(x, y + 1, z + 1, c)
    var v111 := buffer.get_voxel_f(x + 1, y + 1, z + 1, c)

    var a := lerpf(v000, v100, f.x)
    var b := lerpf(v010, v110, f.x)
    var d := lerpf(v001, v101, f.x)
    var e := lerpf(v011, v111, f.x)

    return lerpf(
        lerpf(a, b, f.y),
        lerpf(d, e, f.y),
        f.z
    )


func benchmark_batch(origin: Vector3) -> void:
    var local_origin := _terrain.to_local(origin)
    var block_origin := Vector3i(local_origin.floor()) \
        + Vector3i(0, -10, 0)

    var size := Vector3i(21, 21, 26)
    var bounds := AABB(Vector3(block_origin), Vector3(size))

    if not _tool.is_area_editable(bounds):
        print("HYD_BATCH_ABORT unavailable")
        return

    var start := Time.get_ticks_usec()

    var buffer := VoxelBuffer.new()

    print("HYD_DEPTH default=",
        buffer.get_channel_depth(VoxelBuffer.CHANNEL_SDF))

    buffer.create(size.x, size.y, size.z)

    print("HYD_DEPTH after_create=",
        buffer.get_channel_depth(VoxelBuffer.CHANNEL_SDF))

    buffer.set_channel_depth(
        VoxelBuffer.CHANNEL_SDF,
        VoxelBuffer.DEPTH_32_BIT
    )

    print("HYD_DEPTH after_set=",
        buffer.get_channel_depth(VoxelBuffer.CHANNEL_SDF))

    _tool.copy(
        block_origin,
        buffer,
        1 << VoxelBuffer.CHANNEL_SDF,
        false
    )

    print("HYD_DEPTH after_copy=",
        buffer.get_channel_depth(VoxelBuffer.CHANNEL_SDF))

    var copy_us := Time.get_ticks_usec() - start

    var points := PackedVector3Array()

    for x in range(20):
        for y in range(20):
            for z in range(25):
                points.append(
                    Vector3(x, y, z) +
                    Vector3(0.25, 0.5, 0.75)
                )

    var results := PackedFloat64Array()
    results.resize(points.size())

    start = Time.get_ticks_usec()

    for i in range(points.size()):
        results[i] = _interpolate_buffer(buffer, points[i])

    var interpolation_us := Time.get_ticks_usec() - start

    start = Time.get_ticks_usec()

    var max_error := 0.0
    var sum_error := 0.0
    var mismatches := 0
    var sign_mismatches := 0

    for i in range(points.size()):
        var reference := _tool.get_voxel_f_interpolated(
            Vector3(block_origin) + points[i]
        )

        var error := absf(reference - results[i])

        max_error = maxf(max_error, error)
        sum_error += error

        if error > 0.0001:
            mismatches += 1

        if (reference <= 0.0) != (results[i] <= 0.0):
            sign_mismatches += 1

    var reference_us := Time.get_ticks_usec() - start
    var batch_us := copy_us + interpolation_us

    print("HYD_BATCH queries=", points.size(),
        " copy_ms=", copy_us / 1000.0,
        " interpolation_ms=", interpolation_us / 1000.0,
        " total_ms=", batch_us / 1000.0,
        " reference_ms=", reference_us / 1000.0,
        " speedup=", float(reference_us) / maxf(batch_us, 1.0),
        " depth=", buffer.get_channel_depth(VoxelBuffer.CHANNEL_SDF))

    print("HYD_BATCH_ACCURACY max_error=", max_error,
        " mean_error=", sum_error / points.size(),
        " mismatches=", mismatches,
        " sign_mismatches=", sign_mismatches)

func benchmark_integer_samples(origin: Vector3) -> void:
    var block_origin := Vector3i(
        _terrain.to_local(origin).floor()
    ) + Vector3i(0, -10, 0)

    var size := Vector3i(21, 21, 26)
    var bounds := AABB(Vector3(block_origin), Vector3(size))
    var c := VoxelBuffer.CHANNEL_SDF

    if not _tool.is_area_editable(bounds):
        print("HYD_INTEGER_ABORT unavailable")
        return

    var buffer := VoxelBuffer.new()
    buffer.create(size.x, size.y, size.z)

    _tool.copy(block_origin, buffer, 1 << c, false)

    var max_copy_error := 0.0
    var max_interp_error := 0.0
    var copy_mismatches := 0
    var interp_mismatches := 0
    var count := 0

    for x in range(20):
        for y in range(20):
            for z in range(25):
                var p := block_origin + Vector3i(x, y, z)

                var copied := buffer.get_voxel_f(x, y, z, c)
                var direct := _tool.get_voxel_f(p)
                var interpolated := _tool.get_voxel_f_interpolated(
                    Vector3(p)
                )

                var copy_error := absf(copied - direct)
                var interp_error := absf(interpolated - direct)

                max_copy_error = maxf(max_copy_error, copy_error)
                max_interp_error = maxf(max_interp_error, interp_error)

                if copy_error > 0.0001:
                    copy_mismatches += 1

                if interp_error > 0.0001:
                    interp_mismatches += 1

                count += 1

    print("HYD_INTEGER count=", count,
        " max_copy_error=", max_copy_error,
        " copy_mismatches=", copy_mismatches,
        " max_interp_error=", max_interp_error,
        " interp_mismatches=", interp_mismatches)

func benchmark_array(origin: Vector3) -> void:
    var block_origin := Vector3i(
        _terrain.to_local(origin).floor()
    ) + Vector3i(0, -10, 0)

    var size := Vector3i(21, 21, 26)
    var bounds := AABB(Vector3(block_origin), Vector3(size))
    var c := VoxelBuffer.CHANNEL_SDF

    if not _tool.is_area_editable(bounds):
        print("HYD_ARRAY_ABORT unavailable")
        return

    var start := Time.get_ticks_usec()

    var buffer := VoxelBuffer.new()
    buffer.create(size.x, size.y, size.z)
    _tool.copy(block_origin, buffer, 1 << c, false)

    var copy_us := Time.get_ticks_usec() - start

    start = Time.get_ticks_usec()

    var values := PackedFloat32Array()
    values.resize(size.x * size.y * size.z)

    var stride_x := size.y
    var stride_z := size.x * size.y

    for z in range(size.z):
        for x in range(size.x):
            for y in range(size.y):
                var i := z * stride_z + x * stride_x + y
                values[i] = buffer.get_voxel_f(x, y, z, c)

    var decode_us := Time.get_ticks_usec() - start

    var results := PackedFloat32Array()
    results.resize(10000)

    start = Time.get_ticks_usec()

    var n := 0

    for x in range(20):
        for y in range(20):
            for z in range(25):
                var i := z * stride_z + x * stride_x + y

                var a := lerpf(
                    values[i],
                    values[i + stride_x],
                    0.25
                )
                var b := lerpf(
                    values[i + 1],
                    values[i + stride_x + 1],
                    0.25
                )
                var d := lerpf(
                    values[i + stride_z],
                    values[i + stride_z + stride_x],
                    0.25
                )
                var e := lerpf(
                    values[i + stride_z + 1],
                    values[i + stride_z + stride_x + 1],
                    0.25
                )

                results[n] = lerpf(
                    lerpf(a, b, 0.5),
                    lerpf(d, e, 0.5),
                    0.75
                )

                n += 1

    var interpolation_us := Time.get_ticks_usec() - start

    var max_error := 0.0
    var mismatches := 0
    var sign_mismatches := 0

    n = 0

    for x in range(20):
        for y in range(20):
            for z in range(25):
                var p := Vector3(block_origin) \
                    + Vector3(x, y, z) \
                    + Vector3(0.25, 0.5, 0.75)

                var reference := _tool.get_voxel_f_interpolated(p)
                var error := absf(reference - results[n])

                max_error = maxf(max_error, error)

                if error > 0.0001:
                    mismatches += 1

                if (reference <= 0.0) != (results[n] <= 0.0):
                    sign_mismatches += 1

                n += 1

    var total_us := copy_us + decode_us + interpolation_us

    print("HYD_ARRAY queries=", n,
        " copy_ms=", copy_us / 1000.0,
        " decode_ms=", decode_us / 1000.0,
        " interpolation_ms=", interpolation_us / 1000.0,
        " total_ms=", total_us / 1000.0)

    print("HYD_ARRAY_ACCURACY max_error=", max_error,
        " mismatches=", mismatches,
        " sign_mismatches=", sign_mismatches)

func benchmark_native(origin: Vector3) -> void:
    var block_origin := Vector3i(
        _terrain.to_local(origin).floor()
    ) + Vector3i(0, -10, 0)

    var size := Vector3i(21, 21, 26)
    var grid_size := Vector3i(20, 20, 25)
    var grid_origin := Vector3(0.25, 0.5, 0.75)
    var grid_step := Vector3.ONE

    var bounds := AABB(Vector3(block_origin), Vector3(size))
    var c := VoxelBuffer.CHANNEL_SDF

    if not _tool.is_area_editable(bounds):
        print("HYD_GRID_ABORT unavailable")
        return

    var native := SpatialFieldQuery.new()

    var start := Time.get_ticks_usec()

    var buffer := VoxelBuffer.new()
    buffer.create(size.x, size.y, size.z)
    _tool.copy(block_origin, buffer, 1 << c, false)

    var copy_us := Time.get_ticks_usec() - start

    if buffer.get_channel_depth(c) != VoxelBuffer.DEPTH_16_BIT:
        print("HYD_GRID_ABORT unsupported depth")
        return

    start = Time.get_ticks_usec()

    buffer.decompress_channel(c)
    var bytes := buffer.get_channel_as_byte_array(c)

    var extraction_us := Time.get_ticks_usec() - start

    if bytes.size() != size.x * size.y * size.z * 2:
        print("HYD_GRID_ABORT invalid byte count")
        return

    start = Time.get_ticks_usec()

    var results := native.interpolate_sdf16_grid(
        bytes,
        size,
        grid_size,
        grid_origin,
        grid_step
    )

    var native_us := Time.get_ticks_usec() - start

    var count := grid_size.x * grid_size.y * grid_size.z

    if results.size() != count:
        print("HYD_GRID_ABORT invalid result size")
        return

    var max_error := 0.0
    var mismatches := 0
    var sign_mismatches := 0
    var invalid_results := 0
    var n := 0

    start = Time.get_ticks_usec()

    for x in range(grid_size.x):
        for y in range(grid_size.y):
            for z in range(grid_size.z):
                var p := Vector3(block_origin) \
                    + grid_origin \
                    + Vector3(x, y, z) * grid_step

                var reference := _tool.get_voxel_f_interpolated(p)
                var result := results[n]

                n += 1

                if not is_finite(result) or not is_finite(reference):
                    invalid_results += 1
                    continue

                var error := absf(reference - result)
                max_error = maxf(max_error, error)

                if error > 0.0001:
                    mismatches += 1

                if (reference <= 0.0) != (result <= 0.0):
                    sign_mismatches += 1

    var reference_us := Time.get_ticks_usec() - start
    var total_us := copy_us + extraction_us + native_us

    print("HYD_GRID queries=", count,
        " copy_ms=", copy_us / 1000.0,
        " extraction_ms=", extraction_us / 1000.0,
        " native_ms=", native_us / 1000.0,
        " total_ms=", total_us / 1000.0,
        " reference_ms=", reference_us / 1000.0,
        " speedup=", float(reference_us) / maxf(total_us, 1.0))

    print("HYD_GRID_ACCURACY max_error=", max_error,
        " mismatches=", mismatches,
        " sign_mismatches=", sign_mismatches,
        " invalid_results=", invalid_results)


