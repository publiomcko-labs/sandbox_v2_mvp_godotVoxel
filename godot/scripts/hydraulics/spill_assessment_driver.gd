extends RefCounted
# Explicit observational snapshot supplied by a mod/test caller. Empty is
# incomplete by default. No implicit ocean, drain, owner or transport.
var declarations: Array = []
var declaration_serial := 1
var complete_snapshot := false
var pinned_catalogue := false
var _host: Node
var _source: RefCounted
var _source_id := 0
var _cursor_id := 0
var _revision := 0
var _generation := 0
var _serial := 0
var _active_declarations: Array = []
var _active_complete := false
var _active_catalogue := false
var _deadline := 0
var _phase := "IDLE"
var _native_live := false
var _result := {"status":"IDLE","authorized":false,"certified":false}
var _rest: Dictionary = {}
var _natural: RefCounted
var _natural_lo := Vector3i.ZERO
var _natural_hi := Vector3i.ZERO
var _natural_topology := 0
var _natural_capture: Dictionary = {}
var _basin_captures: Array = []
var _basin_pending := false
var _dispatches := 0
var _charged_ops := 0
var _progress: Dictionary = {}
var _nominations_partial := false
var last_begin_failure := ""

func set_snapshot(items: Array, complete: bool = false) -> bool:
    if items.size() > 256 or declaration_serial == 9223372036854775807:
        return false
    declarations = items.duplicate(true)
    complete_snapshot = complete
    pinned_catalogue = false
    declaration_serial += 1
    return true

# Opt in to the native immutable, world+seed-scoped mod catalogue.
# The caller must not supply a partial or substituted declaration list.
func set_pinned_catalogue() -> bool:
    if not set_snapshot([],true):
        return false
    pinned_catalogue = true
    return true

func idle() -> bool:
    return _phase in ["IDLE","READY"]

func _live() -> bool:
    if not is_instance_valid(_host) or _host.closing or not is_instance_valid(_source) or _serial != declaration_serial or _active_declarations != declarations or _active_complete != complete_snapshot or _active_catalogue != pinned_catalogue or Time.get_ticks_msec() > _deadline:
        return false
    if _cursor_id != 0:
        if not _host.hybrid_spill_cursor_live() or int(_host._hybrid_job.request.get("spill_cursor_id",0)) != _cursor_id:
            return false
    return _source.spill_observation_valid(_revision,_generation,_source_id) and _host.geo7_observation_generation() == _generation

func _begin(host: Node, source: RefCounted, spec: Dictionary, material: int, cursor_id: int = 0, rest: Dictionary = {}) -> bool:
    last_begin_failure = ""
    if _phase != "IDLE" or not complete_snapshot or not is_instance_valid(host) or not host.running or host.closing or not is_instance_valid(source):
        last_begin_failure = "ASSESSMENT_NOT_IDLE_OR_SNAPSHOT_INVALID"
        return false
    if OS.get_environment("HYD_SCOUT_HYBRID_RUNTIME") != "1" or source._geometry != host.geometry_query or host._session_scan_owner != 0 or host._scout_owner != 0 or host._session_job_pending or host._scout_publication_pending or host._geo7_dom_draining or not host._geo7_dom_request.is_empty() or host._recovery_phase != 0:
        last_begin_failure = "RUNTIME_BUSY_OR_DISABLED"
        return false
    if (cursor_id == 0 and is_instance_valid(host._hybrid_job)) or host._dom_next_owner >= 4611686018427387904:
        last_begin_failure = "OWNER_UNAVAILABLE"
        return false
    if source.spill_capture_status() != "CURRENT" or host.session.get_fluid_properties(material).is_empty():
        last_begin_failure = "SOURCE_OR_MATERIAL_UNAVAILABLE"
        return false
    _host = host
    _source = source
    _source_id = source.spill_observation_id()
    _cursor_id = cursor_id
    _revision = host.geometry_query.revision
    _generation = host.geo7_observation_generation()
    _serial = declaration_serial
    _active_declarations = declarations.duplicate(true)
    _active_complete = complete_snapshot
    _active_catalogue = pinned_catalogue
    _deadline = Time.get_ticks_msec() + 120000
    _rest = rest.duplicate(true)
    if not _live():
        _reset()
        last_begin_failure = "SOURCE_EPOCH_NOT_CURRENT"
        return false
    spec = spec.duplicate(true)
    if not spec.is_empty():
        spec["complete_snapshot"] = _active_complete
        spec["pinned_catalogue"] = _active_catalogue
    if not spec.is_empty():
        if not host.session.begin_spill_assessment(source._native,spec,_active_declarations,_revision,_generation,_serial,material,host._dom_next_owner):
            _reset()
            last_begin_failure = "NATIVE_ASSESSMENT_REJECTED"
            return false
        host._dom_next_owner += 1
        _basin_captures = spec.get("natural_basins",[]).duplicate(true)
        if spec.has("natural_basin"):
            _basin_captures.append(spec["natural_basin"].duplicate(true))
        _basin_pending = not _basin_captures.is_empty()
        _native_live = true
        _phase = "PROVING"
        _result = {"status":"PENDING","authorized":false,"certified":false}
    elif not _rest.is_empty():
        _phase = "NATURAL_BEGIN"
        _result = {"status":"INCONCLUSIVE","authorized":false,"certified":false}
    else:
        _reset()
        return false
    return true

func begin_component(host: Node, source: RefCounted, target: Vector3i, material: int) -> bool:
    return _begin(host,source,{"kind":"COMPONENT","target":target},material)

func begin_lower(host: Node, source: RefCounted, lo: Vector3i, hi: Vector3i, ceiling: int, material: int) -> bool:
    return _begin(host,source,{"kind":"LOWER","lo":lo,"hi":hi,"ceiling":ceiling},material)

# Only the actual live job may supply the proposal. These floating chords
# are separately verified as geometry, never relabelled as collision proof.
# No analytic assertion is made about contact or penetration recovery.
func begin_lower_cut(host: Node, source: RefCounted, lo: Vector3i, hi: Vector3i, ceiling: int, material: int) -> bool:
    return _begin(host,source,{"kind":"LOWER_CUT","lo":lo,"hi":hi,"ceiling":ceiling},material)

# Independent local origin witness: the Native binding checks the exact
# retained source seed and level. A positive is local membership only.
func begin_source_basin(host: Node, source: RefCounted, seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int, material: int) -> bool:
    last_begin_failure = ""
    if not is_instance_valid(host) or not is_instance_valid(source):
        last_begin_failure = "INVALID_SOURCE_OR_HOST"
        return false
    var basin := _capture_basin(host,seed,lo,hi,ceiling)
    if basin.is_empty():
        last_begin_failure = "SOURCE_BASIN_CAPTURE_UNAVAILABLE"
        return false
    return _begin(host,source,{"kind":"SOURCE_BASIN","natural_basin":basin},material)

func _capture_basin(host: Node, seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int) -> Dictionary:
    var size := hi-lo+Vector3i(2,2,2)
    if size.x < 2 or size.y < 2 or size.z < 2 or size.x > 32 or size.y > 32 or size.z > 32:
        return {}
    var fresh: Dictionary = host.geometry_query.capture_field(lo,size)
    if not fresh.get("available",false) or fresh.get("revision",-1) != host.geometry_query.revision or fresh.get("generation",0) != host.geo7_observation_generation() or fresh.get("origin") != lo or fresh.get("size") != size:
        return {}
    return {"origin":lo,"size":size,"bytes":fresh["bytes"],"seed":seed,"lo":lo,"hi":hi,"ceiling":ceiling}

func begin_job(host: Node, material: int, first_segment_only: bool = false, allow_partial_nominations: bool = false) -> bool:
    if not is_instance_valid(host._hybrid_job) or not host.hybrid_spill_cursor_live():
        return false
    var job: Node = host._hybrid_job
    var spec: Dictionary = job.request
    if not spec.get("unpublished_spill",false) or not host.terrain.global_transform.basis.is_equal_approx(Basis.IDENTITY):
        return false
    if not first_segment_only and job.result.get("status") == "PENDING":
        return false
    var rest: Dictionary = job.result.get("segment",{}) if job.result.get("status") == "SPILL_REST_CANDIDATE" else {}
    var points: PackedVector3Array = job.linear_proposal
    if first_segment_only and points.size() > 2:
        points = points.slice(0,2)
    var query: Dictionary = {"kind":"TRACE" if first_segment_only else "TRACE_LINKED","tile":spec["tile_index"],"points":points} if points.size() >= 2 else {}
    # Contact nominations are chronological hints, not exhaustive coverage.
    # A missing capture or truncated nomination list cannot clear a route.
    var partial := false
    if not query.is_empty() and not first_segment_only:
        if job.spill_contacts_overflow and not allow_partial_nominations:
            return false
        partial = job.spill_contacts_overflow
        var nominations: Array = []
        var seen := {}
        var contacts: Array = job.spill_contacts.duplicate(true)
        # Preserve the actual final recurrent rest seed, not merely the
        # first contact in the same root. The Native proof decides capacity.
        var rest_root := Vector3i.ZERO
        var has_rest: bool = not rest.is_empty() and rest.get("rest",false) and rest.get("terrain_hit",false)
        if has_rest:
            var rest_seed := Vector3i((Vector3(rest["to"])*16.0).floor())+Vector3i(0,2,0)
            rest_root = Vector3i((Vector3(rest_seed)/16.0).floor())
            contacts.append({"root":rest_root,"seed":rest_seed})
        for contact in contacts:
            var root: Vector3i = contact["root"]
            if seen.has(root) and not (has_rest and root == rest_root and contact == contacts.back()):
                continue
            # Retain the bounded earliest distinct nominations and reserve a
            # slot for actual final rest. Bound this opt-in diagnostic to 12
            # basins (existing Native reservation is 8+8 MiB per basin).
            # A partial scan can only nominate,
            # never certify chronological exclusion or a first destination.
            if allow_partial_nominations and not seen.has(root) and nominations.size() >= (11 if has_rest and contact != contacts.back() else 12):
                partial = true
                continue
            var seed: Vector3i = contact["seed"]
            var basin := _capture_basin(host,seed,root-Vector3i(5,2,5),root+Vector3i(5,0,5),(root.y+1)*16)
            if basin.is_empty():
                return false
            if seen.has(root):
                nominations[int(seen[root])] = basin
            else:
                seen[root] = nominations.size()
                nominations.append(basin)
        if nominations.size() > 16:
            return false
        if not nominations.is_empty():
            query["natural_basins"] = nominations
            if has_rest:
                query["rest_basin_index"] = int(seen[rest_root])
    if allow_partial_nominations and OS.get_environment("HYD_HYDRAULIC_LINK_PREVIEW") == "1":
        query["preview_profile"] = true
    var begun := _begin(host,spec.spill_observer,query,material,int(spec.spill_cursor_id),rest)
    if begun:
        _nominations_partial = partial
    return begun

func _reset() -> void:
    _host = null
    _source = null
    _cursor_id = 0
    _rest.clear()
    _active_declarations.clear()
    _natural = null
    _native_live = false
    _natural_capture.clear()
    _basin_captures.clear()
    _basin_pending = false
    _dispatches = 0
    _charged_ops = 0
    _progress.clear()
    _nominations_partial = false
    _phase = "IDLE"

func _retire_native() -> void:
    if _native_live:
        _host.session.retire_spill_assessment()
        _phase = "NATIVE_DRAIN"

func cancel(status: String = "CANCELLED") -> void:
    if _phase == "IDLE":
        return
    _result = {"status":status,"authorized":false,"certified":false}
    _rest.clear()
    if _native_live:
        _retire_native()
    elif is_instance_valid(_natural):
        _natural.cancel()
        _phase = "NATURAL_DRAIN"
    else:
        _phase = "READY"

# A natural-storage witness requires recurrent actual support, distinct
# geometry, positive capacity and an independently SOLID side/bottom shell.
# The bounded box is only a sufficient test; failure is inconclusive.
func _natural_begin() -> void:
    if not _rest.get("rest",false) or not _rest.get("terrain_hit",false):
        _result["natural_storage"] = {"status":"INCONCLUSIVE","authorized":false,"certified":false}
        _phase = "READY"
        return
    var position: Vector3 = _rest["to"]
    var seed := Vector3i((position * 16.0).floor()) + Vector3i(0,2,0)
    var r := Vector3i((Vector3(seed)/16.0).floor())
    _natural_lo = r - Vector3i(5,2,5)
    _natural_hi = r + Vector3i(5,0,5)
    var ceiling := (r.y+1)*16
    var gate: Dictionary = _host.session.inspect_unpublished_spill_segment(Vector3(_natural_lo),Vector3(_natural_hi)+Vector3.ONE,_revision,_generation)
    if _source.spill_component_may_overlap(_natural_lo,_natural_hi) or gate.get("status") != "CLEAR":
        _result["natural_storage"] = {"status":"POSSIBLE_STORAGE","authorized":false,"certified":false}
        _phase = "READY"
        return
    _natural_topology = int(gate.get("topology_version",0))
    _natural = load("res://scripts/hydraulics/domain_incremental_observer.gd").new()
    var begun: Dictionary = _natural.begin(_host.geometry_query,seed,_natural_lo,_natural_hi,ceiling,true)
    if begun.get("status") == "PENDING":
        _natural_capture = {"origin":_natural._origin,"size":_natural._size,"bytes":_natural._bytes}
        _phase = "NATURAL"
    else:
        _result["natural_storage"] = {"status":begun.get("status","INCONCLUSIVE"),"authorized":false,"certified":false}
        _phase = "NATURAL_DRAIN"

func dispatch_diagnostics() -> Dictionary:
    return {"phase":_phase,"dispatches":_dispatches,"charged_ops":_charged_ops,"last":_progress.duplicate(true)}

func work(ops: int, us: int) -> int:
    if ops < 1 or us < 300 or idle():
        return 0
    if _phase not in ["NATIVE_DRAIN","NATURAL_DRAIN"] and not _live():
        cancel("STALE")
        return 1
    match _phase:
        "PROVING":
            # Spend the assigned frame allowance, not exactly one operation
            # per rendered frame. Only the independent immutable basin stage
            # can use batches; Native caps live GEO verification to one read.
            # IncrementalProbe already caps each snapshot slice at 1000 us.
            var started := Time.get_ticks_usec()
            var used := 0
            while used < ops:
                var remaining := us - (Time.get_ticks_usec()-started)
                if remaining < 300:
                    break
                # The existing worker cap is 256; the snapshot already
                # observes a 1000 us slice. Charge live verification singly
                # instead of reserving an immutable batch for one GEO read.
                var snapshot_stage: bool = _basin_pending and _progress.get("natural_basin_phase","SHELL_PREFLIGHT") != "LIVE_VERIFY"
                var batch := mini(ops-used,256) if snapshot_stage and remaining >= 1400 else 1
                var r: Dictionary = _host.session.advance_spill_assessment(_host.geometry_query.capture_scout_root,_host.geo7_observation_generation,_host.geo7_register_owned_dependency,_live,_serial,batch)
                used += batch
                _dispatches += 1
                _charged_ops += batch
                _progress = r
                if _basin_pending and int(r.get("natural_basin_processed",0)) >= _basin_captures.size():
                    _basin_pending = false
                if r.get("status") != "PENDING":
                    _result = r
                    if r.get("status") in ["STALE","UNKNOWN","INVALID"]:
                        _rest.clear()
                    _phase = "VALIDATE"
                    break
            return used
        "VALIDATE":
            var live: String = _source.spill_capture_status()
            if live != "CURRENT":
                cancel(live)
            else:
                _retire_native()
            return 1
        "NATIVE_DRAIN":
            var drained: Dictionary = _host.session.drain_spill_assessment(_host.geo7_unregister_owned_dependency,mini(ops,16))
            if drained.get("ready",false):
                _native_live = false
                _phase = "NATURAL_BEGIN" if not _rest.is_empty() and _live() else "READY"
            return maxi(1,int(drained.get("used",0)))
        "NATURAL_BEGIN":
            _natural_begin()
            return 1
        "NATURAL":
            var gate: Dictionary = _host.session.inspect_unpublished_spill_segment(Vector3(_natural_lo),Vector3(_natural_hi)+Vector3.ONE,_revision,_generation)
            if gate.get("status") != "CLEAR" or int(gate.get("topology_version",0)) != _natural_topology:
                cancel("STALE")
                return 1
            var r: Dictionary = _natural.advance(mini(ops,256),mini(us,1000))
            if r.get("status") != "PENDING":
                # This does NOT certify the path that led to the storage.
                var witnessed: bool = r.get("status") == "LEVEL_REACHED" and r.get("solid_shell_proven",false) and not r.get("boundary_at_level",true) and int(r.get("capacity_ml",0)) > 0
                _result["natural_storage"] = {"status":"NATURAL_STORAGE_WITNESS" if witnessed else "INCONCLUSIVE","capacity_ml":int(r.get("capacity_ml",0)),"shell":r.get("solid_shell_proven",false),"authorized":false,"certified":false}
                _natural.cancel()
                _phase = "NATURAL_DRAIN"
            return mini(ops,256)
        "NATURAL_DRAIN":
            var cleanup: Dictionary = _natural.drain(mini(ops,256),mini(us,1000))
            if cleanup.get("status") == "IDLE":
                _natural = null
                _phase = "READY"
            return mini(ops,256)
    return 0

func discard_orphan() -> void:
    if _phase == "READY" and _cursor_id != 0 and (not is_instance_valid(_host) or not _host.hybrid_spill_cursor_live()):
        _reset()

func take() -> Dictionary:
    if _phase == "IDLE":
        return {"status":"IDLE","authorized":false,"certified":false}
    if _phase != "READY":
        return {"status":"PENDING","authorized":false,"certified":false}
    if _result.get("status") not in ["CANCELLED","STALE","UNKNOWN"] and (not _live() or _source.spill_capture_status() != "CURRENT"):
        _result = {"status":"STALE","authorized":false,"certified":false}
    if _result.has("topology_version") and _result.get("status") not in ["CANCELLED","STALE","UNKNOWN"]:
        var gate: Dictionary = _host.session.inspect_unpublished_spill_segment(Vector3.ZERO,Vector3.ZERO,_revision,_generation)
        if int(gate.get("topology_version",0)) != int(_result["topology_version"]):
            _result = {"status":"STALE","authorized":false,"certified":false}
    # The Native lease has been cooperatively retired before READY. Check
    # exact nomination bytes again at consumption; neither a same-epoch
    # changed capture nor an unavailable root may retain positive evidence.
    if _result.get("status") not in ["CANCELLED","STALE","UNKNOWN"] and int(_result.get("natural_basin_processed",0)) > 0:
        for basin in _basin_captures:
            var current: Dictionary = _host.geometry_query.capture_field(basin["origin"],basin["size"])
            if not _live() or not current.get("available",false) or current.get("revision",-1) != _revision or current.get("generation",0) != _generation or current.get("origin") != basin["origin"] or current.get("size") != basin["size"] or current.get("bytes") != basin["bytes"]:
                _result = {"status":"STALE","authorized":false,"certified":false}
                break
    if _result.get("natural_storage",{}).get("status") == "NATURAL_STORAGE_WITNESS":
        var fresh: Dictionary = _host.geometry_query.capture_field(_natural_capture["origin"],_natural_capture["size"])
        var gate: Dictionary = _host.session.inspect_unpublished_spill_segment(Vector3(_natural_lo),Vector3(_natural_hi)+Vector3.ONE,_revision,_generation)
        if not _live() or not fresh.get("available",false) or fresh.get("revision",-1) != _revision or fresh.get("generation",0) != _generation or fresh.get("origin") != _natural_capture["origin"] or fresh.get("size") != _natural_capture["size"] or fresh.get("bytes") != _natural_capture["bytes"] or gate.get("status") != "CLEAR" or int(gate.get("topology_version",0)) != _natural_topology:
            _result["natural_storage"] = {"status":"STALE","authorized":false,"certified":false}
    var out := _result.duplicate(true)
    if _nominations_partial:
        out["nominations_partial"] = true
        out["natural_storage_exclusion"] = false
        out.erase("connectivity_upper_ticks")
    out["assessment_dispatches"] = _dispatches
    out["assessment_charged_ops"] = _charged_ops
    _reset()
    return out
