extends RefCounted

const SPEED := 18.0
const DISTANCE := 360.0
const TIMEOUT := 60.0
const VALID := ["GEO7E2", "GEO7E1", "SCOUT5B1", "QUICK", "FULL", "GEO1", "GEO2", "GEO3", "GEO3B", "GEO4A", "GEO4B", "GEO6A", "GEO6B", "GEO6B2", "DOM6B3", "DOM6B4", "DOM6C1", "DOM6C2", "DOM6D", "DOM6D2", "DOM6D3C", "DOM7B1R7", "DOM7B1R36", "DOM7B2", "DOM7B3", "DOM7CLEAN7", "DOM7CLEAN36", "DOM7B4A7", "DOM7B4A36", "DOM7B4B7", "DOM7B4B36", "DOM7B4C7", "DOM7B4C36", "DOM7C2"]
var enabled := false
var finished := false
var player: Node3D
var runtime: Node
var origin := Vector3.ZERO
var scenario := ""
var jobs: Array[String] = []
var index := 0
var phase := 0
var elapsed := 0.0
var phase_start := 0
var next_poll := 0
var edit_count := 0
var unloaded_count := 0
var known_count := 0
var initial_samples: Dictionary = {}
var _dom_stream = null
var _dom_perf = null
var _dom_scale = null
var _dom_incremental = null
var _dom_processing_start := 0

func configure(target: Node3D, coordinator: Node) -> void:
    scenario = OS.get_environment("HYD_CERTIFICATION").to_upper()
    enabled = not scenario.is_empty()
    if not enabled:
        return
    player = target
    runtime = coordinator
    origin = player.global_position
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    runtime.world.get_node("EditController").set_process(false)
    runtime.world.get_node("EditController").set_process_unhandled_input(false)
    print("HYD_AUTO_START scenario=", scenario, " origin=", origin)
    if not scenario in VALID or OS.get_environment("HYD_BENCHMARK") == "1" or OS.get_environment("HYD_CACHE") == "0":
        _finish(false, "invalid scenario or conflicting flags")
        return
    if scenario == "QUICK":
        jobs.assign(["GEO4B", "GEO6A", "GEO4A", "GEO6B"])
    elif scenario == "FULL":
        jobs.assign(["GEO4B", "GEO6A", "GEO4A", "GEO6B", "GEO1", "GEO2", "GEO3B", "GEO3", "GEO6B2"])
    else:
        jobs.append(scenario)
    _reset_phase()

func _reset_phase() -> void:
    elapsed = 0.0
    phase_start = Time.get_ticks_msec()
    next_poll = 0

func _advance() -> void:
    phase += 1
    _reset_phase()

func _finish(success: bool, reason: String) -> void:
    finished = true
    if scenario == "GEO7E1":
        if runtime.geometry_root_invalidated.is_connected(_geo7_on_root):
            runtime.geometry_root_invalidated.disconnect(_geo7_on_root)
        if runtime.geometry_global_invalidated.is_connected(_geo7_on_global):
            runtime.geometry_global_invalidated.disconnect(_geo7_on_global)
        print("GEO7_REAL signals disconnected")
    print("HYD_AUTO_SUMMARY scenario=", scenario, " status=", "PASS" if success else "FAIL", " reason=", reason)
    runtime.call_deferred("request_close")

func _pass_job() -> void:
    print("HYD_AUTO_CASE scenario=", jobs[index], " status=PASS")
    index += 1
    phase = 0
    edit_count = 0
    _reset_phase()
    if index == jobs.size():
        _finish(true, "all phases approved")

func _fail(reason: String) -> void:
    _finish(false, jobs[index] + " phase=" + str(phase) + " " + reason)

func _poll() -> bool:
    var now := Time.get_ticks_msec()
    if now < next_poll:
        return false
    next_poll = now + 250
    return true

func _available(center: Vector3, size: int) -> bool:
    var local: Vector3 = runtime.terrain.to_local(center)
    var base := local.floor() - Vector3.ONE * floorf(size / 2.0)
    return runtime.geometry_query._is_region_available(AABB(base, Vector3.ONE * size))

func _check(expected: String) -> bool:
    runtime.geometry_diagnostics.certify_field_invalidation(player.global_position)
    var actual: String = runtime.geometry_diagnostics.certification_status
    if actual != expected:
        _fail(expected + " received=" + actual)
        return false
    return true

func _edit(check_counts: bool) -> bool:
    var q: Dictionary = runtime.geometry_query.sample(origin)
    if q["sdf"] == null:
        _fail("edit position unknown")
        return false
    var add: bool = float(q["sdf"]) > 0.0
    var before: Dictionary = {}
    if check_counts:
        before = runtime.geometry_diagnostics.certify_edit_region(origin)
        if before["status"] != "PASS":
            _fail("before edit")
            return false
    var rev: int = runtime.geometry_query.revision
    var result: String = runtime.submit_brush(origin, add, 2.0)
    if result != "accepted" or runtime.geometry_query.revision != rev + 1:
        _fail("edit rejected or revision incorrect: " + result)
        return false
    if check_counts:
        var after: Dictionary = runtime.geometry_diagnostics.certify_edit_region(origin)
        if after["status"] != "PASS" or after["revision"] != rev + 1:
            _fail("after edit")
            return false
        var change: int = int(after["solid"]) - int(before["solid"])
        if (add and change <= 0) or (not add and change >= 0):
            _fail("solid count direction")
            return false
        print("HYD_AUTO_EDIT add=", add, " before=", before, " after=", after)
    return true

func _move(outward: bool) -> bool:
    var d := minf(elapsed * SPEED, DISTANCE)
    player.global_position = origin + Vector3(d if outward else DISTANCE - d, 0, 0)
    return d >= DISTANCE

func _streaming_job(field_test: bool) -> void:
    var diag = runtime.geometry_diagnostics
    match phase:
        0:
            if not _poll() or not _available(origin, 25):
                return
            if field_test:
                if not _check("CAPTURED") or not _edit(false) or not _check("EDIT_PASS") or not _check("CAPTURED"):
                    return
            else:
                diag._streaming_baseline.clear()
                diag.certify_streaming(origin)
                if diag.certification_status != "PASS":
                    _fail("initial mixed streaming coverage")
                    return
                known_count = int(diag.streaming_result["known"])
                initial_samples = diag._streaming_baseline.duplicate(true)
            _advance()
        1:
            if _move(true):
                _advance()
        2:
            if not _poll() or _available(origin, 8):
                return
            if field_test:
                if not _check("STREAMING_PASS"):
                    return
            else:
                # Wait for every previously known point to unload.
                for d in diag._streaming_baseline:
                    if diag._streaming_baseline[d]["state"] != 0:
                        var q: Dictionary = runtime.geometry_query.sample(Vector3(34, 11, 50) + Vector3(d, 0, 0))
                        if q["state"] != 0:
                            return
                diag.certify_streaming(player.global_position)
                unloaded_count = int(diag.streaming_result["unloaded"])
                if diag.certification_status == "FAIL" or unloaded_count != known_count:
                    _fail("unload coverage")
                    return
            _advance()
        3:
            if _move(false):
                _advance()
        4:
            if not _poll() or not _available(origin, 25):
                return
            if field_test:
                if not _check("RECOVERY_PASS"):
                    return
            else:
                # Require all initially known points to be available again.
                for d in initial_samples:
                    if initial_samples[d]["state"] == 0:
                        continue
                    var q: Dictionary = runtime.geometry_query.sample(Vector3(34, 11, 50) + Vector3(d, 0, 0))
                    if q["state"] == 0:
                        return
                    if q["state"] != initial_samples[d]["state"] or q["revision"] != initial_samples[d]["revision"] or absf(float(q["sdf"]) - float(initial_samples[d]["sdf"])) > 0.0001:
                        _fail("reloaded sample differs")
                        return
                diag.certify_streaming(origin)
                if diag.certification_status != "PASS" or int(diag.streaming_result["recovered"]) < unloaded_count:
                    _fail("recovery coverage")
                    return
            _pass_job()

func update(delta: float) -> void:
    if not enabled or finished:
        return
    elapsed += delta
    var processing := jobs[index] == "DOM6D3C" and _dom_incremental != null
    var timeout_start := _dom_processing_start if processing else phase_start
    var timeout_seconds: float = 300.0 if processing else TIMEOUT
    if Time.get_ticks_msec() - timeout_start > timeout_seconds * 1000:
        _fail("processing timeout" if processing else "readiness timeout")
        return
    var job := jobs[index]
    if job == "GEO7E2":
        _geo7_stationary_job()
        return
    if job == "GEO7E1":
        _geo7_real_job()
        return
    if job == "SCOUT5B1":
        _scout_geo_job()
        return
    var diag = runtime.geometry_diagnostics
    if job in ["DOM7B1R7", "DOM7B1R36", "DOM7B2", "DOM7B3", "DOM7CLEAN7", "DOM7CLEAN36", "DOM7B4A7", "DOM7B4A36", "DOM7B4B7", "DOM7B4B36", "DOM7B4C7", "DOM7B4C36", "DOM7C2"]:
        _dom7_preflight(job)
        return
    if job == "DOM6D3C":
        if _dom_incremental == null:
            if not _poll() or not _available(origin, 35):
                return
            _dom_incremental = load("res://scripts/hydraulics/domain_incremental_certification.gd").new()
            _dom_processing_start = Time.get_ticks_msec()
        var result: String = _dom_incremental.step(runtime, origin)
        if result == "WAIT":
            return
        if result != "PASS":
            _fail(result)
            return
        _dom_incremental = null
        _pass_job()
        return
    if job == "DOM6D2":
        if _dom_scale == null:
            if not _poll() or not _available(origin, 35):
                return
            _dom_scale = load("res://scripts/hydraulics/domain_scale_certification.gd").new()
        var result: String = _dom_scale.step(runtime, origin)
        if result == "WAIT":
            return
        if result != "PASS":
            _fail(result)
            return
        _dom_scale = null
        _pass_job()
        return
    if job == "DOM6D":
        if _dom_perf == null:
            if not _poll() or not _available(origin, 9):
                return
            _dom_perf = load("res://scripts/hydraulics/domain_perf_certification.gd").new()
        var result: String = _dom_perf.step(runtime, origin)
        if result == "WAIT":
            return
        if result != "PASS":
            _fail(result)
            return
        _dom_perf = null
        _pass_job()
        return
    if job == "DOM6C2":
        if phase == 0:
            if not _poll() or not _available(origin, 9):
                return
            _dom_stream = load("res://scripts/hydraulics/domain_stream_certification.gd").new()
            var result: String = _dom_stream.baseline(runtime, origin)
            if result != "PASS":
                _fail(result)
                return
            _advance()
        elif phase == 1:
            if _move(true):
                _advance()
        elif phase == 2 or phase == 4:
            if not _poll():
                return
            var result: String = _dom_stream.check(runtime, phase == 4)
            if result == "WAIT":
                return
            if result != "PASS":
                _fail(result)
                return
            if phase == 4:
                _dom_stream = null
                _pass_job()
            else:
                _advance()
        elif phase == 3:
            if _move(false):
                _advance()
        return
    if job == "DOM6C1":
        if not _poll() or not _available(origin, 9):
            return
        var probe = load("res://scripts/hydraulics/domain_edit_certification.gd").new()
        var result: Dictionary = probe.run(runtime, origin)
        print("DOM6C1_REAL ", result)
        if result.get("status") == "PASS":
            _pass_job()
        else:
            _fail(str(result))
        return
    if job == "DOM6B4":
        if not _poll() or not _available(origin, 9):
            return
        var probe = load("res://scripts/hydraulics/domain_coverage_certification.gd").new()
        var result: Dictionary = probe.run(runtime, origin)
        print("DOM6B4_REAL ", result)
        if result.get("status") == "PASS":
            _pass_job()
        else:
            _fail(str(result))
        return
    if job == "DOM6B3":
        if not _poll() or not _available(origin, 9):
            return
        var probe = load("res://scripts/hydraulics/domain_real_certification.gd").new()
        var result: Dictionary = probe.run(runtime, origin)
        print("DOM6B3_REAL ", result)
        if result.get("status") == "PASS":
            _pass_job()
        else:
            _fail(str(result))
        return
    if job == "GEO3" or job == "GEO6B2":
        _streaming_job(job == "GEO6B2")
        return
    if job != "GEO4B" and job != "GEO6A":
        if not _poll() or not _available(origin, 25):
            return
    match job:
        "GEO1":
            if not _edit(true):
                return
            edit_count += 1
            if edit_count >= 4:
                _pass_job()
            return
        "GEO2":
            diag.certify_surfaces(origin)
        "GEO3B":
            diag.certify_partial_buffers(origin)
        "GEO4A":
            diag.certify_world_bounds(origin)
        "GEO4B":
            diag.certify_native_contract()
        "GEO6A":
            diag.certify_native_limits()
        "GEO6B":
            diag.certify_production_api(origin)
    if diag.certification_status != "PASS":
        _fail("diagnostic status=" + str(diag.certification_status))
        return
    _pass_job()

# DOM7B1: read-only historical geometry preflight; no legacy runtime.
var _dom7_edits: Array = []
var _dom7_index: int = 0
var _dom7_accepted: int = 0
var _dom7_no_effect: int = 0

func _dom7_preflight(job: String) -> void:
    if _dom7_edits.is_empty():
        var path: String = OS.get_environment("HYD_DOM7_FIXTURE")
        if not FileAccess.file_exists(path):
            _fail("fixture missing")
            return
        var data: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
        if not data is Dictionary:
            _fail("invalid fixture JSON")
            return
        var expected: int = 7 if job in ["DOM7B1R7", "DOM7B2"] else 36
        if job in ["DOM7CLEAN7", "DOM7B4A7", "DOM7B4B7", "DOM7B4C7", "DOM7C2"]:
            expected = 4
        elif job in ["DOM7CLEAN36", "DOM7B4A36", "DOM7B4B36", "DOM7B4C36"]:
            expected = 15
        if job in ["DOM7CLEAN7", "DOM7CLEAN36", "DOM7B4A7", "DOM7B4A36", "DOM7B4B7", "DOM7B4B36", "DOM7B4C7", "DOM7B4C36", "DOM7C2"] and (data.get("status") != "clean_controlled_reconstruction" or data.get("replay_authorized") != true):
            _fail("derived fixture not authorized")
            return
        var spawn: Variant = data.get("cave_spawn")
        if not spawn is Array or spawn.size() != 3:
            _fail("fixture spawn shape")
            return
        if data.get("schema") != "clean_dom_geometry_replay_v1" or float(data.get("seed", -1)) != 20261119.0 or data.get("geometry_profile") != "earth:temperate" or data.get("cave_profile") != "karst:natural" or float(spawn[0]) != 90.0 or float(spawn[1]) != 22.0 or float(spawn[2]) != 20.0:
            _fail("fixture metadata mismatch: " + str(data.get("schema")) + " seed=" + str(data.get("seed")) + " geology=" + str(data.get("geometry_profile")) + " cave=" + str(data.get("cave_profile")) + " spawn=" + str(spawn))
            return
        var edits: Variant = data.get("edits")
        if not edits is Array or edits.size() != expected or runtime.geometry_query.revision != 0 or runtime.last_revision != 0:
            _fail("fixture count or initial revision")
            return
        var previous: int = -1
        for i in range(expected):
            var e: Variant = edits[i]
            if not e is Dictionary or e.get("revision") != i + 1 or e.get("add") != false or e.get("radius_m") != 1.5:
                _fail("invalid edit")
                return
            var c: Variant = e.get("center")
            var t: int = int(e.get("relative_usec", -1))
            if not c is Array or c.size() != 3 or t < 0 or t < previous:
                _fail("invalid coordinates or timing")
                return
            if not Vector3(float(c[0]), float(c[1]), float(c[2])).is_finite():
                _fail("nonfinite coordinates")
                return
            previous = t
        _dom7_edits = edits
    if _dom7_index == _dom7_edits.size():
        if job == "DOM7C2":
            _dom7_export_capture()
        elif job in ["DOM7B4B7", "DOM7B4B36", "DOM7B4C7", "DOM7B4C36"]:
            _dom7_matrix()
        else:
            _dom7_discover()
        return
    var e: Dictionary = _dom7_edits[_dom7_index]
    var c: Array = e["center"]
    var center := Vector3(float(c[0]), float(c[1]), float(c[2]))
    player.global_position = center + Vector3(0, 4, 0)
    if not _poll() or not _available(center, 8):
        return
    var q = runtime.geometry_query
    var local: Vector3 = runtime.terrain.to_local(center)
    if not runtime.terrain.to_global(local).is_equal_approx(center):
        _fail("coordinate round trip")
        return
    var base := Vector3i(local.floor()) - Vector3i(3, 3, 3)
    var field: Dictionary = q.capture_field(base, Vector3i(8, 8, 8))
    if not field.get("available", false):
        return
    var sample: Dictionary = q.sample(center)
    var values: PackedFloat32Array = q.sample_field_batch(field, PackedVector3Array([local - Vector3(base)]))
    if sample.get("sdf") == null or values.size() != 1 or not is_finite(values[0]) or absf(values[0] - float(sample["sdf"])) > 0.002 or q.revision != runtime.last_revision or q.revision != (_dom7_accepted if job in ["DOM7B2", "DOM7B3", "DOM7CLEAN7", "DOM7CLEAN36", "DOM7B4A7", "DOM7B4A36", "DOM7B4B7", "DOM7B4B36", "DOM7B4C7", "DOM7B4C36", "DOM7C2"] else 0):
        _fail("SDF equivalence or revision")
        return
    if job in ["DOM7B2", "DOM7B3", "DOM7CLEAN7", "DOM7CLEAN36", "DOM7B4A7", "DOM7B4A36", "DOM7B4B7", "DOM7B4B36", "DOM7B4C7", "DOM7B4C36", "DOM7C2"]:
        if runtime.selected_material_id() != "earth:grass":
            _fail("unexpected brush material")
            return
        var rev: int = q.revision
        var result: String = runtime.submit_brush(center, false, 1.5)
        var after: Dictionary = q.capture_field(base, Vector3i(8, 8, 8))
        if not after.get("available", false):
            _fail("post-edit capture unavailable")
            return
        var changed: bool = field["bytes"] != after["bytes"]
        if result == "accepted":
            if q.revision != rev + 1 or runtime.last_revision != rev + 1 or not changed or not q.sample_field_batch(field, PackedVector3Array([local - Vector3(base)])).is_empty():
                _fail("accepted edit contract")
                return
            _dom7_accepted += 1
        elif result == "no_effect":
            if q.revision != rev or runtime.last_revision != rev or changed:
                _fail("no-effect edit contract")
                return
            _dom7_no_effect += 1
            print("DOM7_REPLAY_DIVERGENCE index=", _dom7_index + 1, " reason=no_effect")
        else:
            _fail("brush rejected: " + result)
            return
        print("DOM7_REPLAY_EDIT index=", _dom7_index + 1, " result=", result, " revision=", q.revision, " changed=", changed)
        # Continue collecting divergence evidence; strict verdict remains FAIL.
    print("DOM7B1_POINT index=", _dom7_index + 1, " world=", center, " local=", local, " sdf=", sample["sdf"], " field_sdf=", values[0], " revision=", q.revision)
    _dom7_index += 1
    if _dom7_index == _dom7_edits.size():
        print("DOM7_REPLAY_TOTAL accepted=", _dom7_accepted, " no_effect=", _dom7_no_effect, " attempted=", _dom7_index)
        if _dom7_no_effect > 0:
            _fail("historical accepted edits not reproduced; complete diagnostic collected")
            return
        if job in ["DOM7B4A7", "DOM7B4A36", "DOM7B4B7", "DOM7B4B36", "DOM7B4C7", "DOM7B4C36", "DOM7C2"]:
            _reset_phase()
            return
        _pass_job()
    else:
        _reset_phase()

var _dom7_probe_index: int = 0
var _dom7_positive: int = 0

func _dom7_discover() -> void:
    var e: Dictionary = _dom7_edits[_dom7_probe_index]
    var c: Array = e["center"]
    var center := Vector3(float(c[0]), float(c[1]), float(c[2]))
    player.global_position = center + Vector3(0, 4, 0)
    if not _poll() or not _available(center, 8):
        return
    var q: RefCounted = runtime.geometry_query
    var root := Vector3i(runtime.terrain.to_local(center).floor())
    var observer = load("res://scripts/hydraulics/domain_observer.gd").new()
    var result: Dictionary = observer.inspect(q, root * 16 + Vector3i(8,8,8), root, root, (root.y + 1) * 16)
    var capacity: int = result.get("capacity_ml", -1)
    if result.get("status") != "LEVEL_REACHED" or result.get("authorized", true) or result.get("revision") != _dom7_accepted or q.revision != _dom7_accepted or capacity < 0 or capacity > 1000000 or int(result.get("reads",-1)) != 1:
        _fail("post-replay discovery " + str(result))
        return
    if capacity > 0:
        _dom7_positive += 1
    print("DOM7B4A_DISCOVERY index=", _dom7_probe_index + 1, " root=", root, " result=", result)
    _dom7_probe_index += 1
    if _dom7_probe_index == _dom7_edits.size():
        print("DOM7B4A_TOTAL probes=", _dom7_probe_index, " positive=", _dom7_positive)
        if _dom7_positive == 0:
            _fail("no positive capacity coverage")
            return
        _pass_job()
    else:
        _reset_phase()

var _dom7_matrix_observer = null
var _dom7_matrix_case: int = 0
var _dom7_matrix_active: bool = false
var _dom7_matrix_draining: bool = false
var _dom7_matrix_signatures: Dictionary = {}
var _dom7_matrix_ops: int = 0
var _dom7_matrix_calls: int = 0
var _dom7_matrix_peak: int = 0
var _dom7_matrix_mixed: bool = false

func _dom7_matrix() -> void:
    var q: RefCounted = runtime.geometry_query
    var e: Dictionary = _dom7_edits.back()
    var c: Array = e["center"]
    var center := Vector3(float(c[0]), float(c[1]), float(c[2]))
    var seed_root := Vector3i(runtime.terrain.to_local(center).floor())
    var perf: bool = scenario in ["DOM7B4C7", "DOM7B4C36", "DOM7C2"]
    if perf and _dom7_matrix_case == 1:
        _dom7_idle()
        return
    var width: int = 8 if perf else [2,4,8][int(_dom7_matrix_case / 3.0)]
    var budget: int = 2048 if perf else [256,2048,4096][_dom7_matrix_case % 3]
    if q.revision != _dom7_accepted:
        _fail("matrix revision")
        return
    if _dom7_matrix_observer == null:
        player.global_position = center + Vector3(0,4,0)
        if not _poll() or not _available(center, 25):
            return
        _dom7_matrix_observer = load("res://scripts/hydraulics/domain_incremental_observer.gd").new()
    var start := Time.get_ticks_usec()
    if _dom7_matrix_draining:
        var d: Dictionary = _dom7_matrix_observer.drain(4096,800)
        var us := Time.get_ticks_usec()-start
        _dom7_matrix_peak = maxi(_dom7_matrix_peak,us)
        if us > 2000 or d.get("authorized",true):
            _fail("matrix cleanup budget")
            return
        if d.get("status") == "DRAINING":
            return
        if d.get("status") != "IDLE" or d.get("session_live",true):
            _fail("matrix cleanup state")
            return
        if perf and (int(d.get("sdf_reads",-1)) != _dom7_terminal_reads or int(d.get("peak_bytes",-1)) != _dom7_terminal_peak):
            _fail("cleanup telemetry changed")
            return
        _dom7_matrix_draining = false
        _dom7_matrix_case += 1
        _dom7_matrix_ops = 0
        _dom7_matrix_calls = 0
        _reset_phase()
        if _dom7_matrix_case == 9:
            print("DOM7B4B_TOTAL cases=9 max_us=",_dom7_matrix_peak," mixed=",_dom7_matrix_mixed)
            _pass_job()
        return
    if not _dom7_matrix_active:
        var lo := seed_root - Vector3i(int(width/2.0),0,int(width/2.0))
        var hi := lo + Vector3i(width-1,0,width-1)
        var b: Dictionary = _dom7_matrix_observer.begin(q,seed_root*16+Vector3i(8,8,8),lo,hi,(seed_root.y+1)*16)
        var us := Time.get_ticks_usec()-start
        _dom7_matrix_peak = maxi(_dom7_matrix_peak,us)
        if b.get("status") != "PENDING" or b.get("authorized",true) or us > 2000:
            _fail("matrix begin "+str(b))
            return
        _dom7_matrix_active = true
        return
    var r: Dictionary = _dom7_matrix_observer.advance(budget,800)
    var us := Time.get_ticks_usec()-start
    _dom7_matrix_peak = maxi(_dom7_matrix_peak,us)
    var n: int = r.get("operations",-1)
    var cap: int = r.get("capacity_ml",-1)
    _dom7_matrix_ops += n
    _dom7_matrix_calls += 1
    if us > 2000 or n < 0 or n > budget or cap < 0 or cap > width*width*1000000 or r.get("authorized",true) or r.get("revision") != _dom7_accepted or int(r.get("peak_bytes",-1)) < 0 or int(r.get("peak_bytes",-1)) > 128*1024*1024:
        _fail("matrix contract "+str(r)+" us="+str(us))
        return
    if r.get("status") == "PENDING":
        if cap != 0 or _dom7_matrix_calls >= 10000:
            _fail("matrix progress")
        return
    if r.get("status") != "LEVEL_REACHED" or cap <= 0 or int(r.get("reads",-1)) < 1 or int(r.get("reads",-1)) > width*width:
        _fail("matrix terminal "+str(r))
        return
    var sig := [cap,r.get("leaves"),r.get("reads"),r.get("boundary"),r.get("mixed"),_dom7_matrix_ops]
    if _dom7_matrix_signatures.has(width) and _dom7_matrix_signatures[width] != sig:
        _fail("matrix determinism "+str(sig))
        return
    if perf:
        var expected: Array = [51086914,9689,64,true,true,208130] if scenario == "DOM7B4C7" else [10467285,3030,20,true,true,53146]
        if sig != expected or int(r.get("seen_count",-1)) < 0 or int(r.get("seen_count",-1)) > 65536 or int(r.get("sdf_reads",-1)) != int(r.get("reads",-2)) or int(r.get("face_tiles",-1))+int(r.get("queue_pops",-1))+int(r.get("capacity_ops",-1))+1 != _dom7_matrix_ops:
            _fail("performance signature or telemetry "+str(r))
            return
        _dom7_terminal_reads = int(r["sdf_reads"])
        _dom7_terminal_peak = int(r["peak_bytes"])
    _dom7_matrix_signatures[width] = sig
    _dom7_matrix_mixed = _dom7_matrix_mixed or r.get("mixed",false)
    print("DOM7B4B_COMPLETE width=",width," budget=",budget," calls=",_dom7_matrix_calls," signature=",sig," telemetry=",r)
    _dom7_matrix_active = false
    _dom7_matrix_draining = true

var _dom7_terminal_reads: int = -1
var _dom7_terminal_peak: int = -1
var _dom7_idle_calls: int = 0
var _dom7_idle_peak: int = 0

func _dom7_idle() -> void:
    var start := Time.get_ticks_usec()
    var d: Dictionary = _dom7_matrix_observer.drain(4096,800)
    var us := Time.get_ticks_usec()-start
    _dom7_idle_peak = maxi(_dom7_idle_peak,us)
    if us > 2000 or d.get("status") != "IDLE" or d.get("authorized",true) or d.get("session_live",true) or d.has("sdf_reads"):
        _fail("idle contract "+str(d))
        return
    _dom7_idle_calls += 1
    if _dom7_idle_calls == 120:
        print("DOM7B4C_TOTAL max_us=",_dom7_matrix_peak," peak_bytes=",_dom7_terminal_peak," sdf_reads=",_dom7_terminal_reads," idle_calls=",_dom7_idle_calls," idle_max_us=",_dom7_idle_peak)
        _pass_job()

func _dom7_export_capture() -> void:
    var e: Dictionary = _dom7_edits.back()
    var c: Array = e["center"]
    var center := Vector3(float(c[0]),float(c[1]),float(c[2]))
    player.global_position = center + Vector3(0,4,0)
    if not _poll() or not _available(center,8):
        return
    var q: RefCounted = runtime.geometry_query
    var root := Vector3i(runtime.terrain.to_local(center).floor())
    var field: Dictionary = q.capture_field(root,Vector3i(2,2,2))
    if not field.get("available",false) or field.get("revision") != 4 or q.revision != 4:
        _fail("capture revision or availability")
        return
    var bytes: PackedByteArray = field["bytes"]
    if bytes.size() != 16:
        _fail("capture size")
        return
    var f := FileAccess.open("res://../dom7c2-sdf.bin",FileAccess.WRITE)
    if f == null:
        _fail("capture output")
        return
    f.store_buffer(bytes)
    f.close()
    print("DOM7C2_CAPTURE root=",root," revision=4 bytes=",bytes.hex_encode())
    _pass_job()

func _scout_geo_job() -> void:
    if not _poll() or not _available(origin, 9):
        return
    var geo = runtime.geometry_query
    var rev: int = geo.revision
    var base := Vector3i(runtime.terrain.to_local(origin).floor())
    var max_error := 0.0
    var varied := 0
    for z in range(-2, 3):
        for x in range(-2, 3):
            for y in range(-2, 3):
                var root := base + Vector3i(x, y, z)
                var field: Dictionary = geo.capture_scout_root(root, rev)
                var corners: PackedFloat32Array = geo.read_scout_root(root, rev)
                if not field["available"] or corners.size() != 8:
                    _fail("missing scout root")
                    return
                if corners[0] != corners[7]:
                    varied += 1
                var points := PackedVector3Array([Vector3(0,0,0), Vector3(0.25,0.5,0.75), Vector3(0.75,0.25,0.5)])
                var reference: PackedFloat32Array = geo.sample_field_batch(field, points)
                if reference.size() != points.size():
                    _fail("missing GEO reference")
                    return
                for i in range(points.size()):
                    var p := points[i]
                    var v := lerpf(lerpf(lerpf(corners[0],corners[2],p.x),lerpf(corners[1],corners[3],p.x),p.y),lerpf(lerpf(corners[4],corners[6],p.x),lerpf(corners[5],corners[7],p.x),p.y),p.z)
                    if not is_finite(v) or not is_finite(reference[i]):
                        _fail("nonfinite SDF")
                        return
                    max_error = maxf(max_error, absf(v-reference[i]))
    if varied == 0 or max_error > 0.001 or not geo.read_scout_root(base, rev+1).is_empty():
        _fail("equivalence, variation or stale guard")
        return
    if not _edit(false):
        return
    if not geo.read_scout_root(base, rev).is_empty() or geo.read_scout_root(base, geo.revision).size() != 8:
        _fail("edit revision guard")
        return
    print("SCOUT_GEO_REAL roots=125 samples=375 varied=", varied, " max_error=", max_error)
    _pass_job()

# Real terrain observation, with stationary waits at both endpoints.
var _geo7_root := Vector3i.ZERO
var _geo7_field: Dictionary = {}
var _geo7_hits := 0
var _geo7_global_hits := 0
func _geo7_on_root(root: Vector3i) -> void:
    if root == _geo7_root:
        _geo7_hits += 1
func _geo7_on_global() -> void:
    _geo7_global_hits += 1
func _geo7_real_job() -> void:
    if OS.get_environment("HYD_GEO7") != "1":
        _fail("GEO7 gate disabled")
        return
    var q = runtime.geometry_query
    match phase:
        0:
            if not _poll() or runtime.geo7_observation_generation() == 0 or not _available(origin, 9):
                return
            _geo7_root = Vector3i(runtime.terrain.to_local(origin).floor())
            _geo7_field = q.capture_scout_root(_geo7_root, q.revision)
            if not _geo7_field.get("available", false):
                return
            if q.read_scout_root(_geo7_root, q.revision).size() != 8:
                _fail("native root read")
                return
            if not runtime.geo7_register_dependency(_geo7_root):
                return
            runtime.geometry_root_invalidated.connect(_geo7_on_root)
            runtime.geometry_global_invalidated.connect(_geo7_on_global)
            print("GEO7_REAL baseline generation=", _geo7_field.generation, " root=", _geo7_root)
            _advance()
        1:
            if _move(true):
                _advance()
        2:
            if not _poll() or runtime.geo7_observation_generation() == 0 or _available(origin, 2):
                return
            if _geo7_hits == 0 and _geo7_global_hits == 0:
                _fail("missing unload invalidation")
                return
            if q.capture_scout_root(_geo7_root, q.revision).get("available", false):
                _fail("unloaded capture accepted")
                return
            print("GEO7_REAL unload hits=", _geo7_hits, " global=", _geo7_global_hits)
            _geo7_hits = 0
            _geo7_global_hits = 0
            _advance()
        3:
            if _move(false):
                _advance()
        4:
            if not _poll() or runtime.geo7_observation_generation() == 0 or not _available(origin, 9):
                return
            var recovered: Dictionary = q.capture_scout_root(_geo7_root, q.revision)
            if not recovered.get("available", false):
                return
            if recovered.revision != _geo7_field.revision or recovered.bytes != _geo7_field.bytes or recovered.generation <= _geo7_field.generation:
                _fail("recovery identity")
                return
            if _geo7_hits == 0 and _geo7_global_hits == 0:
                _fail("missing reload invalidation")
                return
            if not runtime.geo7_unregister_dependency(_geo7_root):
                return
            print("GEO7_REAL recovery generation=", recovered.generation, " hits=", _geo7_hits, " global=", _geo7_global_hits)
            _pass_job()

var _geo7_idle_frames := 0
var _geo7_idle_generation := 0
var _geo7_boundary_field: Dictionary = {}
func _geo7_stationary_job() -> void:
    if OS.get_environment("HYD_GEO7") != "1":
        _fail("GEO7 gate disabled")
        return
    var q = runtime.geometry_query
    var generation: int = runtime.geo7_observation_generation()
    match phase:
        0:
            if generation == 0 or not _available(origin, 25):
                _geo7_idle_frames = 0
                return
            if generation != _geo7_idle_generation:
                _geo7_idle_generation = generation
                _geo7_idle_frames = 0
                return
            _geo7_idle_frames += 1
            if _geo7_idle_frames < 120:
                return
            var b: int = runtime.terrain.get_data_block_size()
            var p: Vector3 = runtime.terrain.to_local(origin)
            _geo7_root = Vector3i(floori(p.x / b) * b - 1, floori(p.y / b) * b - 1, floori(p.z / b) * b - 1)
            _geo7_boundary_field = q.capture_scout_root(_geo7_root, q.revision)
            if not _geo7_boundary_field.get("available", false):
                return
            if q.sample_field_batch(_geo7_boundary_field, PackedVector3Array([Vector3(0.5, 0.5, 0.5)])).size() != 1:
                _fail("boundary interpolation")
                return
            if not runtime.geo7_register_dependency(_geo7_root):
                return
            if OS.get_environment("HYD_GEO7_E9") == "1":
                var seed := _geo7_root * 16 + Vector3i(8,8,8)
                var lo := _geo7_root
                var hi := _geo7_root + Vector3i(2,2,2)
                if OS.get_environment("HYD_GEO7_E9_ACTIVE") == "1":
                    var found := false
                    for y in range(0, 12):
                        var candidate := Vector3i(runtime.terrain.to_local(origin).floor()) + Vector3i(0,y,0)
                        var corners: PackedFloat32Array = q.read_scout_root(candidate, q.revision)
                        var free := corners.size() == 8
                        for corner in corners:
                            if not is_finite(corner) or corner <= 0.1:
                                free = false
                        if free:
                            seed = candidate * 16 + Vector3i(8,8,8)
                            lo = candidate - Vector3i(4,0,4)
                            hi = candidate + Vector3i(4,4,4)
                            found = true
                            break
                    if not found:
                        _fail("E9 no free seed")
                        return
                if not runtime.geo7_request_dom(seed, lo, hi, seed.y + 32):
                    _fail("E9 DOM admission")
                    return
                if not runtime.geo7_request_scout(1, 1, 1, seed, Vector3.RIGHT, 1.0):
                    _fail("E9 SCOUT admission")
                    return
                phase = 5
                return
            print("GEO7_E2 idle_frames=", _geo7_idle_frames, " generation=", generation, " boundary_root=", _geo7_root, " block_size=", b)
            _advance()
        5:
            var d: Dictionary = runtime.geo7_observer_diagnostics()
            var scout: Dictionary = d.scout_result
            var dom: Dictionary = d.dom_result
            if scout.get("authorized", true) or dom.get("authorized", true):
                _fail("E9 authority")
                return
            _e9_wait_frames += 1
            _e9_scout_seen = _e9_scout_seen or int(scout.get("roots", 0)) > 0
            _e9_dom_seen = _e9_dom_seen or d.dom_started
            if not _e9_scout_seen or not _e9_dom_seen:
                if _e9_wait_frames > 600:
                    _fail("E9 missing observer work " + str(d))
                return
            if OS.get_environment("HYD_GEO7_E9_ACTIVE") == "1" and (not d.dom_started or dom.get("status") != "PENDING" or scout.get("status") != "PENDING"):
                if d.dom_idle or d.scout_idle:
                    _fail("E9 simultaneous active window missed " + str(d))
                return
            if OS.get_environment("HYD_GEO7_E9_ACTIVE") == "1":
                _e9_overlap_frames += 1
                if _e9_overlap_frames < 8:
                    return
            print("GEO7_E9 observed overlap_frames=", _e9_overlap_frames, " ", d)
            _e9_generation = generation
            _e9_revision = q.revision
            if OS.get_environment("HYD_GEO7_E9_FAULT") == "1":
                runtime._geo7_invalidation._fault = true
                phase = 7
                return
            if not _edit(false):
                return
            phase = 6
        7:
            var d: Dictionary = runtime.geo7_observer_diagnostics()
            if generation != 0:
                _fail("E9 fault gate reopened")
                return
            if runtime.geo7_register_owned_dependency(4611686018427387903, _geo7_root, _e9_generation):
                _fail("E9 fault admitted dependency")
                return
            if not d.dom_idle or not d.scout_idle:
                return
            if d.indexed_roots != 1 or d.scout_result.get("status") != "STALE" or d.dom_result.get("status") != "STALE":
                _fail("E9 fault retirement " + str(d))
                return
            print("GEO7_E9 fault retirement PASS ", d)
            _pass_job()
        6:
            var d: Dictionary = runtime.geo7_observer_diagnostics()
            if not d.dom_idle or not d.scout_idle:
                return
            if generation == 0:
                return
            if generation == _e9_generation and q.revision == _e9_revision:
                _fail("E9 neither revision nor generation changed " + str(d))
                return
            if d.scout_result.get("status") != "STALE" or d.dom_result.get("authorized", true):
                _fail("E9 stale observation " + str(d))
                return
            if d.indexed_roots != 1:
                _fail("E9 dependency leak " + str(d))
                return
            if dom_stale_required() and d.dom_result.get("status") != "STALE":
                _fail("E9 stale DOM result " + str(d))
                return
            print("GEO7_E9 cleanup PASS generation=", generation, " revision=", q.revision, " ", d)
            if OS.get_environment("HYD_GEO7_E9_ACTIVE") == "1" and d.overruns > 0:
                _fail("E9 shared budget overrun " + str(d))
                return
            _geo7_boundary_field = q.capture_scout_root(_geo7_root, q.revision)
            if not _geo7_boundary_field.get("available", false):
                _fail("E9 post-edit baseline")
                return
            if OS.get_environment("HYD_GEO7_E9_ACTIVE") == "1":
                if not runtime.geo7_unregister_dependency(_geo7_root):
                    _fail("E9 legacy cleanup")
                    return
                _pass_job()
                return
            phase = 1
        1:
            if _move(true):
                _advance()
        2:
            if generation == 0 or q.scout_root_available(_geo7_root):
                return
            _advance()
        3:
            if _move(false):
                _advance()
        4:
            if generation == 0 or not q.scout_root_available(_geo7_root):
                return
            var fresh: Dictionary = q.capture_scout_root(_geo7_root, q.revision)
            if not fresh.get("available", false):
                return
            var points := PackedVector3Array([Vector3(0.5, 0.5, 0.5)])
            if fresh.bytes != _geo7_boundary_field.bytes or fresh.revision != _geo7_boundary_field.revision or fresh.generation <= _geo7_boundary_field.generation:
                _fail("boundary recovery identity")
                return
            if not q.sample_field_batch(_geo7_boundary_field, points).is_empty() or not q.sample_field_grid(_geo7_boundary_field, Vector3i.ONE, Vector3.ZERO, Vector3.ONE).is_empty():
                _fail("stale capture accepted")
                return
            if q.sample_field_batch(fresh, points).size() != 1:
                _fail("fresh capture rejected")
                return
            if not runtime.geo7_unregister_dependency(_geo7_root):
                return
            print("GEO7_E2 stale_rejected=true fresh_accepted=true generation=", fresh.generation)
            _pass_job()

var _e9_wait_frames := 0
var _e9_scout_seen := false
var _e9_dom_seen := false

var _e9_generation := 0

var _e9_revision := -1

func dom_stale_required() -> bool:
    return OS.get_environment("HYD_GEO7_E9") == "1"

var _e9_overlap_frames := 0
