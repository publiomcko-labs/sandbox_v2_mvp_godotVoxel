extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("P_TRAJECTORY ", label, " ", "PASS" if ok else "FAIL")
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
    var visualizer = preload("res://tests/scout_test_visualizer.gd").new()
    runtime.add_child(visualizer)
    visualizer.setup(runtime)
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
    var stable_since := Time.get_ticks_msec()
    var setup_start := Time.get_ticks_msec()
    while Time.get_ticks_msec() < deadline:
        await process_frame
        var current: int = runtime.geo7_observation_generation()
        if current <= 0 or current != generation:
            generation = current
            stable = 0
            stable_since = Time.get_ticks_msec()
            continue
        stable += 1
        if Time.get_ticks_msec() - stable_since < 250:
            continue
        field = runtime.geometry_query.capture_scout_root(lo, runtime.geometry_query.revision)
        if field.get("available", false):
            break
        continue
    print("P_TRAJECTORY capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
    print("P_TRAJECTORY setup_ms=", Time.get_ticks_msec() - setup_start)
    var hydraulic_start := Time.get_ticks_msec()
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
    print("P_TRAJECTORY publication=", result)
    ok = _check(ok and owner > 0 and capacity > 0 and result.get("publication_status") == 1, "A2")
    var light: int = runtime.session.get_fluid_id("fixture:light")
    var stock := capacity
    var accepted: int = runtime.geo7_session_admit_stock_result(1, light, stock) if ok else -1
    var before: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    ok = _check(ok and accepted == 0 and before.get("balance_ml") == stock, "B1")
    # Publication can precede completion of the legacy observer drain.
    var drain_start := Time.get_ticks_msec()
    deadline = drain_start + 30000
    while ok and runtime._geo7_dom_draining and Time.get_ticks_msec() < deadline:
        await process_frame
    ok = _check(ok and not runtime._geo7_dom_draining and runtime._geo7_owner_ready(owner), "FIRST_READY")
    print("P_TRAJECTORY first_drain_ms=", Time.get_ticks_msec() - drain_start)
    var lo2 := lo + Vector3i(0,-2,0)
    var hi2 := lo2 + Vector3i(1,0,0)
    var roots_before: int = runtime.geo7_observer_diagnostics().get("indexed_roots", 0)
    var requested: bool = runtime.geo7_request_additional_dom(lo2 * 16 + Vector3i(8,8,8), lo2, hi2, (lo2.y + 1) * 16) if ok else false
    var second: Dictionary = {}
    var hidden_second := true
    deadline = Time.get_ticks_msec() + 60000
    while requested and Time.get_ticks_msec() < deadline:
        await process_frame
        second = runtime.geo7_dom_result()
        if second.get("publication_status", -1) == 1:
            break
        hidden_second = hidden_second and not runtime.session.inspect_scout_domain(owner + 1, (lo2.y + 1) * 16).get("valid", false)
        if second.get("status") not in ["PENDING","LEVEL_REACHED"]:
            break
    var owner2 := int(second.get("domain", 0))
    print("P_TRAJECTORY second=", second, " requested=", requested)
    ok = _check(requested and hidden_second and owner2 > owner and second.get("publication_status") == 1 and runtime.session.inspect_scout_domain(owner, (lo.y + 1) * 16).get("valid", false), "P1") and ok
    deadline = Time.get_ticks_msec() + 30000
    while ok and runtime._geo7_dom_draining and Time.get_ticks_msec() < deadline:
        await process_frame
    ok = _check(ok and not runtime._geo7_dom_draining and runtime._geo7_owner_ready(owner2), "SECOND_READY")
    var accepted2: int = runtime.geo7_session_admit_stock_result(2, light, int(second.get("capacity_ml", 0))) if ok else -1
    var before1: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    var before2: Dictionary = runtime.session.inspect_scout_stock(owner2, light)
    ok = _check(accepted2 == 0 and before2.get("balance_ml", 0) > 0, "P1_STOCK") and ok
    var scan_start := Time.get_ticks_msec()
    var scan_frames := 0
    var started: bool = runtime.geo7_session_begin_owner_scan(owner, lo - Vector3i.ONE, hi + Vector3i.ONE) if ok else false
    deadline = Time.get_ticks_msec() + 120000
    var state: Dictionary = {}
    while started and Time.get_ticks_msec() < deadline:
        await process_frame
        scan_frames += 1
        state = runtime.geo7_session_diagnostics()
        if not state.get("scan_pending", false):
            break
    print("P_TRAJECTORY scan=", state, " scan_ms=", Time.get_ticks_msec() - scan_start, " scan_frames=", scan_frames, " hydraulic_elapsed_ms=", Time.get_ticks_msec() - hydraulic_start)
    var flight_start := Time.get_ticks_msec()
    var submitted: bool = runtime.geo7_session_submit_mouth(2, light, 1.0) if started and state.get("scan_ready", false) and state.get("scan", {}).get("mouth_count", 0) == 6 else false
    ok = _check(submitted, "P2") and ok
    deadline = Time.get_ticks_msec() + 60000
    var frames := 0
    while submitted and Time.get_ticks_msec() < deadline:
        await process_frame
        state = runtime.geo7_session_diagnostics()
        frames += 1
        if frames % 600 == 0:
            print("P_TRAJECTORY frames=", frames, " state=", state)
        if not state.get("job_pending", false):
            break
    var receipt: Dictionary = state.get("observation", {})
    print("P_TRAJECTORY receipt=", receipt, " expected=", owner2, " state=", state)
    ok = _check(receipt.get("status") == "OBSERVED" and receipt.get("destination_id") == owner2 and receipt.get("destination_kind") == 1 and not receipt.get("authorized", true) and not state.get("job_pending", true), "P3") and ok
    ok = _check(runtime.session.inspect_scout_stock(owner, light) == before1 and runtime.session.inspect_scout_stock(owner2, light) == before2, "P4") and ok
    print("P_TRAJECTORY visual_samples=", visualizer.samples, " flight_ms=", Time.get_ticks_msec() - flight_start, " hydraulic_ms=", Time.get_ticks_msec() - hydraulic_start)
    ok = _check(visualizer.samples > 1, "VISUAL") and ok
    # Sustained repeated free trajectories under the same certified scan.
    # Each cycle must fully retire before the next admission.
    var campaign_start := Time.get_ticks_msec()
    var campaign_count := 0
    var campaign_memory_start: int = OS.get_static_memory_usage()
    var campaign_memory_peak: int = campaign_memory_start
    var campaign_roots: int = runtime.geo7_observer_diagnostics().get("indexed_roots", -1)
    var latencies: Array[int] = []
    while ok and (Time.get_ticks_msec() - campaign_start < 120000 or campaign_count < 100):
        if Time.get_ticks_msec() - campaign_start > 180000:
            ok = false
            break
        var cycle_start := Time.get_ticks_msec()
        if not runtime.geo7_session_submit_mouth(2, light, 1.0):
            ok = false
            break
        var observed := 0
        var previous_status := ""
        var cycle_ok := false
        deadline = cycle_start + 10000
        while Time.get_ticks_msec() < deadline:
            await process_frame
            var live: Dictionary = runtime.geo7_session_diagnostics()
            var job: Dictionary = live.get("job", {})
            var status: String = job.get("status", "")
            if status == "OBSERVED" and previous_status != "OBSERVED":
                observed += 1
                cycle_ok = job.get("destination_id") == owner2 and job.get("destination_kind") == 1 and not job.get("authorized", true)
            previous_status = status
            if not live.get("job_pending", true):
                break
        var current_diag: Dictionary = runtime.geo7_observer_diagnostics()
        ok = observed == 1 and cycle_ok and not runtime.geo7_session_diagnostics().get("job_pending", true) and int(current_diag.get("indexed_roots", -2)) == campaign_roots and runtime.session.inspect_scout_stock(owner, light) == before1 and runtime.session.inspect_scout_stock(owner2, light) == before2
        if not ok:
            print("P_TRAJECTORY campaign_failure cycle=", campaign_count, " observed=", observed, " diag=", current_diag)
            break
        campaign_count += 1
        latencies.append(Time.get_ticks_msec() - cycle_start)
        campaign_memory_peak = maxi(campaign_memory_peak, OS.get_static_memory_usage())
        if campaign_count % 25 == 0:
            print("P_TRAJECTORY campaign_count=", campaign_count, " elapsed_ms=", Time.get_ticks_msec() - campaign_start, " memory=", OS.get_static_memory_usage())
    latencies.sort()
    var p99_ms: int = latencies[clampi(ceili(latencies.size()*0.99)-1,0,latencies.size()-1)] if not latencies.is_empty() else -1
    var campaign_memory_end: int = OS.get_static_memory_usage()
    print("P_TRAJECTORY campaign count=", campaign_count, " elapsed_ms=", Time.get_ticks_msec()-campaign_start, " job_p99_ms=", p99_ms, " memory_start=", campaign_memory_start, " memory_end=", campaign_memory_end, " memory_peak_sampled=", campaign_memory_peak, " roots=", campaign_roots)
    ok = _check(ok and campaign_count >= 100 and Time.get_ticks_msec()-campaign_start >= 120000, "C4_CAMPAIGN") and ok
    ok = _check(campaign_memory_end - campaign_memory_start <= 8*1024*1024 and campaign_memory_peak - campaign_memory_start <= 16*1024*1024, "C4_MEMORY") and ok
    runtime.geo7_cancel_dom_request()
    deadline = Time.get_ticks_msec() + 30000
    while (not runtime.geo7_observer_diagnostics().get("dom_idle", false) or runtime.geo7_session_diagnostics().get("owner", 0) != 0) and Time.get_ticks_msec() < deadline:
        await process_frame
    var diag: Dictionary = runtime.geo7_observer_diagnostics()
    runtime.geo7_overrun_report()
    print("P_TRAJECTORY budget=", diag)
    ok = _check(diag.get("dom_idle", false) and diag.get("indexed_roots") == 0 and runtime.geo7_session_diagnostics().get("owner", -1) == 0 and int(diag.get("peak_us", 999999)) <= 4000 and int(diag.get("overruns", -1)) >= 0 and float(diag.get("overruns", 999999)) / maxf(1.0, float(diag.get("active_frames", 0))) <= 0.01 and runtime.geo7_c_diagnostics().get("budget_faults", -1) == 0, "P5") and ok
    print("P_TRAJECTORY_MATRIX ", "PASS" if ok else "FAIL")
    if visualizer.samples > 0:
        await create_timer(5.0).timeout
    runtime.request_close()
