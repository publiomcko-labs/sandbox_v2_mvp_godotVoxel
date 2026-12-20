extends RefCounted

const QUERY := preload("res://scripts/hydraulics/geometry_query.gd")
var _query: QUERY
var _terrain: VoxelLodTerrain
var _tool: VoxelToolLodTerrain
var _test_field: Dictionary = {}
var _test_unloaded := false
var certification_status := ""
var streaming_result: Dictionary = {}
var revision: int:
    get:
        return _query.revision

func configure(query: QUERY, terrain: VoxelLodTerrain) -> bool:
    _query = query
    _terrain = terrain
    _tool = terrain.get_voxel_tool() as VoxelToolLodTerrain
    if _tool == null:
        return false
    _tool.channel = VoxelBuffer.CHANNEL_SDF
    return true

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

    if not _query._is_region_available(bounds):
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

    if not _query._is_region_available(bounds):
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

    if not _query._is_region_available(bounds):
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

var _streaming_baseline: Dictionary = {}

var _geo6b2_control_batch := PackedFloat32Array()
var _geo6b2_control_grid := PackedFloat32Array()

func certify_field_invalidation(origin: Vector3) -> void:
    certification_status = "FAIL"

    var points := PackedVector3Array([
        Vector3(0.5, 0.5, 0.5),
        Vector3(1.5, 1.5, 1.5)
    ])

    var grid_size := Vector3i(2, 2, 2)
    var grid_origin := Vector3(0.25, 0.25, 0.25)

    if _test_field.is_empty():
        var block_origin := Vector3i(
            _terrain.to_local(origin).floor()
        ) - Vector3i(4, 4, 4)

        var field := _query.capture_field(
            block_origin, Vector3i(8, 8, 8)
        )

        if not field["available"]:
            print("HYD_GEO6B2_INCONCLUSIVE unavailable")
            return

        var control := _query.sample_field_batch(field, points)

        var grid_control := _query.sample_field_grid(
            field, grid_size, grid_origin, Vector3.ONE
        )

        if control.size() != 2 or grid_control.size() != 8:
            print("HYD_GEO6B2_FAIL initial control")
            return

        for value in control:
            if not is_finite(value):
                print("HYD_GEO6B2_FAIL invalid control")
                return

        for value in grid_control:
            if not is_finite(value):
                print("HYD_GEO6B2_FAIL invalid grid control")
                return

        _geo6b2_control_batch = control.duplicate()
        _geo6b2_control_grid = grid_control.duplicate()
        _test_field = field
        _test_unloaded = false
        certification_status = "CAPTURED"

        print("HYD_GEO6B2_CAPTURE revision=", revision,
            " origin=", block_origin)
        return

    var field_origin: Vector3i = _test_field["origin"]
    var field_size: Vector3i = _test_field["size"]

    var available := _query._is_region_available(
        AABB(Vector3(field_origin), Vector3(field_size))
    )

    var stale: bool = _test_field["revision"] != revision

    var batch := _query.sample_field_batch(_test_field, points)

    var grid := _query.sample_field_grid(
        _test_field, grid_size, grid_origin, Vector3.ONE
    )

    var rejected := batch.is_empty() and grid.is_empty()

    if stale:
        var status := "PASS" if rejected else "FAIL"

        if not available and rejected:
            status = "INCONCLUSIVE"

        certification_status = "EDIT_" + status

        print("HYD_GEO6B2_EDIT status=", status,
            " old_revision=", _test_field["revision"],
            " new_revision=", revision,
            " available=", available,
            " rejected=", rejected)

        _test_field.clear()
        return

    if not available:
        certification_status = "STREAMING_PASS" if rejected else "FAIL"
        _test_unloaded = rejected

        print("HYD_GEO6B2_STREAMING status=",
            "PASS" if rejected else "FAIL",
            " revision=", revision,
            " available=", available,
            " rejected=", rejected)
        return

    var fresh := _query.capture_field(field_origin, field_size)

    var fresh_batch := _query.sample_field_batch(fresh, points)

    var fresh_grid := _query.sample_field_grid(
        fresh, grid_size, grid_origin, Vector3.ONE
    )

    var geo7: bool = OS.get_environment("HYD_GEO7") == "1"
    var consistent: bool = (
        fresh["available"]
        and fresh_batch.size() == 2
        and fresh_grid.size() == 8
        and fresh["bytes"] == _test_field["bytes"]
        and fresh_batch == _geo6b2_control_batch
        and fresh_grid == _geo6b2_control_grid
    )
    if geo7 and _test_unloaded:
        consistent = consistent and rejected and int(fresh["generation"]) > int(_test_field["generation"])
    else:
        consistent = consistent and batch == fresh_batch and grid == fresh_grid
    print("HYD_GEO6B2_GENERATION geo7=", geo7,
        " old=", _test_field.get("generation", -1),
        " fresh=", fresh.get("generation", -1),
        " rejected=", rejected,
        " bytes_equal=", fresh["bytes"] == _test_field["bytes"])

    var phase := "RECOVERY" if _test_unloaded else "STABLE"

    certification_status = phase + "_PASS" if consistent else "FAIL"

    print("HYD_GEO6B2_", phase, " status=",
        "PASS" if consistent else "FAIL",
        " revision=", revision,
        " available=", available,
        " consistent=", consistent)



func certify_production_api(origin: Vector3) -> void:
    certification_status = "FAIL"
    var block_origin := Vector3i(
        _terrain.to_local(origin).floor()
    ) - Vector3i(10, 10, 10)

    var size := Vector3i(21, 21, 21)
    var grid_size := Vector3i(20, 20, 20)
    var grid_origin := Vector3(0.25, 0.5, 0.75)

    var start := Time.get_ticks_usec()
    var field := _query.capture_field(block_origin, size)
    var capture_us := Time.get_ticks_usec() - start

    if not field["available"]:
        print("HYD_GEO6B_INCONCLUSIVE field unavailable")
        return

    var points := PackedVector3Array()

    for x in range(grid_size.x):
        for y in range(grid_size.y):
            for z in range(grid_size.z):
                points.append(
                    Vector3(x, y, z) + grid_origin
                )

    start = Time.get_ticks_usec()

    var batch := _query.sample_field_batch(field, points)

    var batch_us := Time.get_ticks_usec() - start

    start = Time.get_ticks_usec()

    var grid := _query.sample_field_grid(
        field, grid_size, grid_origin, Vector3.ONE
    )

    var grid_us := Time.get_ticks_usec() - start

    if batch.size() != points.size() \
        or grid.size() != points.size():
        print("HYD_GEO6B_FAIL invalid result size")
        return

    var failures := 0
    var sign_mismatches := 0
    var max_error := 0.0
    var solid := 0
    var free := 0

    for i in range(points.size()):
        var reference := _tool.get_voxel_f_interpolated(
            Vector3(block_origin) + points[i]
        )

        if not is_finite(reference) \
            or not is_finite(batch[i]) \
            or not is_finite(grid[i]):
            failures += 1
            continue

        var error := maxf(
            absf(reference - batch[i]),
            absf(reference - grid[i])
        )

        max_error = maxf(max_error, error)

        if error > 0.0001:
            failures += 1

        if (reference <= 0.0) != (batch[i] <= 0.0) \
            or (reference <= 0.0) != (grid[i] <= 0.0):
            sign_mismatches += 1

        if reference <= 0.0:
            solid += 1
        else:
            free += 1

    var rejected := 0

    # Simulate an obsolete snapshot without changing
    # the real terrain revision.
    var stale := field.duplicate()
    stale["revision"] = revision - 1

    if _query.sample_field_batch(stale, points).is_empty():
        rejected += 1

    if _query.sample_field_grid(
        stale, grid_size, grid_origin, Vector3.ONE
    ).is_empty():
        rejected += 1

    # Unavailable distant region.
    var distant := _query.capture_field(
        block_origin + Vector3i(10000, 0, 10000),
        size
    )

    if not distant["available"]:
        rejected += 1

    if _query.sample_field_batch(distant, points).is_empty():
        rejected += 1

    if _query.sample_field_grid(
        distant, grid_size, grid_origin, Vector3.ONE
    ).is_empty():
        rejected += 1

    # Invalid capture dimensions.
    var invalid := _query.capture_field(
        block_origin, Vector3i(1, 21, 21)
    )

    if not invalid["available"]:
        rejected += 1

    # Excessive capture dimensions.
    var excessive := _query.capture_field(
        block_origin, Vector3i(1000, 1000, 1000)
    )

    if not excessive["available"]:
        rejected += 1

    # Individual invalid positions inside a batch.
    var invalid_points := PackedVector3Array([
        Vector3(-1, 0, 0),
        Vector3(20, 0, 0),
        Vector3(NAN, 0, 0),
        Vector3(INF, 0, 0)
    ])

    var invalid_results := _query.sample_field_batch(
        field, invalid_points
    )

    var nan_count := 0

    for value in invalid_results:
        if is_nan(value):
            nan_count += 1

    if nan_count != 4 or invalid_results.size() != 4:
        failures += 1

    # Reuse the same captured field.
    var repeated := _query.sample_field_batch(field, points)
    var reuse_ok := repeated == batch

    if not reuse_ok:
        failures += 1

    if rejected != 7:
        failures += 1

    var status := "PASS"

    if failures > 0 or sign_mismatches > 0:
        status = "FAIL"

    certification_status = status
    print("HYD_GEO6B_SUMMARY status=", status,
        " revision=", revision,
        " points=", points.size(),
        " solid=", solid,
        " free=", free,
        " max_error=", max_error,
        " sign_mismatches=", sign_mismatches,
        " rejected=", rejected,
        " nan_count=", nan_count,
        " reuse_ok=", reuse_ok,
        " failures=", failures,
        " capture_ms=", capture_us / 1000.0,
        " batch_ms=", batch_us / 1000.0,
        " grid_ms=", grid_us / 1000.0)


func certify_native_limits() -> void:
    certification_status = "FAIL"
    var native := SpatialFieldQuery.new()

    var bytes := PackedByteArray()
    bytes.resize(16)

    var values := PackedFloat32Array()
    values.resize(8)

    var points := PackedVector3Array([
        Vector3(0.5, 0.5, 0.5)
    ])

    var valid_size := Vector3i(2, 2, 2)
    var failures := 0
    var rejected := 0

    var extreme_sizes: Array[Vector3i] = [
        Vector3i(2147483647, 2147483647, 2147483647),
        Vector3i(2147483647, 2, 2),
        Vector3i(1000, 1000, 1000),
        Vector3i(5000001, 2, 2),
        Vector3i(-2147483647, 2, 2),
        Vector3i(0, 2, 2)
    ]

    for size in extreme_sizes:
        var raw_result := native.interpolate_sdf16_batch(
            bytes, size, points
        )

        var float_result := native.interpolate_batch(
            values, size, points
        )

        var grid_result := native.interpolate_sdf16_grid(
            bytes, size, Vector3i.ONE,
            Vector3.ZERO, Vector3.ONE
        )

        for result in [
            raw_result, float_result, grid_result
        ]:
            if result.is_empty():
                rejected += 1
            else:
                failures += 1

    var extreme_grids: Array[Vector3i] = [
        Vector3i(2147483647, 2147483647, 2147483647),
        Vector3i(10000001, 1, 1),
        Vector3i(1000, 1000, 1000),
        Vector3i(10000000, 1, 2),
        Vector3i(-1, 1, 1),
        Vector3i(0, 1, 1)
    ]

    for grid in extreme_grids:
        var result := native.interpolate_sdf16_grid(
            bytes, valid_size, grid,
            Vector3.ZERO, Vector3.ONE
        )

        if result.is_empty():
            rejected += 1
        else:
            failures += 1

    var invalid_bytes := PackedByteArray()

    var invalid_result := native.interpolate_sdf16_grid(
        invalid_bytes, valid_size,
        Vector3i(10000000, 1, 1),
        Vector3.ZERO, Vector3.ONE
    )

    if invalid_result.is_empty():
        rejected += 1
    else:
        failures += 1

    var control := native.interpolate_sdf16_batch(
        bytes, valid_size, points
    )

    var control_ok := (
        control.size() == 1
        and control[0] == 0.0
    )

    if not control_ok:
        failures += 1

    certification_status = "PASS" if failures == 0 and rejected == 25 else "FAIL"
    print("HYD_GEO6A_SUMMARY status=",
        "PASS" if failures == 0 else "FAIL",
        " rejected=", rejected,
        " expected_rejected=25",
        " control_ok=", control_ok,
        " failures=", failures)


func certify_native_contract() -> void:
    certification_status = "FAIL"
    var native := SpatialFieldQuery.new()
    var size := Vector3i(5, 6, 7)

    var values := PackedFloat32Array()
    values.resize(size.x * size.y * size.z)

    var bytes := PackedByteArray()
    bytes.resize(values.size() * 2)

    for z in range(size.z):
        for x in range(size.x):
            for y in range(size.y):
                var i := z * size.x * size.y + x * size.y + y
                var raw := 100 * x + 200 * y - 300 * z

                values[i] = float(raw) / 32767.0 * 500.0
                bytes.encode_s16(i * 2, raw)

    var points := PackedVector3Array([
        Vector3.ZERO,
        Vector3(0.125, 0.25, 0.5),
        Vector3(1.5, 2.25, 3.75),
        Vector3(3.999, 4.999, 5.999),
        Vector3(2, 3, 4),
        Vector3(0, 0, 0.001),
        Vector3(0.001, 0, 0),
        Vector3(-0.001, 0, 0),
        Vector3(0, -0.001, 0),
        Vector3(0, 0, -0.001),
        Vector3(4, 0, 0),
        Vector3(0, 5, 0),
        Vector3(0, 0, 6),
        Vector3(100, 100, 100),
        Vector3(NAN, 0, 0),
        Vector3(0, INF, 0),
        Vector3(0, 0, -INF)
    ])

    var float_results := native.interpolate_batch(
        values, size, points
    )

    var raw_results := native.interpolate_sdf16_batch(
        bytes, size, points
    )

    if float_results.size() != points.size() \
        or raw_results.size() != points.size():
        print("HYD_GEO4B_FAIL invalid result size")
        return

    var failures := 0
    var valid := 0
    var rejected := 0
    var max_error := 0.0

    for i in range(points.size()):
        var p := points[i]
        var a := float_results[i]
        var b := raw_results[i]

        if i < 7:
            var expected := (
                100.0 * p.x
                + 200.0 * p.y
                - 300.0 * p.z
            ) / 32767.0 * 500.0

            var error := maxf(
                absf(a - expected),
                absf(b - expected)
            )

            max_error = maxf(max_error, error)

            if not is_finite(a) \
                or not is_finite(b) \
                or error > 0.0001:
                failures += 1
            else:
                valid += 1

        else:
            if is_nan(a) and is_nan(b):
                rejected += 1
            else:
                failures += 1

        print("HYD_GEO4B_POINT index=", i,
            " position=", p,
            " float=", a,
            " raw=", b)

    var invalid_buffers := 0

    var truncated := bytes.duplicate()
    truncated.resize(bytes.size() - 1)

    if native.interpolate_sdf16_batch(
        truncated, size, points
    ).is_empty():
        invalid_buffers += 1
    else:
        failures += 1

    if native.interpolate_sdf16_batch(
        bytes, Vector3i(1, 6, 7), points
    ).is_empty():
        invalid_buffers += 1
    else:
        failures += 1

    if native.interpolate_batch(
        PackedFloat32Array(), size, points
    ).is_empty():
        invalid_buffers += 1
    else:
        failures += 1

    if native.interpolate_sdf16_batch(
        bytes, Vector3i(5, 6, 8), points
    ).is_empty():
        invalid_buffers += 1
    else:
        failures += 1

    var grid_queries := 0
    var grid_size := Vector3i(4, 4, 4)
    var grid_origin := Vector3(0.125, 0.25, 0.375)

    var steps: Array[Vector3] = [
        Vector3(0.125, 0.125, 0.125),
        Vector3(0.25, 0.25, 0.25),
        Vector3(0.5, 0.5, 0.5),
        Vector3(1, 1, 1),
        Vector3(0.25, 0.5, 1.25)
    ]

    for step in steps:
        var results := native.interpolate_sdf16_grid(
            bytes, size, grid_size, grid_origin, step
        )

        if results.size() != 64:
            failures += 1
            continue

        var n := 0

        for x in range(grid_size.x):
            for y in range(grid_size.y):
                for z in range(grid_size.z):
                    var p := grid_origin \
                        + Vector3(x, y, z) * step

                    var expected := (
                        100.0 * p.x
                        + 200.0 * p.y
                        - 300.0 * p.z
                    ) / 32767.0 * 500.0

                    var result := results[n]
                    n += 1
                    grid_queries += 1

                    var error := absf(result - expected)
                    max_error = maxf(max_error, error)

                    if not is_finite(result) \
                        or error > 0.0001:
                        failures += 1

    var invalid_grids := 0

    if native.interpolate_sdf16_grid(
        bytes, size, Vector3i(0, 4, 4),
        grid_origin, Vector3.ONE
    ).is_empty():
        invalid_grids += 1
    else:
        failures += 1

    if native.interpolate_sdf16_grid(
        bytes, size, Vector3i(4, 4, 4),
        Vector3(NAN, 0, 0), Vector3.ONE
    ).is_empty():
        invalid_grids += 1
    else:
        failures += 1

    if native.interpolate_sdf16_grid(
        bytes, size, Vector3i(4, 4, 4),
        grid_origin, Vector3(INF, 1, 1)
    ).is_empty():
        invalid_grids += 1
    else:
        failures += 1

    var status := "PASS" if failures == 0 else "FAIL"

    certification_status = status
    print("HYD_GEO4B_SUMMARY status=", status,
        " valid=", valid,
        " rejected=", rejected,
        " invalid_buffers=", invalid_buffers,
        " invalid_grids=", invalid_grids,
        " grid_queries=", grid_queries,
        " max_error=", max_error,
        " failures=", failures)


func certify_world_bounds(origin: Vector3) -> void:
    certification_status = "FAIL"
    var bounds: AABB = _terrain.get_voxel_bounds()
    var local_origin := _terrain.to_local(origin).floor()

    var tests: Array[AABB] = [
        AABB(bounds.position - Vector3(4, 0, 0), Vector3(8, 8, 8)),
        AABB(bounds.position - Vector3(16, 0, 0), Vector3(8, 8, 8)),
        AABB(bounds.end - Vector3(4, 4, 4), Vector3(8, 8, 8)),
        AABB(bounds.end + Vector3.ONE, Vector3(8, 8, 8)),
        AABB(local_origin, Vector3.ZERO),
        AABB(local_origin, Vector3(-1, 8, 8)),
        AABB(Vector3(INF, 0, 0), Vector3.ONE),
        AABB(Vector3(NAN, 0, 0), Vector3.ONE)
    ]

    var rejected := 0
    var failures := 0

    for i in range(tests.size()):
        var available := _query._is_region_available(tests[i])

        if available:
            failures += 1
        else:
            rejected += 1

        print("HYD_GEO4A_CASE index=", i,
            " available=", available)

    var control := _query._is_region_available(
        AABB(local_origin, Vector3(2, 2, 2))
    )

    var status := "PASS"

    if failures > 0:
        status = "FAIL"
    elif not control:
        status = "INCONCLUSIVE"

    certification_status = status
    print("HYD_GEO4A_SUMMARY status=", status,
        " world_bounds=", bounds,
        " rejected=", rejected,
        " failures=", failures,
        " valid_control=", control)


func certify_partial_buffers(origin: Vector3) -> void:
    certification_status = "FAIL"
    var anchor := Vector3(34, 11, 50)

    var partial := 0
    var rejected := 0
    var failures := 0
    var fully_known := 0
    var fully_unknown := 0

    for distance in range(0, 257):
        var center := anchor + Vector3(distance, 0, 0)

        var local_center := _terrain.to_local(center)
        var block_origin := Vector3i(
            local_center.floor()
        ) - Vector3i(3, 3, 3)

        var size := Vector3i(8, 8, 8)

        var available := 0
        var unavailable := 0

        for x in range(size.x):
            for y in range(size.y):
                for z in range(size.z):
                    var p := block_origin + Vector3i(x, y, z)

                    var bounds := AABB(
                        Vector3(p), Vector3.ONE
                    )

                    if _tool.is_area_editable(bounds):
                        available += 1
                    else:
                        unavailable += 1

        var full_bounds := AABB(
            Vector3(block_origin), Vector3(size)
        )

        var full_available := _tool.is_area_editable(
            full_bounds
        )

        if available > 0 and unavailable > 0:
            partial += 1

            var result := certify_edit_region(center)

            if not full_available \
                and result["status"] == "UNKNOWN":
                rejected += 1
            else:
                failures += 1

            print("HYD_GEO3B_PARTIAL center=", center,
                " available=", available,
                " unavailable=", unavailable,
                " full_available=", full_available,
                " status=", result["status"])

        elif unavailable == 0:
            fully_known += 1

            if not full_available:
                failures += 1

        elif available == 0:
            fully_unknown += 1

            if full_available:
                failures += 1

    var status := "PASS"

    if failures > 0:
        status = "FAIL"
    elif partial == 0:
        status = "INCONCLUSIVE"

    certification_status = status
    print("HYD_GEO3B_SUMMARY status=", status,
        " player=", origin,
        " revision=", revision,
        " partial=", partial,
        " rejected=", rejected,
        " fully_known=", fully_known,
        " fully_unknown=", fully_unknown,
        " failures=", failures)


func certify_streaming(origin: Vector3) -> void:
    certification_status = "FAIL"
    var anchor := Vector3(34, 11, 50)

    var known := 0
    var unknown := 0
    var recovered := 0
    var unloaded := 0
    var stable := 0
    var mismatches := 0
    var failures := 0
    var first_unknown := -1

    var current: Dictionary = {}

    for distance in range(0, 257, 4):
        var p := anchor + Vector3(distance, 0, 0)
        var result := _query.sample(p)

        current[distance] = result

        if result["state"] == QUERY.State.UNKNOWN:
            unknown += 1

            if first_unknown == -1:
                first_unknown = distance

            if result["sdf"] != null:
                failures += 1
        else:
            known += 1

            if result["sdf"] == null:
                failures += 1
            elif not is_finite(float(result["sdf"])):
                failures += 1

        if _streaming_baseline.has(distance):
            var previous: Dictionary = _streaming_baseline[distance]

            if previous["state"] == QUERY.State.UNKNOWN:
                if result["state"] != QUERY.State.UNKNOWN:
                    recovered += 1
            elif result["state"] == QUERY.State.UNKNOWN:
                unloaded += 1
            elif previous["revision"] == result["revision"]:
                stable += 1

                if previous["state"] != result["state"]:
                    mismatches += 1
                elif absf(float(previous["sdf"]) \
                    - float(result["sdf"])) > 0.0001:
                    mismatches += 1

        print("HYD_GEO3_POINT distance=", distance,
            " state=", result["state"],
            " sdf=", result["sdf"],
            " revision=", result["revision"])

    var distant := _query.sample(anchor + Vector3(10000, 0, 10000))

    if distant["state"] != QUERY.State.UNKNOWN or distant["sdf"] != null:
        failures += 1

    var batch_pass := 0
    var batch_unknown := 0
    var batch_fail := 0

    for distance in range(0, 257, 16):
        var p := anchor + Vector3(distance, 0, 0)
        var result := certify_edit_region(p)

        match result["status"]:
            "PASS":
                batch_pass += 1
            "UNKNOWN":
                batch_unknown += 1
            _:
                batch_fail += 1

        print("HYD_GEO3_BATCH distance=", distance,
            " result=", result)

    var status := "PASS"

    if failures > 0 or mismatches > 0 or batch_fail > 0:
        status = "FAIL"
    elif known == 0 or unknown == 0:
        status = "INCONCLUSIVE"

    certification_status = status
    print("HYD_GEO3_SUMMARY status=", status,
        " player=", origin,
        " revision=", revision,
        " known=", known,
        " unknown=", unknown,
        " first_unknown=", first_unknown,
        " recovered=", recovered,
        " unloaded=", unloaded,
        " stable=", stable,
        " mismatches=", mismatches,
        " failures=", failures,
        " distant_unknown=", distant["state"] == QUERY.State.UNKNOWN,
        " batch_pass=", batch_pass,
        " batch_unknown=", batch_unknown,
        " batch_fail=", batch_fail)

    streaming_result = {"known": known, "unknown": unknown, "unloaded": unloaded, "recovered": recovered, "stable": stable, "failures": failures + mismatches + batch_fail, "batch_pass": batch_pass, "batch_unknown": batch_unknown}
    _streaming_baseline = current


func certify_surfaces(origin: Vector3) -> void:
    certification_status = "FAIL"
    var block_origin := Vector3i(
        _terrain.to_local(origin).floor()
    ) - Vector3i(12, 12, 12)

    var size := Vector3i(25, 25, 25)
    var bounds := AABB(Vector3(block_origin), Vector3(size))
    var c := VoxelBuffer.CHANNEL_SDF

    if not _query._is_region_available(bounds):
        print("HYD_GEO2_ABORT unavailable")
        return

    var buffer := VoxelBuffer.new()
    buffer.create(size.x, size.y, size.z)
    _tool.copy(block_origin, buffer, 1 << c, false)

    if buffer.get_channel_depth(c) != VoxelBuffer.DEPTH_16_BIT:
        print("HYD_GEO2_ABORT unsupported depth")
        return

    buffer.decompress_channel(c)
    var bytes := buffer.get_channel_as_byte_array(c)

    if bytes.size() != size.x * size.y * size.z * 2:
        print("HYD_GEO2_ABORT invalid bytes")
        return

    var native := SpatialFieldQuery.new()
    var points := PackedVector3Array()
    var references := PackedFloat32Array()

    var surface_cells := 0
    var near_zero := 0
    var very_near_zero := 0
    var exact_zero := 0

    for x in range(size.x - 1):
        for y in range(size.y - 1):
            for z in range(size.z - 1):
                var low := INF
                var high := -INF

                for dx in range(2):
                    for dy in range(2):
                        for dz in range(2):
                            var v := buffer.get_voxel_f(
                                x + dx, y + dy, z + dz, c
                            )
                            low = minf(low, v)
                            high = maxf(high, v)

                if low > 0.0 or high <= 0.0:
                    continue

                surface_cells += 1

                for dx in range(1, 8):
                    for dy in range(1, 8):
                        for dz in range(1, 8):
                            var p := Vector3(x, y, z) \
                                + Vector3(dx, dy, dz) / 8.0

                            var reference := _tool.get_voxel_f_interpolated(
                                Vector3(block_origin) + p
                            )

                            if not is_finite(reference):
                                print("HYD_GEO2_ABORT invalid reference")
                                return

                            if absf(reference) > 0.1:
                                continue

                            points.append(p)
                            references.append(reference)
                            near_zero += 1

                            if absf(reference) <= 0.001:
                                very_near_zero += 1

                            if reference == 0.0:
                                exact_zero += 1

    if points.is_empty():
        print("HYD_GEO2_INCONCLUSIVE no surface samples")
        return

    var results := native.interpolate_sdf16_batch(
        bytes, size, points
    )

    if results.size() != points.size():
        print("HYD_GEO2_FAIL invalid result size")
        return

    var max_error := 0.0
    var mismatches := 0
    var sign_mismatches := 0
    var invalid := 0
    var solid := 0
    var free := 0

    for i in range(points.size()):
        var reference := references[i]
        var result := results[i]

        if not is_finite(result):
            invalid += 1
            continue

        var error := absf(reference - result)
        max_error = maxf(max_error, error)

        if error > 0.0001:
            mismatches += 1

        if (reference <= 0.0) != (result <= 0.0):
            sign_mismatches += 1

            if sign_mismatches <= 10:
                print("HYD_GEO2_SIGN_ERROR position=",
                    Vector3(block_origin) + points[i],
                    " reference=", reference,
                    " native=", result)

        if result <= 0.0:
            solid += 1
        else:
            free += 1

    var status := "PASS"

    if mismatches > 0 or sign_mismatches > 0 or invalid > 0:
        status = "FAIL"
    elif solid == 0 or free == 0 or very_near_zero == 0:
        status = "INCONCLUSIVE"

    certification_status = status
    print("HYD_GEO2 status=", status,
        " revision=", revision,
        " origin=", origin,
        " surface_cells=", surface_cells,
        " queries=", points.size(),
        " near_zero=", near_zero,
        " very_near_zero=", very_near_zero,
        " exact_zero=", exact_zero,
        " solid=", solid,
        " free=", free,
        " max_error=", max_error,
        " mismatches=", mismatches,
        " sign_mismatches=", sign_mismatches,
        " invalid=", invalid)


func certify_edit_region(center: Vector3) -> Dictionary:
    var local_center := _terrain.to_local(center)
    var block_origin := Vector3i(local_center.floor()) - Vector3i(3, 3, 3)
    var size := Vector3i(8, 8, 8)
    var grid_size := Vector3i(14, 14, 14)
    var grid_origin := Vector3(0.25, 0.25, 0.25)
    var step := Vector3(0.5, 0.5, 0.5)
    var bounds := AABB(Vector3(block_origin), Vector3(size))
    var c := VoxelBuffer.CHANNEL_SDF

    if not _query._is_region_available(bounds):
        return {"status": "UNKNOWN", "revision": revision}

    var buffer := VoxelBuffer.new()
    buffer.create(size.x, size.y, size.z)
    _tool.copy(block_origin, buffer, 1 << c, false)

    if buffer.get_channel_depth(c) != VoxelBuffer.DEPTH_16_BIT:
        return {"status": "FAIL_DEPTH", "revision": revision}

    buffer.decompress_channel(c)
    var bytes := buffer.get_channel_as_byte_array(c)

    if bytes.size() != size.x * size.y * size.z * 2:
        return {"status": "FAIL_BYTES", "revision": revision}

    var native := SpatialFieldQuery.new()
    var results := native.interpolate_sdf16_grid(
        bytes, size, grid_size, grid_origin, step
    )

    var count := grid_size.x * grid_size.y * grid_size.z

    if results.size() != count:
        return {"status": "FAIL_SIZE", "revision": revision}

    var max_error := 0.0
    var mismatches := 0
    var sign_mismatches := 0
    var invalid := 0
    var solid := 0
    var free := 0
    var n := 0

    for x in range(grid_size.x):
        for y in range(grid_size.y):
            for z in range(grid_size.z):
                var p := Vector3(block_origin) \
                    + grid_origin \
                    + Vector3(x, y, z) * step

                var reference := _tool.get_voxel_f_interpolated(p)
                var result := results[n]
                n += 1

                if not is_finite(result) or not is_finite(reference):
                    invalid += 1
                    continue

                var error := absf(reference - result)
                max_error = maxf(max_error, error)

                if error > 0.0001:
                    mismatches += 1

                if (reference <= 0.0) != (result <= 0.0):
                    sign_mismatches += 1

                if result <= 0.0:
                    solid += 1
                else:
                    free += 1

    var status := "PASS"

    if mismatches > 0 or sign_mismatches > 0 or invalid > 0:
        status = "FAIL"

    return {
        "status": status,
        "revision": revision,
        "queries": count,
        "solid": solid,
        "free": free,
        "max_error": max_error,
        "mismatches": mismatches,
        "sign_mismatches": sign_mismatches,
        "invalid": invalid
    }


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

    if not _query._is_region_available(bounds):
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


