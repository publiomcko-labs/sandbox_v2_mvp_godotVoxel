extends Node
# Gameplay-radius DFL3.1 GPU gate. All terrain changes go through the
# real V3 EditController._do_edit, which fixes brush radius at 1.5 metres.
# This test never calls WorldCore submit or edits VoxelTool directly.
const NORMAL_RADIUS := 1.5
const WARMUP_S := 12.0
const SURVEY_S := 46.0
var runtime: Node
var terrain: VoxelLodTerrain
var control: Node
var status: Label
var cfg: Dictionary
var mode := ""
var _stopped := false
var _start_us := 0
var _prev_us := 0
var _edits: Array[Vector3] = []
var _index := 0
var _accepted := 0
var _no_effect := 0
var _deferred := 0
var _first_accepted := -1
var _first_transfer_ms := -1.0
var _first_visual_ms := -1.0
var _first_receiver := -1
var _max_receiver := 0
var _max_inflight := 0
var _source_after := 0
var _last_route: Dictionary = {}
var _frames: Array[Vector2] = []
var _solver: Array[float] = []
var _active_frames := 0
var _window_begin_admitted := -1
var _window_end_admitted := -1
var _pre_aperture_dry := true
var _flow_open := false
var _closed := false
var _closed_us := 0
var _upstream_dry := false
var _widened := false
var _widen_steps := 0
var _portal_before := 0.0
var _portal_after := 0.0
var _sill_before := 0.0
var _sill_after := 0.0
var _screenshots := 0
var _capture_early := false

func _ready() -> void:
    runtime=get_parent().get_parent()
    terrain=get_parent().get_node("Terrain")
    control=get_parent().get_node("EditController")
    status=get_parent().get_node("HUD/Status")
    cfg=runtime.fluid_config
    mode=OS.get_environment("DFL31_MODE")
    var cx:=float(cfg["lake_center_x_m"])
    var cz:=float(cfg["lake_center_z_m"])
    var radius:=float(cfg["lake_radius_m"])
    var head:=float(cfg["lake_head_m"])
    var player: Node3D=get_parent().get_node("Player")
    player.global_position=Vector3(cx+radius+11,head+14,cz+15)
    player.get_node("Camera3D").look_at(Vector3(cx+radius+6,head-2,cz),
        Vector3.UP)
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    control.set_process(false)
    control.set_process_unhandled_input(false)
    # First carve a local lower receiving pocket with ordinary brushes,
    # then open the upstream shoreline and progressively connect the channel.
    # The receiver stays closed until the actual SDF opening is present.
    var receiving_x:=cx+radius+26.5
    for depth in [9.0,10.2,11.4,12.6]:
        _edits.append(Vector3(receiving_x,head-depth,cz))
    # Normal 1.5m gameplay strokes; no 6m artificial test brush.
    # Centre positions follow a manually carvable descending channel.
    # A neighbouring brush overlaps by only 0.3m.
    for i in range(23):
        var x:=cx+radius-1.0+float(i)*1.2
        var y:=head-0.35-0.3*(x-(cx+radius+1.0))
        _edits.append(Vector3(x,y,cz))
    # Dig a series of additional small, ordinary shoreline cuts at
    # submerged heights. The original surface-level strokes alone may leave
    # a thin physical wall at the base; never infer connectivity through it.
    for p in [
        Vector3(cx+radius-2.0,head-1.0,cz),
        Vector3(cx+radius-1.0,head-1.0,cz),
        Vector3(cx+radius,head-1.2,cz),
        Vector3(cx+radius+1.0,head-1.4,cz),
        Vector3(cx+radius+2.0,head-1.8,cz)]:
        _edits.append(p)

    _start_us=Time.get_ticks_usec()
    _prev_us=_start_us
    print("DFL31_GAME_START mode=",mode," strokes=",_edits.size(),
        " radius=",NORMAL_RADIUS,
        " gpu=",RenderingServer.get_video_adapter_name())

func _fail(message: String) -> void:
    if _stopped:return
    push_error("DFL31_GAME_FAIL "+message)
    _finish(1)

func _perform_edit(point: Vector3) -> bool:
    if not runtime.world.can_edit_sphere(point,NORMAL_RADIUS):
        return false
    var before:=int(runtime.last_revision)
    control.call("_do_edit",point,false)
    var after:=int(runtime.last_revision)
    var message:=String(status.text)
    if after>before:
        _accepted+=1
        if _first_accepted<0:_first_accepted=Time.get_ticks_usec()
        print("DFL31_CONTROLLER_BRUSH_ACCEPTED index=",_index,
            " rev=",after," center=",point," radius=",NORMAL_RADIUS)
    elif "deferred" in message or "rejected" in message:
        _deferred+=1
        _fail("normal player brush blocked: "+message+" at "+str(point))
        return true
    else:
        _no_effect+=1
        print("DFL31_CONTROLLER_NO_EFFECT index=",_index," center=",point)
    return true

func _process(_delta: float) -> void:
    if _stopped:return
    var now:=Time.get_ticks_usec()
    var t:=float(now-_start_us)/1000000.0
    if _index<_edits.size() and t>=2.5+float(_index)*0.23:
        if _perform_edit(_edits[_index]):
            if _stopped:return
            _index+=1
        elif t>28.0:
            _fail("editable LOD0 unavailable for normal brush "+str(_index))
            return
    # Same extra inlet-deepening brush in OFF/ON and in the drain fixture.
    # Do not alter the paired terrain workload based on hydraulic feedback.
    if _index>=_edits.size() and not _widened and t>=10.0:
        # Both face-adjacent throat cells must be cut before a lower sill
        # can conduct. Two ordinary player strokes, identical in OFF/ON.
        var inlet:=Vector3(float(cfg["lake_center_x_m"])+
            float(cfg["lake_radius_m"])-2.0+float(_widen_steps),
            float(cfg["lake_head_m"])-2.4,
            float(cfg["lake_center_z_m"]))
        if _perform_edit(inlet):
            if _stopped:return
            _widen_steps+=1
            _widened=_widen_steps>=2
    var snapshot: Dictionary={}
    var routes: Array=[]
    if mode!="survey_off":
        snapshot=runtime.session.dfl3_snapshot()
        if not bool(snapshot.get("ledger_exact",false)):
            _fail("integer mass ledger diverged: "+str(snapshot.get("error","")))
            return
        routes=snapshot.get("routes",[])
        if _index<=6 and not routes.is_empty():
            _pre_aperture_dry=false
            _fail("hydraulic transfer before closed barrier opened")
            return
        if not routes.is_empty():
            var route: Dictionary=routes[0]
            _last_route=route
            _flow_open=true
            _source_after=int(route["source_volume_litres"])
            _max_receiver=maxi(_max_receiver,int(route["receiver_volume_litres"]))
            _max_inflight=maxi(_max_inflight,int(route["volume_litres"]))
            if _portal_before<=0:
                _portal_before=float(route["portal_area_m2"])
                _sill_before=float(route["portal_sill_m"])
            var accepted_us:=int(snapshot.get("accepted_usec",0))
            if _first_transfer_ms<0 and accepted_us>0 and int(route["admitted_litres"])>0:
                _first_transfer_ms=float(now-accepted_us)/1000.0
                print("DFL31_FIRST_TRANSFER_MS ",_first_transfer_ms)
            var render: Dictionary=runtime.dynamic_layer.get_report()
            if _first_visual_ms<0 and int(render.get("published_surfaces",0))>0:
                _first_visual_ms=float(render.get("edit_to_first_surface_ms",-1))
                print("DFL31_FIRST_VISUAL_MS ",_first_visual_ms)
            if _widened:
                _portal_after=float(route["portal_area_m2"])
                _sill_after=float(route["portal_sill_m"])
                if _portal_after>_portal_before or _sill_after<_sill_before:
                    if not _closed:
                        print("DFL31_PORTAL_EDIT_UPDATE area=",_portal_before,
                            "->",_portal_after," sill=",_sill_before,
                            "->",_sill_after)
            if (mode=="gate" and _index>=_edits.size() and _max_receiver>0
                    and _widened and not _closed):
                _snapshot("flow")
                if not runtime.session.dfl3_set_gate(String(route["owner"]),false):
                    _fail("cannot close flow gate")
                    return
                _closed=true
                _closed_us=now
                print("DFL31_GATE_CLOSED in_flight=",route["volume_litres"],
                    " receiver=",route["receiver_volume_litres"])
            if mode=="survey_on" and t>=WARMUP_S and t<=SURVEY_S:
                var lifetime:=int(route["admitted_litres"])
                if _window_begin_admitted<0:_window_begin_admitted=lifetime
                _window_end_admitted=lifetime
                if int(route["volume_litres"])>0:_active_frames+=1
            if _closed:
                var wet: Array=route["wet"]
                if (not wet.is_empty() and float(wet[0])<0.00001
                        and int(route["volume_litres"])>0):
                    _upstream_dry=true
        var timings: Dictionary=runtime.last_dfl3_step
        if not timings.is_empty():_solver.append(float(timings.get("solver_ms",0)))
    if t>=WARMUP_S and t<=SURVEY_S:
        _frames.append(Vector2(t,float(now-_prev_us)/1000.0))
    _prev_us=now
    if mode=="gate":
        if _closed and now-_closed_us>2500000 and _upstream_dry:
            _snapshot("draining")
            _finish(0)
        elif t>40:
            _fail("no certified source->receiver/drain; strokes="+str(_accepted)+
                " routes="+str(routes.size())+" receiver="+str(_max_receiver)+
                " stage="+str(_last_route.get("certificate_state","none")))
    elif t>=SURVEY_S:
        _finish(0)

func _snapshot(label: String) -> void:
    var path:=OS.get_environment("DFL31_SCREENSHOT_ROOT").path_join(
        "dfl31_"+label+".png")
    if get_viewport().get_texture().get_image().save_png(path)!=OK:
        _fail("cannot capture "+label)
        return
    _screenshots+=1
    print("DFL31_SCREENSHOT_PASS "+path)

func _p95(values: Array[float]) -> float:
    if values.is_empty():return -1.0
    var sorted:=values.duplicate()
    sorted.sort()
    return sorted[mini(sorted.size()-1,ceili(0.95*sorted.size())-1)]

func _finish(code: int) -> void:
    if _stopped and code==0:return
    _stopped=true
    var render: Dictionary=runtime.dynamic_layer.get_report() \
        if runtime.dynamic_layer!=null else {}
    var fields={
        "mode":mode,"status":"PASS" if code==0 else "FAIL",
        "radius_m":NORMAL_RADIUS,"planned_strokes":_edits.size(),
        "controller_accepted":_accepted,"no_effect":_no_effect,
        "controller_deferred":_deferred,
        "dry_until_open":_pre_aperture_dry,
        "flow_activated":_flow_open,
        "first_transfer_ms":_first_transfer_ms,
        "first_visual_ms":_first_visual_ms,
        "source_final_litres":_source_after,
        "source_initial_litres":int(cfg["initial_volume_litres"]),
        "max_receiver_litres":_max_receiver,
        "max_inflight_litres":_max_inflight,
        "widening_edits":_widen_steps,
        "portal_area_before":_portal_before,
        "portal_area_after":_portal_after,
        "portal_sill_before":_sill_before,
        "portal_sill_after":_sill_after,
        "gate_closed":_closed,"upstream_dry":_upstream_dry,
        "screenshots":_screenshots,
        "solver_p95_ms":_p95(_solver),
        "dynamic_render":render,
        "active_frames":_active_frames,
        "window_admitted_litres":maxi(0,_window_end_admitted-_window_begin_admitted)
            if _window_begin_admitted>=0 else 0,
        "frames":_frames.size(),
        "gpu":RenderingServer.get_video_adapter_name(),
        "renderer":RenderingServer.get_current_rendering_method(),
        "native_snapshot":runtime.session.dfl3_snapshot() \
            if mode!="survey_off" else {}
    }
    if code==0 and (_accepted<12 or _deferred>0):
        code=9
    if code==0 and mode=="gate":
        if (not _pre_aperture_dry or not _flow_open or
            not _widened or not _closed or not _upstream_dry or
            _max_receiver<=0 or
            (_portal_after<=_portal_before and _sill_after>=_sill_before) or
            _first_transfer_ms<=0 or
            _first_transfer_ms>250 or _first_visual_ms<=0 or
            _first_visual_ms>500 or _screenshots<2 or
            _source_after>=int(cfg["initial_volume_litres"]) or
            float(render.get("publication_p95_ms",99))>2 or
            _p95(_solver)>2):
            code=10
    if code==0 and mode=="survey_on":
        if _active_frames<1000 or _window_end_admitted<=_window_begin_admitted:
            code=11
    if code==0 and mode!="gate" and _frames.size()<1000:
        code=12
    fields["status"]="PASS" if code==0 else "FAIL"
    var meta:=OS.get_environment("DFL31_JSON")
    if not meta.is_empty():
        var file=FileAccess.open(meta,FileAccess.WRITE)
        if file!=null:
            file.store_string(JSON.stringify(fields,"  "))
            file.close()
    var csv:=OS.get_environment("DFL31_CSV")
    if mode!="gate" and not csv.is_empty():
        var file=FileAccess.open(csv,FileAccess.WRITE)
        if file!=null:
            file.store_line("t_s,interval_ms")
            for v in _frames:file.store_line("%.6f,%.6f" % [v.x,v.y])
            file.close()
    if code==0:
        print("DFL31_GAME_PASS ",JSON.stringify(fields))
    else:
        push_error("DFL31_GAME_GATE_FAIL "+JSON.stringify(fields))
    get_tree().quit(code)
