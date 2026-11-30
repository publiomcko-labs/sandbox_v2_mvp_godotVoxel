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
        # A quarter-turn after the rim, with a nearby lower terminal pocket.
        for j in range(1,6):
            _strokes.append(_position(radius+3.3,head-1.8-float(j)*0.18,
                float(j)*0.85))
        for side in [-1.0,0.0,1.0]:
            _strokes.append(_position(radius+3.3,head-3.3,4.2+side))
    elif scenario=="drop":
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
    control.call("_do_edit",point,false)
    var after:=int(runtime.last_revision)
    if after<=before:
        _fail("normal gameplay brush rejected/no-effect at "+str(point)+
            " status="+str(status.text))
        return true
    _accepted+=1
    print("DFL32_BRUSH_ACCEPTED scenario=",scenario,
        " rev=",after," at=",point)
    return true

func _capture(tag: String) -> void:
    var path:=OS.get_environment("DFL32_SCREENSHOT_ROOT").path_join(
        "dfl32_"+scenario+"_"+tag+".png")
    if get_viewport().get_texture().get_image().save_png(path)!=OK:
        _fail("screenshot failed "+path)
        return
    _screenshots.append(path)
    _screenshot_count+=1
    print("DFL32_SCREENSHOT_PASS ",path)

func _process(_delta: float) -> void:
    if _stopped:return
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
    var snapshot: Dictionary=runtime.session.dfl3_snapshot()
    _last_snapshot=snapshot
    if not bool(snapshot.get("ledger_exact",false)):
        _fail("exact integer mass ledger violated")
        return
    var routes: Array=snapshot.get("routes",[])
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
        _portal_sill=float(route.get("portal_sill_m",0))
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
    if elapsed>13.0 and _screenshot_count==0:
        _capture("flow")
    if elapsed>22.0 and _screenshot_count==1:
        _capture("result")
    if elapsed>30.0:
        _finish(0)

func _finish(code: int) -> void:
    if _stopped:return
    _stopped=true
    var render: Dictionary=runtime.dynamic_layer.get_report()
    var fields={
        "scenario":scenario,"status":"PASS" if code==0 else "FAIL",
        "radius_m":BRUSH_RADIUS,"planned_strokes":_strokes.size(),
        "controller_accepted":_accepted,"route_seen":_route_seen,
        "admitted_litres":_flow_litres,"receiver_litres":_receiver_litres,
        "inflight_peak_litres":_max_inflight,"min_route_y":_min_route_y,
        "turn_extent_m":_max_turn_m,"portal_area_before":_area_before,
        "portal_area_after":_area_after,"portal_sill_m":_portal_sill,
        "screenshots":_screenshots,"dynamic_render":render,
        "native_snapshot":_last_snapshot,
        "gpu":RenderingServer.get_video_adapter_name(),
        "renderer":RenderingServer.get_current_rendering_method()
    }
    if code==0 and (_accepted!=_strokes.size() or _screenshot_count<2):
        code=10
    if code==0 and scenario=="barrier" and (_route_seen or _flow_litres!=0):
        code=11
    if code==0 and scenario!="barrier":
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
    if code==0 and scenario in ["short","curve","drop","north","south"] \
            and _receiver_litres<=0:
        code=16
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
