extends RefCounted
# Match the complete bounded DOM discovery, not the former live sample.
const MAX_DOM_VISUAL_CELLS := 65536
const MAX_LAB_VISUAL_CELLS := 262144
const MAX_LAB_SNAPSHOT_SAMPLES := 262144

# Same volume contract as IncrementalProbe::snapshot_shape_allowed.
# For a fixed-level lab, a long shallow capture is not a large cubic one.
static func capture_extent_allowed(lo: Vector3i,hi: Vector3i,fixed_lab: bool) -> bool:
    var count:=1
    for axis in range(3):
        var n:=int(hi[axis])-int(lo[axis])+2
        if n<2 or (not fixed_lab and n>32) or n>MAX_LAB_SNAPSHOT_SAMPLES:
            return false
        count*=n
        if count>MAX_LAB_SNAPSHOT_SAMPLES:
            return false
    return true

var _fixed_lab := false
var _surface := false
var _implicit := false
var _native := DomainSnapshotProbe.new()
var _geometry: RefCounted
var _origin: Vector3i
var _size: Vector3i
var _revision: int
var _generation: int = -1
var _bytes: PackedByteArray
var _clean := true
var _adaptive := false
var _retain_spill_level := false
var _spill_level_ready := false
var _spill_serial: int = 0
var _allowed_lo: Vector3i
var _allowed_hi: Vector3i
var _growth: Dictionary = {}

func cancel() -> void:
    if not _clean:
        _native.cancel_session()
    _growth.clear()
    _adaptive = false
    _fixed_lab = false
    _surface = false
    _implicit = false
    _retain_spill_level = false
    _spill_level_ready = false
    _geometry = null
    _bytes = PackedByteArray()

func drain(budget: int = 4096, time_us: int = 800) -> Dictionary:
    var result: Dictionary = _native.drain_session(budget, time_us)
    _clean = result.get("status") == "IDLE"
    return result

func _fail(status: String) -> Dictionary:
    cancel()
    return {"status": status, "authorized": false}

func begin(geometry: RefCounted, seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int, prove_shell: bool = false, adaptive: bool = false, allowed_lo: Vector3i = Vector3i.ZERO, allowed_hi: Vector3i = Vector3i.ZERO, retain_spill_level: bool = false, clip_free_at_ceiling: bool = false, compact_lab: bool = false) -> Dictionary:
    cancel()
    if not _clean:
        var cleanup: Dictionary = drain()
        if cleanup.get("status") != "IDLE":
            return {"status": "BUSY", "authorized": false}
    if not is_instance_valid(geometry):
        return _fail("INVALID")
    if not capture_extent_allowed(lo,hi,clip_free_at_ceiling) or (adaptive and not capture_extent_allowed(allowed_lo,allowed_hi,clip_free_at_ceiling)):
        return _fail("INVALID")
    for axis in range(3):
        if lo[axis] < -134217728 or hi[axis] > 134217726 or hi[axis] < lo[axis]:
            return _fail("INVALID")
        if int(seed[axis]) < int(lo[axis])*16 or int(seed[axis]) >= (int(hi[axis])+1)*16:
            return _fail("INVALID")
    if adaptive:
        for axis in range(3):
            if allowed_lo[axis] > lo[axis] or allowed_hi[axis] < hi[axis] or allowed_lo[axis] < -134217728 or allowed_hi[axis] > 134217726:
                return _fail("INVALID")
    if (retain_spill_level and not adaptive) or (clip_free_at_ceiling and (not retain_spill_level or not adaptive or prove_shell or OS.get_environment("HYD_SCOUT_VISUAL_LAB")!="1")):
        return _fail("INVALID")
    if compact_lab and (not clip_free_at_ceiling or lo!=allowed_lo or hi!=allowed_hi):
        return _fail("INVALID")
    if retain_spill_level:
        if _spill_serial == 9223372036854775807:
            return _fail("INVALID")
        _spill_serial += 1
    _retain_spill_level = retain_spill_level
    _adaptive = adaptive
    _fixed_lab = clip_free_at_ceiling
    _allowed_lo = allowed_lo
    _allowed_hi = allowed_hi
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
    if _generation <= 0:
        return _fail("UNKNOWN")
    _bytes = field.get("bytes", PackedByteArray())
    _clean = false
    var result: Dictionary = _native.begin_session(_bytes, lo, _size, _revision, seed, hi, ceiling, prove_shell, adaptive, retain_spill_level, clip_free_at_ceiling, compact_lab)
    if result.get("status") != "PENDING":
        cancel()
    return result

# Experimental 12.5 cm horizontal surface producer: no DOM publication.
func begin_surface(geometry: RefCounted, seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int) -> Dictionary:
    cancel()
    if not _clean and drain().get("status")!="IDLE":
        return {"status":"BUSY","authorized":false}
    if OS.get_environment("HYD_SCOUT_VISUAL_LAB")!="1" or not is_instance_valid(geometry) or not capture_extent_allowed(lo,hi,true):
        return _fail("INVALID")
    _geometry=geometry
    _origin=lo
    _size=hi-lo+Vector3i(2,2,2)
    _revision=geometry.revision
    var field: Dictionary=geometry.capture_field(_origin,_size)
    _generation=int(field.get("generation",0))
    _bytes=field.get("bytes",PackedByteArray())
    if not field.get("available",false) or field.get("revision")!=_revision or field.get("origin")!=_origin or field.get("size")!=_size or _generation<=0:
        return _fail("UNKNOWN")
    _clean=false
    _surface=true
    var result: Dictionary=_native.begin_surface(_bytes,_origin,_size,_revision,_generation,seed,ceiling)
    if result.get("status")!="PENDING":
        cancel()
    return result

func surface_current(exact: bool=false) -> bool:
    if not _surface or not is_instance_valid(_geometry) or _geometry.revision!=_revision or not _geometry._generation_matches(_generation):
        return false
    if not exact:
        return true
    var fresh: Dictionary=_geometry.capture_field(_origin,_size)
    return surface_current() and fresh.get("available",false) and fresh.get("revision")==_revision and fresh.get("generation")==_generation and fresh.get("origin")==_origin and fresh.get("size")==_size and fresh.get("bytes")==_bytes

func advance_surface(budget: int,time_us: int) -> Dictionary:
    if not surface_current():
        return _fail("STALE")
    var r: Dictionary=_native.step_surface(_revision,_generation,budget,time_us)
    if not surface_current():
        return _fail("STALE")
    return r

func surface_cells(profile: bool=false) -> Dictionary:
    if not surface_current(profile):
        return {"status":"STALE","authorized":false}
    return _native.surface_cells(_revision,_generation,profile)

# Separate experimental producer. It reads the same owner capture, never
# falls back to column/voxel discovery, and retains the frontier on extension.
func _implicit_capture(lo: Vector3i, hi: Vector3i) -> Dictionary:
    if not capture_extent_allowed(lo,hi,true):
        return {"status":"RESOURCE_LIMIT"}
    var size:=hi-lo+Vector3i(2,2,2)
    var field: Dictionary=_geometry.capture_field(lo,size)
    if _geometry.revision!=_revision or not _geometry._generation_matches(_generation) or field.get("revision")!=_revision:
        return {"status":"STALE"}
    if not field.get("available",false):
        return {"status":"UNKNOWN"}
    if field.get("generation")!=_generation or field.get("origin")!=lo or field.get("size")!=size or field.get("bytes",PackedByteArray()).size()!=size.x*size.y*size.z*2:
        return {"status":"INVALID"}
    field["status"]="CURRENT"
    return field

func begin_implicit(geometry: RefCounted, seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int, generation: int) -> Dictionary:
    cancel()
    if not _clean and drain().get("status")!="IDLE":
        return {"status":"BUSY","authorized":false}
    if OS.get_environment("HYD_SCOUT_VISUAL_LAB")!="1" or not is_instance_valid(geometry) or generation<=0 or not _native.has_method("begin_implicit"):
        return _fail("INVALID")
    _geometry=geometry
    _revision=geometry.revision
    _generation=generation
    var field:=_implicit_capture(lo,hi)
    # If a rectangular envelope straddles unknown terrain, start from the
    # actual free seed's root, not a different producer or fabricated wall.
    if field.get("status") in ["UNKNOWN","RESOURCE_LIMIT"]:
        var r:=Vector3i((Vector3(seed)/16.0).floor())
        field=_implicit_capture(r,r)
    if field.get("status")!="CURRENT":
        return _fail(str(field.get("status","UNKNOWN")))
    _origin=field.origin
    _size=field.size
    _bytes=field.bytes
    _clean=false
    _implicit=true
    var result: Dictionary=_native.begin_implicit(_bytes,_origin,_size,_revision,_generation,(Vector3(seed)+Vector3.ONE*0.5)/16.0,ceiling)
    if result.get("status")!="PENDING":
        cancel()
    return result

func implicit_current(exact: bool=false) -> bool:
    if not _implicit or not is_instance_valid(_geometry) or _geometry.revision!=_revision or not _geometry._generation_matches(_generation):
        return false
    if not exact:
        return true
    var fresh:=_implicit_capture(_origin,_origin+_size-Vector3i(2,2,2))
    return fresh.get("status")=="CURRENT" and fresh.get("bytes")==_bytes

func advance_implicit(budget: int,time_us: int) -> Dictionary:
    if not implicit_current():
        return _fail("STALE")
    var r: Dictionary=_native.step_implicit(_revision,_generation,budget,time_us)
    if not implicit_current():
        return _fail("STALE")
    if r.get("status")!="CAPTURE_REQUIRED":
        return r
    if typeof(r.get("target"))!=TYPE_VECTOR3I:
        return _fail("INVALID")
    var target: Vector3i=r.target
    var old_hi:=_origin+_size-Vector3i(2,2,2)
    var field: Dictionary={}
    # Extend only the side reached by a positive-area portal. Try a real
    # four-root page first, then the smallest exact containing envelope.
    for padding in [3,0]:
        var lo:=_origin
        var hi:=old_hi
        for axis in range(3):
            if target[axis]<_origin[axis]:
                lo[axis]=target[axis]-padding
            elif target[axis]>old_hi[axis]:
                hi[axis]=target[axis]+padding
        field=_implicit_capture(lo,hi)
        if field.get("status")=="CURRENT":
            break
        if field.get("status") in ["STALE","INVALID"]:
            break
    if field.get("status")!="CURRENT":
        r["status"]=field.get("status","UNKNOWN")
        r["capture_boundary"]=target
        return r
    if not _native.extend_implicit(field.bytes,field.origin,field.size,_revision,_generation) or not implicit_current():
        return _fail("STALE")
    _origin=field.origin
    _size=field.size
    _bytes=field.bytes
    r["status"]="PENDING"
    r["capture_extended"]=true
    return r

func implicit_page(cursor: int,budget: int=256) -> Dictionary:
    if not implicit_current():
        return {"status":"STALE","authorized":false}
    return _native.implicit_geometry_page(_revision,_generation,cursor,budget)

func implicit_profile() -> Dictionary:
    if not implicit_current(true):
        return {"status":"STALE","authorized":false}
    return _native.implicit_profile(_revision,_generation)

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
    if _adaptive:
        if publication_session != null:
            return _fail("INVALID")
        if _spill_level_ready:
            return {"status":"SPILL_LEVEL_READY", "authorized":false, "revision":_revision, "generation":_generation}
        return _advance_adaptive(budget, time_us - capture_us, started)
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

# Observational only. The existing GEO capture owner supplies every expansion.
func _advance_adaptive(budget: int, time_us: int, started: int) -> Dictionary:
    var result: Dictionary
    if not _growth.is_empty():
        var fresh: Dictionary = _geometry.capture_field(_growth["origin"], _growth["size"])
        if _geometry.revision != _revision or fresh.get("revision", -1) != _revision or not _geometry._generation_matches(_generation) or fresh.get("generation", 0) != _generation:
            return _fail("STALE")
        if not fresh.get("available", false):
            return _fail("UNKNOWN")
        if fresh.get("origin") != _growth["origin"] or fresh.get("size") != _growth["size"] or fresh.get("bytes") != _growth["bytes"]:
            return _fail("STALE")
        var remaining: int = time_us - int(Time.get_ticks_usec() - started)
        if remaining < 1:
            return {"status": "PENDING", "authorized": false}
        result = _native.step_growth(_revision, true, budget, remaining)
        if result.get("status") == "READY":
            _origin = _growth["origin"]
            _size = _growth["size"]
            _bytes = _growth["bytes"]
            _growth.clear()
            result["status"] = "PENDING"
    else:
        if budget < 2:
            return _fail("INVALID")
        result = _native.step_adaptive(_allowed_lo, _allowed_hi, _revision, true, budget, time_us)
        if result.get("status") == "CAPTURE_REQUIRED":
            var origin: Vector3i = result["origin"]
            var size: Vector3i = result["size"]
            var fresh: Dictionary = _geometry.capture_field(origin, size)
            if _geometry.revision != _revision or fresh.get("revision", -1) != _revision or fresh.get("generation", 0) != _generation or not _geometry._generation_matches(_generation):
                return _fail("STALE")
            if not fresh.get("available", false):
                return _fail("UNKNOWN")
            if fresh.get("origin") != origin or fresh.get("size") != size:
                return _fail("INVALID")
            if not _native.begin_growth(fresh["bytes"], origin, size, _revision):
                return _fail("INVALID")
            _growth = fresh
            result["capture_requested"] = true
            result["status"] = "PENDING"
    if _geometry.revision != _revision or not _geometry._generation_matches(_generation):
        return _fail("STALE")
    result["authorized"] = false
    result["containment_certified"] = false
    result["revision"] = _revision
    result["generation"] = _generation
    result["total_us"] = Time.get_ticks_usec() - started
    if _retain_spill_level and result.get("status") in ["NO_FRONTIER","SEARCH_LIMIT"]:
        _spill_level_ready = true
        result["discovery_status"] = result["status"]
        result["status"] = "SPILL_LEVEL_READY"
    elif result.get("status") != "PENDING":
        cancel()
    return result

# The retained capture is revalidated before every native spill operation.
func advance_spill_level(budget: int = 256) -> Dictionary:
    if not _spill_level_ready or not _adaptive or not is_instance_valid(_geometry):
        return _fail("INVALID")
    if _generation <= 0 or _geometry.revision != _revision or not _geometry._generation_matches(_generation):
        return _fail("STALE")
    var fresh: Dictionary = _geometry.capture_field(_origin, _size)
    if _geometry.revision != _revision or fresh.get("revision", -1) != _revision or fresh.get("generation", 0) != _generation:
        return _fail("STALE")
    if not fresh.get("available", false):
        return _fail("UNKNOWN")
    if fresh.get("origin") != _origin or fresh.get("size") != _size or fresh.get("bytes") != _bytes:
        return _fail("STALE")
    var result: Dictionary = _native.step_spill_level(_bytes, _origin, _size, _revision, _generation, true, budget)
    if _geometry.revision != _revision or not _geometry._generation_matches(_generation):
        return _fail("STALE")
    result["revision"] = _revision
    result["generation"] = _generation
    result["authorized"] = false
    if result.get("status") not in ["PENDING","READY"]:
        cancel()
    return result

# Diagnostic candidate query; no ownership or route authority.
func spill_candidate(index: int) -> Dictionary:
    if not _spill_level_ready or not is_instance_valid(_geometry):
        return _fail("INVALID")
    if _geometry.revision != _revision or not _geometry._generation_matches(_generation):
        return _fail("STALE")
    var result: Dictionary = _native.spill_tile(index, _revision, _generation)
    if result.get("status") == "CANDIDATE":
        var live := spill_capture_status()
        if live != "CURRENT":
            return _fail(live)
    if not spill_observation_valid(_revision, _generation):
        return _fail("STALE")
    result["revision"] = _revision
    result["generation"] = _generation
    return result

func spill_observation_id() -> int:
    return _spill_serial if _spill_level_ready else 0

func spill_observation_valid(revision: int, generation: int, observation_id: int = -1) -> bool:
    return _spill_level_ready and _adaptive and not _clean and is_instance_valid(_geometry) and (observation_id == -1 or observation_id == _spill_serial) and revision == _revision and generation == _generation and _geometry.revision == revision and _geometry._generation_matches(generation)

# Exact retained capture identity at admission and consumption; no route authority.
func spill_capture_status() -> String:
    if not spill_observation_valid(_revision, _generation):
        return "STALE"
    var fresh: Dictionary = _geometry.capture_field(_origin, _size)
    if not spill_observation_valid(_revision, _generation):
        return "STALE"
    if fresh.get("revision", -1) != _revision or fresh.get("generation", 0) != _generation:
        return "STALE"
    if not fresh.get("available", false):
        return "UNKNOWN"
    if fresh.get("origin") != _origin or fresh.get("size") != _size or fresh.get("bytes") != _bytes:
        return "STALE"
    return "CURRENT"

# A connected cell chain is a geometric witness, not a Scout trajectory.
func spill_chain(target: Vector3i) -> Dictionary:
    var live := spill_capture_status()
    if live != "CURRENT":
        return _fail(live)
    var result: Dictionary = _native.spill_chain(target, _revision, _generation, true)
    if not spill_observation_valid(_revision, _generation):
        return _fail("STALE")
    result["revision"] = _revision
    result["generation"] = _generation
    result["authorized"] = false
    return result

# Advance the same retained discovery, never reset the source to a new seed.
# Active evidence leases must drain before the native level can be replaced.
func raise_spill_level(next_ceiling: int) -> bool:
    if spill_capture_status() != "CURRENT" or _spill_serial == 9223372036854775807:
        return false
    if not _native.raise_spill_level(next_ceiling, _revision, _generation):
        return false
    _spill_serial += 1
    _spill_level_ready = false
    return true

func spill_component_may_overlap(lo: Vector3i, hi: Vector3i) -> bool:
    if not spill_observation_valid(_revision, _generation):
        return true
    return _native.spill_component_may_overlap(lo, hi, _revision, _generation)


# Presentation only; use the exact same current capture check as advance().
func preview_discovery_cells() -> Dictionary:
    if not _adaptive or not is_instance_valid(_geometry) or not _growth.is_empty() or not _native.has_method("preview_discovery_cells"):
        return {}
    if _geometry.revision != _revision or not _geometry._generation_matches(_generation):
        return {}
    var fresh: Dictionary = _geometry.capture_field(_origin,_size)
    if not fresh.get("available",false) or fresh.get("revision",-1) != _revision or fresh.get("generation",0) != _generation or fresh.get("origin") != _origin or fresh.get("size") != _size or fresh.get("bytes") != _bytes:
        return {}
    return _native.preview_discovery_cells(_revision,_generation,MAX_LAB_VISUAL_CELLS if _fixed_lab else MAX_DOM_VISUAL_CELLS)
