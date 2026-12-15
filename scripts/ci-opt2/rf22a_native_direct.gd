extends SceneTree
var runtime:Node
var player:Node3D
var tool:VoxelTool
var report:Dictionary={"status":"FAIL","cases":{},"scope":"diagnostic DLL only; original producer and Motion forwarding unchanged"}
var axes:=Vector3(.09,.09,.09)
var center:=Vector3(96,18,20)
var start:=center-Vector3(2.5,0,0)
var end:=center+Vector3(2.5,0,0)
func _initialize()->void:
    call_deferred("_run")
func finish(reason:String,code:int)->void:
    report["reason"]=reason
    report["status"]="PASS" if code==0 else "FAIL"
    report["gpu"]=RenderingServer.get_video_adapter_name()
    var f:=FileAccess.open(OS.get_environment("RF22A_DIRECT_JSON"),FileAccess.WRITE)
    if f==null:
        quit(90)
        return
    f.store_string(JSON.stringify(report,"  "))
    f.close()
    print("RF22A_DIRECT ",reason)
    quit(code)
func call_probe(mode:int,a:Vector3,b:Vector3,extent:Vector3=Vector3(.09,.09,.09))->Array:
    var p:=PackedVector3Array([Vector3(9000000,mode,0),a,b,extent])
    return Array(runtime.session.rpl3_batch_probe(runtime.world,p))
func verdict(q:Array,v:int)->bool:
    return q.size()>=4 and int(q[0])==v
func resident(where:Vector3,roi:AABB,want:bool)->bool:
    player.global_position=where
    var deadline:int=Time.get_ticks_msec()+25000
    while Time.get_ticks_msec()<deadline:
        if not runtime.session.update_interest(player.global_position):
            return false
        if tool.is_area_editable(roi)==want:
            return true
        await create_timer(.15).timeout
    return false
func plane(slope:float)->bool:
    var origin:=Vector3i(91,12,15)
    var dims:=Vector3i(11,13,11)
    var roi:=AABB(Vector3(origin),Vector3(dims))
    if not await resident(center+Vector3(0,5,4),roi,true):
        return false
    var buf:=VoxelBuffer.new()
    buf.create(dims.x,dims.y,dims.z)
    tool.copy(origin,buf,1<<VoxelBuffer.CHANNEL_SDF,false)
    for x:int in range(dims.x):
        for y:int in range(dims.y):
            for z:int in range(dims.z):
                var value:float=96.5-float(origin.x+x)+slope*float(origin.z+z-20)
                buf.set_voxel_f(value,x,y,z,VoxelBuffer.CHANNEL_SDF)
    tool.paste(origin,buf,1<<VoxelBuffer.CHANNEL_SDF)
    return tool.is_area_editable(roi)
func _run()->void:
    if DisplayServer.get_name()=="headless":
        finish("GPU_REQUIRED",1)
        return
    var legacy:bool=OS.get_environment("RF22A_DIRECT_MODE")=="legacy"
    if legacy:
        runtime=Node.new()
        runtime.set_script(load("res://scripts/v3_runtime.gd"))
    else:
        runtime=load("res://scenes/v3_rpl2_main.tscn").instantiate()
    root.add_child(runtime)
    if not runtime.running:
        finish("RUNTIME_NOT_READY",2)
        return
    runtime.set_process(false)
    player=runtime.world.get_node("Player")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    var controller:Node=runtime.world.get_node("EditController")
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    tool=runtime.terrain.get_voxel_tool()
    var roi:=AABB(Vector3(92,14,16),Vector3(10,9,9))
    if not await resident(center+Vector3(0,5,4),roi,true):
        finish("RESIDENCY_INITIAL",3)
        return
    var free:Array=call_probe(2,start,end)
    var other:Vector3=center+Vector3(0,0,3)
    var unaffected_before:Array=call_probe(4,other,other)
    report["cases"]["free"]={"held":free,"unaffected":unaffected_before}
    if not verdict(free,1) or not verdict(unaffected_before,1):
        finish("FREE_FIXTURE_NOT_FREE",4)
        return
    var rev:int=runtime.last_revision
    var epoch:int=runtime.world.get_successful_edits()
    var result:String=runtime.submit_brush(center,true,1.5)
    var old_current:Array=call_probe(3,other,other)
    var old_old:Array=call_probe(4,other,other)
    var fresh_obstacle:Array=call_probe(1,start,end)
    var left:Array=call_probe(1,start,start)
    var right:Array=call_probe(1,end,end)
    var stale_obstacle:Array=call_probe(4,start,end)
    report["cases"]["edit"]={"legacy":legacy,"result":result,"rev_before":rev,"rev_after":runtime.last_revision,"epoch_before":epoch,"epoch_after":runtime.world.get_successful_edits(),"held_current_revision":old_current,"held_old_revision_unaffected":old_old,"held_old_revision_obstacle":stale_obstacle,"fresh_sweep":fresh_obstacle,"fresh_endpoints":[left,right]}
    if result!="accepted" or runtime.last_revision!=rev+1 or runtime.world.get_successful_edits()!=epoch+(1 if legacy else 0):
        finish("EDIT_PATH_COUNTER_CONTRACT",5)
        return
    if not verdict(old_current,0) or not verdict(fresh_obstacle,0) or not verdict(stale_obstacle,0) or not verdict(left,1) or not verdict(right,1):
        finish("REVISION_OR_INTERIOR_REJECTION",6)
        return
    # Deliberately retaining a probe beyond normal synchronous lifetime:
    # material path's old revision + old epoch is NOT independently stale
    # checked. A fresh copy still rejects the new obstacle; unrelated free
    # region can be certified at old rev. Record this limitation explicitly.
    if not verdict(old_old,0 if legacy else 1):
        finish("HELD_EPOCH_BEHAVIOR_UNEXPECTED",7)
        return
    if legacy:
        finish("LEGACY_DIRECT_PASS",0)
        return
    var raw_center:Vector3=center+Vector3(0,0,5)
    if not await resident(raw_center+Vector3(0,5,4),AABB(raw_center-Vector3.ONE*4,Vector3.ONE*8),true):
        finish("RAW_SPHERE_RESIDENCY",8)
        return
    var raw_held:Array=call_probe(2,other,other)
    var raw_epoch:int=runtime.world.get_successful_edits()
    var raw_rev:int=runtime.last_revision
    var raw:bool=runtime.world.edit_sphere(raw_center,true,1.5)
    var raw_stale:Array=call_probe(4,other,other)
    report["cases"]["raw"]={"applied":raw,"held_before":raw_held,"held_after":raw_stale,"epoch_before":raw_epoch,"epoch_after":runtime.world.get_successful_edits(),"rev_before":raw_rev,"rev_after":runtime.last_revision}
    if not raw or not verdict(raw_held,1) or not verdict(raw_stale,0) or runtime.world.get_successful_edits()!=raw_epoch+1 or runtime.last_revision!=raw_rev:
        finish("RAW_EPOCH_CONTRACT",9)
        return
    var far:=Vector3(4096,64,4096)
    var too_long:Array=call_probe(1,center-Vector3(6,0,0),center+Vector3(6,0,0))
    var unknown:Array=call_probe(1,far,far)
    var hold:Array=call_probe(2,other,other)
    var unresident:bool=await resident(center+Vector3(512,0,512),roi,false)
    var unloaded:Array=call_probe(4,other,other)
    var reloaded:bool=await resident(center+Vector3(0,5,4),roi,true)
    var returned:Array=call_probe(1,start,end)
    report["cases"]["residency"]={"too_long":too_long,"unknown":unknown,"held":hold,"unloaded":unloaded,"unresident_observed":unresident,"reloaded_observed":reloaded,"obstacle_after_reload":returned}
    if not verdict(too_long,0) or not verdict(unknown,0) or not verdict(hold,1) or not unresident or not verdict(unloaded,0) or not reloaded or not verdict(returned,0):
        finish("RESIDENCY_OR_ROI_CONTRACT",10)
        return
    if not await plane(.2):
        finish("INCLINE_LATTICE_NOT_READY",11)
        return
    var incline_from:=Vector3(95.9,18,19)
    var incline_to:=Vector3(96.1,17.8,20)
    var incline:Array=call_probe(1,incline_from,incline_to)
    report["cases"]["incline"]=incline
    if not verdict(incline,1):
        finish("INCLINE_NOT_CERTIFIED",12)
        return
    if not await plane(0.0):
        finish("WALL_LATTICE_NOT_READY",13)
        return
    var margins:Array=call_probe(8,center,center)
    report["cases"]["margins"]=margins
    if margins.size()!=5 or margins[0]!=1.0 or margins[1]!=0.0 or margins[2]!=0.0:
        finish("RESERVE_OR_OUTWARD_ROUNDING",14)
        return
    var seeded:Array=call_probe(5,center,center)
    if seeded.size()!=10 or seeded[0]!=1.0 or seeded[9]!=3.0:
        report["cases"]["seed"]=seeded
        finish("MOTION_FIXTURE_NOT_SEEDED",15)
        return
    var step:Dictionary=runtime.session.rpl2_step(runtime.world,50000000)
    var after:Array=call_probe(6,center,center)
    var snap:Dictionary=runtime.session.rpl2_snapshot()
    report["cases"]["motion"]={"seed":seeded,"after":after,"ticks":step.get("ticks",-1),"trials":step.get("rf22a_contact_sweep_trials",-1),"accepted":step.get("rf22a_contact_sweep_accepted",-1),"g2a":step.get("g2a_fast_sweep_enabled",null),"ledger":snap.get("ledger_exact",false)}
    if after.size()!=13 or after[0]!=1.0 or after[8]!=seeded[8] or after[9]!=3.0 or not bool(snap.get("ledger_exact",false)) or not bool(step.get("ok",false)) or int(step.get("ticks",0))!=1 or int(step.get("rf22a_contact_sweep_trials",0))<1 or int(step.get("rf22a_contact_sweep_accepted",0))<1:
        finish("MOTION_CALLBACK_NOT_EXERCISED",16)
        return
    var final_pos:=Vector3(after[1],after[2],after[3])
    var initial_pos:=Vector3(seeded[1],seeded[2],seeded[3])
    var final_axes:=Vector3(after[4],after[5],after[6])
    var speed:=Vector3(after[10],after[11],after[12]).length()
    var whole:Array=call_probe(1,initial_pos,final_pos,final_axes.max(Vector3(seeded[4],seeded[5],seeded[6])))
    report["cases"]["motion"]["whole_after"]=whole
    report["cases"]["motion"]["distance"]=final_pos.distance_to(initial_pos)
    report["cases"]["motion"]["energy_final_m"]=final_pos.y+speed*speed/(2.0*9.81)
    if final_pos.y>=initial_pos.y or absf(final_pos.x-initial_pos.x)>.0001 or after[7]>seeded[7]+.0001 or final_pos.y+speed*speed/(2.0*9.81)>seeded[7]+.013 or not verdict(whole,1) or absf(4.0*PI*final_axes.x*final_axes.y*final_axes.z/3.0-.003)>1e-7:
        finish("MOTION_PHYSICAL_CONTRACT",17)
        return
    finish("MATERIAL_DIRECT_AND_MOTION_PASS",0)
