extends RefCounted
var _native := DomainSnapshotProbe.new()
var _geometry: RefCounted
var _origin: Vector3i
var _size: Vector3i
var _revision: int
var _generation: int = -1
var _bytes: PackedByteArray
var _clean := true

func cancel() -> void:
    if not _clean:
        _native.cancel_session()
    _geometry = null
    _bytes = PackedByteArray()

func drain(budget: int = 4096, time_us: int = 800) -> Dictionary:
    var result: Dictionary = _native.drain_session(budget, time_us)
    _clean = result.get("status") == "IDLE"
    return result

func _fail(status: String) -> Dictionary:
    cancel()
    return {"status": status, "authorized": false}

func begin(geometry: RefCounted, seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int, prove_shell: bool = false) -> Dictionary:
    cancel()
    if not _clean:
        var cleanup: Dictionary = drain()
        if cleanup.get("status") != "IDLE":
            return {"status": "BUSY", "authorized": false}
    if not is_instance_valid(geometry):
        return _fail("INVALID")
    for axis in range(3):
        if lo[axis] < -134217728 or hi[axis] > 134217726 or hi[axis] < lo[axis] or int(hi[axis]) - int(lo[axis]) > 30:
            return _fail("INVALID")
        if int(seed[axis]) < int(lo[axis])*16 or int(seed[axis]) >= (int(hi[axis])+1)*16:
            return _fail("INVALID")
    _geometry = geometry
    _origin = lo
    _size = hi - lo + Vector3i(2,2,2)
    _revision = geometry.revision
    var field: Dictionary = geometry.capture_field(_origin, _size)
    if geometry.revision != _revision or field.get("revision", -1) != _revision:
        return _fail("STALE")
    if not field.get("available", false):
        return _fail("UNKNOWN")
    if field.get("origin") != _origin or field.get("size") != _size:
        return _fail("INVALID")
    _generation = int(field.get("generation", -1))
    if _generation == 0:
        return _fail("UNKNOWN")
    _bytes = field.get("bytes", PackedByteArray())
    _clean = false
    var result: Dictionary = _native.begin_session(_bytes, lo, _size, _revision, seed, hi, ceiling, prove_shell)
    if result.get("status") != "PENDING":
        cancel()
    return result

func advance(budget: int = 4096, time_us: int = 1000, publication_session: V3WorldSession = null) -> Dictionary:
    if not is_instance_valid(_geometry):
        return _fail("INVALID")
    if _geometry.revision != _revision:
        return _fail("STALE")
    var started := Time.get_ticks_usec()
    var field: Dictionary = _geometry.capture_field(_origin, _size)
    if _geometry.revision != _revision or field.get("revision", -1) != _revision:
        return _fail("STALE")
    if not field.get("available", false):
        return _fail("UNKNOWN")
    if int(field.get("generation", -1)) != _generation:
        return _fail("STALE")
    if field.get("origin") != _origin or field.get("size") != _size or field.get("bytes") != _bytes:
        return _fail("STALE")
    var capture_us := Time.get_ticks_usec() - started
    if capture_us >= time_us:
        return {"status": "PENDING", "authorized": false, "capture_us": capture_us, "total_us": capture_us}
    var result: Dictionary = _native.step_session(_revision, true, budget, time_us - capture_us)
    if _geometry.revision != _revision:
        return _fail("STALE")
    if not _geometry._generation_matches(_generation):
        return _fail("STALE")
    result["generation"] = _generation
    result["capture_us"] = capture_us
    result["total_us"] = Time.get_ticks_usec() - started
    result["revision"] = _revision
    # Envelope closure is only a necessary condition, not a hydraulic
    # certificate: unresolved mixed cells and mesh freshness remain separate.
    if result.get("status") == "LEVEL_REACHED":
        result["envelope_clear_at_level"] = result.has("boundary_at_level") and not result.get("boundary_at_level", true)
        result["containment_certified"] = false
    if result.get("status") == "LEVEL_REACHED" and publication_session != null:
        result["publication_staged"] = publication_session.begin_scout_publication(_native, _generation) == 0
    if result.get("status") != "PENDING":
        cancel()
    return result
