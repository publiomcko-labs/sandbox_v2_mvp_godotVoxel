extends Node
# Explicit source-tree entrypoint. Do not change the A5 default main scene.
# WorldCore owns command IDs and revisions; Voxel Tools owns voxel streaming.
signal terrain_edited(bounds: AABB, revision: int, command: int)
const WORLD_SCENE := preload("res://scenes/main.tscn")
const EDITOR := preload("res://scripts/v3_edit_controller.gd")
const TICK_BUDGET := 4
var _perf_start := Time.get_ticks_usec()
var _perf_last := Time.get_ticks_usec()
var _perf_frames := 0
var _perf_sum_ms := 0.0
var _perf_max_ms := 0.0
const GEOMETRY_QUERY := preload(
    "res://scripts/hydraulics/geometry_query.gd"
)
@export var geology_enabled := false
@export var caves_enabled := false
var cave_config: Dictionary = {}
var geology_config: Dictionary = {}
var selected_material := 0
var session: V3WorldSession
var world: WorldBootstrap
var terrain: VoxelLodTerrain
var player: Node3D
var rocks: Node3D
var status: Label
var running := false
var saving := false
var closing := false
var last_revision := 0
var geometry_query := GEOMETRY_QUERY.new()
var _geo7_feed := preload("res://scripts/hydraulics/geometry_change_feed.gd").new()
var _geo7_index := preload("res://scripts/hydraulics/geometry_dependency_index.gd").new()
var _geo7_invalidation := preload("res://scripts/hydraulics/geometry_invalidation.gd").new()
var _geo7_enabled := false
var _geometry_frame_budget := preload("res://scripts/hydraulics/geometry_frame_budget.gd").new()
var _geo7_profile_frames := 0
var _geo7_profile_ops := 0
var _geo7_profile_idle := 0
var _geo7_profile_idle_us := 0
var _geo7_profile_busy_us := 0
var _geo7_profile_max := 0
signal geometry_root_invalidated(root: Vector3i)
signal geometry_generation_acknowledged(generation: int, global_change: bool)
signal geometry_global_invalidated

# Registration is allowed only at an acknowledged observation boundary.
func geo7_register_dependency(root: Vector3i) -> bool:
    if not _geo7_enabled or _geo7_invalidation.capture_generation() == 0:
        return false
    return _geo7_index.register_root(root)

func geo7_unregister_dependency(root: Vector3i) -> bool:
    if not _geo7_enabled or _geo7_invalidation.capture_generation() == 0:
        return false
    return _geo7_index.unregister_root(root)

var _dom_dependency_lease := preload("res://scripts/hydraulics/domain_dependency_lease.gd").new()
var _dom_next_owner: int = 1
var _scout_observer: RefCounted
var _scout_owner: int = 0
var _scout_generation: int = 0
var _scout_revision: int = 0
var _scout_roots: Dictionary = {}
var _scout_order: Array[Vector3i] = []
var _scout_running := false
var _scout_result: Dictionary = {}

func geo7_request_scout(source: int, mouth: int, material: int, seed: Vector3i, outward: Vector3, speed: float) -> bool:
    if _hydraulic_preview.busy():
        return false
    if is_instance_valid(_hybrid_job):
        return false
    if not _geo7_enabled or _scout_owner != 0 or _dom_next_owner >= 4611686018427387904:
        return false
    var generation := geo7_observation_generation()
    if generation <= 0 or not ClassDB.class_exists("ScoutObserver"):
        return false
    _scout_observer = ClassDB.instantiate("ScoutObserver")
    _scout_revision = geometry_query.revision
    if not _scout_observer.begin(source, mouth, material, _scout_revision, generation, seed, outward, speed):
        _scout_observer = null
        return false
    _scout_owner = _dom_next_owner
    _dom_next_owner += 1
    _scout_generation = generation
    _scout_running = true
    _scout_result = {"status": "PENDING", "authorized": false}
    return true

func _geo7_scout_retain(owner: int, root: Vector3i, generation: int) -> bool:
    if not _scout_running or owner != _scout_owner or generation != _scout_generation or geo7_observation_generation() != generation:
        return false
    if _scout_roots.has(root):
        return true
    if _scout_order.size() >= 32768 or not geo7_register_owned_dependency(owner, root, generation):
        return false
    _scout_roots[root] = true
    _scout_order.append(root)
    return true

func geo7_cancel_scout() -> void:
    _scout_running = false
    _scout_result = {"status": "CANCELLED", "authorized": false}

var _e9_peak_us := 0
var _e9_peak_bytes := 0
var _e9_active_frames := 0
var _e9_idle_frames := 0
var _e9_overruns := 0
var _e9_worker_us := PackedInt64Array([0, 0, 0, 0, 0, 0, 0])
var _e9_worker_ops := PackedInt64Array([0, 0, 0, 0, 0, 0, 0])
var _e9_overrun_buffer := _e9_make_buffer()

func _e9_make_buffer() -> PackedInt64Array:
    var buffer := PackedInt64Array()
    buffer.resize(64 * 18)
    return buffer

func _e9_timed_advance(slot: int, worker: Callable, cap: int) -> int:
    var started := Time.get_ticks_usec()
    var used: int = _geometry_frame_budget.advance(worker, cap)
    _e9_worker_us[slot] += Time.get_ticks_usec() - started
    _e9_worker_ops[slot] += used
    return used

func geo7_overrun_report() -> void:
    print("R_BUDGET_WORKERS order=geo7,recovery,lease,dom,observer,session,retained total=", _e9_overruns)
    for i in range(mini(_e9_overruns, 64)):
        var base := i * 18
        print("R_BUDGET_OVERRUN us=", _e9_overrun_buffer[base], " phase=", _e9_overrun_buffer[base + 1], " generation=", _e9_overrun_buffer[base + 2], " charged=", _e9_overrun_buffer[base + 3], " worker_us=", _e9_overrun_buffer.slice(base + 4, base + 11), " worker_ops=", _e9_overrun_buffer.slice(base + 11, base + 18))


func geo7_dom_result() -> Dictionary:
    if _geo7_dom_result.is_empty():
        return {"status": "IDLE", "authorized": false}
    if _geo7_dom_revision != geometry_query.revision or _geo7_dom_generation != geo7_observation_generation():
        return {"status": "STALE", "authorized": false}
    return _geo7_dom_result.duplicate(true)

func geo7_observer_diagnostics() -> Dictionary:
    return {"peak_us": _e9_peak_us, "peak_static_bytes": _e9_peak_bytes, "active_frames": _e9_active_frames, "idle_frames": _e9_idle_frames, "overruns": _e9_overruns, "dom_result": geo7_dom_result(), "dom_idle": _dom_dependency_lease.idle() and _retained_domains.is_empty() and not _geo7_dom_draining, "dom_started": _geo7_dom_started, "scout_result": geo7_scout_result(), "scout_idle": _scout_owner == 0, "scout_roots": _scout_order.size(), "indexed_roots": _geo7_index.all_roots().size()}

func geo7_scout_result() -> Dictionary:
    var result := _scout_result.duplicate()
    if _scout_generation != geo7_observation_generation() or _scout_revision != geometry_query.revision:
        result = {"status": "STALE", "authorized": false}
    return result

func _geo7_scout_worker(ops: int, us: int) -> int:
    if _scout_owner == 0 or ops <= 0 or us <= 0:
        return 0
    if _scout_running:
        if geo7_observation_generation() != _scout_generation or geometry_query.revision != _scout_revision:
            _scout_result = {"status": "STALE", "authorized": false}
            _scout_running = false
        else:
            _scout_result = _scout_observer.step(_scout_revision, _scout_generation, geometry_query.capture_scout_root, geo7_observation_generation, _geo7_scout_retain, _scout_owner)
            _scout_running = _scout_result.get("status") == "PENDING"
            return ops
    var deadline := Time.get_ticks_usec() + us
    var used := 0
    while used < ops and Time.get_ticks_usec() < deadline and not _scout_order.is_empty():
        var root: Vector3i = _scout_order.back()
        if not geo7_unregister_owned_dependency(_scout_owner, root):
            break
        _scout_order.pop_back()
        _scout_roots.erase(root)
        used += 1
    if _scout_order.is_empty() and used < ops and Time.get_ticks_usec() < deadline:
        _scout_observer.cancel()
        _scout_observer = null
        _scout_owner = 0
        used += 1
    return used


var _geo7_dom_observer := preload("res://scripts/hydraulics/domain_incremental_observer.gd").new()
var _geo7_dom_request: Dictionary = {}
var _geo7_dom_started := false
var _geo7_dom_revision := -1
var _geo7_dom_generation := 0
var _geo7_dom_draining := false
var _geo7_dom_result: Dictionary = {}
var _scout_publication_enabled := OS.get_environment("HYD_SCOUT_SESSION") == "1"
const MAX_LIVE_DOMAINS := 2
var _retained_domains: Dictionary = {}
var _scout_publication_pending := false
var _scout_publication_live := false
var _session_scan_owner := 0
var _session_job_owner := 0
var _session_scan_pending := false
var _session_scan_ready := false
var _session_job_pending := false
var _session_retiring := false
var _session_scout_result: Dictionary = {}

func geo7_session_admit_stock(command: int, material: int, volume: int) -> bool:
    return geo7_session_admit_stock_result(command, material, volume) == 0

# Preserve the existing boolean API while exposing exact ledger receipts.
func geo7_session_admit_stock_result(command: int, material: int, volume: int) -> int:
    return geo7_session_admit_owner(command, int(_geo7_dom_result.get("domain", 0)), material, volume)

func _geo7_owner_ready(owner: int) -> bool:
    if _geo7_dom_revision != geometry_query.revision or _geo7_dom_generation != geo7_observation_generation():
        return false
    if _retained_domains.has(owner):
        return _retained_domains[owner].ready()
    return owner > 0 and owner == int(_geo7_dom_result.get("domain", 0)) and geo7_dom_dependencies_ready()

func geo7_session_admit_owner(command: int, owner: int, material: int, volume: int) -> int:
    if _hydraulic_preview.busy():
        return 1
    if not _scout_publication_enabled or not _scout_publication_live or closing or _session_scan_owner != 0:
        return 1
    if _recovery_phase != 0 or not _geo7_owner_ready(owner):
        return 1
    return session.admit_scout_stock(command, owner, material, volume, geo7_observation_generation())

var _recovery_unknown_generation := 0
var _recovery_phase := 0
var _recovery_event := 0
var _recovery_domains: Array = []
var _recovery_mouth := 0
var _recovery_scan_lo := Vector3i.ZERO
var _recovery_scan_hi := Vector3i.ZERO
var _session_scan_result: Dictionary = {}
var _session_last_observation: Dictionary = {}

func geo7_session_diagnostics() -> Dictionary:
    return {"unknown_generation": _recovery_unknown_generation, "recovery_phase": _recovery_phase, "recovery_event": _recovery_event, "scan": _session_scan_result.duplicate(true), "scan_ready": _session_scan_ready, "scan_pending": _session_scan_pending, "job_pending": _session_job_pending, "job": _session_scout_result.duplicate(true), "observation": _session_last_observation.duplicate(true), "owner": _session_scan_owner, "authorized": false}

func geo7_session_begin_scan(lo: Vector3i, hi: Vector3i) -> bool:
    return geo7_session_begin_owner_scan(int(_geo7_dom_result.get("domain", 0)), lo, hi)

func geo7_session_begin_owner_scan(owner: int, lo: Vector3i, hi: Vector3i) -> bool:
    if _hydraulic_preview.busy():
        return false
    if is_instance_valid(_hybrid_job):
        return false
    if (_recovery_phase != 0 and _recovery_phase != 5) or not _geo7_owner_ready(owner):
        return false
    if not _scout_publication_enabled or not _scout_publication_live or closing or _session_scan_owner != 0 or _dom_next_owner >= 4611686018427387902:
        return false
    if not session.begin_scout_scan(owner, lo, hi, _dom_next_owner, geo7_observation_generation()):
        return false
    _recovery_scan_lo = lo
    _recovery_scan_hi = hi
    _session_scan_owner = _dom_next_owner
    _session_job_owner = _dom_next_owner + 1
    _dom_next_owner += 2
    _session_scan_result.clear()
    _session_scout_result.clear()
    _session_last_observation.clear()
    _session_scan_pending = true
    return true

func geo7_session_submit_mouth(index: int, material: int, speed: float) -> bool:
    if _hydraulic_preview.busy():
        return false
    if is_instance_valid(_hybrid_job):
        return false
    if _recovery_phase != 0 or not _session_scan_ready or closing or _session_retiring or not _scout_publication_live:
        return false
    if OS.get_environment("HYD_SCOUT_HYBRID_RUNTIME") == "1":
        # Explicit bounded discovery policy for the experimental backend.
        if _session_job_pending or _scout_owner != 0:
            return false
        var spec: Dictionary = session.prepare_hybrid_mouth(index, material, speed, geometry_query.capture_scout_root, geo7_observation_generation, geo7_register_owned_dependency)
        if not spec.get("valid", false):
            return false
        _session_scan_ready = false
        _session_retiring = true
        _hybrid_job = preload("res://scripts/hydraulics/hybrid_scout_job.gd").new()
        add_child(_hybrid_job)
        var center := Vector3i(Vector3(spec.start).floor())
        spec["lo"] = center - Vector3i(8, 16, 8)
        spec["hi"] = center + Vector3i(8, 2, 8)
        spec["ceiling"] = center.y * 16
        spec["drag"] = spec.friction
        spec["deadline"] = Time.get_ticks_msec()+300000
        _hybrid_job.begin(self, spec)
        return true
    var accepted := session.submit_scout_mouth(index, material, speed, geometry_query.capture_scout_root, geo7_observation_generation, geo7_register_owned_dependency) == 0
    if accepted:
        _session_job_pending = true
    return accepted

# Batch only active job operations; keep scan and retirement scheduling unchanged.
# Each native call retains its own revision/generation checks.
func _geo7_session_budgeted_worker(ops: int, us: int) -> int:
    if ops <= 0 or us <= 0:
        return 0
    if _session_scan_pending and not _session_retiring and _scout_publication_live and not closing:
        var scan_deadline := Time.get_ticks_usec() + maxi(0, us - 300)
        var scan_used := 0
        while scan_used < mini(ops, 32) and _session_scan_pending and Time.get_ticks_usec() < scan_deadline:
            var remaining := scan_deadline - Time.get_ticks_usec()
            # Small native batches amortize callback setup without increasing
            # the shared operation cap. Near expiry retain single-step work.
            var batch := mini(4 if remaining >= 600 else 1, mini(ops, 32) - scan_used)
            var consumed := _geo7_session_worker(batch, remaining)
            if consumed != batch:
                break
            scan_used += consumed
        return scan_used
    if not _session_job_pending or _session_retiring or not _scout_publication_live or closing:
        return _geo7_session_worker(1, us)
    # Reserve a native-call tail in addition to the shared dispatch margin.
    # A cooperative operation is indivisible; do not start one near expiry.
    const NATIVE_TAIL_US := 300
    var deadline := Time.get_ticks_usec() + maxi(0, us - NATIVE_TAIL_US)
    var used := 0
    while used < mini(ops, 32) and Time.get_ticks_usec() < deadline:
        if not _session_job_pending or _session_retiring or not _scout_publication_live or closing:
            break
        # Cleanup may perform a separate native operation; leave it to the
        # existing single-operation path on the next dispatch.
        if _session_scout_result.get("cleanup", false):
            if used == 0:
                return _geo7_session_worker(1, us)
            break
        var remaining := deadline - Time.get_ticks_usec()
        if remaining <= 0:
            break
        var consumed := _geo7_session_worker(1, remaining, true)
        if consumed != 1:
            break
        used += consumed
        if not _session_scout_result.get("worked", false) or _session_scout_result.get("cleanup", false):
            break
    return used

func _geo7_session_worker(ops: int, us: int, _defer_cleanup: bool = false) -> int:
    if ops <= 0 or us <= 0 or _session_scan_owner == 0:
        return 0
    if not _scout_publication_live or closing:
        _session_retiring = true
        _session_scan_pending = false
        _session_scan_ready = false
        _session_job_pending = false
    if _session_retiring:
        var retired := session.drain_scout_session(geo7_unregister_owned_dependency, 1, closing)
        _c_cleanup_ops += 1
        if retired.get("ready", false):
            _session_scan_owner = 0
            _session_job_owner = 0
            _session_retiring = false
        return 1
    if _session_scan_pending:
        var batch := mini(ops, 4)
        var result := session.step_scout_scan(geometry_query.capture_scout_root, geo7_observation_generation, geo7_register_owned_dependency, batch)
        _session_scan_result = result
        var state := int(result.get("status", -1))
        _session_scan_pending = state == 0
        _session_scan_ready = state == 1
        if not _session_scan_pending and not _session_scan_ready:
            session.observe_scout_session(0)
            _session_retiring = true
        return batch
    if _session_job_pending:
        if _session_scout_result.get("cleanup", false):
            session.drain_scout_session(geo7_unregister_owned_dependency, 1, false)
            _c_cleanup_ops += 1
            # Recheck native state on the next dispatch, not in this one.
            _session_scout_result["cleanup"] = false
            return 1
        _session_scout_result = session.step_scout_job(geometry_query.capture_scout_root, geo7_observation_generation, geo7_register_owned_dependency, _session_job_owner)
        if _session_scout_result.get("status") == "OBSERVED":
            _session_last_observation = _session_scout_result.duplicate(true)
        _session_job_pending = bool(_session_scout_result.get("active", false)) or int(_session_scout_result.get("pending", 0)) > 0 or bool(_session_scout_result.get("cleanup", false))
        return 1
    return 0

func geo7_request_dom(seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int, prove_shell: bool = false) -> bool:
    if _hydraulic_preview.busy():
        return false
    if closing or not _geo7_dom_request.is_empty() or _geo7_dom_draining or _scout_publication_pending or _scout_publication_live:
        return false
    for axis in range(3):
        if hi[axis] < lo[axis] or int(hi[axis]) - int(lo[axis]) > 30:
            return false
    if not geo7_begin_dom_dependencies(lo, hi - lo + Vector3i.ONE):
        return false
    _geo7_dom_revision = geometry_query.revision
    _geo7_dom_generation = geo7_observation_generation()
    _geo7_dom_request = {"seed": seed, "lo": lo, "hi": hi, "ceiling": ceiling, "prove_shell": prove_shell}
    _geo7_dom_started = false
    _geo7_dom_result = {"status": "PENDING", "authorized": false}
    return true

var _additional_previous: Dictionary = {}
var _additional_failed: Dictionary = {}

func geo7_request_additional_dom(seed: Vector3i, lo: Vector3i, hi: Vector3i, ceiling: int, prove_shell: bool = false) -> bool:
    if _hydraulic_preview.busy():
        return false
    if not _scout_publication_live or _session_scan_owner != 0 or _geo7_dom_draining or closing or _retained_domains.size() >= MAX_LIVE_DOMAINS - 1:
        return false
    var owner := int(_geo7_dom_result.get("domain", 0))
    if not _geo7_owner_ready(owner):
        return false
    for axis in range(3):
        if hi[axis] < lo[axis] or int(hi[axis]) - int(lo[axis]) > 30:
            return false
    var previous = _dom_dependency_lease
    _additional_previous = _geo7_dom_result.duplicate(true)
    _additional_failed.clear()
    _retained_domains[owner] = previous
    _dom_dependency_lease = preload("res://scripts/hydraulics/domain_dependency_lease.gd").new()
    _scout_publication_live = false
    if geo7_request_dom(seed, lo, hi, ceiling, prove_shell):
        return true
    _dom_dependency_lease = previous
    _retained_domains.erase(owner)
    _additional_previous.clear()
    _scout_publication_live = true
    return false

func _geo7_retained_needs_work() -> bool:
    for lease in _retained_domains.values():
        if not lease.ready():
            return true
    return false

func _geo7_retained_worker(ops: int, us: int) -> int:
    for owner in _retained_domains.keys():
        var lease = _retained_domains[owner]
        if not lease.ready():
            var used: int = lease.advance(ops, us)
            if lease.idle():
                _retained_domains.erase(owner)
            return used
    return 0

func geo7_cancel_dom_request() -> void:
    _additional_previous.clear()
    _additional_failed.clear()
    if _recovery_phase != 0:
        print("R_RECOVERY_CANCEL phase=", _recovery_phase, " generation=", geo7_observation_generation(), " event=", _recovery_event, " stack=", get_stack())
        session.abort_scout_recovery()
    _recovery_phase = 0
    _recovery_unknown_generation = 0
    _recovery_event = 0
    _recovery_domains.clear()
    for lease in _retained_domains.values():
        lease.cancel()
    _scout_publication_pending = false
    _scout_publication_live = false
    if _scout_publication_enabled:
        session.observe_scout_session(0)
    _geo7_dom_observer.cancel()
    _geo7_dom_draining = true
    geo7_cancel_dom_dependencies()
    _geo7_dom_request.clear()
    _geo7_dom_started = false
    _geo7_dom_result = {"status": "CANCELLED", "authorized": false}

func _geo7_dom_worker(ops: int, us: int) -> int:
    if _scout_publication_pending:
        if not geo7_dom_dependencies_ready() or _geo7_dom_revision != geometry_query.revision:
            geo7_cancel_dom_request()
            _geo7_dom_result = {"status": "STALE", "authorized": false}
            return 0
        # Preserve single-operation native proof slices, but consume the
        # available shared frame allowance instead of one slice per frame.
        var started := Time.get_ticks_usec()
        var used := 0
        var publication: Dictionary = {"status": 0}
        while used < mini(ops, 256) and Time.get_ticks_usec() - started < us:
            if _geo7_dom_generation != geo7_observation_generation() or _geo7_dom_revision != geometry_query.revision:
                geo7_cancel_dom_request()
                _geo7_dom_result = {"status": "STALE", "authorized": false}
                return used
            publication = session.advance_scout_publication(geometry_query.capture_scout_root, geo7_observation_generation, 1)
            used += 1
            if int(publication.get("status", 3)) != 0:
                break
        if int(publication.get("status", 3)) != 0:
            _scout_publication_pending = false
            _scout_publication_live = int(publication.get("status", 3)) == 1
            _geo7_dom_result["domain"] = int(publication.get("domain", 0))
            _geo7_dom_result["publication_status"] = int(publication.get("status", 3))
            if _scout_publication_live:
                _additional_previous.clear()
            if not _scout_publication_live:
                print("H3_DOM_PUBLICATION_FAILURE ", _geo7_dom_result, " native=", publication)
                geo7_cancel_dom_request()
            _geo7_dom_request.clear()
            _geo7_dom_started = false
            _geo7_dom_draining = true
        return used
    if _geo7_dom_draining:
        var cleanup: Dictionary = _geo7_dom_observer.drain(ops, us)
        _geo7_dom_draining = cleanup.get("status") != "IDLE"
        if not _additional_failed.is_empty():
            if _geo7_dom_revision != geometry_query.revision or _geo7_dom_generation != geo7_observation_generation():
                geo7_cancel_dom_request()
                _geo7_dom_result = {"status":"STALE","authorized":false}
                return ops
            if not _dom_dependency_lease.idle():
                _dom_dependency_lease.advance(ops, us)
                _geo7_dom_draining = true
            if not _geo7_dom_draining:
                var owner := int(_additional_previous.get("domain",0))
                if not _retained_domains.has(owner) or not _retained_domains[owner].ready():
                    geo7_cancel_dom_request()
                    return ops
                _dom_dependency_lease = _retained_domains[owner]
                _retained_domains.erase(owner)
                _geo7_dom_result = _additional_previous.duplicate(true)
                _scout_publication_live = true
                _additional_previous.clear()
        return ops
    if _geo7_dom_request.is_empty():
        return 0
    if _geo7_dom_revision != geometry_query.revision or _geo7_dom_generation != geo7_observation_generation():
        geo7_cancel_dom_request()
        _geo7_dom_result = {"status": "STALE", "authorized": false}
        return 0
    if not geo7_dom_dependencies_ready():
        if _dom_dependency_lease.idle() or _geo7_dom_started:
            geo7_cancel_dom_request()
        return 0
    if not _geo7_dom_started:
        _geo7_dom_result = _geo7_dom_observer.begin(geometry_query, _geo7_dom_request.seed, _geo7_dom_request.lo, _geo7_dom_request.hi, _geo7_dom_request.ceiling, _geo7_dom_request.get("prove_shell", false))
        _geo7_dom_started = true
    else:
        _geo7_dom_result = _geo7_dom_observer.advance(ops, us, session if _scout_publication_enabled else null)
    _geo7_dom_result["authorized"] = false
    if _geo7_dom_result.get("publication_staged", false):
        _scout_publication_pending = true
        return ops
    if _geo7_dom_result.get("status") != "PENDING":
        if not _retained_domains.is_empty():
            print("H3_DOM_DISCOVERY_FAILURE ", _geo7_dom_result, " request=", _geo7_dom_request)
            # Only pre-publication resource exhaustion is locally recoverable.
            # Geometry uncertainty and native publication failures remain global fail-closed.
            if _geo7_dom_result.get("status") == "RESOURCE_LIMIT" and not _additional_previous.is_empty():
                _additional_failed = _geo7_dom_result.duplicate(true)
                _geo7_dom_observer.cancel()
                _dom_dependency_lease.cancel()
                _geo7_dom_request.clear()
                _geo7_dom_started = false
                _geo7_dom_draining = true
                return ops
            geo7_cancel_dom_request()
            return ops
        _geo7_dom_draining = true
        geo7_cancel_dom_dependencies()
        _geo7_dom_request.clear()
        _geo7_dom_started = false
    # Conservative charge: native work does not expose exact shared op accounting.
    return ops

func geo7_begin_dom_dependencies(lo: Vector3i, size: Vector3i) -> bool:
    if not _geo7_enabled or not _dom_dependency_lease.idle() or _dom_next_owner >= 4611686018427387904:
        return false
    var generation := geo7_observation_generation()
    if not _dom_dependency_lease.begin(self, _dom_next_owner, generation, lo, size):
        return false
    _dom_next_owner += 1
    return true

func geo7_dom_dependencies_ready() -> bool:
    return _dom_dependency_lease.ready()

func geo7_cancel_dom_dependencies() -> void:
    _dom_dependency_lease.cancel()

func geo7_register_owned_dependency(owner: int, root: Vector3i, generation: int) -> bool:
    if not _geo7_enabled or generation <= 0 or _geo7_invalidation.capture_generation() != generation:
        return false
    return _geo7_index.register_owned_root(owner, root)

func geo7_unregister_owned_dependency(owner: int, root: Vector3i) -> bool:
    # Retirement only: no new observation can be authorized by releasing a root.
    # Coordinator cursors hold copied root lists; retired owners need no notification.
    if not _geo7_enabled:
        return false
    return _geo7_index.unregister_owned_root(owner, root)

func geo7_observation_generation() -> int:
    return _geo7_invalidation.capture_generation() if _geo7_enabled else 0

var _c_cursor := 0
var _c_budget_faults := 0
var _c_peak_charged := 0
var _c_lease_ops := 0
var _c_dom_ops := 0
var _c_observer_ops := 0
var _c_events := 0
var _c_session_dispatches := 0
var _c_session_ops := 0
var _c_cleanup_ops := 0

func _c_charge(used: int) -> int:
    if used < 0:
        _c_budget_faults += 1
        return 0
    return used

func geo7_c_diagnostics() -> Dictionary:
    return {"events": _c_events, "session_dispatches": _c_session_dispatches, "session_ops": _c_session_ops, "cleanup_ops": _c_cleanup_ops, "lease_ops": _c_lease_ops, "dom_ops": _c_dom_ops, "observer_ops": _c_observer_ops, "budget_faults": _c_budget_faults, "peak_charged": _c_peak_charged}

func _geo7_hydraulic_event() -> void:
    if not _scout_publication_enabled or not (_scout_publication_live or _scout_publication_pending or not _retained_domains.is_empty()):
        return
    _c_events += 1
    # Fail closed immediately; dependency retirement remains cooperative.
    geo7_cancel_dom_request()
    _geo7_dom_result = {"status": "STALE", "authorized": false}

func _geo7_hydraulic_edit(_bounds, _revision, _command) -> void:
    _geo7_hydraulic_event()

func _geo7_invalidate_root(root: Vector3i) -> bool:
    geometry_root_invalidated.emit(root)
    return true

func _geo7_invalidate_global() -> bool:
    if _recovery_phase != 0:
        print("R_RECOVERY_CANCEL global")
    _geo7_hydraulic_event()
    geometry_global_invalidated.emit()
    return true
const GEOMETRY_DIAGNOSTICS := preload("res://scripts/hydraulics/geometry_diagnostics.gd")
var geometry_diagnostics := GEOMETRY_DIAGNOSTICS.new()
var _edit_diagnostics := OS.get_environment("HYD_EDIT_DIAGNOSTICS") == "1"
const GEOMETRY_BENCHMARK := preload(
    "res://scripts/hydraulics/geometry_benchmark.gd"
)

var geometry_benchmark := GEOMETRY_BENCHMARK.new()
const GEOMETRY_CERTIFICATION := preload(
    "res://scripts/hydraulics/geometry_certification.gd"
)
var geometry_certification := GEOMETRY_CERTIFICATION.new()
var _last_usec := 0
var _next_command := 1

func _monitor_geometry_performance(delta: float) -> void:
    _perf_frames += 1

    var frame_ms := delta * 1000.0

    _perf_sum_ms += frame_ms
    _perf_max_ms = maxf(_perf_max_ms, frame_ms)

    var now := Time.get_ticks_usec()
    var elapsed := float(now - _perf_last) / 1000000.0

    if elapsed < 5.0:
        return

    print("HYD_GEO5 cache=", terrain.cache_generated_blocks,
        " elapsed_s=", float(now - _perf_start) / 1000000.0,
        " fps=", float(_perf_frames) / elapsed,
        " avg_ms=", _perf_sum_ms / maxf(_perf_frames, 1),
        " max_ms=", _perf_max_ms,
        " static_ram_mb=", Performance.get_monitor(
            Performance.MEMORY_STATIC
        ) / 1048576.0,
        " video_ram_mb=", Performance.get_monitor(
            Performance.RENDER_VIDEO_MEM_USED
        ) / 1048576.0,
        " position=", player.global_position)

    _perf_last = now
    _perf_frames = 0
    _perf_sum_ms = 0.0
    _perf_max_ms = 0.0


func _ready() -> void:
    get_tree().auto_accept_quit = false
    var first := ProjectSettings.globalize_path("res://mods/first-party")
    var mods := OS.get_environment("V3_MOD_ROOT")
    var worlds := OS.get_environment("V3_WORLD_ROOT")
    var world_id := OS.get_environment("V3_WORLD_ID")
    var seed_text := OS.get_environment("V3_WORLD_SEED")
    if mods.is_empty():
        mods = ProjectSettings.globalize_path("user://mods_v3")
    if worlds.is_empty():
        worlds = ProjectSettings.globalize_path("user://worlds_v33c" if caves_enabled else ("user://worlds_v32" if geology_enabled else "user://worlds_v3"))
    if world_id.is_empty():
        world_id = "world"
    if seed_text.is_empty():
        seed_text = "20261119"
    if not seed_text.is_valid_int() or seed_text.to_int() < 0 or seed_text.to_int() > 2147483000:
        _fatal("invalid seed")
        return
    if not mods.is_absolute_path() or not worlds.is_absolute_path():
        _fatal("mod and world roots must be absolute")
        return
    if DirAccess.make_dir_recursive_absolute(mods) != OK or DirAccess.make_dir_recursive_absolute(worlds) != OK:
        _fatal("cannot create V3 directories")
        return
    session = V3WorldSession.new()
    var opened := false
    if geology_enabled:
        var profile := OS.get_environment("V3_GEOLOGY_PROFILE")
        if profile.is_empty():
            profile = "earth:temperate"
        if caves_enabled:
            var cave_profile := OS.get_environment("V3_CAVE_PROFILE")
            if cave_profile.is_empty():
                cave_profile = "karst:natural"
            opened = session.open_caves(first, mods, worlds, world_id, seed_text.to_int(),
                ProjectSettings.globalize_path("res://mods/geology"),profile,
                ProjectSettings.globalize_path("res://mods/caves"),cave_profile)
            if opened:
                var cave_parsed: Variant = JSON.parse_string(session.get_cave_json())
                if not cave_parsed is Dictionary:
                    _fatal("invalid compiled cave config")
                    return
                cave_config = cave_parsed
        else:
            opened = session.open_geology(first, mods, worlds, world_id, seed_text.to_int(),
                ProjectSettings.globalize_path("res://mods/geology"), profile)
        if opened:
            var parsed: Variant = JSON.parse_string(session.get_geology_json())
            if not parsed is Dictionary:
                _fatal("invalid compiled geology config")
                return
            geology_config = parsed
    else:
        opened = session.open(first, mods, worlds, world_id, seed_text.to_int())
    if not opened:
        _fatal("session open: " + session.get_last_error())
        return
    var path := session.get_world_path()
    OS.set_environment("A3_SAVE_PATH", path.path_join("terrain.sqlite"))
    OS.set_environment("A4_ROCK_STATE_PATH", path.path_join("rocks.json"))
    world = WORLD_SCENE.instantiate() as WorldBootstrap
    terrain = world.get_node("Terrain") as VoxelLodTerrain
    terrain.set("world_seed", seed_text.to_int())
    terrain.set("geology_config", geology_config)
    terrain.set("cave_config", cave_config)
    player = world.get_node("Player") as Node3D
    # Optional explicit exploratory spawn from validated fixture coordinates.
    if caves_enabled:
        var spawn := OS.get_environment("V3_CAVE_SPAWN").split(",")
        if spawn.size()==3 and spawn[0].is_valid_float() and spawn[1].is_valid_float() and spawn[2].is_valid_float():
            var pos := Vector3(float(spawn[0]),float(spawn[1]),float(spawn[2]))
            if pos.is_finite() and pos.length()<1000000.0:
                player.position=pos
    rocks = world.get_node("RockManager") as Node3D
    status = world.get_node("HUD/Status") as Label
    var editor := world.get_node("EditController")
    editor.set_script(EDITOR)
    editor.set("coordinator", self)
    terrain.cache_generated_blocks = OS.get_environment("HYD_CACHE") != "0"
    print("HYD_CACHE enabled=", terrain.cache_generated_blocks)

    add_child(world)

    if not bool(terrain.get("graph_ready")) or not session.bind_world(world):
        _fatal("world bind: " + session.get_last_error())
        return

    var state := session.get_state()
    last_revision = int(state.get("terrain_revision"))

    if not geometry_query.configure(terrain, last_revision):
        _fatal("geometry query initialization failed")
        return

    if not geometry_diagnostics.configure(geometry_query, terrain):
        _fatal("geometry diagnostics initialization failed")
        return

    _geo7_enabled = OS.get_environment("HYD_GEO7") == "1"
    if _geo7_enabled:
        if not terrain.has_method("geo7_data_state") or not terrain.has_method("geo7_drain_data_changes"):
            _fatal("GEO7 native interface missing")
            return
        if not _geo7_index.configure(terrain.get_data_block_size()):
            _fatal("GEO7 dependency index initialization failed")
            return
        _geo7_feed.configure(terrain)
        _geo7_invalidation.configure(_geo7_feed, _geo7_index)
        geometry_query.configure_geo7_gate(_geo7_invalidation)

    terrain_edited.connect(geometry_query.on_terrain_edited)
    terrain_edited.connect(_geo7_hydraulic_edit)

    print("HYD_GEOMETRY_READY revision=", last_revision)

    _next_command = int(state.get("last_command")) + 1
    _last_usec = Time.get_ticks_usec()
    running = true

    geometry_benchmark.configure(player, self)
    geometry_certification.configure(player, self)

    _perf_start = Time.get_ticks_usec()
    _perf_last = _perf_start

    if geology_enabled:
        select_material(0)

    print("V3_RUNTIME_READY path=", path, " ids=", session.get_content_ids(), " state=", state)

func _fatal(reason: String) -> void:
    running = false
    push_error("V3_RUNTIME_FAIL: " + reason)
    get_tree().quit(1)

func _set_status(message: String) -> void:
    if is_instance_valid(status):
        status.text = message
    print(message)

func _geo7_budget_worker(ops: int, us: int) -> int:
    var used: int = _geo7_invalidation.advance(_geo7_invalidate_root, _geo7_invalidate_global, ops, us)
    var event: Dictionary = _geo7_invalidation.take_acknowledged_event()
    if not event.is_empty():
        if not bool(event.global):
            _recovery_event = int(event.generation)
        geometry_generation_acknowledged.emit(int(event.generation), bool(event.global))
    return used

# Experimental native Scout accounting: physics callbacks preceding the next
# process callback share one allowance, including multiple physics ticks.
const SCOUT_PACING := preload("res://scripts/hydraulics/hydraulic_scout_pacing.gd")
var _hybrid_turbo_us := 12000
var _hybrid_turbo_frame_us := 0
var _hybrid_turbo_started_us := 0
var _hybrid_pending_us := 0
var _hybrid_pending_ops := 0
var _hybrid_lab_dispatches := 0
var _hybrid_lab_peak_dispatches := 0
var _hybrid_lab_completed_steps := 0
var _hybrid_lab_peak_steps := 0
var _hybrid_samples: Array[int] = []
var _hybrid_measure := false

func hybrid_budget_enable() -> void:
    _hybrid_measure = true
    _hybrid_samples.clear()

func hybrid_budget_pause(paused: bool) -> void:
    _hybrid_measure = not paused

func _hybrid_fast_lab() -> bool:
    return OS.get_environment("HYD_LAB_BASIN_PRODUCER")=="implicit" and OS.get_environment("HYD_SCOUT_VISUAL_LAB")=="1" and is_instance_valid(_hybrid_job) and _hybrid_job.request.get("unpublished_seed",false)

func _hybrid_batch_enabled() -> bool:
    return OS.get_environment("HYD_LAB_AUTO_NETWORK")=="1" and OS.get_environment("HYD_SCOUT_VISUAL_LAB")=="1" and OS.get_environment("HYD_LAB_BASIN_PRODUCER")=="implicit" and OS.get_environment("HYD_SCOUT_PACING")=="batch"

func _hybrid_lab_dispatch_limit() -> int:
    if _hybrid_batch_enabled():
        return SCOUT_PACING.BATCH_MAX_DISPATCHES
    if OS.get_environment("HYD_SCOUT_PACING")=="turbo":
        return SCOUT_PACING.MAX_DISPATCHES
    return 12 if OS.get_environment("HYD_SCOUT_PACING")=="normal" else 1 if OS.get_environment("HYD_SCOUT_PACING")=="slow" else 6

func hybrid_physics_can_step(reserve: int = 1) -> bool:
    # The ordinary ordered guard reserves 4096 operations per dispatch,
    # hence it previously allowed one actual step per rendered frame.
    # In this isolated visual lab only, permit a bounded batch of guarded dispatches.
    # The job's fixed 1/120 s physics integration does not change.
    if _hybrid_fast_lab():
        if _hybrid_batch_enabled():
            if _hybrid_turbo_started_us==0:
                _hybrid_turbo_started_us=Time.get_ticks_usec()
            return SCOUT_PACING.batch_allows(_hybrid_lab_dispatches,_hybrid_pending_us,_hybrid_pending_ops,reserve,Time.get_ticks_usec()-_hybrid_turbo_started_us,_hybrid_turbo_us)
        var limit:=_hybrid_lab_dispatch_limit()
        var budget:=mini(12000,limit*1600)
        if OS.get_environment("HYD_SCOUT_PACING")=="turbo":
            budget=_hybrid_turbo_us
            if _hybrid_turbo_started_us==0:
                _hybrid_turbo_started_us=Time.get_ticks_usec()
            elif Time.get_ticks_usec()-_hybrid_turbo_started_us>=budget:
                return false
        return _hybrid_lab_dispatches<limit and _hybrid_pending_us<budget and _hybrid_pending_ops+maxi(1,reserve)<=limit*4096
    return _hybrid_pending_us < 1600 and _hybrid_pending_ops + maxi(1,reserve) <= 4096

func hybrid_charge_physics(us: int, ops: int = 1) -> void:
    if _hybrid_fast_lab():
        _hybrid_lab_dispatches+=1
        _hybrid_lab_peak_dispatches=maxi(_hybrid_lab_peak_dispatches,_hybrid_lab_dispatches)
    _hybrid_pending_us += maxi(0, us)
    _hybrid_pending_ops += maxi(0, ops)

func hybrid_note_completed_step() -> void:
    if _hybrid_fast_lab():
        _hybrid_lab_completed_steps+=1
        _hybrid_lab_peak_steps=maxi(_hybrid_lab_peak_steps,_hybrid_lab_completed_steps)

func hybrid_budget_report() -> Dictionary:
    var samples := _hybrid_samples.duplicate()
    samples.sort()
    var over := 0
    for us in samples:
        if us > 2000:
            over += 1
    return {"frames":samples.size(), "peak_us":samples.back() if not samples.is_empty() else 0,
        "p99_us":samples[ceili(samples.size()*0.99)-1] if not samples.is_empty() else 0,
        "overrun_ratio":float(over)/maxi(1,samples.size()), "pending_us":_hybrid_pending_us}

func _process(_delta: float) -> void:
    if not running or closing:
        return

    _e9_worker_us.fill(0)
    _e9_worker_ops.fill(0)
    var e9_started := Time.get_ticks_usec()
    var orphan_spill: bool = is_instance_valid(_hybrid_job) and _hybrid_job.request.get("unpublished_spill", false) and not hybrid_spill_cursor_live()
    if orphan_spill:
        hybrid_cancel_observation()
    var e9_active := _recovery_phase != 0 or _geo7_retained_needs_work() or _session_scan_pending or _session_job_pending or _session_retiring or not _dom_dependency_lease.idle() or _geo7_dom_draining or not _geo7_dom_request.is_empty() or _scout_owner != 0
    var prior_us := _hybrid_pending_us
    var prior_ops := _hybrid_pending_ops
    var batch_active:=_hybrid_fast_lab() and _hybrid_batch_enabled()
    if (OS.get_environment("HYD_SCOUT_PACING")=="turbo" and _hybrid_fast_lab()) or batch_active:
        var wall:=Time.get_ticks_usec()
        if _hybrid_turbo_frame_us>0:
            _hybrid_turbo_us=SCOUT_PACING.adapt_batch(_hybrid_turbo_us,wall-_hybrid_turbo_frame_us,prior_us) if batch_active else SCOUT_PACING.adapt(_hybrid_turbo_us,wall-_hybrid_turbo_frame_us,prior_us)
        elif batch_active:
            _hybrid_turbo_us=SCOUT_PACING.BATCH_INITIAL_US
        _hybrid_turbo_frame_us=wall
    else:
        _hybrid_turbo_frame_us=0
        _hybrid_turbo_us=12000
    _hybrid_turbo_started_us=0
    _hybrid_pending_us = 0
    _hybrid_pending_ops = 0
    _hybrid_lab_dispatches = 0
    _hybrid_lab_completed_steps = 0
    e9_active = e9_active or prior_ops > 0 or orphan_spill or not spill_assessment.idle() or geometry_query.ordered_work_pending() or _hydraulic_preview.busy()
    # Batch mode is isolated to the massless AUTO lab. Reserve the ordinary
    # 2 ms/4096 op worker slice in addition to the Scout motion allowance
    # so epoch invalidation and ordered certificate verification can drain.
    _geometry_frame_budget.begin_frame(0 if batch_active else prior_us,0 if batch_active else prior_ops)
    if _geo7_enabled:
        if OS.get_environment("HYD_GEO7_PROFILE") == "1":
            var started := Time.get_ticks_usec()
            var ops: int = _e9_timed_advance(0, _geo7_budget_worker, 256)
            var elapsed := Time.get_ticks_usec() - started
            _geo7_profile_frames += 1
            _geo7_profile_ops += ops
            _geo7_profile_max = maxi(_geo7_profile_max, elapsed)
            if ops == 0:
                _geo7_profile_idle += 1
                _geo7_profile_idle_us += elapsed
            else:
                _geo7_profile_busy_us += elapsed
            if _geo7_profile_frames == 120:
                print("GEO7_PROFILE frames=120 idle=", _geo7_profile_idle, " ops=", _geo7_profile_ops, " idle_us=", _geo7_profile_idle_us, " busy_us=", _geo7_profile_busy_us, " max_us=", _geo7_profile_max)
                _geo7_profile_frames = 0
                _geo7_profile_ops = 0
                _geo7_profile_idle = 0
                _geo7_profile_idle_us = 0
                _geo7_profile_busy_us = 0
                _geo7_profile_max = 0
        else:
            _e9_timed_advance(0, _geo7_budget_worker, 256)

    if _recovery_phase > 1:
        if _geo7_dom_revision != geometry_query.revision:
            print("R_RECOVERY_CANCEL revision")
            geo7_cancel_dom_request()
        elif geo7_observation_generation() != _geo7_dom_generation:
            # A subsequent batch closes the gate. Freeze all reads until
            # the next acknowledged generation, then restart certification.
            _recovery_phase = 1
            _session_scan_ready = false
            _session_scan_pending = false
            _session_job_pending = false
    if _recovery_phase == 0 and _scout_publication_live and int(_session_scout_result.get("waiting", 0)) > 0 and not _session_job_pending and _geo7_dom_revision == geometry_query.revision and _geo7_dom_generation != geo7_observation_generation():
        if geo7_observation_generation() == 0:
            # Gate closed: preserve leases, but do not dispatch any hydraulic reads.
            _recovery_phase = 1
        elif _recovery_event == geo7_observation_generation():
            _recovery_phase = 1
    if _recovery_phase == 1 and _geo7_dom_revision != geometry_query.revision:
        geo7_cancel_dom_request()
    if _recovery_phase == 1:
        if _recovery_event > _geo7_dom_generation and _recovery_event == geo7_observation_generation():
            _c_session_ops += _c_charge(_e9_timed_advance(1, _geo7_recovery_worker, 1))
    elif _recovery_phase != 0:
        _c_session_ops += _c_charge(_e9_timed_advance(1, _geo7_recovery_worker, 1))
    if _recovery_phase == 0 and _scout_publication_live and (not geo7_dom_dependencies_ready() or _geo7_dom_revision != geometry_query.revision or _geo7_dom_generation != geo7_observation_generation()):
        geo7_cancel_dom_request()
        _geo7_dom_result = {"status": "STALE", "authorized": false}
    if _recovery_phase == 0 and _scout_publication_live and _geo7_retained_needs_work():
        geo7_cancel_dom_request()
        _geo7_dom_result = {"status": "STALE", "authorized": false}
    # GEO7 invalidation retains priority. Rotate only the remaining workers.
    for offset in range(4):
        var slot := (_c_cursor + offset) % 4
        match slot:
            0:
                if _recovery_phase == 0 and _geo7_enabled and not _dom_dependency_lease.idle() and not geo7_dom_dependencies_ready():
                    _c_lease_ops += _c_charge(_e9_timed_advance(2, _dom_dependency_lease.advance, 256))
            1:
                if _geo7_enabled and (_geo7_dom_draining or not _geo7_dom_request.is_empty()):
                    _c_dom_ops += _c_charge(_e9_timed_advance(3, _geo7_dom_worker, 256))
            2:
                if _geo7_enabled and _scout_owner != 0:
                    _c_observer_ops += _c_charge(_e9_timed_advance(4, _geo7_scout_worker, 256))
            3:
                if _recovery_phase == 0 and _scout_publication_enabled and (_session_scan_pending or _session_job_pending or _session_retiring or (_session_scan_owner != 0 and not _scout_publication_live)):
                    _c_session_dispatches += 1
                    _c_session_ops += _c_charge(_e9_timed_advance(5, _geo7_session_budgeted_worker, 32))
    if _recovery_phase == 0 and _geo7_retained_needs_work():
        _c_lease_ops += _c_charge(_e9_timed_advance(6, _geo7_retained_worker, 256))
    if not spill_assessment.idle():
        _c_session_ops += _c_charge(_e9_timed_advance(5,spill_assessment.work,256))
    spill_assessment.discard_orphan()
    if not is_instance_valid(_hybrid_job):
        geometry_query.ordered_discard_orphan()
    if geometry_query.ordered_work_pending():
        _c_session_ops += _c_charge(_e9_timed_advance(5,geometry_query.ordered_work,256))
    if _hydraulic_preview.busy():
        _c_session_ops += _c_charge(_e9_timed_advance(5,_hydraulic_preview.work,256))
    _c_cursor = (_c_cursor + 1) % 4
    var frame_charged := 4096 - _geometry_frame_budget.remaining_ops()
    _c_peak_charged = maxi(_c_peak_charged, frame_charged)
    _geometry_frame_budget.end_frame()
    if OS.get_environment("HYD_GEO7_E9") == "1":
        var e9_us := Time.get_ticks_usec() - e9_started
        _e9_peak_us = maxi(_e9_peak_us, e9_us)
        _e9_peak_bytes = maxi(_e9_peak_bytes, int(Performance.get_monitor(Performance.MEMORY_STATIC)))
        if e9_active:
            _e9_active_frames += 1
        else:
            _e9_idle_frames += 1
        if e9_us > 2000:
            _e9_overruns += 1
            if _e9_overruns <= 64:
                var base := (_e9_overruns - 1) * 18
                _e9_overrun_buffer[base] = e9_us
                _e9_overrun_buffer[base + 1] = _recovery_phase
                _e9_overrun_buffer[base + 2] = geo7_observation_generation()
                _e9_overrun_buffer[base + 3] = frame_charged
                for i in range(7):
                    _e9_overrun_buffer[base + 4 + i] = _e9_worker_us[i]
                    _e9_overrun_buffer[base + 11 + i] = _e9_worker_ops[i]

    if _hybrid_measure and e9_active:
        _hybrid_samples.append(prior_us + Time.get_ticks_usec() - e9_started)
    geometry_benchmark.update(_delta)
    geometry_certification.update(_delta)
    if geometry_benchmark.enabled or geometry_certification.enabled:
        _monitor_geometry_performance(_delta)

    var now := Time.get_ticks_usec()
    var elapsed := maxi(0, now - _last_usec)
    _last_usec = now

    if not session.update_interest(player.global_position) or session.advance_ticks(elapsed * 1000, TICK_BUDGET) < 0:
        _fatal("scheduler/interest: " + session.get_last_error())



func submit_brush(center: Vector3, add: bool, radius: float) -> String:
    if not running or saving or closing:
        return "deferred"
    var sdf_before: Dictionary = {}
    var geo_before: Dictionary = {}
    if _edit_diagnostics:
        sdf_before = geometry_query.sample(center)
        geo_before = geometry_diagnostics.certify_edit_region(center)
    var result: String
    if geology_enabled:
        result = session.submit_material(world, _next_command, center, add, radius, selected_material_id())
    else:
        result = session.submit(world, _next_command, center, add, radius)
    if result == "accepted" or result == "no_effect":
        _next_command += 1
    if result == "accepted":
        var e := session.peek_terrain_event()
        if e.is_empty() or int(e.get("revision", -1)) != last_revision + 1:
            _fatal("unexpected terrain event revision")
            return "rejected"
        last_revision = int(e["revision"])
        _hydraulic_link_freeze()
        # Synchronous notification contract for later engine-owned systems.
        # No fluid/tree simulation is claimed or invoked in V3.1.
        terrain_edited.emit(e["bounds"], last_revision, int(e["command"]))

        if _edit_diagnostics:
            print("HYD_EDIT position=", center,
                " before=", sdf_before,
                " after=", geometry_query.sample(center))

            var geo_after: Dictionary = geometry_diagnostics.certify_edit_region(center)

            print("HYD_GEO1 add=", add,
                " center=", center,
                " before=", geo_before,
                " after=", geo_after)

        if not session.ack_terrain_event(last_revision):
            _fatal("terrain event acknowledgement failed")
            return "rejected"
    return result

func selected_material_id() -> String:
    if not geology_enabled:
        return ""
    var palette: Array = geology_config["palette"]
    return String(palette[selected_material])

func select_material(slot: int) -> bool:
    if not geology_enabled or slot < 0 or slot >= 6 or closing:
        return false
    selected_material = slot
    _set_status("V3.2 material: " + selected_material_id() + " | keys 1-6 | LMB/RMB | Ctrl+S")
    return true

func _input(event: InputEvent) -> void:
    if not running:
        return

    if not closing and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F8:
        geometry_diagnostics.certify_field_invalidation(player.global_position)
        get_viewport().set_input_as_handled()
        return

    if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_S and event.ctrl_pressed:
        get_viewport().set_input_as_handled()
        request_flush()
    elif closing:
        get_viewport().set_input_as_handled()
    elif geology_enabled and event is InputEventKey and event.pressed and not event.echo and event.keycode >= KEY_1 and event.keycode <= KEY_6:
        select_material(int(event.keycode) - KEY_1)
        get_viewport().set_input_as_handled()

func _notification(what: int) -> void:
    if what == NOTIFICATION_WM_CLOSE_REQUEST and running:
        request_close()

func request_flush() -> void:
    if running and not saving and not closing:
        _save_async()

func request_close() -> void:
    if not running or closing:
        return
    hydraulic_preview_cancel()
    hybrid_cancel_observation()
    spill_assessment.cancel()
    closing = true
    Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_unhandled_input(false)
    rocks.set_process(false)
    rocks.set_process_unhandled_input(false)
    world.get_node("EditController").set_process(false)
    world.get_node("EditController").set_process_unhandled_input(false)
    for child in rocks.get_children():
        if child is RigidBody3D:
            child.freeze = true
    if not saving:
        _save_async()

func _save_failure(reason: String) -> void:
    saving = false
    _set_status("V3_SAVE_FAIL: " + reason)
    # A dirty session marker remains; never claim a clean checkpoint.
    if closing:
        _fatal(reason)

func _save_async() -> void:
    saving = true
    _set_status("V3: flushing terrain and rock stores...")
    var tracker: VoxelSaveCompletionTracker = terrain.save_modified_blocks()
    if tracker == null:
        _save_failure("tracker unavailable")
        return
    var deadline := Time.get_ticks_msec() + 60000
    while not tracker.is_complete() and not tracker.is_aborted():
        if Time.get_ticks_msec() > deadline:
            _save_failure("terrain save timeout")
            return
        await get_tree().process_frame
    if tracker.is_aborted():
        _save_failure("terrain save aborted")
        return
    terrain.stream.flush()
    if not rocks.call("save_states"):
        _save_failure("rock save failed")
        return
    saving = false
    if not closing:
        _set_status("V3_FLUSH_PASS: stores flushed; close window for clean checkpoint")
        return
    var spill_cleanup_deadline := Time.get_ticks_msec() + 60000
    while not spill_assessment.idle():
        if Time.get_ticks_msec() >= spill_cleanup_deadline:
            _save_failure("spill evidence cleanup timeout")
            return
        spill_assessment.work(256,800)
        await get_tree().process_frame
    spill_assessment.take()
    geometry_query.ordered_discard_orphan()
    var ordered_cleanup_deadline := Time.get_ticks_msec()+60000
    while not geometry_query.ordered_idle():
        if Time.get_ticks_msec() >= ordered_cleanup_deadline:
            _save_failure("ordered route evidence cleanup timeout")
            return
        geometry_query.ordered_work(256,800)
        geometry_query.ordered_discard_orphan()
        await get_tree().process_frame
    var preview_cleanup_deadline := Time.get_ticks_msec()+60000
    while _hydraulic_preview.busy():
        if Time.get_ticks_msec() >= preview_cleanup_deadline:
            _save_failure("hydraulic preview cleanup timeout")
            return
        _hydraulic_preview.work(256,800)
        await get_tree().process_frame
    if _scout_publication_enabled:
        geo7_cancel_dom_request()
        var cleanup_deadline := Time.get_ticks_msec() + 60000
        while _session_scan_owner != 0 or not _dom_dependency_lease.idle() or not _retained_domains.is_empty() or _geo7_dom_draining:
            if Time.get_ticks_msec() >= cleanup_deadline:
                _save_failure("hydraulic cleanup timeout")
                return
            _geo7_session_worker(1, 800)
            _dom_dependency_lease.advance(256, 800)
            _geo7_retained_worker(256, 800)
            if _geo7_dom_draining:
                _geo7_dom_worker(256, 800)
            await get_tree().process_frame
    running = false
    world.queue_free()
    await get_tree().process_frame
    if not session.finish(true, true):
        _fatal("checkpoint finish: " + session.get_last_error())
        return
    print("V3_RUNTIME_CLEAN_CLOSE_PASS state=", session.get_state())
    get_tree().quit(0)

# One recovery operation per shared-budget dispatch. No geometry reads while
# waiting for an acknowledged event. Global changes and edits cancel recovery.
func _geo7_recovery_worker(ops: int, us: int) -> int:
    if ops < 1 or us < 300 or closing:
        return 0
    if _recovery_phase == 1:
        if not session.begin_scout_recovery(geo7_observation_generation):
            print("R_RECOVERY_CANCEL begin")
            geo7_cancel_dom_request()
            return 1
        if not _dom_dependency_lease.rebind_generation(_recovery_event):
            geo7_cancel_dom_request()
            return 1
        for lease in _retained_domains.values():
            if not lease.rebind_generation(_recovery_event):
                geo7_cancel_dom_request()
                return 1
        _geo7_dom_generation = _recovery_event
        _recovery_domains = _retained_domains.keys()
        _recovery_domains.append(int(_geo7_dom_result.get("domain", 0)))
        _session_scan_ready = false
        _recovery_phase = 2
    elif _recovery_phase == 2:
        var retired := session.drain_scout_session(geo7_unregister_owned_dependency, 1, false)
        if retired.get("ready", false):
            _session_scan_owner = 0
            _session_job_owner = 0
            _recovery_phase = 3
    elif _recovery_phase == 3:
        if not session.finish_scout_recovery(geo7_observation_generation):
            geo7_cancel_dom_request()
        else:
            _recovery_phase = 4
    elif _recovery_phase == 4:
        var status: int = session.recertify_scout_domain(int(_recovery_domains[0]), geometry_query.capture_scout_root, geo7_observation_generation, 1)
        if status == 1:
            _recovery_domains.pop_front()
            if _recovery_domains.is_empty():
                _recovery_phase = 5
        elif status == 2:
            # Unknown is not a changed certificate. Await a new acknowledged
            # generation without dispatching further geometry reads.
            _recovery_unknown_generation = _geo7_dom_generation
            _recovery_phase = 1
        elif status != 0:
            print("R_RECOVERY_CANCEL recertify status=", status)
            geo7_cancel_dom_request()
    elif _recovery_phase == 5:
        var source := int(session.get_scout_session_state().get("recovery_source", 0))
        if not geo7_session_begin_owner_scan(source, _recovery_scan_lo, _recovery_scan_hi):
            geo7_cancel_dom_request()
        else:
            _recovery_phase = 6
    elif _recovery_phase == 6:
        _geo7_session_worker(1, us)
        if _session_scan_ready:
            _recovery_mouth = 0
            _recovery_phase = 7
        elif not _session_scan_pending:
            geo7_cancel_dom_request()
    elif _recovery_phase == 7:
        if _recovery_mouth >= int(_session_scan_result.get("mouth_count", 0)):
            geo7_cancel_dom_request()
        elif session.restore_scout_intent(0, _recovery_mouth, geometry_query.capture_scout_root, geo7_observation_generation, geo7_register_owned_dependency) == 0:
            if int(session.get_scout_session_state().get("recovery_intents", 0)) == 0:
                _recovery_phase = 0
                _session_job_pending = true
            else:
                _recovery_mouth = 0
        else:
            _recovery_mouth += 1
    return 1

# H3 isolated observational entry point. Historical Scout remains default.
var _hybrid_job: Node
var _hybrid_last := {"status":"IDLE","authorized":false,"certified":false}
var spill_assessment := preload("res://scripts/hydraulics/spill_assessment_driver.gd").new()
var _hydraulic_preview := preload("res://scripts/hydraulics/hydraulic_preview_pipeline.gd").new()

# Opt-in experimental workflow entrypoints. No default activation, actual
# publication or simulation-side transfers.
func hydraulic_preview_begin(spec: Dictionary) -> bool:
    return not is_instance_valid(_hydraulic_link) and OS.get_environment("HYD_HYDRAULIC_PREVIEW") == "1" and _hydraulic_preview.begin(self,spec)

func hydraulic_preview_result() -> Dictionary:
    return _hydraulic_preview.result()

func hydraulic_preview_cancel() -> void:
    _hydraulic_link_freeze()
    _hydraulic_preview.cancel()

func hydraulic_preview_idle() -> bool:
    return not _hydraulic_preview.busy()

# Isolated opt-in scenario. Neither the real session nor its persistence
# accepts stock or transfer commands from these entrypoints.
var _hydraulic_link: RefCounted

func hydraulic_link_begin(head_mm: int) -> bool:
    if OS.get_environment("HYD_HYDRAULIC_LINK_PREVIEW") != "1" or is_instance_valid(_hydraulic_link) or not _hydraulic_preview.receipt_current() or not ClassDB.class_exists("HydraulicLinkPreview"):
        return false
    var p: Dictionary = _hydraulic_preview.result()
    var geometry: Dictionary = p.get("link_geometry",{})
    if p.get("status") != "PROVISIONAL" or p.get("destination",{}).get("kind") != "NATURAL_REST" or geometry.get("status") != "OBSERVED_APERTURE" or p.get("authorized",true) or p.get("transfer_authorized",true):
        return false
    var link: RefCounted = ClassDB.instantiate("HydraulicLinkPreview")
    if not link.configure(p.source.profile,p.destination.profile,geometry,p.material,head_mm):
        return false
    _hydraulic_link = link
    return true

# Procedural-only partial scenario: do not infer a receiver or containment.
# The same isolated Native Ledger owns source/pending; no outbound balance.
func hydraulic_source_preview_begin() -> bool:
    if OS.get_environment("HYD_PROCEDURAL_PREVIEW") != "1" or OS.get_environment("HYD_HYDRAULIC_LINK_PREVIEW") != "1" or is_instance_valid(_hydraulic_link) or not _hydraulic_preview.receipt_current() or not ClassDB.class_exists("HydraulicLinkPreview"):
        return false
    var p: Dictionary = _hydraulic_preview.result()
    var source: Dictionary = p.get("source",{})
    var profile: Dictionary = source.get("profile",{})
    if p.get("status") not in ["PROVISIONAL","INCONCLUSIVE"] or p.get("authorized",true) or p.get("certified",true) or p.get("transfer_authorized",true) or not p.get("proof_retired",false):
        return false
    if profile.get("status") != "OBSERVED_PROFILE" or profile.get("authorized",true) or profile.get("certified",true) or profile.get("revision",-1) != p.get("revision",-2) or profile.get("generation",0) != p.get("generation",-1) or int(profile.get("capacity_ml",0)) <= 0 or profile.get("capacity_ml") != source.get("capacity_ml") or profile.get("ceiling_ticks") != source.get("ceiling_ticks") or source.get("level",{}).get("status") != "READY":
        return false
    var link: RefCounted = ClassDB.instantiate("HydraulicLinkPreview")
    if not link.has_method("configure_source") or not link.configure_source(profile,p.material):
        return false
    _hydraulic_link = link
    return true

func _hydraulic_link_freeze() -> void:
    if is_instance_valid(_hydraulic_link):
        _hydraulic_link.freeze()

func _hydraulic_link_current() -> bool:
    if not is_instance_valid(_hydraulic_link):
        return false
    if not running or closing or OS.get_environment("HYD_HYDRAULIC_LINK_PREVIEW") != "1" or not _hydraulic_preview.receipt_current():
        _hydraulic_link_freeze()
        return false
    return true

func hydraulic_link_input(command: int, volume_ml: int) -> int:
    return _hydraulic_link.input(command,volume_ml) if _hydraulic_link_current() else 1

func hydraulic_link_advance(steps: int = 1) -> int:
    if steps < 1 or steps > 256 or not _hydraulic_link_current():
        return 0
    var done := 0
    while done < steps and _hydraulic_link.step():
        done += 1
    return done

func hydraulic_link_state() -> Dictionary:
    if not is_instance_valid(_hydraulic_link):
        return {"status":"IDLE","authorized":false,"certified":false,"transfer_authorized":false}
    _hydraulic_link_current()
    return _hydraulic_link.state()

func hydraulic_link_packets() -> Array:
    if not is_instance_valid(_hydraulic_link):
        return []
    _hydraulic_link_current()
    return _hydraulic_link.packets()

func hydraulic_link_end() -> Dictionary:
    _hydraulic_link_freeze()
    var final := hydraulic_link_state()
    _hydraulic_link = null
    return final

# Camera-launched diagnostic Scout: same guarded motion, no published
# source, fabricated spill tile, stock, or simulation-side transfer.
const LAB_SCOUT_SPEED := 6.0

func hybrid_seed_observation_live(job: Node) -> bool:
    return OS.get_environment("HYD_SCOUT_VISUAL_LAB") == "1" and running and not closing and is_instance_valid(job) and _hybrid_job == job and job.request.get("unpublished_seed",false) and not _hydraulic_preview.busy() and not is_instance_valid(_hydraulic_link) and not _scout_publication_pending and not _scout_publication_live and not _session_job_pending and _session_scan_owner == 0 and _scout_owner == 0 and _recovery_phase == 0 and not _geo7_dom_draining and _geo7_dom_request.is_empty()

func hybrid_submit_seed_observation(world_start: Vector3, direction: Vector3, material: int, launch_speed: float=LAB_SCOUT_SPEED) -> bool:
    for flag in ["HYD_SCOUT_VISUAL_LAB","HYD_SCOUT_HYBRID_RUNTIME","HYD_SCOUT_DOM8C_COLLIDER_TRACE","HYD_SCOUT_DOM8C_ORDERED_TRACE","HYD_SCOUT_DOM8C_CERTIFIED_TRACE","HYD_SCOUT_DOM8C_RAW_MOTION","HYD_SCOUT_DOM8C_SKIN_PROXY","HYD_SCOUT_DOM8C_RECOVERY_SUPPORT"]:
        if OS.get_environment(flag) != "1":
            return false
    if not running or closing or not _geo7_enabled or _session_retiring or not _retained_domains.is_empty() or not _dom_dependency_lease.idle() or _scout_owner != 0 or _session_scan_owner != 0 or _session_job_pending or _scout_publication_live or _scout_publication_pending or _geo7_dom_draining or not _geo7_dom_request.is_empty() or _recovery_phase != 0 or is_instance_valid(_hybrid_job) or spill_assessment._phase != "IDLE" or not geometry_query.ordered_idle() or _hydraulic_preview.busy() or is_instance_valid(_hydraulic_link):
        return false
    if not world_start.is_finite() or not direction.is_finite() or direction.length_squared() < 0.000001 or not is_finite(launch_speed) or launch_speed<0.1 or launch_speed>LAB_SCOUT_SPEED or not terrain.global_transform.basis.is_equal_approx(Basis.IDENTITY):
        return false
    var generation := geo7_observation_generation()
    var revision: int = geometry_query.revision
    var fluid: Dictionary = session.get_fluid_properties(material)
    var drag := float(fluid.get("viscosity",-1.0))
    if generation <= 0 or material <= 0 or not is_finite(drag) or drag < 0.0 or session.get_scout_session_state().get("accounts",-1) != 0:
        return false
    if int(geometry_query.sample(world_start).get("state",0)) != 2 or geo7_observation_generation() != generation or geometry_query.revision != revision:
        return false
    if not session.prepare_empty_hydraulic_preview_epoch(revision,generation) or not session.prepare_unpublished_spill_epoch(revision,generation):
        return false
    _hybrid_lab_peak_dispatches=0
    _hybrid_lab_dispatches=0
    _hybrid_lab_peak_steps=0
    _hybrid_lab_completed_steps=0
    if _hybrid_batch_enabled():
        _hybrid_turbo_us=SCOUT_PACING.BATCH_INITIAL_US
        _hybrid_turbo_frame_us=0
        _hybrid_turbo_started_us=0
    _hybrid_job = preload("res://scripts/hydraulics/hybrid_scout_job.gd").new()
    add_child(_hybrid_job)
    _hybrid_job.begin(self, {"start":terrain.to_local(world_start),"velocity":direction.normalized()*launch_speed,"gravity":9.81,"drag":drag,"revision":revision,"generation":generation,"deadline":Time.get_ticks_msec()+(SCOUT_PACING.AUTO_WALL_MAX_MS if OS.get_environment("HYD_LAB_AUTO_NETWORK")=="1" else 300000),"spill_observation":true,"unpublished_seed":true})
    return true

func hybrid_submit_observation(source: int, material: int, start: Vector3, velocity: Vector3, gravity: float, drag: float, lo: Vector3i, hi: Vector3i, ceiling: int, spill_observation: bool = false) -> bool:
    if _hydraulic_preview.busy():
        return false
    if OS.get_environment("HYD_SCOUT_HYBRID_RUNTIME") != "1" or not running or closing or not _scout_publication_live or _session_scan_owner != 0 or _scout_owner != 0 or _session_job_pending or not _geo7_owner_ready(source) or is_instance_valid(_hybrid_job):
        return false
    if not start.is_finite() or not velocity.is_finite() or not is_finite(gravity) or not is_finite(drag) or gravity <= 0.0 or gravity > 100.0 or drag < 0.0 or velocity.length() > 100.0 or material <= 0:
        return false
    for axis in range(3):
        if hi[axis] < lo[axis] or hi[axis]-lo[axis] > 30:
            return false
    var generation := geo7_observation_generation()
    if generation <= 0:
        return false
    _hybrid_job = preload("res://scripts/hydraulics/hybrid_scout_job.gd").new()
    add_child(_hybrid_job)
    _hybrid_job.begin(self, {"source":source,"material":material,"start":start,"velocity":velocity,"gravity":gravity,"drag":drag,"lo":lo,"hi":hi,"ceiling":ceiling,"revision":geometry_query.revision,"generation":generation,"spill_observation":spill_observation,"deadline":Time.get_ticks_msec()+300000})
    return true

func hybrid_observation_result() -> Dictionary:
    if is_instance_valid(_hybrid_job):
        var spec: Dictionary = _hybrid_job.request
        if geometry_query.revision != spec.revision or geo7_observation_generation() != spec.generation:
            return {"status":"STALE","authorized":false,"certified":false}
        if spec.get("unpublished_spill", false):
            if not hybrid_spill_cursor_live() or not is_instance_valid(spec.get("spill_observer")):
                return {"status":"STALE","authorized":false,"certified":false}
            if not spec.spill_observer.spill_observation_valid(spec.revision, spec.generation, spec.spill_observation_id):
                return {"status":"STALE","authorized":false,"certified":false}
            if _hybrid_job.result.status != "PENDING":
                var live: String = spec.spill_observer.spill_capture_status()
                if live != "CURRENT":
                    return {"status":live,"authorized":false,"certified":false}
        return _hybrid_job.result.duplicate(true)
    return _hybrid_last.duplicate(true)

# Explicit consumption frees the single observation slot; never returns authority.
func hybrid_take_observation() -> Dictionary:
    var result := hybrid_observation_result()
    if is_instance_valid(_hybrid_job) and _hybrid_job.result.status != "PENDING":
        _hybrid_job.queue_free()
        _hybrid_job = null
        _hybrid_last = {"status":"IDLE","authorized":false,"certified":false}
    return result

func hybrid_cancel_observation() -> void:
    if is_instance_valid(_hybrid_job):
        if spill_assessment._cursor_id == int(_hybrid_job.request.get("spill_cursor_id",0)) and spill_assessment._cursor_id != 0:
            spill_assessment.cancel()
        if _hybrid_job.waiting_dom:
            geo7_cancel_dom_request()
        _hybrid_job.finish("CANCELLED")
        _hybrid_job.queue_free()
        _hybrid_job = null
    _hybrid_last = {"status":"CANCELLED","authorized":false,"certified":false}

func hybrid_additional_failure() -> Dictionary:
    return _additional_failed.duplicate(true) if not _geo7_dom_draining else {}

# Experimental raw proposal from a retained, unpublished adaptive observation.
# No published source ID, no stock admission, no automatic DOM at rest.
func hybrid_spill_cursor_live() -> bool:
    if not is_instance_valid(_hybrid_job):
        return false
    var id: int = int(_hybrid_job.request.get("spill_cursor_id", 0))
    var cursor_owner = preload("res://scripts/hydraulics/spill_proposal_cursor.gd").resolve_id(id)
    return is_instance_valid(cursor_owner) and cursor_owner.get_script() == preload("res://scripts/hydraulics/spill_proposal_cursor.gd") and cursor_owner.active and not cursor_owner.terminal and cursor_owner.runtime == self and cursor_owner.observer == _hybrid_job.request.get("spill_observer") and Time.get_ticks_msec() <= cursor_owner.deadline

# Diagnostic only, records which admission guard blocked the last proposal.
var _hybrid_spill_admission_reason := "IDLE"

func hybrid_submit_spill_proposal(observer: RefCounted, index: int, gravity: float, drag: float, speed: float, cursor_id: int) -> bool:
    _hybrid_spill_admission_reason = "RUNTIME_BUSY_OR_DISABLED"
    if _hydraulic_preview.busy() and not _hydraulic_preview.owns_cursor(cursor_id):
        return false
    if not geometry_query.ordered_idle() or spill_assessment._phase != "IDLE" or OS.get_environment("HYD_SCOUT_HYBRID_RUNTIME") != "1" or not running or closing or _session_scan_owner != 0 or _scout_owner != 0 or _session_job_pending or is_instance_valid(_hybrid_job):
        return false
    _hybrid_spill_admission_reason = "INVALID_PARAMETERS"
    if not is_instance_valid(observer) or not is_finite(gravity) or not is_finite(drag) or not is_finite(speed) or gravity <= 0.0 or gravity > 100.0 or drag < 0.0 or speed < 0.0 or speed > 100.0:
        return false
    _hybrid_spill_admission_reason = "CURSOR_IDENTITY"
    var cursor_owner = preload("res://scripts/hydraulics/spill_proposal_cursor.gd").resolve_id(cursor_id)
    if not is_instance_valid(cursor_owner) or cursor_owner.get_script() != preload("res://scripts/hydraulics/spill_proposal_cursor.gd") or cursor_owner.observer != observer or cursor_owner.runtime != self or cursor_owner.active or cursor_owner.terminal or cursor_owner.cursor != index or Time.get_ticks_msec() > cursor_owner.deadline:
        return false
    var tile: Dictionary = observer.spill_candidate(index)
    if tile.get("status") != "CANDIDATE":
        _hybrid_spill_admission_reason = "TILE_" + str(tile.get("status","INVALID"))
        return false
    var revision: int = geometry_query.revision
    var generation: int = geo7_observation_generation()
    var observation_id: int = observer.spill_observation_id()
    _hybrid_spill_admission_reason = "OBSERVATION_IDENTITY"
    if generation <= 0 or observation_id <= 0 or observer._geometry != geometry_query or not observer.spill_observation_valid(revision, generation, observation_id):
        return false
    _hybrid_spill_admission_reason = "TOPOLOGY_BUSY"
    if _scout_publication_pending or not _geo7_dom_request.is_empty() or _geo7_dom_draining or _recovery_phase != 0:
        return false
    _hybrid_spill_admission_reason = "NATIVE_EPOCH_REJECTED"
    if not session.prepare_unpublished_spill_epoch(revision, generation):
        return false
    var start := (Vector3(tile["outside_cell"]) + Vector3.ONE * 0.5) / 16.0
    var direction := Vector3.ZERO
    direction[int(tile["axis"])] = float(tile["direction"])
    _hybrid_job = preload("res://scripts/hydraulics/hybrid_scout_job.gd").new()
    add_child(_hybrid_job)
    _hybrid_job.begin(self, {"start":start,"velocity":direction*speed,"gravity":gravity,"drag":drag,"revision":revision,"generation":generation,"deadline":Time.get_ticks_msec()+300000,"spill_observation":true,"unpublished_spill":true,"spill_observer":observer,"spill_cursor_id":cursor_id,"spill_observation_id":observation_id,"tile":tile,"tile_index":index})
    _hybrid_spill_admission_reason = "SUBMITTED"
    return true
