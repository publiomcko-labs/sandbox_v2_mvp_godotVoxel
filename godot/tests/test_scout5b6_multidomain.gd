extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("M_DOMAIN ", label, " ", "PASS" if ok else "FAIL")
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
    print("M_DOMAIN capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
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
    print("M_DOMAIN publication=", result)
    ok = _check(ok and owner > 0 and capacity > 0 and result.get("publication_status") == 1, "A2")
    var light: int = runtime.session.get_fluid_id("fixture:light")
    var stock := capacity
    var accepted: int = runtime.geo7_session_admit_stock_result(1, light, stock) if ok else -1
    var before: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    ok = _check(ok and accepted == 0 and before.get("balance_ml") == stock, "B1")
    for frame in range(120):
        await process_frame
    var lo2 := lo + Vector3i(3,0,0)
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
    print("M_DOMAIN second=", second)
    ok = _check(requested and hidden_second and owner2 > owner and second.get("publication_status") == 1 and runtime.session.inspect_scout_domain(owner, (lo.y + 1) * 16).get("valid", false), "M1") and ok
    for frame in range(120):
        await process_frame
    var accepted2: int = runtime.geo7_session_admit_stock_result(2, light, 1000) if ok else -1
    var accepted1: int = runtime.geo7_session_admit_owner(3, owner, light, 1) if ok else -1
    # First domain is already full: explicit owner admission must reject excess.
    var before2: Dictionary = runtime.session.inspect_scout_stock(owner2, light)
    ok = _check(accepted2 == 0 and accepted1 != 0 and before2.get("balance_ml") == 1000 and runtime.session.inspect_scout_stock(owner, light).get("balance_ml") == stock, "M2_STOCK") and ok
    ok = _check(runtime.geo7_observer_diagnostics().get("indexed_roots", 0) > roots_before, "M3") and ok
    ok = _check(not runtime.geo7_request_additional_dom(lo2 * 16 + Vector3i(8,8,8), lo2, hi2, (lo2.y + 1) * 16) and runtime.geo7_session_admit_owner(4, 999999, light, 1) != 0, "M4") and ok
    var scan_started: bool = runtime.geo7_session_begin_owner_scan(owner, lo - Vector3i.ONE, hi + Vector3i.ONE) if ok else false
    ok = _check(scan_started, "M2") and ok
    var center: Vector3 = runtime.terrain.to_global(Vector3(lo) + Vector3(0.5,0.5,0.5))
    deadline = Time.get_ticks_msec() + 30000
    while not runtime.world.can_edit_sphere(center, 2.0) and Time.get_ticks_msec() < deadline:
        await process_frame
    var edit: String = runtime.submit_brush(center, true, 2.0) if ok else "skipped"
    var rejected1: bool = runtime.geo7_session_admit_owner(5, owner, light, 1) != 0
    var rejected2: bool = runtime.geo7_session_admit_owner(6, owner2, light, 1) != 0
    runtime.geo7_cancel_dom_request()
    deadline = Time.get_ticks_msec() + 30000
    while (not runtime.geo7_observer_diagnostics().get("dom_idle", false) or runtime.geo7_session_diagnostics().get("owner", 0) != 0) and Time.get_ticks_msec() < deadline:
        await process_frame
    var after1: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    var after2: Dictionary = runtime.session.inspect_scout_stock(owner2, light)
    print("M_DOMAIN edit=", edit, " after1=", after1, " after2=", after2)
    ok = _check(edit == "accepted" and rejected1 and rejected2 and not after1.get("domain_valid", true) and not after2.get("domain_valid", true) and after1.get("balance_ml") == stock and after2.get("balance_ml") == 1000 and after2.get("ledger_version") == before2.get("ledger_version"), "M5") and ok
    var diag: Dictionary = runtime.geo7_observer_diagnostics()
    print("M_DOMAIN budget=", diag)
    ok = _check(diag.get("dom_idle", false) and diag.get("indexed_roots") == 0 and runtime.geo7_session_diagnostics().get("owner", -1) == 0 and int(diag.get("peak_us", 999999)) <= 2000 and int(diag.get("overruns", -1)) == 0 and runtime.geo7_c_diagnostics().get("budget_faults", -1) == 0, "M6") and ok
    print("M_DOMAIN_MATRIX ", "PASS" if ok else "FAIL")
    runtime.request_close()
