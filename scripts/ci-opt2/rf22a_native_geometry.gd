extends SceneTree
# Supporting real-lattice focal; never substitute this independent oracle
# or sample() observations for the private contact-certificate verdict.
var runtime:Node
var player:Node3D
var tool:VoxelTool
var report:Dictionary={"status":"FAIL","reason":"unfinished","cases":{},"motion":[],"producer_direct_verdict":"NOT_EXPOSED","epoch_within_probe":"NOT_EXPOSED","energy_head":"NOT_EXPOSED_WITHOUT_TRACE"}
func _initialize()->void:
    call_deferred("_run")
func finish(reason:String,code:int)->void:
    report["reason"]=reason
    report["status"]="SUPPORTING_GEOMETRY_PASS_PRODUCER_PENDING" if code==0 else "FAIL"
    report["gpu"]=RenderingServer.get_video_adapter_name()
    report["renderer"]=RenderingServer.get_current_rendering_method()
    if runtime!=null and runtime.running:
        var s:Dictionary=runtime.session.rpl2_snapshot()
        report["final"]={"ledger_exact":s.get("ledger_exact",false),"revision":s.get("revision",-1),"parcel_litres":s.get("parcel_litres",-1),"reservoir_litres":s.get("reservoir_litres",-1)}
    var f:=FileAccess.open(OS.get_environment("RF22A_NATIVE_FOCAL_JSON"),FileAccess.WRITE)
    if f==null:
        quit(90)
        return
    f.store_string(JSON.stringify(report,"  "))
    f.close()
    print("RF22A_NATIVE_SUPPORT ",reason)
    quit(code)
func resident(center:Vector3,roi:AABB,want:bool,seconds:float=20.0)->bool:
    player.global_position=center
    var deadline:int=Time.get_ticks_msec()+int(seconds*1000.0)
    while Time.get_ticks_msec()<deadline:
        if not runtime.session.update_interest(player.global_position):
            return false
        if tool.is_area_editable(roi)==want:
            return true
        await create_timer(.15).timeout
    return false
func roi_for(a:Vector3,b:Vector3,axes:Vector3)->AABB:
    var lo:Vector3=(a.min(b)-axes-Vector3.ONE*.000001).floor()
    var hi:Vector3=(a.max(b)+axes+Vector3.ONE*.000001).floor()+Vector3.ONE
    return AABB(lo,hi-lo+Vector3.ONE)
func interp(buf:VoxelBuffer,i:Vector3i,f:Vector3)->float:
    var value:float=0.0
    for dx:int in range(2):
        for dy:int in range(2):
            for dz:int in range(2):
                var w:float=(f.x if dx==1 else 1.0-f.x)*(f.y if dy==1 else 1.0-f.y)*(f.z if dz==1 else 1.0-f.z)
                value+=w*buf.get_voxel_f(i.x+dx,i.y+dy,i.z+dz,VoxelBuffer.CHANNEL_SDF)
    return value
func oracle(a:Vector3,b:Vector3,axes:Vector3)->Dictionary:
    var roi:AABB=roi_for(a,b,axes)
    var d:Vector3i=Vector3i(roi.size)
    var rev:int=runtime.last_revision
    var epoch:int=runtime.world.get_successful_edits()
    if d.x>10 or d.y>10 or d.z>10 or not tool.is_area_editable(roi):
        return {"known":false,"reason":"ROI_NOT_ADMITTED","roi_size":[d.x,d.y,d.z]}
    var buf:=VoxelBuffer.new()
    buf.create(d.x,d.y,d.z)
    tool.copy(Vector3i(roi.position),buf,1<<VoxelBuffer.CHANNEL_SDF,false)
    if not tool.is_area_editable(roi) or runtime.world.get_successful_edits()!=epoch:
        return {"known":false,"reason":"RESIDENCY_OR_EPOCH"}
    var low:Vector3=a.min(b)-axes-Vector3.ONE*.000001
    var high:Vector3=a.max(b)+axes+Vector3.ONE*.000001
    var points:=PackedVector3Array()
    var expected:Array[float]=[]
    var min_sdf:float=INF
    for x:int in range(d.x-1):
        for y:int in range(d.y-1):
            for z:int in range(d.z-1):
                var cell:Vector3=roi.position+Vector3(x,y,z)
                var lower:Vector3=low.max(cell)
                var upper:Vector3=high.min(cell+Vector3.ONE)
                if lower.x>upper.x or lower.y>upper.y or lower.z>upper.z:
                    continue
                for px:float in [lower.x,upper.x]:
                    for py:float in [lower.y,upper.y]:
                        for pz:float in [lower.z,upper.z]:
                            var p:=Vector3(px,py,pz)
                            var v:float=interp(buf,Vector3i(x,y,z),p-cell)
                            points.append(p)
                            expected.append(v)
                            min_sdf=minf(min_sdf,v)
    var samples:PackedFloat32Array=runtime.session.rpl3_batch_probe(runtime.world,points)
    if samples.size()!=points.size() or runtime.last_revision!=rev or runtime.world.get_successful_edits()!=epoch or not tool.is_area_editable(roi):
        return {"known":false,"reason":"BATCH_OR_REVISION"}
    var max_error:float=0.0
    for i:int in range(samples.size()):
        if not is_finite(samples[i]):
            return {"known":false,"reason":"UNKNOWN_BATCH"}
        max_error=maxf(max_error,absf(samples[i]-expected[i]))
    return {"known":true,"revision":rev,"epoch":epoch,"roi_origin":[roi.position.x,roi.position.y,roi.position.z],"roi_size":[d.x,d.y,d.z],"corners":points.size(),"minimum_sdf":min_sdf,"oracle_free":min_sdf>.002,"max_batch_error":max_error,"sampler_agrees":max_error<=.0001}
func _run()->void:
    if DisplayServer.get_name()=="headless":
        finish("INTERACTIVE_GPU_REQUIRED",2)
        return
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        finish("SCENE_MISSING",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        finish("RUNTIME_NOT_READY",4)
        return
    runtime.set_process(false)
    player=runtime.world.get_node("Player")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    tool=runtime.terrain.get_voxel_tool()
    var controller:Node=runtime.world.get_node("EditController")
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    var axes:=Vector3(.09,.09,.09)
    var center:=Vector3(96,18,20)
    var start:=center-Vector3(2.5,0,0)
    var end:=center+Vector3(2.5,0,0)
    var roi:AABB=roi_for(start,end,axes)
    if not await resident(center+Vector3(0,5,4),roi,true):
        finish("NO_RESIDENT_ROI",5)
        return
    var initial:Dictionary=oracle(start,end,axes)
    report["cases"]["cross_tile_free_before_edit"]=initial
    if not bool(initial.get("sampler_agrees",false)) or not bool(initial.get("oracle_free",false)):
        finish("NO_CLEAR_INITIAL_ENVELOPE",6)
        return
    var far:=Vector3(4096,64,4096)
    var far_roi:AABB=roi_for(far,far,axes)
    var unknown:PackedFloat32Array=runtime.session.rpl3_batch_probe(runtime.world,PackedVector3Array([far]))
    report["cases"]["unknown_far"]={"editable":tool.is_area_editable(far_roi),"nan":unknown.size()==1 and is_nan(unknown[0])}
    if tool.is_area_editable(far_roi) or unknown.size()!=1 or not is_nan(unknown[0]):
        finish("UNKNOWN_NOT_REFUSED_BY_SAMPLER",7)
        return
    var prev_rev:int=runtime.last_revision
    var prev_epoch:int=runtime.world.get_successful_edits()
    if not await resident(center+Vector3(0,5,4),AABB(center-Vector3.ONE*4,Vector3.ONE*8),true):
        finish("EDIT_ROI_NOT_RESIDENT",8)
        return
    var edit:String=runtime.submit_brush(center,true,1.5)
    if edit!="accepted" or runtime.last_revision!=prev_rev+1 or runtime.world.get_successful_edits()!=prev_epoch:
        report["edit"]={"result":edit,"revision":runtime.last_revision,"epoch":runtime.world.get_successful_edits()}
        finish("MATERIAL_EDIT_CONTRACT_FAIL",9)
        return
    var full:Dictionary=oracle(start,end,axes)
    var left:Dictionary=oracle(start,start,axes)
    var right:Dictionary=oracle(end,end,axes)
    report["cases"]["intermediate_obstacle"]={"swept":full,"from":left,"to":right}
    if not bool(full.get("sampler_agrees",false)) or not bool(left.get("sampler_agrees",false)) or not bool(right.get("sampler_agrees",false)) or not bool(left.get("oracle_free",false)) or not bool(right.get("oracle_free",false)) or float(full.get("minimum_sdf",INF))>=0.0:
        finish("OBSTACLE_FIXTURE_NOT_DISCRIMINATING",10)
        return
    report["cases"]["revision_edit"]={"before":prev_rev,"after":runtime.last_revision,"epoch_before":prev_epoch,"epoch_after":runtime.world.get_successful_edits(),"fresh_sampler_changed":true,"path":"submit_material / material_brush / copy-paste","stale_instance_direct":"NOT_EXPOSED"}
    # Residency transition is observed, not inferred from camera distance.
    var unloaded:bool=await resident(center+Vector3(512,0,512),roi,false,20.0)
    var gone:PackedFloat32Array=runtime.session.rpl3_batch_probe(runtime.world,PackedVector3Array([center]))
    report["cases"]["unload"]={"observed":unloaded,"editable":tool.is_area_editable(roi),"nan":gone.size()==1 and is_nan(gone[0])}
    if not unloaded or tool.is_area_editable(roi) or gone.size()!=1 or not is_nan(gone[0]):
        finish("UNLOAD_NOT_OBSERVED",11)
        return
    if not await resident(center+Vector3(0,5,4),roi,true):
        finish("RELOAD_NOT_OBSERVED",12)
        return
    var restored:Dictionary=oracle(start,end,axes)
    report["cases"]["reload"]=restored
    if not bool(restored.get("sampler_agrees",false)) or float(restored.get("minimum_sdf",INF))>=0.0 or int(restored.get("revision",-1))!=prev_rev+1:
        finish("RELOAD_NOT_SAME_REVISION_OR_OBSTACLE",13)
        return
    # WorldBootstrap direct sphere is a distinct native edit path, not a
    # session command. It increments the epoch but does not advance Core rev.
    var raw_center:Vector3=center+Vector3(0,0,5)
    var raw_roi:AABB=roi_for(raw_center,raw_center,axes)
    if not await resident(raw_center+Vector3(0,5,4),AABB(raw_center-Vector3.ONE*4,Vector3.ONE*8),true):
        finish("SPHERE_ROI_NOT_RESIDENT",15)
        return
    var raw_before:Dictionary=oracle(raw_center,raw_center,axes)
    var raw_rev:int=runtime.last_revision
    var raw_epoch:int=runtime.world.get_successful_edits()
    var applied:bool=runtime.world.edit_sphere(raw_center,true,1.5)
    var raw_after:Dictionary=oracle(raw_center,raw_center,axes)
    report["cases"]["raw_edit_sphere"]={"applied":applied,"revision_before":raw_rev,"revision_after":runtime.last_revision,"epoch_before":raw_epoch,"epoch_after":runtime.world.get_successful_edits(),"before":raw_before,"after":raw_after,"scope":"direct WorldBootstrap only; not a Core command"}
    if not applied or runtime.last_revision!=raw_rev or runtime.world.get_successful_edits()!=raw_epoch+1 or not bool(raw_before.get("oracle_free",false)) or not bool(raw_after.get("sampler_agrees",false)) or float(raw_after.get("minimum_sdf",INF))>=0.0:
        finish("RAW_SPHERE_CONTRACT_FAIL",16)
        return
    # No source opening is created in this dry-lattice focal. Confirm the
    # public Motion route and counters exist, but do NOT call a zero trial PASS.
    var step:Dictionary=runtime.session.rpl2_step(runtime.world,50000000)
    var snap:Dictionary=runtime.session.rpl2_snapshot()
    report["motion"].append({"ticks":step.get("ticks",-1),"ledger_exact":snap.get("ledger_exact",false),"trials":step.get("rf22a_contact_sweep_trials",-1),"accepted":step.get("rf22a_contact_sweep_accepted",-1),"g2a":step.get("g2a_fast_sweep_enabled",null),"parcel_litres":snap.get("parcel_litres",-1)})
    if not bool(step.get("ok",false)) or not bool(snap.get("ledger_exact",false)) or not step.has("rf22a_contact_sweep_trials") or not step.has("rf22a_contact_sweep_accepted"):
        finish("MOTION_ROUTE_FIELDS_OR_LEDGER_FAIL",14)
        return
    report["uncovered"]=["direct_prove_free_sweep_accept_and_refuse","same_probe_stale_revision_and_epoch","direct_ROI_limit_and_2mm_outward_boundary","actual_micro_tangent_transport_and_energy","individual_callback_to_motion_attribution"]
    finish("SUPPORTING_REAL_LATTICE_ONLY",0)
