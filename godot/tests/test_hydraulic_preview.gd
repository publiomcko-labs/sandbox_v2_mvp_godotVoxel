extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("HYD_PREVIEW ", label, " ", "PASS" if ok else "FAIL")
    return ok

func _run() -> void:
    var base := ProjectSettings.globalize_path("user://hyd_preview_" + str(Time.get_ticks_usec()))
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
    OS.set_environment("HYD_HYDRAULIC_PREVIEW", "0")
    OS.set_environment("HYD_SCOUT_DOM8C_COLLIDER_TRACE", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_ORDERED_TRACE", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_CERTIFIED_TRACE", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_RAW_MOTION", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_SKIN_PROXY", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_RECOVERY_SUPPORT", "1")
    OS.set_environment("HYD_SCOUT_V7_FIXTURE", "1")
    OS.set_environment("HYD_SCOUT_HYBRID_BASIN", "1")
    OS.set_environment("HYD_SCOUT_HYBRID_RUNTIME", "1")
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
    var hi := lo + Vector3i.UP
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
    print("HYD_PREVIEW capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
    print("HYD_PREVIEW setup_ms=", Time.get_ticks_msec() - setup_start)
    var ok := _check(field.get("available",false) and generation > 0,"A1")
    var revision: int = runtime.geometry_query.revision
    var material: int = runtime.session.get_fluid_id("fixture:light")
    var seed := lo*16+Vector3i(8,8,8)
    var ceiling := (lo.y+1)*16
    var request := {"seed":seed,"lo":lo,"hi":hi,"allowed_lo":lo-Vector3i(1,0,0),
        "allowed_hi":hi+Vector3i(1,0,0),"source_lo":lo-Vector3i(1,2,1),"source_hi":lo+Vector3i(1,1,1),
        "ceiling":ceiling,"material":material,"exit_cell":Vector3i(seed.x,ceiling,seed.z)}
    var baseline: int = runtime.geo7_observer_diagnostics().get("indexed_roots",-1)
    var stock_before: Dictionary = runtime.session.get_scout_session_state()
    ok = _check(not runtime.hydraulic_preview_begin(request) and runtime.hydraulic_preview_idle(),"DEFAULT_DISABLED") and ok
    OS.set_environment("HYD_HYDRAULIC_PREVIEW","1")
    var started: bool = ok and runtime.hydraulic_preview_begin(request)
    ok = _check(started and not runtime.hydraulic_preview_begin(request),"SINGLE_OWNER") and ok
    # Cancel once while the source observer is active; no duplicate real route.
    var cancel_deadline := Time.get_ticks_msec()+10000
    while started and Time.get_ticks_msec()<cancel_deadline:
        await process_frame
        var phase: String = runtime.hydraulic_preview_result().get("phase","")
        if phase == "DISCOVERY":
            break
    var was_discovering: bool = runtime.hydraulic_preview_result().get("phase") == "DISCOVERY"
    runtime.hydraulic_preview_cancel()
    deadline = Time.get_ticks_msec()+30000
    while not runtime.hydraulic_preview_idle() and Time.get_ticks_msec()<deadline:
        await process_frame
    ok = _check(was_discovering and runtime.hydraulic_preview_idle() and runtime.hydraulic_preview_result().get("status") == "CANCELLED" and runtime.geo7_observer_diagnostics().get("indexed_roots",-1) == baseline,"CANCEL_DRAIN") and ok
    started = ok and runtime.hydraulic_preview_begin(request)
    var p: Dictionary = {}
    deadline = Time.get_ticks_msec()+300000
    var previous_phase := ""
    while started and Time.get_ticks_msec()<deadline:
        await process_frame
        p = runtime.hydraulic_preview_result()
        if p.get("status") != "PENDING":
            break
        if p.get("phase","") != previous_phase:
            previous_phase = p.get("phase","")
            print("HYD_PREVIEW phase=",previous_phase)
    var src: Dictionary = p.get("source",{})
    var local_source: Dictionary = src.get("local_basin",{})
    var mouth: Dictionary = p.get("mouth",{})
    var route: Dictionary = p.get("route",{})
    var ev: Dictionary = route.get("contact_evidence",{})
    var cert: Dictionary = route.get("certificate",{})
    var dst: Dictionary = p.get("destination",{})
    var points: PackedVector3Array = route.get("trace",PackedVector3Array())
    var prefix: PackedVector3Array = route.get("strict_prefix",PackedVector3Array())
    print("HYD_PREVIEW source=",src," mouth=",mouth)
    print("HYD_PREVIEW route=",route.get("status")," steps=",route.get("steps")," contacts=",route.get("contact_nominations")," certificate=",cert)
    print("HYD_PREVIEW evidence=",ev," destination=",dst," decision=",p.get("decision")," result=",p.get("status"))
    if p.get("status") == "PENDING":
        print("HYD_PREVIEW timeout phase=",p.get("phase")," driver=",runtime.spill_assessment.dispatch_diagnostics())
    ok = _check(started and src.get("capacity_ml",0)>1000000 and src.get("observation_id",0)>0 and src.get("level",{}).get("ceiling") == ceiling and src.get("mouth_chain",{}).get("status") == "CONNECTED","SOURCE_DOM") and ok
    ok = _check(local_source.get("status") == "INCONCLUSIVE" and local_source.get("declaration_provenance") == "PINNED_MOD_SNAPSHOT" and not local_source.get("local_source_intersection",true) and not local_source.get("authorized",true),"OPEN_SOURCE_NOT_OWNER") and ok
    ok = _check(mouth.get("tile",{}).get("outside_cell") == request.exit_cell and mouth.get("index",-1)>=0 and not mouth.get("minimum_proven",true) and not mouth.get("tile",{}).get("authorized",true),"REAL_MOUTH") and ok
    ok = _check(route.get("status") == "SPILL_REST_CANDIDATE" and route.get("physical_clear",false) and points.size() == int(route.get("steps",-2))+1 and prefix.size()>1 and prefix.size()<points.size() and prefix == points.slice(0,prefix.size()) and cert.get("status") == "VALIDATED","ACTUAL_ROUTE") and ok
    ok = _check(ev.get("declaration_provenance") == "PINNED_MOD_SNAPSHOT" and ev.get("topology_version",-1) == local_source.get("topology_version",0) and ev.get("declarations",-1) == p.get("declaration_serial",0) and int(ev.get("natural_basin_total",0))>0 and ev.get("natural_basin_processed",-1) == ev.get("natural_basin_total",0) and not ev.get("natural_storage_exclusion",true) and not p.get("earlier_storage_excluded",true),"CHRONOLOGICAL_UNCERTAINTY") and ok
    ok = _check(dst.get("kind") == "NATURAL_REST" and dst.get("native_agreement",false) and int(dst.get("capacity_ml",0))>0 and dst.get("capacity_ml") == ev.get("rest_basin_capacity_ml") and dst.get("capacity_ml") == ev.get("natural_storage",{}).get("capacity_ml") and not points.is_empty() and dst.get("position") == points[points.size()-1] and not dst.get("first_destination_proven",true),"DESTINATION_CAPACITY") and ok
    ok = _check(p.get("status") == "PROVISIONAL" and p.get("decision") == "REST_ALTERNATIVE_EARLIER_STORAGE_UNRESOLVED" and not p.get("joint_live_proof",true) and p.get("proof_retired",false) and not p.get("minimum_spill_proven",true),"JOINED_DECISION") and ok
    print("HYD_PREVIEW full_route_geometry=",cert.get("full_geometry",false)," (not a certification gate)")
    ok = _check(not p.get("authorized",true) and not p.get("certified",true) and not p.get("transfer_authorized",true) and p.get("revision",-1)==revision and p.get("generation",0)==generation and runtime.session.get_scout_session_state().get("accounts",-1) == stock_before.get("accounts",-2) and stock_before.get("accounts",-1)==0 and not runtime._scout_publication_live and not runtime._scout_publication_pending,"NO_AUTHORITY") and ok
    ok = _check(runtime.hydraulic_preview_idle() and not is_instance_valid(runtime._hybrid_job) and runtime.spill_assessment._phase=="IDLE" and runtime.geometry_query.ordered_idle() and runtime.geo7_observer_diagnostics().get("indexed_roots",-1)==baseline and runtime.geo7_c_diagnostics().get("budget_faults",-1)==0,"JOINED_DRAIN") and ok
    # Save the typed observation only (not water state or a new proof).
    var receipt_path := OS.get_environment("HYD_PREVIEW_RECEIPT")
    var receipt_ok := false
    if ok and not receipt_path.is_empty():
        var f := FileAccess.open(receipt_path,FileAccess.WRITE)
        if f != null:
            f.store_var(p,false)
            f.close()
            var reader := FileAccess.open(receipt_path,FileAccess.READ)
            if reader != null:
                receipt_ok = reader.get_var(false) == p
                reader.close()
    ok = _check(receipt_ok,"RECEIPT_CAPTURE") and ok
    # The result cannot become a usable connection after a real terrain command.
    var edit: String = runtime.submit_brush(runtime.terrain.to_global(Vector3(lo)+Vector3.ONE*0.5),true,0.75) if ok else "skipped"
    var stale: Dictionary = runtime.hydraulic_preview_result()
    ok = _check(edit=="accepted" and runtime.geometry_query.revision != revision and stale.get("status")=="STALE" and not stale.has("destination") and not stale.get("authorized",true) and runtime.session.get_scout_session_state().get("accounts",-1)==0,"EDIT_INVALIDATES_PREVIEW") and ok
    if not runtime.hydraulic_preview_idle():
        runtime.hydraulic_preview_cancel()
        deadline = Time.get_ticks_msec()+30000
        while not runtime.hydraulic_preview_idle() and Time.get_ticks_msec()<deadline:
            await process_frame
    print("HYD_PREVIEW_MATRIX ","PASS" if ok else "FAIL")
    runtime.request_close()
