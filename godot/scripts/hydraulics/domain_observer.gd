extends RefCounted
## Read-only snapshot probe. Coordinates are terrain-local; seed and ceiling
## are in sixteenths of a voxel. Never authorizes hydraulic use.
var _native := DomainSnapshotProbe.new()

func inspect(geometry: RefCounted, seed_ticks: Vector3i, envelope_lo: Vector3i, envelope_hi: Vector3i, ceiling_ticks: int, budget: int = 4096) -> Dictionary:
    if not is_instance_valid(geometry) or budget < 1 or budget > 4096:
        return _failure("INVALID")
    # Include the positive interpolation halo. Bound capture before allocation.
    for axis in range(3):
        if envelope_lo[axis] < -134217728 or envelope_hi[axis] > 134217726:
            return _failure("INVALID")
        if envelope_hi[axis] < envelope_lo[axis] or int(envelope_hi[axis]) - int(envelope_lo[axis]) > 30:
            return _failure("INVALID")
        if int(seed_ticks[axis]) < int(envelope_lo[axis]) * 16 or int(seed_ticks[axis]) >= (int(envelope_hi[axis]) + 1) * 16:
            return _failure("INVALID")
    var size := envelope_hi - envelope_lo + Vector3i(2, 2, 2)
    var before: int = geometry.revision
    var field: Dictionary = geometry.capture_field(envelope_lo, size)
    if geometry.revision != before or field.get("revision", -1) != before:
        return _failure("STALE")
    if not field.get("available", false):
        return _failure("UNKNOWN")
    if field.get("origin") != envelope_lo or field.get("size") != size:
        return _failure("INVALID")
    var bytes: PackedByteArray = field.get("bytes", PackedByteArray())
    if bytes.size() != size.x * size.y * size.z * 2:
        return _failure("INVALID")
    var result: Dictionary = _native.inspect(bytes, envelope_lo, size, true, before, geometry.revision, seed_ticks, envelope_lo, envelope_hi, ceiling_ticks, budget)
    if geometry.revision != before:
        return _failure("STALE")
    result["authorized"] = false
    result["revision"] = before
    return result

func _failure(status: String) -> Dictionary:
    return {"status": status, "authorized": false}
