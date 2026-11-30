extends Node
# Physically authored terrain strokes: positions are fixed by scenario geometry,
# NEVER by inferred solver points, diagnostics, or previous trial failures.
const BRUSH_RADIUS:=1.5
var runtime: Node
var terrain: VoxelLodTerrain
var control: Node
var status: Label
var cfg: Dictionary
var scenario: String
var _strokes: Array[Vector3]=[]
var _index:=0
var _accepted:=0
var _idempotent:=0
var _attempted:=0
var _rejected:=0
var _brush_outcomes: Array[Dictionary]=[]
var _capture_ms: Array[float]=[]
var _capture_view: String=""
var _capture_ready_frame:=0
var _frame_index:=0
var _start_us:=0
var _stopped:=false
var _route_seen:=false
var _flow_litres:=0
var _receiver_litres:=0
var _max_inflight:=0
var _min_route_y:=1.0e6
var _max_turn_m:=0.0
var _area_before:=-1.0
var _area_after:=-1.0
var _portal_sill:=0.0
var _screenshot_count:=0
var _screenshots: Array[String]=[]
var _last_route: Dictionary={}
var _last_snapshot: Dictionary={}
var _direction:=Vector3.RIGHT
var _focus:=Vector3.ZERO
var _widen_boundary_index:=7
var _excavated_pit_center:=Vector3.ZERO
var _receiver_horizontal_error_m:=1.0e9
var _receiver_certified_bottom_m:=1.0e9
var _gate_closed:=false
var _closed_at_us:=0
var _upstream_dry:=false
var _first_transfer_ms:=-1.0
var _first_visual_ms:=-1.0
var _last_frame_us:=0
var _frames_ms: Array[float]=[]
var _solver_ms: Array[float]=[]
var _admitted_at_start:=-1
var _admitted_at_end:=-1
var _active_frames:=0
var _off:=false

func _position(r: float, h: float, tangent: float=0.0) -> Vector3:
    var cx:=float(cfg["lake_center_x_m"])
    var cz:=float(cfg["lake_center_z_m"])
    var lateral:=Vector3(-_direction.z,0,_direction.x)
    return Vector3(cx,0,cz)+_direction*r+lateral*tangent+Vector3(0,h,0)

func _build_geometry() -> void:
    var radius:=float(cfg["lake_radius_m"])
    var head:=float(cfg["lake_head_m"])
    var angle:=0.0
    if scenario=="curve": angle=0.42
    if scenario=="north": angle=PI/2.0
    if scenario=="south": angle=-PI/2.0
    _direction=Vector3(cos(angle),0,sin(angle))
    _focus=_position(radius+2.5,head-1.6)
    _excavated_pit_center=_position(radius+3.0,head-3.3)
    if scenario in ["open_sky","open_sky_off","drain"]:
        # Visual roof removal is a separate scenario, not a change to the
        # underground short-channel regression. Same ordinary 1.5m brushes.
        # The unmodified inner lake air is not a roof. The roof excavation
        # starts only where the *solid terrain* shell actually begins.
        for i in range(2,7):
            var r:=radius-1.8+float(i)*0.85
            for ceiling_y in [head+3.0,head+1.65,head+0.30]:
                _strokes.append(_position(r,ceiling_y))
        for i in range(7):
            _strokes.append(_position(radius-1.8+float(i)*0.85,
                head-0.80-0.14*float(i)))
        for depth in [2.4,3.25,4.1]:
            _strokes.append(_position(radius+3.0,head-depth))
        for side in [-1.0,0.0,1.0]:
            _strokes.append(_position(radius+3.0,head-3.3,side))
        return
    if scenario=="barrier":
        # An unconnected 1.5m cavity beyond the solid rim must stay dry.
        _strokes.append(_position(radius+4.0,head-0.9))
        _strokes.append(_position(radius+4.3,head-2.0))
        return
    # Short entrance: ordinary overlapping 1.5m strokes, no long 24m
    # tunnel and no points taken from FlowRuntime's expected path.
    for i in range(7):
        _strokes.append(_position(radius-1.8+float(i)*0.85,
            head-0.80-0.14*float(i)))
    if scenario=="curve":
        _excavated_pit_center=_position(radius+3.3,head-3.3,4.2)
        # A quarter-turn after the rim, with a nearby lower terminal pocket.
        for j in range(1,6):
            _strokes.append(_position(radius+3.3,head-1.8-float(j)*0.18,
                float(j)*0.85))
        for side in [-1.0,0.0,1.0]:
            _strokes.append(_position(radius+3.3,head-3.3,4.2+side))
    elif scenario=="drop":
        _excavated_pit_center=_position(radius+2.8,head-5.5)
        for depth in [2.2,3.3,4.4,5.5]:
            _strokes.append(_position(radius+2.8,head-depth))
        for side in [-1.0,0.0,1.0]:
            _strokes.append(_position(radius+2.8,head-5.5,side))
    else:
        for depth in [2.4,3.25,4.1]:
            _strokes.append(_position(radius+3.0,head-depth))
        for side in [-1.0,1.0]:
            _strokes.append(_position(radius+3.0,head-3.3,side))
    if scenario=="widen":
        _widen_boundary_index=_strokes.size()
        for side in [-0.9,0.9]:
            _strokes.append(_position(radius+0.8,head-1.9,side))

func _ready() -> void:
    runtime=get_parent().get_parent()
    terrain=get_parent().get_node("Terrain")
    control=get_parent().get_node("EditController")
    status=get_parent().get_node("HUD/Status")
    cfg=runtime.fluid_config
    scenario=OS.get_environment("DFL32_CASE")
    _off=scenario=="open_sky_off"
    _build_geometry()
    var player: Node3D=get_parent().get_node("Player")
    player.global_position=_focus+Vector3(0,19,13)
    player.get_node("Camera3D").look_at(_focus,Vector3.UP)
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    control.set_process(false)
    control.set_process_unhandled_input(false)
    _start_us=Time.get_ticks_usec()
    _last_frame_us=_start_us
    print("DFL32_SCENARIO_START name=",scenario," strokes=",_strokes.size(),
        " radius=",BRUSH_RADIUS," gpu=",RenderingServer.get_video_adapter_name())

func _fail(reason: String) -> void:
    if _stopped:return
    push_error("DFL32_FAIL "+scenario+" "+reason)
    _finish(1)

func _brush(point: Vector3) -> bool:
    if not runtime.world.can_edit_sphere(point,BRUSH_RADIUS):
        return false
    var before:=int(runtime.last_revision)
    # Exactly the same normal player controller as the interactive game.
    control.call("_do_edit",point,false)
    var after:=int(runtime.last_revision)
    var result:=String(control.get("last_edit_result"))
    if result=="deferred" and after==before:
        return false
    _attempted+=1
    _brush_outcomes.append({
        "point":point,"result":result,
        "before_revision":before,"after_revision":after})
    if result=="accepted" and after==before+1:
        _accepted+=1
        print("DFL32_BRUSH_ACCEPTED scenario=",scenario,
            " rev=",after," at=",point)
        return true
    if result=="no_effect" and after==before:
        # The C++ VoxelTools adapter scanned the complete 1.5m brush and
        # proved no SDF/material voxel changes. It is an idempotent stroke,
        # never a fabricated accepted revision or a reason to skip the
        # remaining physically authored strokes.
        _idempotent+=1
        print("DFL32_BRUSH_NO_EFFECT scenario=",scenario,
            " revision=",after," at=",point)
        return true
    _rejected+=1
    _fail("normal gameplay brush rejected or revision invariant failed "+
        " result="+result+" before="+str(before)+" after="+str(after)+
        " at="+str(point)+" status="+str(status.text))
    return true

# Observational camera positions only. No alteration to the authored 1.5m
# brushes, SDF geometry, hydraulic path, or receiver ownership. Evidence
# from within a verified air corridor avoids terrain occluding the surface.
func _camera_view(tag: String) -> void:
    var player: Node3D=get_parent().get_node("Player")
    var camera: Camera3D=player.get_node("Camera3D")
    camera.fov=105.0 # wider proof frame, no runtime or fixture modification
    if tag=="receiver" and bool(_last_route.get("certified",false)):
        var center: Vector3=_last_route["receiver_center"]
        var surface:=float(_last_route.get("receiver_head_m",center.y+0.6))
        player.global_position=Vector3(center.x,surface+1.05,center.z+0.25)
        camera.look_at(Vector3(center.x,surface-0.20,center.z),Vector3.UP)
        return
    if tag=="flow" and _last_route.has("points"):
        var points: PackedVector3Array=_last_route["points"]
        var visible: PackedVector3Array=_last_route.get("visual_points",PackedVector3Array())
        if points.size()>4 and visible.size()==points.size():
            var mid:=clampi(int(points.size()/2),2,points.size()-3)
            player.global_position=visible[mid]+Vector3(0,0.95,0.8)
            camera.look_at(visible[mid+2]-Vector3(0,0.20,0),Vector3.UP)
            return
    player.global_position=_focus+Vector3(0,19,13)
    camera.look_at(_focus,Vector3.UP)

func _capture_from_view(tag: String) -> void:
    if _capture_view!=tag:
        _camera_view(tag)
        _capture_view=tag
        _capture_ready_frame=_frame_index+3
    elif _frame_index>=_capture_ready_frame:
        _capture(tag)
        _capture_view=""

func _capture(tag: String) -> void:
    var capture_started:=Time.get_ticks_usec()
    var path:=OS.get_environment("DFL32_SCREENSHOT_ROOT").path_join(
        "dfl32_"+scenario+"_"+tag+".png")
    if get_viewport().get_texture().get_image().save_png(path)!=OK:
        _fail("screenshot failed "+path)
        return
    _screenshots.append(path)
    _screenshot_count+=1
    var ms:=float(Time.get_ticks_usec()-capture_started)/1000.0
    _capture_ms.append(ms)
    print("DFL32_SCREENSHOT_PASS ",path," sync_capture_ms=",ms)

func _process(_delta: float) -> void:
    if _stopped:return
    _frame_index+=1
    var now:=Time.get_ticks_usec()
    var elapsed:=float(now-_start_us)/1000000.0
    var due:=2.5+0.36*float(_index)
    if scenario=="widen" and _index>=_widen_boundary_index:
        due=maxf(due,12.0+0.6*float(_index-_widen_boundary_index))
    if _index<_strokes.size() and elapsed>=due:
        if _brush(_strokes[_index]):
            if _stopped:return
            _index+=1
        elif elapsed>24.0:
            _fail("LOD0 unavailable to real player brush "+str(_index))
            return
    if elapsed>=12.0 and elapsed<=46.0:
        _frames_ms.append(float(now-_last_frame_us)/1000.0)
    _last_frame_us=now
    var snapshot: Dictionary={}
    var routes: Array=[]
    if not _off:
        snapshot=runtime.session.dfl3_snapshot()
        _last_snapshot=snapshot
        if not bool(snapshot.get("ledger_exact",false)):
            _fail("exact integer mass ledger violated")
            return
        routes=snapshot.get("routes",[])
        var timings: Dictionary=runtime.last_dfl3_step
        if not timings.is_empty():
            _solver_ms.append(float(timings.get("solver_ms",0.0)))
    if scenario=="barrier" and not routes.is_empty():
        _fail("hydraulic route crosses incomplete solid barrier")
        return
    if not routes.is_empty():
        _route_seen=true
        var route: Dictionary=routes[0]
        _last_route=route
        _flow_litres=maxi(_flow_litres,int(route.get("admitted_litres",0)))
        _receiver_litres=maxi(_receiver_litres,int(route.get("receiver_volume_litres",0)))
        _max_inflight=maxi(_max_inflight,int(route.get("volume_litres",0)))
        if int(route.get("admitted_litres",0))>0 and _first_transfer_ms<0:
            var accept_usec:=int(snapshot.get("accepted_usec",0))
            if accept_usec>0:
                _first_transfer_ms=float(now-accept_usec)/1000.0
        if elapsed>=12.0 and elapsed<=46.0:
            var admitted:=int(route.get("admitted_litres",0))
            if _admitted_at_start<0:
                _admitted_at_start=admitted
            _admitted_at_end=admitted
            if int(route.get("volume_litres",0))>0:
                _active_frames+=1
        if scenario=="drain":
            if not _gate_closed and _receiver_litres>0 and _max_inflight>0:
                if not runtime.session.dfl3_set_gate(String(route["owner"]),false):
                    _fail("cannot close flow gate")
                    return
                _gate_closed=true
                _closed_at_us=now
                print("DFL32_GATE_CLOSED admitted=",_flow_litres,
                    " receiver=",_receiver_litres," inflight=",_max_inflight)
            if _gate_closed:
                var wet: Array=route.get("wet",[])
                if not wet.is_empty() and float(wet[0])<0.00001 and int(route.get("volume_litres",0))>0:
                    _upstream_dry=true
        _portal_sill=float(route.get("portal_sill_m",0))
        if bool(route.get("certified",false)):
            var receiver: Vector3=route["receiver_center"]
            var horizontal_delta:=Vector2(receiver.x-_excavated_pit_center.x,
                receiver.z-_excavated_pit_center.z)
            _receiver_horizontal_error_m=horizontal_delta.length()
            _receiver_certified_bottom_m=float(route.get("certificate_bottom_m",1.0e9))
        var points: PackedVector3Array=route["points"]
        for point in points:
            _min_route_y=minf(_min_route_y,point.y)
            var lateral:=Vector3(-_direction.z,0,_direction.x)
            _max_turn_m=maxf(_max_turn_m,
                absf((point-_focus).dot(lateral)))
        if scenario=="widen":
            if _index<=_widen_boundary_index and _area_before<0:
                _area_before=float(route.get("portal_area_m2",0))
            if _index>=_strokes.size() and _area_before>=0:
                _area_after=float(route.get("portal_area_m2",0))
    # Keep screenshot readback/PNG encode *outside* the 12..46s
    # performance window. Report capture duration separately, so apparent
    # 600-700ms frame spikes cannot be mistaken for hydraulic runtime cost.
    var paired:=scenario in ["open_sky","open_sky_off"]
    if paired:
        if elapsed>46.3 and _screenshot_count==0:
            _capture_from_view("flow")
        if elapsed>47.0 and _screenshot_count==1:
            _capture_from_view("result")
        if _receiver_litres>0 and elapsed>47.6 and _screenshot_count==2:
            _capture_from_view("receiver")
        if elapsed>49.0:
            _finish(0)
    else:
        if elapsed>26.0 and _screenshot_count==0:
            _capture_from_view("flow")
        if elapsed>28.0 and _screenshot_count==1:
            _capture_from_view("result")
        if _receiver_litres>0 and elapsed>29.0 and _screenshot_count==2:
            _capture_from_view("receiver")
        if elapsed>31.0:
            _finish(0)

func _p95(values: Array[float]) -> float:
    if values.is_empty():return -1.0
    var sorted:=values.duplicate()
    sorted.sort()
    return sorted[mini(sorted.size()-1,ceili(0.95*sorted.size())-1)]

func _finish(code: int) -> void:
    if _stopped:return
    _stopped=true
    var render: Dictionary=runtime.dynamic_layer.get_report() if runtime.dynamic_layer!=null else {}
    if not _off:_first_visual_ms=float(render.get("edit_to_first_surface_ms",-1.0))
    var fields={
        "scenario":scenario,"status":"PASS" if code==0 else "FAIL",
        "radius_m":BRUSH_RADIUS,"planned_strokes":_strokes.size(),
        "controller_accepted":_accepted,"controller_no_effect":_idempotent,
        "controller_attempted":_attempted,"controller_rejected":_rejected,
        "brush_outcomes":_brush_outcomes,"capture_ms":_capture_ms,
        "route_seen":_route_seen,
        "admitted_litres":_flow_litres,"receiver_litres":_receiver_litres,
        "inflight_peak_litres":_max_inflight,"min_route_y":_min_route_y,
        "turn_extent_m":_max_turn_m,
        "excavated_pit_center":_excavated_pit_center,
        "receiver_horizontal_error_m":_receiver_horizontal_error_m,
        "receiver_certified_bottom_m":_receiver_certified_bottom_m,
        "portal_area_before":_area_before,
        "portal_area_after":_area_after,"portal_sill_m":_portal_sill,
        "screenshots":_screenshots,"dynamic_render":render,
        "native_snapshot":_last_snapshot,
        "first_transfer_ms":_first_transfer_ms,"first_visual_ms":_first_visual_ms,
        "gate_closed":_gate_closed,"upstream_dry":_upstream_dry,
        "frames_ms":_frames_ms,"solver_p95_ms":_p95(_solver_ms),
        "active_frames":_active_frames,
        "window_admitted_litres":maxi(0,_admitted_at_end-_admitted_at_start) if _admitted_at_start>=0 else 0,
        "gpu":RenderingServer.get_video_adapter_name(),
        "renderer":RenderingServer.get_current_rendering_method()
    }
    if code==0 and (_attempted!=_strokes.size() or
            _accepted+_idempotent!=_attempted or _rejected!=0 or
            _screenshot_count<2):
        code=10
    if code==0 and scenario=="barrier" and (_route_seen or _flow_litres!=0):
        code=11
    if code==0 and scenario not in ["barrier","open_sky_off"]:
        if not _route_seen or _flow_litres<=0 or _max_inflight<=0 or \
                int(render.get("published_surfaces",0))<=0:
            code=12
    if code==0 and scenario=="curve" and _max_turn_m<1.5:
        code=13
    if code==0 and scenario=="drop" and _min_route_y>float(cfg["lake_head_m"])-2.5:
        code=14
    if code==0 and scenario=="widen" and (
            _area_before<=0 or _area_after<=_area_before):
        code=15
    if code==0 and scenario in ["short","curve","drop","north","south","open_sky","drain"] \
            and _receiver_litres<=0:
        code=16
    if code==0 and scenario=="drain" and (not _gate_closed or not _upstream_dry or _receiver_litres<=0):
        code=17
    if code==0 and scenario=="open_sky" and (
            _first_transfer_ms<=0 or _first_transfer_ms>250 or
            _first_visual_ms<=0 or _first_visual_ms>500 or
            _receiver_litres<=0 or
            float(render.get("publication_p95_ms",99))>2 or
            _p95(_solver_ms)>2 or _active_frames<1000):
        code=18
    if code==0 and scenario in ["open_sky","open_sky_off"] and _frames_ms.size()<1000:
        code=19
    if code==0 and scenario=="open_sky_off" and _route_seen:
        code=20
    if code==0 and _receiver_litres>0 and int(render.get("receiver_publications",0))<=0:
        code=21 # Native capacity alone is not visual proof.
    # The solver must reach the independently sculpted downstream depression,
    # not merely declare an incidental inlet notch as the receiver. The
    # tolerance measures the brush footprint, not an expected solver node.
    if code==0 and scenario in [
            "short","curve","drop","north","south","widen",
            "open_sky","drain"] and _receiver_litres>0:
        if _receiver_horizontal_error_m>BRUSH_RADIUS+0.25:
            code=22
        if scenario=="drop" and _receiver_certified_bottom_m>float(cfg["lake_head_m"])-3.5:
            code=23
    fields["status"]="PASS" if code==0 else "FAIL"
    var file=FileAccess.open(OS.get_environment("DFL32_JSON"),FileAccess.WRITE)
    if file!=null:
        file.store_string(JSON.stringify(fields,"  "))
        file.close()
    if code==0:
        print("DFL32_SCENARIO_PASS ",JSON.stringify(fields))
    else:
        push_error("DFL32_SCENARIO_GATE_FAIL "+JSON.stringify(fields))
    get_tree().quit(code)
