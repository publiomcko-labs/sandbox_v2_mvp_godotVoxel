extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("P_TRAJECTORY ", label, " ", "PASS" if ok else "FAIL")
    return ok

# Local differential witness, not a global collider revision certificate.
func _edit_ray(runtime: Node, center: Vector3) -> Dictionary:
    var query := PhysicsRayQueryParameters3D.create(center + Vector3.UP * 2.0, center - Vector3.UP * 2.0, 1)
    query.collide_with_areas = false
    return runtime.terrain.get_world_3d().direct_space_state.intersect_ray(query)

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
    OS.set_environment("HYD_SCOUT_V7_FIXTURE", "1")
    OS.set_environment("HYD_SCOUT_HYBRID_BASIN", "1")
    OS.set_environment("HYD_SCOUT_HYBRID_RUNTIME", "1")
    var rest_case := OS.get_environment("HYD_SCOUT_HYBRID_BASIN") == "1"
    var contained_case := rest_case and OS.get_environment("HYD_SCOUT_CONTAINED") == "1"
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
    var lo := Vector3i(-1, 20, 18)
    var hi := lo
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
    runtime.hybrid_budget_enable()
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
    # Reproduce the exact failed additional DOM request, without rerunning motion.
    var requested: bool = runtime.geo7_request_additional_dom(Vector3i(48,286,288),Vector3i(-8,4,10),Vector3i(8,22,26),320,true) if ok else false
    deadline = Time.get_ticks_msec()+120000
    var failure: Dictionary = {}
    while requested and Time.get_ticks_msec()<deadline:
        await process_frame
        failure = runtime.hybrid_additional_failure()
        if not failure.is_empty():
            break
    print("P_TRAJECTORY H3_ISOLATION failure=",failure," restored=",runtime.geo7_dom_result())
    ok = _check(requested and failure.get("status")=="RESOURCE_LIMIT" and failure.get("seen_count")==65536,"RESOURCE_LIMIT") and ok
    ok = _check(runtime.geo7_dom_result().get("domain")==owner and runtime._geo7_owner_ready(owner) and runtime.session.inspect_scout_stock(owner,light)==before,"SOURCE_PRESERVED") and ok
    runtime.geo7_cancel_dom_request()
    deadline = Time.get_ticks_msec()+30000
    while not runtime.geo7_observer_diagnostics().get("dom_idle",false) and Time.get_ticks_msec()<deadline:
        await process_frame
    ok = _check(runtime.geo7_observer_diagnostics().get("dom_idle",false) and runtime.geo7_observer_diagnostics().get("indexed_roots")==0,"P5") and ok
    print("P_TRAJECTORY_MATRIX ","PASS" if ok else "FAIL")
    runtime.request_close()
