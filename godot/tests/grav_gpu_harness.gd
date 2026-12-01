extends SceneTree
# R4 true VoxelTool GPU: pre-excavate physical C/B before the last shore brush.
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
func _initialize()->void:
    call_deferred("_run")
func _end(reason:String,code:int)->void:
    var report={
        "schema":"dfl4r_gpu_autonomous_1",
        "status":"PASS" if code==0 else "FAIL","reason":reason,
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
        print("DFL4R_GPU_AUTONOMOUS_PASS ",JSON.stringify({
            "b":b_litres,"c":c_litres,"delivered":spill_delivered,
            "ledger":snap.get("ledger_exact",false)}))
    else:
        push_error("DFL4R_GPU_AUTONOMOUS_FAIL "+reason)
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
    # Physically independent C must be outside B's bounded 18m SDF
    # owner survey horizon. A short/deep B-C tunnel is one connected
    # owner, NOT an autonomous B->C spill (GPU 46628014024 confirmed).
    # Construct distant C and a fully solid-supported elevated spill
    # corridor before opening A; no solver waypoint or receiver injection.
    for depth in [11.0,12.3,13.5]:
        edits.append(place.call(37.0,float(depth)))
    for lateral in [-1.3,1.3]:
        edits.append(place.call(37.0,12.2,float(lateral)))
    # Vertical air shaft from deep distal C to physical saddle at y=h-2.3.
    for depth in [12.4,10.9,9.4,7.9,6.4,4.9,3.4,2.3]:
        edits.append(place.call(37.0,float(depth)))
    # Level saddle from B to C remains above B's physical floor.
    # Below it is untouched rock, so the B reservoir must first fill
    # before overflowing by gravity at the independently surveyed lip.
    for i in range(29):
        edits.append(place.call(37.0-float(i),2.3))
    # B's upward shaft reaches the same high saddle without any low
    # tunnel that would merge both depressions into one SDF owner.
    for depth in [6.4,4.9,3.4,2.3]:
        edits.append(place.call(10.0,float(depth)))
    # Independently GPU-qualified B bowl and A-to-B downhill corridor.
    for depth in [6.4,7.7,8.9]:
        edits.append(place.call(10.0,float(depth)))
    for lateral in [-1.2,1.2]:
        edits.append(place.call(10.0,7.8,float(lateral)))
    for i in range(11):
        edits.append(place.call(9.4-0.86*float(i),6.75-0.50*float(i)))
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
    if premature>0:
        _end("FLOW_BEGAN_BEFORE_FINAL_RIM_BRUSH",8)
        return
    var deadline:int=Time.get_ticks_msec()+300000
    while Time.get_ticks_msec()<deadline:
        snap=runtime.session.dfl3_snapshot()
        if not bool(snap.get("ledger_exact",false)):
            _end("LEDGER_BROKEN_DURING_CYCLE",9)
            return
        var routes:Array=snap.get("routes",[])
        for r in routes:
            if bool(r.get("is_spill",false)) or not bool(r.get("certified",false)):
                continue
            var owner:String=String(r.get("receiver_id",""))
            if owner.is_empty() or owner==String(r.get("owner","")):continue
            b_owner=owner
            b_litres=maxi(b_litres,int(r.get("receiver_volume_litres",0)))
            break
        if not b_owner.is_empty():
            for r in routes:
                if not bool(r.get("is_spill",false)) or (
                    String(r.get("owner",""))!=b_owner) or not bool(r.get("certified",false)):
                    continue
                var dest:String=String(r.get("receiver_id",""))
                if dest.is_empty() or dest==b_owner:continue
                c_owner=dest
                c_litres=maxi(c_litres,int(r.get("receiver_volume_litres",0)))
                c_capacity=maxi(c_capacity,int(r.get("receiver_capacity_litres",0)))
                spill_delivered=maxi(spill_delivered,int(r.get("delivered_litres",0)))
        if c_litres>=1000 and spill_delivered>0 and c_capacity>c_litres:
            var camera:Camera3D=player.get_node("Camera3D")
            for lateral in [-1.5,1.5]:
                camera.global_position=place.call(10.5,6.6,float(lateral))
                camera.look_at(place.call(13.5,8.2,0.0),Vector3.UP)
                camera.current=true
                for k in range(6):await process_frame
                var image:Image=root.get_texture().get_image()
                var path:=OS.get_environment("DFL4R_OUTPUT").path_join(
                    "autonomous_"+("left" if lateral<0 else "right")+".png")
                if image.save_png(path)==OK:images.append(path)
            if images.size()<2:
                _end("GPU_CAPTURE_FAILED",10)
                return
            var export:String=runtime.export_dfl4_diagnostics()
            if export.is_empty() or not FileAccess.file_exists(export):
                _end("F9_EXPORT_MISSING",11)
                return
            print("DFL4R_GPU_F9_SAVED ",export)
            _end("A_B_C_NO_POST_OPENING_EDIT",0)
            return
        await create_timer(0.2).timeout
    print("DFL4R_GPU_NO_C route_count=",((snap.get("routes",[]) as Array).size()),
        " b=",b_litres," c=",c_litres," spill=",spill_delivered,
        " spill_state=",snap.get("spill_last_state",""),
        " receiver_spill_head=",((snap.get("routes",[]) as Array)[0].get("receiver_spill_head_m",-999.0)) if (snap.get("routes",[]) as Array).size()>0 else -999.0)
    _end("AUTONOMOUS_SPILL_NOT_CERTIFIED",12)
