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
    var ok := _check(field.get("available",false) and generation > 0,"A1")
    var observer = load("res://scripts/hydraulics/domain_incremental_observer.gd").new()
    var allowed_lo := lo - Vector3i(1,0,0)
    var allowed_hi := hi + Vector3i(1,0,0)
    var result: Dictionary = observer.begin(runtime.geometry_query,lo*16+Vector3i(8,8,8),lo,hi,(lo.y+1)*16,false,true,allowed_lo,allowed_hi)
    ok = _check(ok and result.get("status")=="PENDING","BEGIN")
    var requests := 0
    deadline = Time.get_ticks_msec()+60000
    while ok and Time.get_ticks_msec()<deadline:
        await process_frame
        result = observer.advance(256,2000)
        if result.get("capture_requested",false):
            requests += 1
            break
        if result.get("status")!="PENDING":
            break
    ok = _check(requests==1 and result.get("status")=="PENDING" and not observer._growth.is_empty(),"GROWTH_PENDING") and ok
    var revision: int = runtime.geometry_query.revision
    var center: Vector3 = runtime.terrain.to_global(Vector3(lo)+Vector3(0.5,0.5,0.5))
    var edit: String = runtime.submit_brush(center,true,0.75) if ok else "skipped"
    ok = _check(edit=="accepted" and runtime.geometry_query.revision!=revision,"EDIT_ACCEPTED") and ok
    result = observer.advance(256,2000)
    print("P_TRAJECTORY DOM8B_STALE old_revision=",revision," new_revision=",runtime.geometry_query.revision," result=",result)
    ok = _check(result.get("status")=="STALE" and not result.get("authorized",true) and observer._growth.is_empty(),"STALE_REJECTED") and ok
    ok = _check(not runtime.session.inspect_scout_domain(1,(lo.y+1)*16).get("valid",false),"NO_PUBLICATION") and ok
    deadline = Time.get_ticks_msec()+30000
    var cleanup: Dictionary = {}
    while Time.get_ticks_msec()<deadline:
        await process_frame
        cleanup = observer.drain(256,1000)
        if cleanup.get("status")=="IDLE":
            break
    ok = _check(cleanup.get("status")=="IDLE" and not cleanup.get("session_live",true),"DRAIN") and ok
    print("P_TRAJECTORY_MATRIX ","PASS" if ok else "FAIL")
    runtime.request_close()
