extends SceneTree
# T5 R2/R3 physical SDF GPU: real normal edits, no route/receiver injection.
# Never register hydraulic owners or supply fluid solver waypoints.
var edits:Array[Vector3]=[]
var log:Array[Dictionary]=[]
var snap:Dictionary={}
var accepted:=0
var no_effect:=0
var premature:=0
var b_owner:=""
var c_owner:=""
var b_litres:=0
var c_litres:=0
var c_capacity:=0
var spill_delivered:=0
var images:Array[String]=[]
var opened_us:=0
var mode:String=""
var t5_flat:int=0
var t5_drops:int=0
var t5_suspended:int=0
var t5_sdf_checks:int=0
var t5_unknown:int=0
var t5_wet_outward:float=0.0
var t5_pool:int=0
var t5_stop:String=""
var t5_violations:Array[Dictionary]=[]
func _t5_probe(p:Vector3)->Dictionary:
    var q:Dictionary=runtime_ref.session.dfl4_sdf_probe(runtime_ref.world,p)
    if bool(q.get("known",false)) and int(q.get("revision",-1))==runtime_ref.last_revision:
        return q
    return {}
var runtime_ref:Node
func _t5_inspect(centre_x:float,centre_z:float,radius:float,head:float)->bool:
    snap=runtime_ref.session.dfl3_snapshot()
    if not bool(snap.get("ledger_exact",false)):return false
    for route in snap.get("routes",[]):
        var points:PackedVector3Array=route.get("points",PackedVector3Array())
        var wet:Array=route.get("wet",[])
        var spans:PackedVector2Array=route.get("wet_spans",PackedVector2Array())
        if points.size()<2:continue
        if spans.size()!=wet.size():
            t5_violations.append({"route":route.get("id",""),"reason":"invalid_wet_span_count"})
            t5_suspended+=1
            continue
        for i in range(mini(wet.size(),points.size()-1)):
            if float(wet[i])<=0.02:continue
            var span:Vector2=spans[i]
            if span.y-span.x<0.0001:continue
            var a:Vector3=points[i]
            var b:Vector3=points[i+1]
            # Audit the actual parcel-supported wet footprint, not a
            # potentially dry geometric midpoint of the proposed reach.
            var fraction:float=clampf((span.x+span.y)*0.5,0.0,1.0)
            var mid:Vector3=a.lerp(b,fraction)
            var sample:Dictionary=_t5_probe(mid)
            if sample.is_empty():
                t5_unknown+=1
                continue
            t5_sdf_checks+=1
            if float(sample["sdf"])<=0.16:
                t5_suspended+=1
                t5_violations.append({"reason":"wet_crosses_solid","route":route.get("id",""),
                    "index":i,"segment_start":a,"segment_end":b,"wet_span":span,
                    "midpoint_fraction":fraction,"wet_midpoint":mid,"sdf":sample["sdf"],
                    "certificate":route.get("certificate_state",""),
                    "volume":route.get("volume_litres",0)})
                continue
            t5_wet_outward=maxf(t5_wet_outward,b.x-(centre_x+radius))
            if b.y<a.y-0.18:
                t5_drops+=1
            elif absf(b.y-a.y)<=0.18 and Vector2(a.x-b.x,a.z-b.z).length()>0.2:
                var ground:Dictionary=_t5_probe(mid-Vector3(0,0.75,0))
                if ground.is_empty():
                    t5_unknown+=1
                    continue
                var pristine:bool=Vector2(mid.x-centre_x,mid.z-centre_z).length()<radius-0.5 and mid.y<head
                if float(ground["sdf"])>0.16 and not pristine:
                    t5_suspended+=1
                    t5_violations.append({"reason":"horizontal_wet_suspended","route":route.get("id",""),
                        "index":i,"wet_span":span,"midpoint_fraction":fraction,
                        "wet_midpoint":mid,"support_sdf":ground["sdf"],
                        "certificate":route.get("certificate_state","")})
                else:
                    t5_flat+=1
        if bool(route.get("certified",false)) and not bool(route.get("is_spill",false)):
            t5_pool=maxi(t5_pool,int(route.get("receiver_volume_litres",0)))
    return true

func _initialize()->void:
    call_deferred("_run")
func _end(reason:String,code:int)->void:
    var report={
        "schema":"dfl4r_t5_gpu_r2r3_1",
        "status":"PASS" if code==0 else "FAIL","reason":reason,
        "scenario":mode,"t5_flat":t5_flat,"t5_drops":t5_drops,
        "t5_suspended":t5_suspended,"t5_sdf_checks":t5_sdf_checks,
        "t5_unknown":t5_unknown,"t5_wet_outward":t5_wet_outward,
        "t5_pool":t5_pool,"t5_stop":t5_stop,"t5_violations":t5_violations,
        "accepted":accepted,"no_effect":no_effect,"planned":edits.size(),
        "edits":log,"premature_admission_litres":premature,
        "b_owner":b_owner,"c_owner":c_owner,
        "b_litres":b_litres,"c_litres":c_litres,"c_capacity_litres":c_capacity,
        "b_to_c_delivered":spill_delivered,"screenshots":images,
        "last_snapshot":snap,"gpu":RenderingServer.get_video_adapter_name(),
        "renderer":RenderingServer.get_current_rendering_method()
    }
    var path:=OS.get_environment("DFL4R_JSON")
    if not path.is_empty():
        var f:=FileAccess.open(path,FileAccess.WRITE)
        if f!=null:
            f.store_string(JSON.stringify(report,"  "))
            f.close()
    if code==0:
        print("DFL4R_T5_GPU_PASS ",JSON.stringify({
            "b":b_litres,"c":c_litres,"delivered":spill_delivered,
            "ledger":snap.get("ledger_exact",false)}))
    else:
        push_error("DFL4R_T5_GPU_FAIL "+reason)
    quit(code)
func _run()->void:
    if DisplayServer.get_name()=="headless" or OS.get_environment("DFL4_DOMAIN_MODE")!="1":
        _end("INTERACTIVE_DOMAIN_GPU_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1920,1080))
    root.size=Vector2i(1920,1080)
    var scene:PackedScene=load("res://scenes/v3_dfl_flow_main.tscn")
    if scene==null:
        _end("SCENE_LOAD_FAILED",3)
        return
    var runtime=scene.instantiate()
    root.add_child(runtime)
    runtime_ref=runtime
    if not runtime.running or runtime.world==null:
        _end("RUNTIME_NOT_RUNNING",4)
        return
    var player:Node3D=runtime.world.get_node("Player")
    var ctl:Node=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    ctl.set_process(false)
    ctl.set_process_unhandled_input(false)
    var cfg:Dictionary=runtime.fluid_config
    var cx:float=float(cfg["lake_center_x_m"])
    var cz:float=float(cfg["lake_center_z_m"])
    var rad:float=float(cfg["lake_radius_m"])
    var h:float=float(cfg["lake_head_m"])
    var place:=func(x:float,depth:float,z:float=0.0)->Vector3:
        return Vector3(cx+rad+x,h-depth,cz+z)
    mode=OS.get_environment("DFL4R_T5_SCENARIO")
    if mode!="basin" and mode!="flat":
        _end("INVALID_T5_SCENARIO",20)
        return
    if mode=="basin":
        # Independently certified B bowl from the completed R4/R5 GPU case.
        for depth in [6.4,7.7,8.9]:
            edits.append(place.call(10.0,float(depth)))
        for lateral in [-1.2,1.2]:
            edits.append(place.call(10.0,7.8,float(lateral)))
        for i in range(11):
            edits.append(place.call(9.4-0.86*float(i),6.75-0.50*float(i)))
    else:
        # Shallow, level-depth actual terrain excavation. Not a solver path.
        for i in range(11):
            edits.append(place.call(10.0-0.85*float(i),1.6))
    for rim in [[0.8,1.45],[-0.2,1.0],[-1.2,0.7]]:
        edits.append(place.call(float(rim[0]),float(rim[1])))
    print("DFL4R_GPU_AUTONOMOUS_BEGIN planned=",edits.size()," gpu=",RenderingServer.get_video_adapter_name())
    for i in range(edits.size()):
        var p:Vector3=edits[i]
        # Only stream the locally edited chunk; edits remain fixed scene
        # coordinates and never follow a solver point or discovered route.
        if player.global_position.distance_to(Vector3(p.x,h+13.0,p.z+8.0))>10.0:
            player.global_position=Vector3(p.x,h+13.0,p.z+8.0)
            for _stream in range(12):
                await process_frame
        var start:int=Time.get_ticks_msec()
        var outcome:=""
        while Time.get_ticks_msec()-start<35000:
            if runtime.world.can_edit_sphere(p,1.5):
                var rev:int=runtime.last_revision
                ctl.call("_do_edit",p,false)
                outcome=String(ctl.get("last_edit_result"))
                if outcome=="accepted" and runtime.last_revision==rev+1:
                    accepted+=1
                elif outcome=="no_effect" and runtime.last_revision==rev:
                    no_effect+=1
                elif outcome=="deferred" and runtime.last_revision==rev:
                    outcome=""
                else:
                    _end("REJECTED_EDIT_"+str(i)+"_"+outcome,5)
                    return
                if not outcome.is_empty():
                    log.append({"i":i,"center":p,"result":outcome,"revision":runtime.last_revision})
                    break
            await create_timer(0.12).timeout
        if outcome.is_empty():
            _end("EDIT_UNKNOWN_OR_RESIDENCY_TIMEOUT_"+str(i)+"_"+String(runtime.session.get_last_error()),6)
            return
        snap=runtime.session.dfl3_snapshot()
        if not bool(snap.get("ledger_exact",false)):
            _end("LEDGER_AFTER_EDIT_"+str(i),7)
            return
        if i<edits.size()-1:
            premature=maxi(premature,int(snap.get("total_admitted",0)))
        else:
            opened_us=Time.get_ticks_usec()
        if i%5==0 or i==edits.size()-1:
            print("DFL4R_GPU_CSG i=",i," revision=",runtime.last_revision,
                " premature_litres=",premature)
        await create_timer(0.18).timeout
    # No trajectory or receiver supplied. All inspected wet points come
    # from the actual Core link; physical support is queried from VoxelTool.
    var deadline:int=Time.get_ticks_msec()+120000
    var admitted:int=0
    var prior:int=Time.get_ticks_msec()
    while Time.get_ticks_msec()<deadline:
        if not _t5_inspect(cx,cz,rad,h):
            _end("LEDGER_NOT_EXACT",21)
            return
        if t5_suspended>0:
            t5_stop="solid_or_unsupported_wet_link"
            _end("SDF_SOLID_OR_HORIZONTAL_SUSPENSION",22)
            return
        admitted=maxi(admitted,int(snap.get("total_admitted",0)))
        if Time.get_ticks_msec()-prior>7000:
            print("DFL4R_T5_SCAN scenario=",mode," admitted=",admitted,
                " wet_m=",t5_wet_outward," flat=",t5_flat,
                " drops=",t5_drops," basin=",t5_pool)
            prior=Time.get_ticks_msec()
        if mode=="basin" and t5_pool>=1000 and t5_drops>0:
            break
        if mode=="flat" and admitted>0 and t5_flat>0 and Time.get_ticks_msec()>deadline-65000:
            break
        await create_timer(0.4).timeout
    t5_stop="unknown_or_budget" if t5_unknown>0 else "head_sill_volume_or_geometry_requires_specific_audit"
    if admitted==0:
        _end("NO_CAUSAL_ADMISSION",23)
        return
    if mode=="basin" and (t5_pool<1000 or t5_drops==0):
        _end("PHYSICAL_DESCENT_AND_POOL_NOT_PROVED",24)
        return
    if mode=="flat" and t5_flat==0:
        _end("SUPPORTED_LEVEL_OUTFLOW_NOT_PROVED",25)
        return
    var f9:String=runtime.export_dfl4_diagnostics()
    if f9.is_empty() or not FileAccess.file_exists(f9):
        _end("F9_EXPORT_MISSING",26)
        return
    _end("SCOPED_T5_R2_R3_SDF_PASS",0)
