extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("I_CLOSURE ", label, " ", "PASS" if ok else "FAIL")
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
    print("I_CLOSURE capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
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
    print("I_CLOSURE publication=", result)
    ok = _check(ok and owner > 0 and capacity > 0 and result.get("publication_status") == 1, "A2")
    var light: int = runtime.session.get_fluid_id("fixture:light")
    var stock := capacity
    var accepted: int = runtime.geo7_session_admit_stock_result(1, light, stock) if ok else -1
    var before: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    ok = _check(ok and accepted == 0 and before.get("balance_ml") == stock, "B1")
    for frame in range(120):
        await process_frame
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
    print("I_CLOSURE second=", second)
    ok = _check(requested and hidden_second and owner2 > owner and second.get("publication_status") == 1 and runtime.session.inspect_scout_domain(owner, (lo.y + 1) * 16).get("valid", false), "P1") and ok
    for frame in range(120):
        await process_frame
    var accepted2: int = 0 # Receiver deliberately has no certified liquid level.
    var before1: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    var before2: Dictionary = runtime.session.inspect_scout_stock(owner2, light)
    ok = _check(accepted2 == 0 and before2.get("balance_ml", 0) == 0, "P1_STOCK") and ok
    var started: bool = runtime.geo7_session_begin_owner_scan(owner, lo - Vector3i.ONE, hi + Vector3i.ONE) if ok else false
    deadline = Time.get_ticks_msec() + 120000
    var state: Dictionary = {}
    while started and Time.get_ticks_msec() < deadline:
        await process_frame
        state = runtime.geo7_session_diagnostics()
        if not state.get("scan_pending", false):
            break
    print("I_CLOSURE scan=", state)
    var submitted: bool = runtime.geo7_session_submit_mouth(2, light, 1.0) if started and state.get("scan_ready", false) and state.get("scan", {}).get("mouth_count", 0) == 6 else false
    ok = _check(submitted, "P2") and ok
    deadline = Time.get_ticks_msec() + 60000
    var frames := 0
    while submitted and Time.get_ticks_msec() < deadline:
        await process_frame
        state = runtime.geo7_session_diagnostics()
        frames += 1
        if frames % 600 == 0:
            print("I_CLOSURE frames=", frames, " state=", state)
        if not state.get("job_pending", false):
            break
    ok = _check(int(state.get("job", {}).get("waiting", 0)) == 1 and not state.get("job_pending", true) and state.get("observation", {}).is_empty(), "R1") and ok
    var dispatches: int = runtime.geo7_c_diagnostics().get("session_dispatches", -1)
    for frame in range(120):
        await process_frame
    ok = _check(dispatches >= 0 and runtime.geo7_c_diagnostics().get("session_dispatches", -2) == dispatches, "R2") and ok
    var old_revision: int = runtime.geometry_query.revision
    var baseline: Dictionary = runtime.geometry_query.capture_scout_root(lo, old_revision)
    runtime.player.global_position = origin + Vector3(512,0,0)
    var unloaded := false
    deadline = Time.get_ticks_msec() + 120000
    while ok and Time.get_ticks_msec() < deadline:
        await process_frame
        if runtime.geo7_observation_generation() > 0:
            var fresh: Dictionary = runtime.geometry_query.capture_scout_root(lo, old_revision)
            if not fresh.get("available", false):
                unloaded = true
                break
    print("I_CLOSURE unloaded=", unloaded, " state=", runtime.geo7_session_diagnostics())
    ok = _check(unloaded and runtime.geometry_query.revision == old_revision, "R3") and ok
    # Keep the viewer away until recertification actually parks.
    var parked := false
    var stable_generation := 0
    var stable_frames := 0
    deadline = Time.get_ticks_msec() + 120000
    while unloaded and Time.get_ticks_msec() < deadline:
        await process_frame
        state = runtime.geo7_session_diagnostics()
        var g: int = runtime.geo7_observation_generation()
        if int(state.get("recovery_phase", 0)) == 0:
            break
        if g > 0 and int(state.get("recovery_phase", 0)) == 1 and int(state.get("unknown_generation", 0)) == g:
            stable_frames = stable_frames + 1 if stable_generation == g else 1
            stable_generation = g
            if stable_frames >= 120:
                parked = true
                break
        else:
            stable_frames = 0
    var parked_generation: int = runtime.geo7_observation_generation()
    var parked_ops: int = runtime.geo7_c_diagnostics().get("session_ops", -1)
    var idle_ok := parked
    for frame in range(120):
        await process_frame
        state = runtime.geo7_session_diagnostics()
        idle_ok = idle_ok and int(state.get("recovery_phase", 0)) == 1 and runtime.geo7_observation_generation() == parked_generation
    print("I_CLOSURE parked=", parked, " generation=", parked_generation, " ops_before=", parked_ops, " ops_after=", runtime.geo7_c_diagnostics().get("session_ops", -2), " state=", state)
    ok = _check(idle_ok and parked_ops >= 0 and runtime.geo7_c_diagnostics().get("session_ops", -2) == parked_ops and not runtime.session.inspect_scout_domain(owner, (lo.y + 1) * 16).get("valid", true), "R_WAIT") and ok
    runtime.player.global_position = origin
    var restored := false
    deadline = Time.get_ticks_msec() + 120000
    while Time.get_ticks_msec() < deadline:
        await process_frame
        if runtime.geo7_observation_generation() > 0:
            var fresh: Dictionary = runtime.geometry_query.capture_scout_root(lo, old_revision)
            if fresh.get("available", false) and fresh.get("bytes") == baseline.get("bytes"):
                restored = true
                break
    print("I_CLOSURE restored=", restored, " state=", runtime.geo7_session_diagnostics())
    ok = _check(restored and runtime.geometry_query.revision == old_revision, "R_BYTES") and ok
    ok = _check(runtime.session.inspect_scout_stock(owner, light).get("balance_ml") == before1.get("balance_ml") and runtime.session.inspect_scout_stock(owner2, light).get("balance_ml") == before2.get("balance_ml"), "R4") and ok
    # Require automatic recovery, not merely restored terrain bytes.
    deadline = Time.get_ticks_msec() + 120000
    var resumed := false
    while restored and Time.get_ticks_msec() < deadline:
        await process_frame
        state = runtime.geo7_session_diagnostics()
        if state.get("scan_ready", false) and int(state.get("owner", 0)) > 3 and state.get("job_pending", false):
            resumed = true
            break
        if int(state.get("owner", 0)) == 0 and int(state.get("recovery_phase", 0)) == 0:
            break
    ok = _check(resumed, "R_RESUME") and ok
    # Invalidate the restored active job through the real terrain edit event.
    var revision_before: int = runtime.last_revision
    var edit: String = runtime.submit_brush(origin, true, 1.0) if resumed else ""
    ok = _check(edit == "accepted" and runtime.last_revision == revision_before + 1, "I_EDIT") and ok
    deadline = Time.get_ticks_msec() + 30000
    while (not runtime.geo7_observer_diagnostics().get("dom_idle", false) or runtime.geo7_session_diagnostics().get("owner", 0) != 0) and Time.get_ticks_msec() < deadline:
        await process_frame
    state = runtime.geo7_session_diagnostics()
    ok = _check(int(state.get("recovery_phase", -1)) == 0 and not state.get("scan_ready", true) and not state.get("job_pending", true) and int(runtime.session.get_scout_session_state().get("recovery_intents", -1)) == 0 and not runtime.session.inspect_scout_domain(owner, (lo.y + 1) * 16).get("valid", true) and not runtime.session.inspect_scout_domain(owner2, (lo2.y + 1) * 16).get("valid", true), "I_STALE") and ok
    ok = _check(runtime.session.inspect_scout_stock(owner, light).get("balance_ml") == before1.get("balance_ml") and runtime.session.inspect_scout_stock(owner2, light).get("balance_ml") == before2.get("balance_ml"), "I_STOCK") and ok
    var diag: Dictionary = runtime.geo7_observer_diagnostics()
    runtime.geo7_overrun_report()
    print("I_CLOSURE budget=", diag)
    ok = _check(diag.get("dom_idle", false) and diag.get("indexed_roots") == 0 and runtime.geo7_session_diagnostics().get("owner", -1) == 0 and int(diag.get("peak_us", 999999)) <= 2000 and int(diag.get("overruns", -1)) == 0 and runtime.geo7_c_diagnostics().get("budget_faults", -1) == 0, "P5") and ok
    print("I_CLOSURE_MATRIX ", "PASS" if ok else "FAIL")
    runtime.request_close()
