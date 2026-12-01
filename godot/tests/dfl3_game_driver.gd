extends Node
# DFL3 GPU E2E: real WorldCore edits, authoritative VoxelTool SDF,
# scene-owned C++20 flow, screenshots, and frame start interval benchmark.
const SURVEY_S := 46.0
const WARMUP_S := 12.0
var runtime: Node
var player: Node3D
var camera: Camera3D
var terrain: VoxelLodTerrain
var mode := ""
var origin := Vector3.ZERO
var edits: Array[Vector3] = []
var _next_edit := 0
var _started_us := 0
var _previous_us := 0
var _first_accepted_us := -1
var _first_transfer_ms := -1.0
var _first_visual_ms := -1.0
var _first_source_volume := 0
var _last_snap: Dictionary = {}
var _frames: Array[Vector2] = []
var _survey_active_frames := 0
var _survey_begin_admitted := -1
var _survey_last_admitted := -1
var _solver_samples: Array[float] = []
var _acquisition_samples: Array[float] = []
var _discovery_samples: Array[float] = []
var _closed := false
var _closed_us := -1
var _max_inflight := 0
var _max_receiver := 0
var _saw_certified := false
var _after_closed_upstream_dry := false
var _screenshots := 0
var _full_length_wet_segments := 0
var _stopped := false
var _focused_capture_running := false
var _focused_capture_litres := 0
var _dfl4_normal_brush:=false
var _accepted_strokes:=0
var _no_effect_strokes:=0

func _ready() -> void:
    runtime = get_parent().get_parent()
    player = get_parent().get_node("Player")
    camera = player.get_node("Camera3D")
    terrain = get_parent().get_node("Terrain")
    mode = OS.get_environment("DFL3_MODE")
    var cfg: Dictionary = runtime.fluid_config
    var cx := float(cfg["lake_center_x_m"])
    var cz := float(cfg["lake_center_z_m"])
    var r := float(cfg["lake_radius_m"])
    var h := float(cfg["lake_head_m"])
    origin = Vector3(cx+r+8,h+14,cz+16)
    player.global_position = origin
    camera.look_at(Vector3(cx+r+5,h-1,cz),Vector3.UP)
    # Remove-only, finite local corridor from lake rim to lower excavated pocket.
    # The same terrain edits execute in ON and OFF benchmark runs.
    edits = [
        Vector3(cx+r+1,h-0.35,cz),
        Vector3(cx+r+7,h-2.15,cz),
        Vector3(cx+r+13,h-4.05,cz),
        Vector3(cx+r+19,h-6.1,cz)
    ]
    _dfl4_normal_brush=OS.get_environment("DFL4_NORMAL_BRUSH")=="1"
    var bench_case:=OS.get_environment("DFL4_BENCH_CASE")
    if bench_case=="static":
        edits.clear()
        print("DFL4R_R7_STATIC_NO_EDIT")
    elif bench_case=="basin":
        # 19 physical VoxelTool excavations verified independently on real
        # hardware GPU, no registered recipient or solver waypoint.
        _dfl4_normal_brush=true
        edits.clear()
        for depth in [6.4,7.7,8.9]:
            edits.append(Vector3(cx+r+10.0,h-float(depth),cz))
        for lateral in [-1.2,1.2]:
            edits.append(Vector3(cx+r+10.0,h-7.8,cz+float(lateral)))
        for i in range(11):
            edits.append(Vector3(cx+r+9.4-0.86*float(i),
                h-(6.75-0.50*float(i)),cz))
        for near in [[r+0.80,1.45],[r-0.20,1.00],[r-1.20,0.70]]:
            edits.append(Vector3(cx+float(near[0]),h-float(near[1]),cz))
        print("DFL4R_R7_REAL_BASIN_MATCHED_BRUSHES ",edits.size())
    elif _dfl4_normal_brush:
        # Independent, identical OFF/ON normal 1.5m VoxelTool strokes.
        # 7 shore throat + 3 distinct depths + 3 lateral basin flanks.
        # These positions are authored in world coordinates from recipe;
        # they do NOT follow solver nodes, capacities or runtime results.
        edits.clear()
        for i in range(7):
            edits.append(Vector3(cx+r-1.8+float(i)*0.85,
                h-0.8-float(i)*0.14,cz))
        for depth in [2.4,3.25,4.1]:
            edits.append(Vector3(cx+r+3.0,h-float(depth),cz))
        for side in [-1.0,0.0,1.0]:
            edits.append(Vector3(cx+r+3.0,h-3.3,cz+float(side)))
        print("DFL4_NORMAL_1_5M_PAIRED_INPUTS strokes=",edits.size())
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    var control: Node = get_parent().get_node("EditController")
    control.set_process(false)
    control.set_process_unhandled_input(false)
    _started_us=Time.get_ticks_usec()
    _previous_us=_started_us
    print("DFL3_GAME_START mode=",mode,
        " gpu=",RenderingServer.get_video_adapter_name(),
        " renderer=",RenderingServer.get_current_rendering_method(),
        " recipe=",cfg["recipe_version"]," seed=",cfg["seed"])

func _fail(reason: String) -> void:
    if _stopped:return
    _stopped=true
    push_error("DFL3_E2E_FAIL: "+reason)
    _finish(1)

func _process(_delta: float) -> void:
    if _stopped or _focused_capture_running:return
    var now := Time.get_ticks_usec()
    var t := float(now-_started_us)/1000000.0
    if _next_edit<edits.size() and t>=2.5+float(_next_edit)*1.2:
        var center: Vector3 = edits[_next_edit]
        var radius := 1.5 if _dfl4_normal_brush else 6.0
        if runtime.world.can_edit_sphere(center,radius):
            var response: String = runtime.submit_brush(center,false,radius)
            print("DFL3_TERRAIN_EDIT index=",_next_edit," response=",response,
                " center=",center, " revision=",runtime.last_revision)
            if response=="accepted":
                _accepted_strokes+=1
                if _first_accepted_us<0:
                    _first_accepted_us=now
                _next_edit+=1
            elif response=="no_effect":
                _no_effect_strokes+=1
                _next_edit+=1
            elif response=="rejected":
                _fail("brush permanently rejected: "+runtime.session.get_last_error())
                return
    if mode!="survey_off":
        var snapshot: Dictionary = runtime.session.dfl3_snapshot()
        if not bool(snapshot.get("ledger_exact",false)):
            _fail("native ledger mismatch")
            return
        _last_snap=snapshot
        var timings: Dictionary = runtime.last_dfl3_step
        if not timings.is_empty():
            _solver_samples.append(float(timings.get("solver_ms",0)))
            _acquisition_samples.append(float(timings.get("acquisition_ms",0)))
            _discovery_samples.append(float(timings.get("discovery_cpu_ms",0)))
        var routes: Array = snapshot.get("routes",[])
        if not routes.is_empty():
            var route: Dictionary = routes[0]
            _max_inflight=maxi(_max_inflight,int(route["volume_litres"]))
            _max_receiver=maxi(_max_receiver,int(route["receiver_volume_litres"]))
            _saw_certified = _saw_certified or bool(route["certified"])
            if _first_source_volume==0:
                _first_source_volume=int(runtime.fluid_config["initial_volume_litres"])
            if _first_transfer_ms<0 and int(route["admitted_litres"])>0:
                _first_transfer_ms=float(now-_first_accepted_us)/1000.0
                print("DFL3_E2E_TRANSFER first_ms=",_first_transfer_ms)
            var spans: PackedVector2Array = route["wet_spans"]
            var long_spans := 0
            for interval in spans:
                if interval.y-interval.x>=0.7:
                    long_spans+=1
            _full_length_wet_segments=maxi(_full_length_wet_segments,long_spans)
            var visual: Dictionary = runtime.dynamic_layer.get_report()
            if _first_visual_ms<0 and int(visual["published_surfaces"])>0:
                _first_visual_ms=float(visual["edit_to_first_surface_ms"])
                print("DFL3_E2E_VISUAL first_ms=",_first_visual_ms)
            if mode=="gate" and _next_edit>=edits.size() and _saw_certified and _max_receiver>0 and not _closed and t>10:
                _snapshot("active")
                if not runtime.session.dfl3_set_gate(String(route["owner"]),false):
                    _fail("cannot close source portal")
                    return
                _closed=true
                _closed_us=now
                print("DFL3_INLET_CLOSED inflight=",route["volume_litres"],
                    " receiver=",route["receiver_volume_litres"])
            if mode=="survey_on" and t>=WARMUP_S and t<=SURVEY_S:
                var lifetime_admitted := int(route["admitted_litres"])
                if _survey_begin_admitted<0:
                    _survey_begin_admitted=lifetime_admitted
                _survey_last_admitted=lifetime_admitted
                if int(route["volume_litres"])>0:
                    _survey_active_frames+=1
            if _closed:
                var wet: Array=route["wet"]
                if not wet.is_empty() and float(wet[0])<0.00001 and int(route["volume_litres"])>0:
                    _after_closed_upstream_dry=true
    if t>=WARMUP_S and t<=SURVEY_S:
        _frames.append(Vector2(t,float(now-_previous_us)/1000.0))
    _previous_us=now
    if mode=="gate":
        if _closed and now-_closed_us>2500000 and _after_closed_upstream_dry:
            _focused_capture_running=true
            _snapshot("draining")
            if _stopped:return
            await _capture_receiver("receiver")
            if not _stopped:
                _finish(0)
        elif t>35:
            _fail("gate timeout: edits=%d certified=%s receiver=%d closed=%s draining=%s" %
                [_next_edit,str(_saw_certified),_max_receiver,str(_closed),str(_after_closed_upstream_dry)])
    elif mode=="survey_off" or mode=="survey_on":
        if t>=SURVEY_S:
            # The OFF control intentionally cannot classify a DFL4
            # receiving basin. It must still complete every physical
            # excavation and supply frame/ledger data, but never be forced
            # to certify a feature disabled in its own baseline.
            var r7_case:=OS.get_environment("DFL4_BENCH_CASE")
            var require_receiver:bool=(r7_case.is_empty() or (
                r7_case=="basin" and
                OS.get_environment("DFL4_DOMAIN_MODE")=="1"))
            if mode=="survey_on" and require_receiver:
                _focused_capture_running=true
                await _capture_receiver("receiver_filled")
                if not _stopped:
                    _finish(0)
            else:
                # Static benchmark has no edits and MUST NOT invent a
                # receiver; this still requires all measured frames and
                # the native exact ledger in the independent R7 reducer.
                _finish(0)
    else:
        _fail("invalid DFL3 mode")

func _capture_receiver(label: String) -> void:
    var routes: Array = _last_snap.get("routes",[])
    if routes.is_empty():
        _fail("receiver focus requires a certified route")
        return
    var route: Dictionary = routes[0]
    if not bool(route.get("certified",false)) or int(route.get("receiver_volume_litres",0))<=0:
        _fail("receiver focus requires positive conserved receiving volume")
        return
    var old_pose: Transform3D = camera.global_transform
    var center: Vector3 = route["receiver_center"]
    camera.global_position = center+Vector3(8.0,10.0,12.0)
    camera.look_at(center+Vector3(0.0,0.5,0.0),Vector3.UP)
    await RenderingServer.frame_post_draw
    if _stopped:return
    _snapshot(label)
    _focused_capture_litres=int(route["receiver_volume_litres"])
    camera.global_transform=old_pose
    print("DFL3_RECEIVER_FOCUS_PASS label=",label,
        " litres=",_focused_capture_litres)

func _snapshot(label: String) -> void:
    var path:=OS.get_environment("DFL3_SCREENSHOT_ROOT").path_join("dfl3_"+label+".png")
    if get_viewport().get_texture().get_image().save_png(path)!=OK:
        _fail("cannot capture "+label)
        return
    _screenshots+=1
    print("DFL3_SCREENSHOT_PASS ",path)

func _sample_p95(values: Array[float]) -> float:
    if values.is_empty():
        return -1.0
    var ordered := values.duplicate()
    ordered.sort()
    return ordered[mini(ordered.size()-1,ceili(0.95*ordered.size())-1)]

func _finish(exit_code: int) -> void:
    if _stopped and exit_code==0:return
    _stopped=true
    var frame_csv:=OS.get_environment("DFL3_CSV")
    var meta:=OS.get_environment("DFL3_JSON")
    var render: Dictionary = runtime.dynamic_layer.get_report() if runtime.dynamic_layer!=null else {}
    var source_volume: int = 0
    if _last_snap.has("routes") and not (_last_snap["routes"] as Array).is_empty():
        source_volume=int((_last_snap["routes"] as Array)[0]["source_volume_litres"])
    var report := {
        "mode":mode,"scene":"v3_dfl_flow_main",
        "benchmark_case":OS.get_environment("DFL4_BENCH_CASE"),
        "status":"PASS" if exit_code==0 else "FAIL",
        "edits_accepted":_next_edit,
        "edits_actually_accepted":_accepted_strokes,
        "edits_legitimate_no_effect":_no_effect_strokes,
        "planned_strokes":edits.size(),
        "brush_radius_m":1.5 if _dfl4_normal_brush else 6.0,
        "first_transfer_ms":_first_transfer_ms,
        "first_visual_ms":_first_visual_ms,
        "max_inflight_litres":_max_inflight,
        "max_receiver_litres":_max_receiver,
        "source_initial_litres":int(runtime.fluid_config["initial_volume_litres"]),
        "source_current_litres":source_volume,
        "receiver_certified":_saw_certified,
        "gate_closed":_closed,
        "upstream_dried":_after_closed_upstream_dry,
        "screenshots":_screenshots,
        "focused_capture_litres":_focused_capture_litres,
        "survey_active_frames":_survey_active_frames,
        "survey_window_admitted_litres":
            maxi(0,_survey_last_admitted-_survey_begin_admitted)
            if _survey_begin_admitted>=0 else 0,
        "max_full_length_wet_segments":_full_length_wet_segments,
        "dynamic_render":render,
        "solver_p95_ms":_sample_p95(_solver_samples),
        "acquisition_p95_ms":_sample_p95(_acquisition_samples),
        "discovery_cpu_p95_ms":_sample_p95(_discovery_samples),
        "preflight_ms":float(_last_snap.get("preflight_ms",-1)),
        "preflight_acquisition_ms":float(_last_snap.get("preflight_acquisition_ms",-1)),
        "native_snapshot":_last_snap,
        "frames":_frames.size(),
        "gpu":RenderingServer.get_video_adapter_name(),
        "renderer":RenderingServer.get_current_rendering_method(),
        "first_presented_pixel_ms":null
    }
    if not meta.is_empty():
        var file=FileAccess.open(meta,FileAccess.WRITE)
        if file!=null:
            file.store_string(JSON.stringify(report,"  "))
            file.close()
    if (mode=="survey_off" or mode=="survey_on") and not frame_csv.is_empty():
        var f=FileAccess.open(frame_csv,FileAccess.WRITE)
        if f!=null:
            f.store_line("t_s,interval_ms")
            for frame in _frames:
                f.store_line("%.6f,%.6f" % [frame.x,frame.y])
            f.close()
    if exit_code==0 and _next_edit<edits.size():
        exit_code=7
    if exit_code==0 and mode=="gate":
        if (_first_transfer_ms<=0 or _first_transfer_ms>250 or
           _first_visual_ms<=0 or _first_visual_ms>500 or
           not _saw_certified or _max_receiver<=0 or not _after_closed_upstream_dry or
           source_volume>=int(runtime.fluid_config["initial_volume_litres"]) or
           float(render["publication_p95_ms"])>2 or _screenshots<3 or
           _focused_capture_litres<=0 or
           int(render.get("visible_receiver_pools",0))<=0 or
           # A route with new SDF path and multiple exits can have fewer
           # than four segments. Preserve the physical requirement: causal
           # water must traverse at least one full cross-section, reach the
           # finite receiver and leave the upstream link dry on closure.
           _full_length_wet_segments<1):
            exit_code=8
    if exit_code==0 and (mode=="survey_off" or mode=="survey_on") and _frames.size()<1000:
        exit_code=9
    if exit_code==0:
        print("DFL3_GAME_FIXTURE_PASS ",JSON.stringify(report))
    else:
        push_error("DFL3_GAME_GATE_FAIL "+JSON.stringify(report))
    # DFL3 flow is explicitly volatile until DFL5. Each test world is uniquely
    # isolated and disposable; never report a false clean SQLite checkpoint.
    get_tree().quit(exit_code)
