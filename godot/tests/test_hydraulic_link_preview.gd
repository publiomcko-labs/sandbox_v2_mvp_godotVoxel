extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("HYD_LINK ", label, " ", "PASS" if ok else "FAIL")
    return ok

func _run() -> void:
    var base := ProjectSettings.globalize_path("user://hyd_link_" + str(Time.get_ticks_usec()))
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
    OS.set_environment("HYD_HYDRAULIC_LINK_PREVIEW", "0")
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
    print("HYD_LINK capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
    print("HYD_LINK setup_ms=", Time.get_ticks_msec() - setup_start)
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
    ok = _check(not runtime.hydraulic_link_begin(250),"LINK_DEFAULT_DISABLED") and ok
    OS.set_environment("HYD_HYDRAULIC_PREVIEW","1")
    OS.set_environment("HYD_HYDRAULIC_LINK_PREVIEW","1")
    var started: bool = ok and runtime.hydraulic_preview_begin(request)
    ok = _check(started and not runtime.hydraulic_preview_begin(request),"SINGLE_OWNER") and ok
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
            print("HYD_LINK phase=",previous_phase)
    var src: Dictionary = p.get("source",{})
    var route: Dictionary = p.get("route",{})
    var cert: Dictionary = route.get("certificate",{})
    var dst: Dictionary = p.get("destination",{})
    var points: PackedVector3Array = route.get("trace",PackedVector3Array())
    var source_profile: Dictionary = src.get("profile",{})
    var destination_profile: Dictionary = dst.get("profile",{})
    var geometry: Dictionary = p.get("link_geometry",{})
    print("HYD_LINK observation status=",p.get("status")," decision=",p.get("decision")," source_ml=",src.get("capacity_ml")," destination_ml=",dst.get("capacity_ml")," geometry=",geometry)
    ok = _check(p.get("status") == "PROVISIONAL" and route.get("physical_clear",false) and dst.get("kind") == "NATURAL_REST" and not p.get("transfer_authorized",true) and not p.get("earlier_storage_excluded",true) and not p.get("minimum_spill_proven",true),"REAL_JOIN") and ok
    ok = _check(_profile(source_profile,src,p) and _profile(destination_profile,dst,p),"OBSERVED_PROFILES") and ok
    ok = _check(geometry.get("status") == "OBSERVED_APERTURE" and int(geometry.get("section_tiles",0))>0 and int(geometry.get("mouth_tiles",0))==1 and float(geometry.get("length_m",0.0))>0 and not geometry.get("global_bottleneck_proven",true) and int(geometry.get("steps",0)) == points.size()-1,"ACTUAL_APERTURE_AND_LENGTH") and ok
    var began: bool = ok and runtime.hydraulic_link_begin(250)
    ok = _check(began and not runtime.hydraulic_link_begin(250) and not runtime.hydraulic_preview_begin(request),"ISOLATED_SINGLE_LINK") and ok
    var final: Dictionary = {}
    var first: Dictionary = {}
    var was_conserved := true
    if began:
        var source_ml: int = source_profile.capacity_ml
        var destination_ml: int = destination_profile.capacity_ml
        var initial: Dictionary = runtime.hydraulic_link_state()
        var half := int(source_ml/2.0)
        var sent: int = runtime.hydraulic_link_input(1,half)
        var duplicate: int = runtime.hydraulic_link_input(1,half)
        var conflict: int = runtime.hydraulic_link_input(1,half+1)
        var done: int = runtime.hydraulic_link_advance()
        var filled: Dictionary = runtime.hydraulic_link_state()
        ok = _check(sent==0 and duplicate==5 and conflict==6 and done==1 and filled.source_ml==half and filled.transit_ml==0 and filled.pending_ml==0 and filled.source_height_m>initial.source_height_m and filled.source_height_m<float(src.ceiling_ticks)/16.0 and filled.conserved,"FILL_AND_IDEMPOTENCE") and ok
        sent = runtime.hydraulic_link_input(2,source_ml-half+destination_ml+10000)
        done = runtime.hydraulic_link_advance()
        first = runtime.hydraulic_link_state()
        var packets: Array = runtime.hydraulic_link_packets()
        ok = _check(sent==0 and done==1 and first.source_ml==source_ml and first.transit_ml>0 and first.destination_ml==0 and first.conserved and first.q_effective_ul_s==mini(first.q_weir_ul_s,first.q_channel_ul_s) and first.head_boundary_mm==250 and first.source_height_m==float(src.ceiling_ticks)/16.0 and packets.size()==1 and packets[0].due_tick==first.tick+first.travel_ticks,"OVERFLOW_RATE_AND_PACKET") and ok
        print("HYD_LINK first=",first," packets=",packets)
        var delay_ok := true
        for i in range(int(first.travel_ticks)-1):
            var advanced: int = runtime.hydraulic_link_advance()
            var sample: Dictionary = runtime.hydraulic_link_state()
            delay_ok = delay_ok and advanced==1 and sample.destination_ml==0 and sample.conserved
        done = runtime.hydraulic_link_advance()
        var arrival: Dictionary = runtime.hydraulic_link_state()
        ok = _check(delay_ok and done==1 and arrival.destination_ml==first.transit_ml and arrival.destination_height_m>initial.destination_height_m and arrival.tick==first.tick+first.travel_ticks,"DELAYED_ARRIVAL") and ok
        final = arrival
        for i in range(10000):
            if int(final.destination_ml)==destination_ml and int(final.transit_ml)==0:
                break
            if runtime.hydraulic_link_advance()!=1:
                was_conserved = false
                break
            final = runtime.hydraulic_link_state()
            was_conserved = was_conserved and final.conserved and final.destination_committed_ml<=destination_ml and final.total_ml==final.input_ml and final.source_ml+final.pending_ml+final.transit_ml+final.destination_ml==final.total_ml
            if i%128==0:
                await process_frame
        done = runtime.hydraulic_link_advance()
        final = runtime.hydraulic_link_state()
        print("HYD_LINK full=",final)
        ok = _check(was_conserved and done==1 and final.source_ml==source_ml and final.destination_ml==destination_ml and final.pending_ml==10000 and final.transit_ml==0 and final.q_effective_ul_s==0 and final.conserved,"CONSERVATION_AND_SATURATION") and ok
        var retired: Dictionary = runtime.hydraulic_link_end()
        ok = _check(retired.status=="FROZEN" and retired.total_ml==final.total_ml and runtime.hydraulic_link_state().status=="IDLE","EXPLICIT_RETIRE") and ok
    else:
        ok = false
    var receipt_ok := false
    var receipt_path := OS.get_environment("HYD_LINK_RECEIPT")
    if ok and not receipt_path.is_empty():
        var snapshot := {"observation":p,"first":first,"full":final}
        var f := FileAccess.open(receipt_path,FileAccess.WRITE)
        if f != null:
            f.store_var(snapshot,false)
            f.close()
            var reader := FileAccess.open(receipt_path,FileAccess.READ)
            if reader != null:
                receipt_ok = reader.get_var(false)==snapshot
                reader.close()
    ok = _check(receipt_ok,"RECEIPT_CAPTURE") and ok
    # Reuse same live observation, not another Scout route. Edit with a
    # packet in flight; freeze every account rather than lose transient mass.
    var restarted: bool = ok and runtime.hydraulic_link_begin(250)
    if restarted:
        restarted = runtime.hydraulic_link_input(1,int(source_profile.capacity_ml)+10000)==0 and runtime.hydraulic_link_advance()==1
    var before: Dictionary = runtime.hydraulic_link_state()
    var edit: String = runtime.submit_brush(runtime.terrain.to_global(Vector3(lo)+Vector3.ONE*0.5),true,0.75) if restarted else "skipped"
    var frozen: Dictionary = runtime.hydraulic_link_state()
    var stale: Dictionary = runtime.hydraulic_preview_result()
    ok = _check(restarted and int(before.get("transit_ml",0))>0 and edit=="accepted" and stale.get("status")=="STALE" and runtime.geometry_query.revision!=revision and frozen.get("status")=="FROZEN" and frozen.get("total_ml") == before.get("total_ml") and frozen.get("transit_ml")==before.get("transit_ml") and frozen.get("conserved",false) and runtime.hydraulic_link_input(2,1000)!=0 and runtime.hydraulic_link_advance()==0,"EDIT_FREEZES_IN_FLIGHT") and ok
    runtime.hydraulic_link_end()
    runtime.hydraulic_preview_cancel()
    ok = _check(runtime.session.get_scout_session_state().get("accounts",-1)==stock_before.get("accounts",-2) and stock_before.get("accounts",-1)==0 and not runtime._scout_publication_live and not runtime._scout_publication_pending and not final.get("authorized",true) and not final.get("certified",true) and not final.get("transfer_authorized",true),"NO_AUTHORITY") and ok
    deadline = Time.get_ticks_msec()+30000
    while not runtime.hydraulic_preview_idle() and Time.get_ticks_msec()<deadline:
        await process_frame
    ok = _check(runtime.hydraulic_preview_idle() and runtime.hydraulic_link_state().status=="IDLE" and not is_instance_valid(runtime._hybrid_job) and runtime.spill_assessment._phase=="IDLE" and runtime.geometry_query.ordered_idle() and runtime.geo7_observer_diagnostics().get("indexed_roots",-1)==baseline and runtime.geo7_c_diagnostics().get("budget_faults",-1)==0,"FINAL_DRAIN") and ok
    print("HYD_LINK FULL_ROUTE_GEOMETRY ",cert.get("full_geometry",false)," (not requalified)")
    print("HYD_LINK_MATRIX ","PASS" if ok else "FAIL")
    runtime.request_close()

func _profile(profile: Dictionary, owner: Dictionary, p: Dictionary) -> bool:
    var samples: PackedInt64Array = profile.get("capacity_samples_ml",PackedInt64Array())
    var cells: PackedInt32Array = profile.get("cells",PackedInt32Array())
    return profile.get("status")=="OBSERVED_PROFILE" and not profile.get("authorized",true) and not profile.get("certified",true) and profile.get("revision")==p.get("revision") and profile.get("generation")==p.get("generation") and int(profile.get("capacity_ml",0))>0 and profile.get("capacity_ml")==owner.get("capacity_ml") and profile.get("ceiling_ticks")==owner.get("ceiling_ticks") and samples.size()>1 and samples[0]==0 and samples[-1]==owner.capacity_ml and cells.size()>0 and cells.size()%4==0
