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
    var started: bool = runtime.geo7_session_begin_owner_scan(owner, lo-Vector3i.ONE, hi+Vector3i.ONE) if ok else false
    deadline = Time.get_ticks_msec()+120000
    var state: Dictionary = {}
    while started and Time.get_ticks_msec()<deadline:
        await process_frame
        state = runtime.geo7_session_diagnostics()
        if not state.get("scan_pending",false):
            break
    print("P_TRAJECTORY H3_SCAN ", state)
    var submitted: bool = runtime.geo7_session_submit_mouth(1,light,1.0) if started and state.get("scan_ready",false) else false
    ok = _check(submitted,"P2") and ok
    deadline = Time.get_ticks_msec()+120000
    var receipt: Dictionary = {}
    while submitted and Time.get_ticks_msec()<deadline:
        await process_frame
        receipt = runtime.hybrid_observation_result()
        if receipt.get("status") != "PENDING":
            break
    var trace: PackedVector3Array = receipt.get("trace",PackedVector3Array())
    var dom: Dictionary = receipt.get("domain",{})
    print("P_TRAJECTORY H3_REST status=",receipt.get("status")," steps=",receipt.get("steps")," domain=",dom," trace_points=",trace.size())
    ok = _check(receipt.get("status")=="REST_CANDIDATE" and int(dom.get("domain",0))>owner and int(dom.get("capacity_ml",0))>0 and not receipt.get("authorized",true) and not receipt.get("certified",true),"REST_CANDIDATE") and ok
    var after: Dictionary = runtime.session.inspect_scout_stock(owner,light)
    print("P_TRAJECTORY H3_STOCK before=",before," after=",after)
    var conserved := true
    for key in ["balance_ml","incoming_ml","outgoing_ml","total_ml","ledger_version"]:
        conserved = conserved and before.has(key) and after.has(key) and before[key]==after[key]
    ok = _check(conserved,"P4") and ok
    ok = _check(after.get("domain_valid",false),"SOURCE_DOMAIN_VALID") and ok
    runtime.hybrid_budget_pause(true)
    if trace.size()>1:
        var material := StandardMaterial3D.new()
        material.albedo_color = Color.YELLOW
        material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
        var trail := MeshInstance3D.new()
        var lines := ImmediateMesh.new()
        trail.mesh = lines
        runtime.terrain.add_child(trail)
        lines.surface_begin(Mesh.PRIMITIVE_LINE_STRIP,material)
        for point in trace:
            lines.surface_add_vertex(point)
        lines.surface_end()
        var marker := MeshInstance3D.new()
        var sphere := SphereMesh.new()
        sphere.radius = 0.10
        sphere.height = 0.20
        marker.mesh = sphere
        marker.material_override = material
        runtime.terrain.add_child(marker)
        var camera := Camera3D.new()
        runtime.add_child(camera)
        var focus: Vector3 = runtime.terrain.to_global((trace[0]+trace[trace.size()-1])*0.5)
        camera.global_position = focus+Vector3(5,4,8)
        camera.look_at(focus)
        camera.make_current()
        var replay_start := Time.get_ticks_msec()
        while Time.get_ticks_msec()-replay_start<8000:
            await process_frame
            marker.position = trace[mini(trace.size()-1,int(float(Time.get_ticks_msec()-replay_start)/8000.0*(trace.size()-1)))]
        marker.position = trace[trace.size()-1]
        await create_timer(3.0).timeout
        marker.queue_free()
        trail.queue_free()
        camera.queue_free()
    ok = _check(trace.size()>1,"VISUAL_TRACE") and ok
    var consumed: Dictionary = runtime.hybrid_take_observation()
    ok = _check(consumed==receipt and runtime.hybrid_observation_result().get("status")=="IDLE","H3_CONSUME") and ok
    runtime.hybrid_cancel_observation()
    runtime.geo7_cancel_dom_request()
    deadline = Time.get_ticks_msec()+30000
    while (not runtime.geo7_observer_diagnostics().get("dom_idle",false) or runtime.geo7_session_diagnostics().get("owner",0)!=0) and Time.get_ticks_msec()<deadline:
        await process_frame
    var diag: Dictionary = runtime.geo7_observer_diagnostics()
    ok = _check(diag.get("dom_idle",false) and diag.get("indexed_roots")==0 and runtime.geo7_session_diagnostics().get("owner",-1)==0 and runtime.geo7_c_diagnostics().get("budget_faults",-1)==0,"P5") and ok
    print("P_TRAJECTORY H3_BUDGET ",runtime.hybrid_budget_report())
    print("P_TRAJECTORY_MATRIX ","PASS" if ok else "FAIL")
    runtime.request_close()
