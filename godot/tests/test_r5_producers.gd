extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("R5_A ", label, " ", "PASS" if ok else "FAIL")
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
    print("R5_A capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
    var ok := _check(field.get("available", false) and generation > 0, "A1")
    if ok:
        ok = runtime.geo7_request_dom(lo * 16 + Vector3i(8,8,8), lo, hi, (lo.y + 1) * 16)
    var result: Dictionary = {}
    deadline = Time.get_ticks_msec() + 60000
    while ok and Time.get_ticks_msec() < deadline:
        await process_frame
        result = runtime.geo7_dom_result()
        if result.has("publication_status"):
            break
        if result.get("status") not in ["PENDING","LEVEL_REACHED"]:
            break
    var owner := int(result.get("domain", 0))
    var capacity := int(result.get("capacity_ml", 0))
    print("R5_A publication=", result)
    ok = _check(ok and owner > 0 and capacity > 0 and result.get("publication_status") == 1, "A2")
    if ok:
        var light: int = runtime.session.get_fluid_id("fixture:light")
        var dense: int = runtime.session.get_fluid_id("fixture:dense")
        var volume := mini(1000, capacity)
        var accepted: int = runtime.geo7_session_admit_stock_result(1, light, volume)
        var before: Dictionary = runtime.session.inspect_scout_stock(owner, light)
        ok = _check(light > 0 and dense > 0 and accepted == 0 and before.get("balance_ml") == volume and before.get("domain_valid"), "A3") and ok
        var duplicate: int = runtime.geo7_session_admit_stock_result(1, light, volume)
        var conflict: int = runtime.geo7_session_admit_stock_result(1, light, volume + 1)
        ok = _check(duplicate == 5 and conflict == 6 and runtime.session.inspect_scout_stock(owner, light) == before, "A4") and ok
        var excess: int = runtime.geo7_session_admit_stock_result(2, light, capacity + 1)
        var mixed: int = runtime.geo7_session_admit_stock_result(3, dense, 1)
        var invalid: int = runtime.geo7_session_admit_stock_result(4, 0, 1)
        ok = _check(excess != 0 and mixed != 0 and invalid != 0 and runtime.session.inspect_scout_stock(owner, light) == before, "A5") and ok
        runtime.geo7_cancel_dom_request()
        var after: Dictionary = runtime.session.inspect_scout_stock(owner, light)
        ok = _check(not after.get("domain_valid", true) and after.get("balance_ml") == volume and after.get("ledger_version") == before.get("ledger_version") and runtime.geo7_session_admit_stock_result(5, light, 1) != 0, "A6") and ok
    runtime.geo7_cancel_dom_request()
    deadline = Time.get_ticks_msec() + 30000
    while not runtime.geo7_observer_diagnostics().get("dom_idle", false) and Time.get_ticks_msec() < deadline:
        await process_frame
    var diag: Dictionary = runtime.geo7_observer_diagnostics()
    ok = _check(diag.get("dom_idle", false) and diag.get("indexed_roots") == 0, "A7_DRAIN") and ok
    print("R5_A_MATRIX ", "PASS" if ok else "FAIL")
    if ok:
        runtime.request_close()
    else:
        quit(1)
