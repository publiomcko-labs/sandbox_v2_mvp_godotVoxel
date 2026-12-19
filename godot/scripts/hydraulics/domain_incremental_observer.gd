extends RefCounted
var _native := DomainSnapshotProbe.new()
var _geometry: RefCounted
var _origin: Vector3i
var _size: Vector3i
var _revision: int
var _bytes: PackedByteArray

func cancel() -> void:
    _native.cancel_session()
    _geometry = null
    _bytes = PackedByteArray()

func drain(budget: int = 4096, time_us: int = 800) -> Dictionary:
    return _native.drain_session(budget, time_us)

func _fail(status: String) -> Dictionary:
    cancel()
    return {"status": status, "authorized": false}

func begin(geometry: RefCounted, seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int) -> Dictionary:
    cancel()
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
    _bytes = field.get("bytes", PackedByteArray())
    var result: Dictionary = _native.begin_session(_bytes, lo, _size, _revision, seed, hi, ceiling)
    if result.get("status") != "PENDING":
        cancel()
    return result

func advance(budget: int = 4096, time_us: int = 1000) -> Dictionary:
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
    if field.get("origin") != _origin or field.get("size") != _size or field.get("bytes") != _bytes:
        return _fail("STALE")
    var capture_us := Time.get_ticks_usec() - started
    var result: Dictionary = _native.step_session(_revision, true, budget, time_us)
    if _geometry.revision != _revision:
        return _fail("STALE")
    result["capture_us"] = capture_us
    result["total_us"] = Time.get_ticks_usec() - started
    result["revision"] = _revision
    if result.get("status") != "PENDING":
        cancel()
    return result
