extends SceneTree

const CONTROLLER := preload("res://scripts/hydraulics/hydraulic_visual_controller.gd")

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("HYD_VISUAL ", label, " ", "PASS" if ok else "FAIL")
    return ok

func _run() -> void:
    var base := ProjectSettings.globalize_path("user://hyd_visual_" + str(Time.get_ticks_usec()))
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
    OS.set_environment("V3_WORLD_ID", "visual_demo")
    OS.set_environment("V3_WORLD_SEED", "20261119")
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
    runtime.player.set_process_input(false)
    runtime.player.set_process_unhandled_input(false)
    runtime.rocks.set_process(false)
    runtime.rocks.set_process_input(false)
    runtime.rocks.set_process_unhandled_input(false)
    runtime.world.get_node("EditController").set_process(false)
    runtime.world.get_node("EditController").set_process_input(false)
    runtime.world.get_node("EditController").set_process_unhandled_input(false)
    Input.mouse_mode=Input.MOUSE_MODE_VISIBLE
    runtime.status.text="Hydraulics: waiting for real terrain..."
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
    print("HYD_VISUAL capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
    print("HYD_VISUAL setup_ms=", Time.get_ticks_msec() - setup_start)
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
    OS.set_environment("HYD_HYDRAULIC_PREVIEW","1")
    OS.set_environment("HYD_HYDRAULIC_LINK_PREVIEW","1")
    var started: bool = ok and runtime.hydraulic_preview_begin(request)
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
            print("HYD_VISUAL phase=",previous_phase)
            runtime.status.text="Hydraulics: "+previous_phase
    var route: Dictionary=p.get("route",{})
    var source: Dictionary=p.get("source",{})
    var destination: Dictionary=p.get("destination",{})
    var points: PackedVector3Array=route.get("trace",PackedVector3Array())
    ok=_check(started and p.get("status")=="PROVISIONAL" and p.get("link_geometry",{}).get("status")=="OBSERVED_APERTURE" and route.get("physical_clear",false) and p.get("proof_retired",false) and not p.get("earlier_storage_excluded",true) and not p.get("minimum_spill_proven",true) and not p.get("transfer_authorized",true),"REAL_OBSERVATION") and ok
    if not ok:
        print("HYD_VISUAL observation blocked: ",p.get("status")," ",p.get("phase"))
        _fail_close(runtime)
        return
    var controller:=CONTROLLER.new()
    runtime.add_child(controller)
    var configured: bool=controller.configure(runtime,p)
    ok=_check(configured,"VISUAL_BIND") and ok
    if not ok:
        _fail_close(runtime)
        return
    runtime.status.hide()
    var state: Dictionary=controller.state
    var diag: Dictionary=controller.visual.diagnostics()
    ok=_check(diag.visible and diag.source_quads==0 and diag.destination_quads==0 and diag.packets==0 and state.total_ml==0,"DRY_START") and ok
    ok=_check(diag.route_points==points.size() and controller.visual.mouth_focus.is_equal_approx(_mouth_position(p.mouth.tile)) and controller.visual.packet_position(1,1)==points[0],"MOUTH_AND_ROUTE") and ok
    var source_capacity: int=source.capacity_ml
    var destination_capacity: int=destination.capacity_ml
    var half:=int(source_capacity/2.0)
    ok=controller.add_ml(half) and controller.advance_ticks(1) and ok
    state=controller.state
    diag=controller.visual.diagnostics()
    ok=_check(diag.source_quads>0 and diag.destination_quads==0 and diag.source_height_m==state.source_height_m and _mesh_at_height(controller.visual._source_water,state.source_height_m),"SOURCE_LEVEL_GEOMETRY") and ok
    if not ok:
        controller.retire()
        _fail_close(runtime)
        return
    ok=controller.add_ml(source_capacity-half+destination_capacity+10000) and controller.advance_ticks(1) and ok
    var first: Dictionary=controller.state
    var first_mark: Dictionary=controller.visual.diagnostics()
    ok=controller.advance_ticks(1) and ok
    var moved: Dictionary=controller.visual.diagnostics()
    ok=_check(first_mark.packets==1 and first_mark.packet_ml==first.transit_ml and first_mark.first_packet.is_equal_approx(points[0]) and moved.first_packet.is_equal_approx(points[12]) and not moved.first_packet.is_equal_approx(first_mark.first_packet) and moved.source_height_m==float(source.ceiling_ticks)/16.0,"TRAVEL_MARKERS") and ok
    var remaining_delay:=int(first.travel_ticks)-1
    ok=remaining_delay>0 and controller.advance_ticks(remaining_delay) and ok
    state=controller.state
    diag=controller.visual.diagnostics()
    ok=_check(state.destination_ml>0 and diag.destination_quads>0 and diag.destination_height_m==state.destination_height_m and _mesh_at_height(controller.visual._destination_water,state.destination_height_m) and diag.packet_ml==state.transit_ml,"RECEIVER_LEVEL_GEOMETRY") and ok
    if not ok:
        controller.retire()
        _fail_close(runtime)
        return
    # Capture a real partial-fill with visible traveling markers; choose the
    # independent overview camera, not a displaced terrain viewer.
    controller.select_view(0)
    var captured: bool=await _capture("visual_flow.png")
    var render_ok:=true
    for i in range(160):
        state=controller.state
        if int(state.destination_ml)==destination_capacity and int(state.transit_ml)==0:
            break
        if not controller.advance_ticks(64):
            render_ok=false
            break
        await process_frame
    state=controller.state
    diag=controller.visual.diagnostics()
    print("HYD_VISUAL final=",state," mesh=",diag)
    ok=_check(render_ok and state.destination_ml==destination_capacity and state.source_ml==source_capacity and state.pending_ml==10000 and state.conserved and diag.source_quads>0 and diag.destination_quads>0 and diag.packets==0 and diag.destination_height_m==float(destination.ceiling_ticks)/16.0 and _mesh_at_height(controller.visual._destination_water,state.destination_height_m),"SATURATION_VIEW") and ok
    controller.select_view(1)
    captured=(await _capture("visual_source.png")) and captured
    controller.select_view(2)
    captured=(await _capture("visual_destination.png")) and captured
    controller.select_view(0)
    await process_frame
    var camera_ok: bool=runtime.player.global_position.is_equal_approx(origin) and runtime.geo7_observation_generation()==generation and runtime.geometry_query.revision==revision and runtime.hydraulic_preview_result().get("status")=="PROVISIONAL"
    ok=_check(camera_ok,"CAMERA_NO_STREAM_CHANGE") and ok
    ok=_check(captured,"CAPTURE") and ok
    ok=_check(runtime.session.get_scout_session_state().get("accounts",-1)==0 and stock_before.get("accounts",-1)==0 and not runtime._scout_publication_live and not runtime._scout_publication_pending and not state.get("authorized",true) and not state.get("transfer_authorized",true),"NO_AUTHORITY") and ok
    ok=_check(runtime.hydraulic_preview_idle() and runtime.spill_assessment._phase=="IDLE" and runtime.geometry_query.ordered_idle() and not is_instance_valid(runtime._hybrid_job) and runtime.geo7_observer_diagnostics().get("indexed_roots",-1)==baseline and runtime.geo7_c_diagnostics().get("budget_faults",-1)==0,"JOINED_DRAIN") and ok
    var reset: bool=controller.reset_scenario()
    if reset:
        controller.queue_demo()
        controller.paused=true
        reset=controller.advance_ticks(1) and int(controller.state.input_ml)==50000 and controller.supply_remaining_ml>0 and controller.reset_scenario()
    diag=controller.visual.diagnostics()
    ok=_check(reset and controller.state.total_ml==0 and diag.source_quads==0 and diag.destination_quads==0 and diag.packets==0 and runtime.hydraulic_preview_result().get("status")=="PROVISIONAL","RESET_AND_SUPPLY_CONTROL") and ok
    # Optional noninteractive mode tests the actual edit/visibility gate.
    # Interactive mode keeps this same live terrain/receipt for owner review.
    if OS.get_environment("HYD_VISUAL_SMOKE")=="1" and ok:
        var fed: bool=controller.add_ml(source_capacity+10000) and controller.advance_ticks(1)
        var total: int=controller.state.get("total_ml",-1)
        var transit: int=controller.state.get("transit_ml",0)
        controller.edit_fixture()
        ok=_check(fed and transit>0 and controller.state.get("status")=="FROZEN" and not controller.visual.visible and controller.state.get("total_ml")==total and controller.state.get("transit_ml")==transit and runtime.hydraulic_preview_result().get("status")=="STALE" and not controller.add_ml(1000) and not controller.advance_ticks(1),"STALE_HIDES_VISUAL") and ok
    print("HYD_VISUAL_MATRIX ","PASS" if ok else "FAIL")
    if not ok or OS.get_environment("HYD_VISUAL_SMOKE")=="1":
        controller.close_demo()
        return
    print("HYD_VISUAL_INTERACTIVE_READY: use Encher e transbordar, +100 L, camera controls; Fechar or window close.")
    # Start dry and paused, leaving the action and camera choice to the owner.

func _fail_close(runtime: Node) -> void:
    print("HYD_VISUAL_MATRIX FAIL")
    runtime.request_close()

func _mouth_position(tile: Dictionary) -> Vector3:
    var point:=Vector3(tile.face)+Vector3.ONE*0.5
    point[int(tile.axis)]-=0.5
    return point/16.0

func _mesh_at_height(instance: MeshInstance3D, expected: float) -> bool:
    if instance.mesh==null or instance.mesh.get_surface_count()!=1:
        return false
    var arrays: Array=instance.mesh.surface_get_arrays(0)
    var vertices: PackedVector3Array=arrays[Mesh.ARRAY_VERTEX]
    if vertices.is_empty():
        return false
    for vertex in vertices:
        if not is_equal_approx(vertex.y,expected):
            return false
    return true

func _capture(filename: String) -> bool:
    await process_frame
    await RenderingServer.frame_post_draw
    var folder:=OS.get_environment("HYD_VISUAL_EVIDENCE")
    if folder.is_empty():
        return false
    var image:=root.get_texture().get_image()
    if image==null or image.is_empty():
        return false
    var path:=folder.path_join(filename)
    var ok:=image.save_png(path)==OK
    print("HYD_VISUAL SCREENSHOT ",filename," ",image.get_size()," ",ok)
    return ok
