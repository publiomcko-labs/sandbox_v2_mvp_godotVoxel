extends RefCounted

const SPEED := 18.0
const DISTANCE := 360.0
const TIMEOUT := 60.0
const VALID := ["QUICK", "FULL", "GEO1", "GEO2", "GEO3", "GEO3B", "GEO4A", "GEO4B", "GEO6A", "GEO6B", "GEO6B2", "DOM6B3", "DOM6B4", "DOM6C1", "DOM6C2", "DOM6D", "DOM6D2", "DOM6D3C"]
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
    var diag = runtime.geometry_diagnostics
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
