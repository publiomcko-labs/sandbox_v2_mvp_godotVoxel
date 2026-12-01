extends SceneTree
# RPL2 physical integration gate. Only Godot's normal edit controller and
# authoritative revisioned Voxel Tools SDF; no injected routes or receivers.
var runtime:Node
var player:Node3D
var controller:Node
var baseline:int=0
var report:Dictionary={
    "schema":"rpl2_real_gpu_1","status":"FAIL","reason":"unfinished",
    "edits":[],"ledger_checks":0,"emission_seen":false,
    "basin_seen":false,"spill_seen":false,"caves":[],
    "unknown_seen":false,"resume_without_edit":false,"F9":false}
func _initialize()->void:
    call_deferred("_run")
func _move(where:Vector3,frames:int=18)->void:
    player.global_position=where
    for i in range(frames):
        await process_frame
func _snap()->Dictionary:
    var data:Dictionary=runtime.session.rpl2_snapshot()
    report["ledger_checks"]=int(report["ledger_checks"])+1
    if not bool(data.get("ledger_exact",false)):
        report["reason"]="RPL2_LEDGER_NOT_EXACT"
    return data
func _probe(p:Vector3)->Dictionary:
    var sample:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,p)
    if not bool(sample.get("known",false)):
        return {}
    return sample
func _edit(p:Vector3,i:int)->bool:
    await _move(p+Vector3(0,11,7),12)
    var until:int=Time.get_ticks_msec()+20000
    while Time.get_ticks_msec()<until:
        if runtime.world.can_edit_sphere(p,1.5):
            var original:int=runtime.last_revision
            controller.call("_do_edit",p,false)
            var result:String=String(controller.get("last_edit_result"))
            if result=="accepted" and runtime.last_revision==original+1:
                report["edits"].append({"n":i,"p":p,"revision":runtime.last_revision})
                return true
            if result=="no_effect":
                report["edits"].append({"n":i,"p":p,"result":"no_effect"})
                return true
            if result!="deferred":
                report["reason"]="EDIT_"+str(i)+"_"+result
                return false
        await create_timer(0.16).timeout
    report["reason"]="EDIT_"+str(i)+"_TIMEOUT"
    return false
func _inspect(s:Dictionary)->void:
    if int(s.get("parcel_litres",0))>0:
        report["emission_seen"]=true
    if s.get("basins",[]).size()>0:
        report["basin_seen"]=true
    for b in s.get("basins",[]):
        if int(b.get("outlet_count",0))>0 and float(
                b.get("head_m",-1))>=float(b.get("spill_m",1e9)):
            report["spill_seen"]=true
    for p in s.get("parcels",[]):
        if String(p.get("phase",""))=="UNKNOWN":
            report["unknown_seen"]=true
func _finish(reason:String,code:int)->void:
    var snap:Dictionary={}
    if runtime!=null and runtime.session!=null and runtime.running:
        snap=_snap()
        report["final"]={
            "revision":runtime.last_revision,
            "source_litres":snap.get("primary_litres",0),
            "reservoir_litres":snap.get("reservoir_litres",0),
            "parcel_litres":snap.get("parcel_litres",0),
            "basin_count":snap.get("basins",[]).size(),
            "ledger_exact":snap.get("ledger_exact",false),
            "shore_openings_seen":snap.get("shore_openings_seen",0),
            "basins":snap.get("basins",[]),
            "parcels":snap.get("parcels",[]).slice(0,16)
        }
        var path:String=runtime.export_rpl2_diagnostics()
        report["F9"]=not path.is_empty() and FileAccess.file_exists(path)
    report["status"]="PASS" if code==0 else "FAIL"
    report["reason"]=reason
    report["gpu"]=RenderingServer.get_video_adapter_name()
    report["renderer"]=RenderingServer.get_current_rendering_method()
    var dest:String=OS.get_environment("RPL2_GPU_JSON")
    if not dest.is_empty():
        var f:=FileAccess.open(dest,FileAccess.WRITE)
        if f!=null:
            f.store_string(JSON.stringify(report,"  "))
            f.close()
    if code==0:
        print("RPL2_REAL_GPU_PASS basins=",report["final"].get("basin_count",0))
    else:
        push_error("RPL2_REAL_GPU_FAIL reason="+reason)
    quit(code)
func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("GPU_DESKTOP_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        _finish("SCENE_MISSING",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("RPL2_RUNTIME_NOT_READY",4)
        return
    player=runtime.world.get_node("Player")
    controller=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    baseline=int(_snap().get("primary_litres",0))
    if baseline<=0:
        _finish("NO_INITIAL_LAKE",5)
        return
    # Physical excavation traverses the entire SDF rock rim: adjacent 1.5m
    # sphere brushes overlap 1m along an actual lake shoreline, with no
    # artificial receivers, vector fields, points or fluid injections.
    var edits:Array[Vector3]=[]
    for n in range(20):
        var x:float=108.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for n in range(13):
        var x:float=109.0+float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for p in [Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
            Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5)]:
        edits.append(p)
    # A shallow excavated depression at the end is a *real edit*, not a
    # seeded RPL recipient. Geometric certification decides whether it
    # deserves reservoir ownership.
    for p in [Vector3(121,1.6,27),Vector3(122,1.3,27),
            Vector3(123,1.3,27),Vector3(124,1.6,27),
            Vector3(123,0.3,27),Vector3(123,0.3,28)]:
        edits.append(p)
    print("RPL2_GPU_BEGIN edits=",edits.size())
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            _finish(String(report["reason"]),10)
            return
        if not bool(_snap().get("ledger_exact",false)):
            _finish("LEDGER_AFTER_EDIT",11)
            return
    baseline=runtime.last_revision
    await _move(Vector3(107,18,35),120)
    var deadline:int=Time.get_ticks_msec()+45000
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("LEDGER_AFTER_FLOW",12)
            return
        _inspect(s)
        if bool(report["emission_seen"]) and bool(report["basin_seen"]):
            break
        await create_timer(0.35).timeout
    if not bool(report["emission_seen"]):
        _finish("NO_REAL_SHORE_EMISSION",13)
        return
    # UNKNOWN by real camera/terrain streaming displacement, never a fake SDF.
    await _move(Vector3(570,30,570),120)
    var unknown_time:int=Time.get_ticks_msec()+10000
    while Time.get_ticks_msec()<unknown_time:
        _inspect(_snap())
        if bool(report["unknown_seen"]):
            break
        await create_timer(0.3).timeout
    await _move(Vector3(107,18,35),120)
    var resume_before:int=runtime.last_revision
    var resume_time:int=Time.get_ticks_msec()+15000
    while Time.get_ticks_msec()<resume_time:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("LEDGER_AFTER_UNKNOWN",14)
            return
        if resume_before!=runtime.last_revision:
            _finish("UNKNOWN_RESUME_REQUIRES_EDIT",15)
            return
        var active:bool=false
        for p in s.get("parcels",[]):
            if String(p.get("phase",""))=="ACTIVE":
                active=true
        if active and bool(report["unknown_seen"]):
            report["resume_without_edit"]=true
            break
        await create_timer(0.3).timeout
    # Isolated dry karst: no actual RPL parcel or reservoir may enter the
    # pre-existing sealed deep cave solely because X/Z coordinates match.
    var cave:Vector3=Vector3(112,-80,48)
    await _move(cave+Vector3(0,6,0),100)
    var air:Dictionary=_probe(cave)
    var dry:bool=true
    for p in _snap().get("parcels",[]):
        if Vector3(p.get("position",Vector3.ZERO)).distance_to(cave)<12:
            dry=false
    for b in _snap().get("basins",[]):
        if Vector3(b.get("center",Vector3.ZERO)).distance_to(cave)<12:
            dry=false
    report["caves"].append({"location":cave,"air_known":not air.is_empty(),
                           "dry":dry})
    if not dry:
        _finish("DRY_CAVE_WET",16)
        return
    if not bool(report["basin_seen"]):
        _finish("NO_CERTIFIED_RECEIVING_BASIN",17)
        return
    if not bool(report["spill_seen"]):
        _finish("NO_AUTONOMOUS_OVERFLOW",18)
        return
    if not bool(report["unknown_seen"]) or not bool(report["resume_without_edit"]):
        _finish("UNKNOWN_RESUME_NOT_PROVEN",19)
        return
    _finish("RPL2_FOCAL_REAL_GPU",0)
