extends SceneTree
# Physical T5.b — SDF and normal brush only; never seed a fluid owner/route.
var runtime:Node
var player:Node3D
var ctl:Node
var start_revision:int=0
var wet_max:float=0.0
var states:Dictionary={}
var report:Dictionary={"schema":"dfl4r_t5b_gpu_1","status":"FAIL",
    "reason":"unfinished","edits":[],"states":[],"caves":[],"ledger_checks":0,
    "sdf_checks":0,"solid_wet":0,"unknown_seen":false,
    "resume_without_edit":false,"max_wet_reach_m":0.0,
    "max_dry_route_reach_m":0.0,"cave_isolated":false}
const CAVES=[Vector3(112,-80,48),Vector3(144,-80,48),Vector3(112,-80,80)]
func _initialize()->void:
    call_deferred("_run")
func _probe(p:Vector3)->Dictionary:
    var q:Dictionary=runtime.session.dfl4_sdf_probe(runtime.world,p)
    report["sdf_checks"]=int(report["sdf_checks"])+1
    if not bool(q.get("known",false)) or int(q.get("revision",-1))!=runtime.last_revision:return {}
    return q
func _snap()->Dictionary:
    var q:Dictionary=runtime.session.dfl3_snapshot()
    report["ledger_checks"]=int(report["ledger_checks"])+1
    return q
func _inspect(q:Dictionary)->void:
    if not bool(q.get("ledger_exact",false)):
        report["reason"]="LEDGER_NOT_EXACT"
        return
    for r in q.get("routes",[]):
        var id:String=String(r.get("id",""))
        var st:String=String(r.get("certificate_state",""))
        if states.get(id,"")!=st:
            states[id]=st
            if report["states"].size()<140:report["states"].append(
                {"id":id,"state":st,"revision":runtime.last_revision,
                "admitted":q.get("total_admitted",0)})
        if bool(r.get("unknown",false)) or st.find("unknown")>=0:
            report["unknown_seen"]=true
        var pts:PackedVector3Array=r.get("points",PackedVector3Array())
        var spans:PackedVector2Array=r.get("wet_spans",PackedVector2Array())
        var wet:Array=r.get("wet",[])
        for p in pts:report["max_dry_route_reach_m"]=maxf(
            float(report["max_dry_route_reach_m"]),p.x-90.0)
        for i in range(mini(pts.size()-1,mini(spans.size(),wet.size()))):
            var span:Vector2=spans[i]
            if float(wet[i])<=0.001 or span.y-span.x<0.0001:continue
            var m:Vector3=pts[i].lerp(pts[i+1],(span.x+span.y)*0.5)
            var end:Vector3=pts[i].lerp(pts[i+1],span.y)
            wet_max=maxf(wet_max,maxf(m.x-90.0,end.x-90.0))
            if i%8==0:
                var sdf:Dictionary=_probe(m)
                if not sdf.is_empty() and float(sdf.get("sdf",0))<=0.16:
                    report["solid_wet"]=int(report["solid_wet"])+1
    report["max_wet_reach_m"]=wet_max
func _move(p:Vector3,frames:int=22)->void:
    player.global_position=p
    for _i in range(frames):await process_frame
func _edit(p:Vector3,index:int)->bool:
    await _move(p+Vector3(0,12,8),12)
    var until:int=Time.get_ticks_msec()+35000
    while Time.get_ticks_msec()<until:
        if runtime.world.can_edit_sphere(p,1.5):
            var old:int=runtime.last_revision
            ctl.call("_do_edit",p,false)
            var st:String=String(ctl.get("last_edit_result"))
            if st=="accepted" and runtime.last_revision==old+1:
                report["edits"].append({"i":index,"point":p,"result":st,
                    "revision":runtime.last_revision})
                return true
            if st=="no_effect" and runtime.last_revision==old:
                report["edits"].append({"i":index,"point":p,"result":st,
                    "revision":runtime.last_revision})
                return true
            if st!="deferred":
                report["edits"].append({"i":index,"point":p,"result":st})
                return false
        await create_timer(0.15).timeout
    return false
func _cave(p:Vector3)->Dictionary:
    await _move(p+Vector3(0,6,0),120)
    var air:Dictionary=_probe(p)
    if air.is_empty() or float(air.get("sdf",0))<=0.6:
        return {"center":p,"reason":"NOT_KNOWN_CAVE_AIR","sdf":air.get("sdf","UNKNOWN")}
    var walls:int=0
    var least_solid:float=-1e4
    for axis in [Vector3.RIGHT,Vector3.LEFT,Vector3.UP,Vector3.DOWN,
            Vector3.FORWARD,Vector3.BACK]:
        var q:Dictionary=_probe(p+axis*11.0)
        if q.is_empty():return {"center":p,"reason":"UNKNOWN_ROCK_SHELL","walls":walls}
        if float(q["sdf"])>0.16:return {
            "center":p,"reason":"OPEN_SHELL","at":p+axis*11,"sdf":q["sdf"]}
        least_solid=maxf(least_solid,float(q["sdf"]))
        walls+=1
    var near:int=0
    var snap:Dictionary=_snap()
    for r in snap.get("routes",[]):
        var pts:PackedVector3Array=r.get("points",PackedVector3Array())
        var spans:PackedVector2Array=r.get("wet_spans",PackedVector2Array())
        var wet:Array=r.get("wet",[])
        for i in range(mini(pts.size()-1,mini(spans.size(),wet.size()))):
            if float(wet[i])<=0.001 or spans[i].y-spans[i].x<=0:continue
            var mid:Vector3=pts[i].lerp(pts[i+1],(spans[i].x+spans[i].y)*0.5)
            if mid.distance_to(p)<11:near+=1
    return {"center":p,"reason":"ISOLATED_DRY_KARST" if near==0 else "WET_CAVE",
        "air_sdf":air["sdf"],"max_wall_sdf":least_solid,"walls":walls,
        "wet_near":near,"revision":runtime.last_revision}
func _done(reason:String,code:int)->void:
    report["status"]="PASS" if code==0 else "FAIL"
    report["reason"]=reason
    report["gpu"]=RenderingServer.get_video_adapter_name()
    report["renderer"]=RenderingServer.get_current_rendering_method()
    if runtime!=null and runtime.session!=null:
        var s:Dictionary=_snap()
        report["final"]={"revision":s.get("current_revision",-1),
            "ledger_exact":s.get("ledger_exact",false),
            "total_admitted":s.get("total_admitted",0),
            "total_delivered":s.get("total_delivered",0),
            "pending_openings":s.get("pending_openings",0)}
        var f9:String=runtime.export_dfl4_diagnostics()
        report["f9_exists"]=not f9.is_empty() and FileAccess.file_exists(f9)
    var path:String=OS.get_environment("DFL4R_T5B_JSON")
    if not path.is_empty():
        var f:=FileAccess.open(path,FileAccess.WRITE)
        if f!=null:
            f.store_string(JSON.stringify(report,"  "))
            f.close()
    if code==0:print("DFL4R_T5B_GPU_PASS reach=",wet_max)
    else:push_error("DFL4R_T5B_GPU_FAIL "+reason)
    quit(code)
func _run()->void:
    if DisplayServer.get_name()=="headless" or OS.get_environment("DFL4_DOMAIN_MODE")!="1":
        _done("GPU_DOMAIN_REQUIRED",2);return
    DisplayServer.window_set_size(Vector2i(1920,1080))
    root.size=Vector2i(1920,1080)
    var sc:PackedScene=load("res://scenes/v3_dfl_flow_main.tscn")
    if sc==null:_done("NO_SCENE",3);return
    runtime=sc.instantiate()
    root.add_child(runtime)
    if not runtime.running or runtime.world==null:_done("NO_RUNTIME",4);return
    player=runtime.world.get_node("Player")
    ctl=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    ctl.set_process(false)
    ctl.set_process_unhandled_input(false)
    var edits:Array[Vector3]=[]
    # Each 1.5m radius brush overlaps the next at 1.0m, eliminating
    # SDF-solid scallops between the older 2m centers (measured at
    # x=105.75,y=2.25: SDF=-0.045 despite an air tip at x=105).
    # This is an ordinary player excavation, not a solver waypoint.
    for i in range(61):
        var x:float=151.0-1.0*float(i)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27.0))
    for rim in [Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
            Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5)]:
        edits.append(rim)
    print("DFL4R_T5B_BEGIN edit_count=",edits.size())
    for i in range(edits.size()):
        if not await _edit(edits[i],i):_done("EDIT_"+str(i)+"_REJECTED",10);return
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):_done("EDIT_LEDGER",11);return
        if i%10==0:print("DFL4R_T5B_EDIT ",i," revision=",runtime.last_revision)
    start_revision=runtime.last_revision
    report["opened_revision"]=start_revision
    var timer:int=Time.get_ticks_msec()+35000
    var first:Dictionary={}
    while Time.get_ticks_msec()<timer:
        first=_snap()
        _inspect(first)
        if int(first.get("total_admitted",0))>100 and wet_max>0.5:break
        await create_timer(0.3).timeout
    report["wet_before_unknown"]=wet_max
    report["admitted_before_unknown"]=first.get("total_admitted",0)
    print("DFL4R_T5B_FIRST wet=",wet_max," admitted=",first.get("total_admitted",0))
    # Natural UNKNOWN via VoxelLodTerrain eviction, never fake SDF.
    await _move(Vector3(570,30,570),150)
    report["unloaded_sample_known"]=not _probe(Vector3(105,2.4,27)).is_empty()
    timer=Time.get_ticks_msec()+16000
    while Time.get_ticks_msec()<timer:
        _inspect(_snap())
        if bool(report["unknown_seen"]):break
        await create_timer(0.3).timeout
    report["unknown_revision"]=runtime.last_revision
    print("DFL4R_T5B_UNKNOWN ",report["unknown_seen"],
        " unloaded_sample_known=",report["unloaded_sample_known"])
    # Return only world interest, never create new stroke.
    await _move(Vector3(105,18,35),130)
    timer=Time.get_ticks_msec()+100000
    while Time.get_ticks_msec()<timer:
        var s:Dictionary=_snap()
        _inspect(s)
        if runtime.last_revision!=start_revision:
            _done("NEW_EDIT_WHILE_RESUMING",20);return
        if int(report["solid_wet"])>0:_done("SDF_WET_SOLID",21);return
        if bool(report["unknown_seen"]) and wet_max>float(report["wet_before_unknown"])+0.5:
            report["resume_without_edit"]=true
        if wet_max>47.0 and bool(report["resume_without_edit"]):break
        await create_timer(0.35).timeout
    report["wet_after_unknown"]=wet_max
    var flow:Dictionary=_snap()
    report["admitted"]=flow.get("total_admitted",0)
    report["delivered"]=flow.get("total_delivered",0)
    report["stop_routes"]=[]
    for r in flow.get("routes",[]):
        report["stop_routes"].append({"id":r.get("id"),
            "certificate_state":r.get("certificate_state"),"unknown":r.get("unknown"),
            "source_head":r.get("source_head_m"),"receiver_head":r.get("receiver_head_m"),
            "sill":r.get("portal_sill_m"),"portal_open":r.get("portal_open"),
            "admitted":r.get("admitted_litres"),"delivered":r.get("delivered_litres"),
            "volume":r.get("volume_litres"),"certified":r.get("certified")})
    # A 61m edited corridor must be independently audited before attributing
    # a short wet reach to a physical obstruction or a solver horizon.
    report["terrain_profile"]=[]
    for n in range(22):
        var xx:float=105.0+2.0*float(n)
        var grade:float=4.15-0.039*(xx-90.0)
        var p:Vector3=Vector3(xx,grade-0.75,27.0)
        var air:Dictionary=_probe(p)
        var below:Dictionary=_probe(p-Vector3(0,0.75,0))
        var between:Dictionary=_probe(p+Vector3(1.0,-0.039,0))
        report["terrain_profile"].append({
            "x":xx,"p":p,"air":air.get("sdf","UNKNOWN"),
            "below":below.get("sdf","UNKNOWN"),
            "between":between.get("sdf","UNKNOWN"),
            "known":not air.is_empty() and not below.is_empty() and not between.is_empty()})
    report["route_tip_probes"]=[]
    for r in flow.get("routes",[]):
        var points:PackedVector3Array=r.get("points",PackedVector3Array())
        if points.is_empty():continue
        var tip:Vector3=points[points.size()-1]
        var tail:Array=[]
        for i in range(maxi(0,points.size()-10),points.size()):
            tail.append(points[i])
        report["route_tip_probes"].append({"route":r.get("id"),
            "point_count":points.size(),"tip":tip,"tail":tail})
        for offset in [Vector3.ZERO,Vector3(0,-0.75,0),
                Vector3(0.75,0,0),Vector3(0.75,-0.75,0),
                Vector3(0,-1.5,0),Vector3(-0.75,0,0),
                Vector3(0,0,0.75),Vector3(0,0,-0.75)]:
            var q:Dictionary=_probe(tip+offset)
            report["route_tip_probes"].append({"offset":offset,
                "p":tip+offset,"sdf":q.get("sdf","UNKNOWN")})
    report["stop_reason"]="GEOMETRIC_RECEIVER_OR_HEAD" if flow.get("basins",[]).size()>0 else "NO_CERTIFIED_RECEIVER_OR_UNKNOWN"
    var proved:int=0
    for c in CAVES:
        var cave:Dictionary=await _cave(c)
        report["caves"].append(cave)
        if cave.get("reason")=="ISOLATED_DRY_KARST":proved+=1
        if proved>=2:break
    report["cave_isolated"]=proved>=1
    report["caves_proved"]=proved
    if not bool(report["cave_isolated"]):_done("CAVE_NOT_PROVED",30)
    elif not bool(report["unknown_seen"]):_done("UNKNOWN_NOT_OBSERVED",31)
    elif not bool(report["resume_without_edit"]):_done("UNKNOWN_NOT_RESUMED",32)
    elif wet_max<=47.0:_done("WET_REACH_BELOW_47",33)
    elif int(report["solid_wet"])>0:_done("SDF_SOLID_WET",34)
    else:_done("PHYSICAL_T5B_R2_R3_PASS",0)
