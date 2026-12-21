extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("R5_C ", label, " ", "PASS" if ok else "FAIL")
    return ok

func _run() -> void:
    var base := ProjectSettings.globalize_path("user://r5_producers_" + str(Time.get_ticks_usec()))
    var mod := base.path_join("mods/fixture")
    DirAccess.make_dir_recursive_absolute(mod.path_join("content"))
    var manifest := FileAccess.open(mod.path_join("manifest.json"), FileAccess.WRITE)
    manifest.store_string(JSON.stringify({"mod_id":"fixture","version":"1.0.0","schema_version":1,"script_policy":"data_only","dependencies":[],"content_roots":["content"]}))
    manifest.close()
    for name in ["light","dense"]:
        var f := FileAccess.open(mod.path_join("content/" + name + ".json"), FileAccess.WRITE)
        f.store_string(JSON.stringify({"id":"fixture:" + name,"type":"liquid","data":{"density":850.0 if name == "light" else 1300.0,"viscosity":0.2}}))
        f.close()
    OS.set_environment("V3_MOD_ROOT", base.path_join("mods"))
    OS.set_environment("V3_WORLD_ROOT", base.path_join("worlds"))
    OS.set_environment("V3_WORLD_ID", "producers")
    OS.set_environment("HYD_GEO7", "1")
    OS.set_environment("HYD_SCOUT_SESSION", "1")
    OS.set_environment("HYD_GEO7_E9", "1")
    var scene: PackedScene = load("res://scenes/v3_main.tscn")
    var runtime = scene.instantiate()
    root.add_child(runtime)
    if not runtime.running:
        quit(1)
        return
    runtime.player.set_process(false)
    runtime.player.set_physics_process(false)
    # Reuse the certified real GEO7 stationary viewer, rather than teleporting
    # to an unqualified region. Poll availability at the certification cadence.
    var origin: Vector3 = runtime.player.global_position
    var lo := Vector3i(runtime.terrain.to_local(origin).floor())
    var hi := lo + Vector3i(1, 0, 0)
    var deadline := Time.get_ticks_msec() + 60000
    var field: Dictionary = {}
    var generation := 0
    var stable := 0
    while Time.get_ticks_msec() < deadline:
        await process_frame
        var current: int = runtime.geo7_observation_generation()
        if current <= 0 or current != generation:
            generation = current
            stable = 0
            continue
        stable += 1
        if stable < 120:
            continue
        field = runtime.geometry_query.capture_scout_root(lo, runtime.geometry_query.revision)
        if field.get("available", false):
            break
        await create_timer(0.25).timeout
    print("R5_C capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
    var ok := _check(field.get("available", false) and generation > 0, "A1")
    if ok:
        ok = runtime.geo7_request_dom(lo * 16 + Vector3i(8,8,8), lo, hi, (lo.y + 1) * 16)
    var pending_seen := false
    var hidden := true
    var result: Dictionary = {}
    deadline = Time.get_ticks_msec() + 60000
    while ok and Time.get_ticks_msec() < deadline:
        await process_frame
        result = runtime.geo7_dom_result()
        if result.get("publication_status", -1) != 1:
            hidden = hidden and not runtime.session.inspect_scout_domain(1, (lo.y + 1) * 16).get("valid", false)
            pending_seen = pending_seen or result.get("publication_staged", false)
        if result.has("publication_status"):
            break
        if result.get("status") not in ["PENDING","LEVEL_REACHED"]:
            break
    var owner := int(result.get("domain", 0))
    var capacity := int(result.get("capacity_ml", 0))
    print("R5_C publication=", result)
    ok = _check(ok and owner > 0 and capacity > 0 and result.get("publication_status") == 1, "A2")
    var light: int = runtime.session.get_fluid_id("fixture:light")
    var stock := capacity
    var accepted: int = runtime.geo7_session_admit_stock_result(1, light, stock) if ok else -1
    var before: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    ok = _check(ok and accepted == 0 and before.get("balance_ml") == stock, "B1")
    var idle_before: Dictionary = runtime.geo7_c_diagnostics()
    for frame in range(120):
        await process_frame
    var idle_after: Dictionary = runtime.geo7_c_diagnostics()
    ok = _check(idle_before.get("session_dispatches") == idle_after.get("session_dispatches") and idle_before.get("lease_ops") == idle_after.get("lease_ops"), "C2") and ok
    var started: bool = runtime.geo7_session_begin_scan(lo - Vector3i.ONE, hi + Vector3i.ONE) if ok else false
    deadline = Time.get_ticks_msec() + 120000
    var diag_b: Dictionary = {}
    var scan_frames := 0
    while started and Time.get_ticks_msec() < deadline:
        await process_frame
        scan_frames += 1
        diag_b = runtime.geo7_session_diagnostics()
        if scan_frames % 600 == 0:
            print("R5_C scan_frames=", scan_frames, " state=", diag_b)
        if not diag_b.get("scan_pending", false):
            break
    var count := int(diag_b.get("scan", {}).get("mouth_count", 0))
    print("R5_C scan=", diag_b)
    ok = _check(started and diag_b.get("scan_ready", false) and count > 0, "B2") and ok
    if ok:
        var rejected: bool = not runtime.geo7_session_submit_mouth(count, light, 1.0)
        var submitted := false
        for index in range(count):
            if runtime.geo7_session_submit_mouth(index, light, 1.0):
                submitted = true
                print("R5_C mouth=", index)
                break
        ok = _check(rejected and submitted, "B3") and ok
        deadline = Time.get_ticks_msec() + 60000
        var active_seen := false
        var peak_ops := 0
        var previous_ops := 0
        while submitted and Time.get_ticks_msec() < deadline:
            await process_frame
            diag_b = runtime.geo7_session_diagnostics()
            var job: Dictionary = diag_b.get("job", {})
            var total := int(job.get("geometry_ops", 0)) + int(job.get("arbitration_ops", 0))
            peak_ops = maxi(peak_ops, total - previous_ops)
            previous_ops = total
            if job.get("active", false) and total >= 600 and peak_ops > 1:
                active_seen = true
                break
            if not diag_b.get("job_pending", false):
                break
        print("R5_C active_before_edit=", diag_b, " peak_ops=", peak_ops)
        ok = _check(active_seen and peak_ops <= 32, "B_BATCH") and ok
        var concurrent_before: Dictionary = runtime.geo7_c_diagnostics()
        var observer_started: bool = runtime.geo7_request_scout(owner, 1, light, lo * 16 + Vector3i(8,8,8), Vector3.DOWN, 1.0)
        for frame in range(120):
            await process_frame
        var concurrent_after: Dictionary = runtime.geo7_c_diagnostics()
        print("R5_C concurrent=", concurrent_before, " -> ", concurrent_after)
        ok = _check(observer_started and int(concurrent_after.get("observer_ops", 0)) > int(concurrent_before.get("observer_ops", 0)) and int(concurrent_after.get("session_ops", 0)) > int(concurrent_before.get("session_ops", 0)), "C4") and ok
        var event_before: int = runtime.geo7_c_diagnostics().get("events", 0)
        var revision: int = runtime.geometry_query.revision
        var center: Vector3 = runtime.terrain.to_global(Vector3(lo) + Vector3(0.5,0.5,0.5))
        var edit: String = runtime.submit_brush(center, true, 2.0) if active_seen else "skipped"
        ok = _check(edit == "accepted" and int(runtime.geo7_c_diagnostics().get("events", 0)) > event_before and not runtime.geo7_session_submit_mouth(0, light, 1.0), "C1") and ok
        runtime.geo7_cancel_scout()
        var rejected_stock: bool = runtime.geo7_session_admit_stock_result(2, light, 1) != 0
        deadline = Time.get_ticks_msec() + 30000
        while Time.get_ticks_msec() < deadline:
            await process_frame
            diag_b = runtime.geo7_session_diagnostics()
            if diag_b.get("owner", -1) == 0:
                break
        var after: Dictionary = runtime.session.inspect_scout_stock(owner, light)
        print("R5_C edit=", edit, " revision=", runtime.geometry_query.revision, " before=", before, " after=", after, " retired=", diag_b)
        ok = _check(active_seen and edit == "accepted" and runtime.geometry_query.revision > revision and rejected_stock and not runtime.geo7_session_submit_mouth(0, light, 1.0) and not after.get("domain_valid", true) and after.get("balance_ml") == stock and after.get("ledger_version") == before.get("ledger_version") and diag_b.get("owner", -1) == 0 and diag_b.get("observation", {}).is_empty(), "B6_ACTIVE") and ok
    runtime.geo7_cancel_dom_request()
    deadline = Time.get_ticks_msec() + 30000
    while (not runtime.geo7_observer_diagnostics().get("dom_idle", false) or runtime.geo7_session_diagnostics().get("owner", 0) != 0 or not runtime.geo7_observer_diagnostics().get("scout_idle", false)) and Time.get_ticks_msec() < deadline:
        await process_frame
    var diag: Dictionary = runtime.geo7_observer_diagnostics()
    ok = _check(diag.get("dom_idle", false) and diag.get("indexed_roots") == 0 and runtime.geo7_session_diagnostics().get("owner", -1) == 0, "C6") and ok
    var accounting: Dictionary = runtime.geo7_c_diagnostics()
    print("R5_C accounting=", accounting)
    ok = _check(int(accounting.get("budget_faults", -1)) == 0 and int(accounting.get("peak_charged", 99999)) <= 4096 and int(accounting.get("session_ops", 0)) > 0 and int(accounting.get("cleanup_ops", 0)) > 0, "C3") and ok
    print("R5_C budget=", diag)
    ok = _check(int(diag.get("peak_us", 999999)) <= 2000 and int(diag.get("overruns", -1)) == 0 and int(diag.get("active_frames", 0)) > 0, "C5") and ok
    print("R5_C_MATRIX ", "PASS" if ok else "FAIL")
    runtime.request_close()
