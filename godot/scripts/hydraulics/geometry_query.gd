extends RefCounted

enum State {
    UNKNOWN,
    SOLID,
    FREE
}

var _terrain: VoxelLodTerrain
var _tool: VoxelToolLodTerrain
var revision: int = 0
var _native := SpatialFieldQuery.new()
var _geo7_gate: RefCounted
var _geo7_binding_fault := false

func configure_geo7_gate(gate: RefCounted) -> void:
    if _geo7_gate != null and gate != _geo7_gate:
        _geo7_binding_fault = true
        return
    _geo7_gate = gate

func _capture_generation() -> int:
    if _geo7_binding_fault:
        return 0
    return -1 if _geo7_gate == null else _geo7_gate.capture_generation()

func _generation_matches(generation: int) -> bool:
    return generation != 0 and generation == _capture_generation()

var total_queries: int = 0
var unknown_queries: int = 0
var solid_queries: int = 0
var free_queries: int = 0


func configure(terrain: VoxelLodTerrain, initial_revision: int) -> bool:
    if _geo7_gate != null and _terrain != null:
        _geo7_binding_fault = true
        return false
    _terrain = terrain
    revision = initial_revision

    if not is_instance_valid(_terrain):
        return false

    _tool = _terrain.get_voxel_tool() as VoxelToolLodTerrain

    if _tool == null:
        return false

    _tool.channel = VoxelBuffer.CHANNEL_SDF
    return true

func _is_region_available(bounds: AABB) -> bool:
    if not is_instance_valid(_terrain) or _tool == null:
        return false

    if not bounds.position.is_finite():
        return false

    if not bounds.size.is_finite():
        return false

    if bounds.size.x <= 0.0 \
        or bounds.size.y <= 0.0 \
        or bounds.size.z <= 0.0:
        return false

    if not bounds.end.is_finite():
        return false

    var world_bounds: AABB = _terrain.get_voxel_bounds()

    if not world_bounds.encloses(bounds):
        return false

    return _tool.is_area_editable(bounds)

func capture_field(
    local_origin: Vector3i,
    size: Vector3i
) -> Dictionary:
    var generation := _capture_generation()
    var result := {
        "generation": generation,
        "available": false,
        "origin": local_origin,
        "size": size,
        "revision": revision,
        "bytes": PackedByteArray()
    }

    if generation == 0 or size.x < 2 or size.y < 2 or size.z < 2:
        return result

    const MAX_VALUES := 10000000

    var xy: int = int(size.x) * int(size.y)

    if xy > MAX_VALUES / size.z:
        return result

    var count: int = xy * size.z

    var bounds := AABB(
        Vector3(local_origin),
        Vector3(size)
    )

    if not _is_region_available(bounds):
        return result

    var buffer := VoxelBuffer.new()
    buffer.create(size.x, size.y, size.z)

    _tool.copy(
        local_origin,
        buffer,
        1 << VoxelBuffer.CHANNEL_SDF,
        false
    )

    if buffer.get_channel_depth(
        VoxelBuffer.CHANNEL_SDF
    ) != VoxelBuffer.DEPTH_16_BIT:
        return result

    buffer.decompress_channel(
        VoxelBuffer.CHANNEL_SDF
    )

    var bytes := buffer.get_channel_as_byte_array(
        VoxelBuffer.CHANNEL_SDF
    )

    if bytes.size() != count * 2:
        return result

    if not _is_region_available(bounds) or result["revision"] != revision or not _generation_matches(generation):
        return result

    result["available"] = true
    result["bytes"] = bytes

    return result

func sample_field_batch(
    field: Dictionary,
    local_points: PackedVector3Array
) -> PackedFloat32Array:
    if not field.get("available", false):
        return PackedFloat32Array()

    if field.get("revision", -1) != revision or not _generation_matches(field.get("generation", -1)):
        return PackedFloat32Array()

    var origin: Vector3i = field["origin"]
    var size: Vector3i = field["size"]

    if not _is_region_available(
        AABB(Vector3(origin), Vector3(size))
    ):
        return PackedFloat32Array()

    var values := _native.interpolate_sdf16_batch(
        field["bytes"],
        size,
        local_points
    )
    return values if _generation_matches(field.get("generation", -1)) else PackedFloat32Array()


func sample_field_grid(
    field: Dictionary,
    grid_size: Vector3i,
    origin: Vector3,
    step: Vector3
) -> PackedFloat32Array:
    if not field.get("available", false):
        return PackedFloat32Array()

    if field.get("revision", -1) != revision or not _generation_matches(field.get("generation", -1)):
        return PackedFloat32Array()

    var field_origin: Vector3i = field["origin"]
    var size: Vector3i = field["size"]

    if not _is_region_available(
        AABB(Vector3(field_origin), Vector3(size))
    ):
        return PackedFloat32Array()

    var values := _native.interpolate_sdf16_grid(
        field["bytes"],
        size,
        grid_size,
        origin,
        step
    )
    return values if _generation_matches(field.get("generation", -1)) else PackedFloat32Array()


func sample(world_position: Vector3) -> Dictionary:
    total_queries += 1
    var generation := _capture_generation()
    if generation == 0:
        return _unknown()

    if not is_instance_valid(_terrain) or _tool == null:
        return _unknown()

    if not world_position.is_finite():
        return _unknown()

    var local_position := _terrain.to_local(world_position)
    var base := local_position.floor()

    # Conservative region covering interpolation samples.
    var bounds := AABB(base, Vector3(2, 2, 2))

    if not _is_region_available(bounds):
        return _unknown()

    var sdf := _tool.get_voxel_f_interpolated(local_position)

    if not is_finite(sdf) or not _generation_matches(generation):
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


# Shared GEO capture entry point for one native root. No independent SDF cache.
func capture_scout_root(root: Vector3i, expected_revision: int) -> Dictionary:
    if expected_revision != revision:
        return {"available": false, "origin": root, "size": Vector3i(2, 2, 2), "revision": revision, "bytes": PackedByteArray()}
    return capture_field(root, Vector3i(2, 2, 2))

func read_scout_root(root: Vector3i, expected_revision: int) -> PackedFloat32Array:
    var capture := capture_scout_root(root, expected_revision)
    if not capture.get("available", false) or revision != expected_revision:
        return PackedFloat32Array()
    var corners := _native.scout_root_corners(capture["bytes"], capture["origin"], root, capture["revision"], revision, true)
    return corners if _generation_matches(capture.get("generation", -1)) else PackedFloat32Array()

# Availability is independent of geometry revision; no SDF copy is needed.
func scout_root_available(root: Vector3i) -> bool:
    var generation := _capture_generation()
    return generation != 0 and _is_region_available(AABB(Vector3(root), Vector3(2, 2, 2))) and _generation_matches(generation)

# Union of the 2x2x2 interpolation neighborhoods of every swept root.
func scout_region_available(lo: Vector3i, hi: Vector3i, expected_revision: int, generation: int) -> bool:
    if revision != expected_revision or not _generation_matches(generation):
        return false
    var size := hi - lo + Vector3i(2,2,2)
    return _is_region_available(AABB(Vector3(lo), Vector3(size))) and revision == expected_revision and _generation_matches(generation)


# Owner capture for the observational collider/C5 conjunction. No caller bytes.
func inspect_scout_swept_field(lower: Vector3, upper: Vector3, endpoint: Vector3, contact: bool, recovery: bool, expected_revision: int, generation: int) -> Dictionary:
    var unknown := {"envelope":"UNKNOWN","continuous_clear":false,"support_candidate":false,"authorized":false,"certified":false}
    if revision != expected_revision or not _generation_matches(generation) or not _native.has_method("inspect_scout_swept"):
        return unknown
    if not lower.is_finite() or not upper.is_finite() or not endpoint.is_finite():
        return unknown
    var origin := Vector3i(lower.floor()) - Vector3i.ONE
    var size := Vector3i(upper.floor()) + Vector3i(3,3,3) - origin
    if mini(size.x,mini(size.y,size.z)) < 2 or maxi(size.x,maxi(size.y,size.z)) > 9:
        return unknown
    var capture := capture_field(origin,size)
    if not capture.get("available",false) or capture.get("generation") != generation or capture.get("revision") != expected_revision:
        return unknown
    var evidence: Dictionary = _native.inspect_scout_swept(capture.bytes,origin,size,lower,upper,endpoint,contact,recovery,expected_revision,256)
    return evidence if revision == expected_revision and _generation_matches(generation) else unknown
