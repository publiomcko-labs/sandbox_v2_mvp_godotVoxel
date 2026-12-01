extends SceneTree
# T4.b: positive partial physical link edit on real interactive GPU.
# Read-only SDF cross-sections select ONE brush; never tune after mutation.
const CUTOFF:float=0.16
const RADIUS:float=1.5
const STEP:float=0.125
var runtime:Node
var player:Node3D
var control:Node
var origin_x:float=0.0
var origin_z:float=0.0
var head:float=0.0
var snap:Dictionary={}
var actions:Array=[]
var evidence:Dictionary={}
var error_status:String=""
func _initialize()->void:
    call_deferred("_start")
func _at(outward:float,depth:float,lateral:float=0.0)->Vector3:
    return Vector3(origin_x+outward,head-depth,origin_z+lateral)
func _route(s:Dictionary)->Dictionary:
    for item in s.get("routes",[]):
        if not bool(item.get("is_spill",false)) and bool(item.get("certified",false)):
            return item
    return {}
func _sdf(p:Vector3)->Dictionary:
    var q:Dictionary=runtime.session.dfl4_sdf_probe(runtime.world,p)
    return q if bool(q.get("known",false)) and int(
        q.get("revision",-1))==runtime.last_revision else {}
func _post_sdf(p:Vector3,solid:Vector3)->float:
    var q:Dictionary=_sdf(p)
    if q.is_empty():
        return -100000.0
    return minf(float(q["sdf"]),p.distance_to(solid)-RADIUS)
func _lane(a:Vector3,b:Vector3)->Vector3:
    var v:Vector3=b-a
    var h:float=Vector2(v.x,v.z).length()
    return Vector3(-v.z/h,0.0,v.x/h) if h>0.001 else Vector3(1,0,0)
func _candidate_model(route:Dictionary,solid:Vector3)->Dictionary:
    var pts:PackedVector3Array=route.get("points",PackedVector3Array())
    var widths:PackedFloat32Array=route.get(
        "segment_half_widths",PackedFloat32Array())
    var wet:Array=route.get("wet",[])
    if pts.size()<10 or widths.size()!=pts.size()-1 or wet.size()!=widths.size():
        return {}
    var reductions:Array=[]
    var first:int=pts.size()
    var score:float=0.0
    for i in range(pts.size()-1):
        var a:Vector3=pts[i]
        var b:Vector3=pts[i+1]
        var v:Vector3=b-a
        if v.length_squared()<0.000001:continue
        var t:float=clampf((solid-a).dot(v)/v.length_squared(),0.0,1.0)
        var nearest:Vector3=a+v*t
        var width:float=float(widths[i])
        if nearest.distance_to(solid)>RADIUS+width+0.18:continue
        var lateral:Vector3=_lane(a,b)
        var fraction:float=1.0
        for alpha in [0.25,0.5,0.75]:
            var mid:Vector3=a+v*float(alpha)
            if _post_sdf(mid,solid)<=CUTOFF:return {}
            for sign in [-1.0,1.0]:
                var initial:float=0.0
                var remaining:float=0.0
                var max_width:float=maxf(0.25,width*1.25)
                var j:int=1
                while float(j)*STEP<=max_width+0.000001:
                    var distance:float=float(j)*STEP
                    var pos:Vector3=mid+lateral*distance*float(sign)
                    var q:Dictionary=_sdf(pos)
                    if q.is_empty():return {}
                    if float(q["sdf"])<=CUTOFF:break
                    initial=distance
                    j+=1
                j=1
                while float(j)*STEP<=max_width+0.000001:
                    var distance:float=float(j)*STEP
                    var pos:Vector3=mid+lateral*distance*float(sign)
                    var q:Dictionary=_sdf(pos)
                    if q.is_empty():return {}
                    if minf(float(q["sdf"]),pos.distance_to(solid)-RADIUS)<=CUTOFF:
                        break
                    remaining=distance
                    j+=1
                if initial>=STEP and remaining<initial-STEP*0.5:
                    fraction=minf(fraction,remaining/initial)
        if fraction<=0.03:return {}
        if fraction<0.999:
            var wet_ratio:float=float(wet[i])
            reductions.append({"index":i,"old_width":width,
                "wet_ratio":wet_ratio,"capacity_ratio_after":fraction})
            first=mini(first,i)
            if wet_ratio>fraction+0.05 and i>=pts.size()-5:
                score+=wet_ratio-fraction
    if reductions.is_empty() or score<0.08:
        return {}
    # The expected refuge is the finite B, downhill of every narrowed
    # occupied section. Check its whole remaining centreline with the
    # identical virtual SDF, not only the local cut cross-section.
    for j in range(first+1,pts.size()-1):
        for alpha in [0.0,0.25,0.5,0.75,1.0]:
            var p:Vector3=pts[j].lerp(pts[j+1],float(alpha))
            if _post_sdf(p,solid)<=CUTOFF:return {}
    return {"center":solid,"score":score,"reductions":reductions,
        "first_segment":first,"geometry":"SDF-VoxelTool virtual positive midpoints"}
func _pick_sdf_brush(route:Dictionary)->Dictionary:
    var pts:PackedVector3Array=route.get("points",PackedVector3Array())
    var widths:PackedFloat32Array=route.get(
        "segment_half_widths",PackedFloat32Array())
    var wet:Array=route.get("wet",[])
    var best:Dictionary={}
    if pts.size()<10 or widths.size()!=pts.size()-1 or wet.size()!=widths.size():
        return best
    # Only the downstream five measured segments with actual wet FIFO,
    # never invented solver waypoints or modified terrain.
    for i in range(maxi(1,pts.size()-6),pts.size()-1):
        if float(wet[i])<0.20 or float(widths[i])<=0.0:continue
        var middle:Vector3=pts[i].lerp(pts[i+1],0.5)
        var direction:Vector3=_lane(pts[i],pts[i+1])
        for sign in [-1.0,1.0]:
            for offset in [1.72,1.78,1.84,1.90,1.96,2.02,2.08,2.14,2.20,2.26]:
                var target:Vector3=middle+direction*float(sign)*float(offset)
                var proposed:Dictionary=_candidate_model(route,target)
                if proposed.is_empty():continue
                proposed["selected_link_index"]=i
                proposed["transverse_sign"]=sign
                proposed["transverse_offset_m"]=offset
                if best.is_empty() or float(proposed["score"])>float(best["score"]):
                    best=proposed
    return best
func _edit(p:Vector3,solid:bool,stage:String)->bool:
    var camera_target:Vector3=Vector3(p.x,head+11.0,p.z+8.0)
    if player.global_position.distance_to(camera_target)>10.0:
        player.global_position=camera_target
        for j in range(10):await process_frame
    var deadline:int=Time.get_ticks_msec()+25000
    while Time.get_ticks_msec()<deadline:
        if not runtime.world.can_edit_sphere(p,RADIUS):
            await create_timer(0.1).timeout
            continue
        var rev:int=runtime.last_revision
        control.call("_do_edit",p,solid)
        var response:String=String(control.get("last_edit_result"))
        var new_rev:int=runtime.last_revision
        actions.append({"phase":stage,"point":p,
            "response":response,"revision_before":rev,
            "revision_after":new_rev,
            "error":String(runtime.session.get_last_error())})
        if response=="accepted" and new_rev==rev+1:
            snap=runtime.session.dfl3_snapshot()
            if not bool(snap.get("ledger_exact",false)):return false
            await create_timer(0.08).timeout
            return true
        if response=="deferred" and new_rev==rev and not solid:
            await create_timer(0.2).timeout
            continue
        return false
    actions.append({"phase":stage,"response":"TIMEOUT","point":p})
    return false
func _record(status:String,exit_code:int)->void:
    var result:Dictionary={
        "schema":"dfl4r_r5_t4b_partial_gpu_1",
        "status":status,"actions":actions,"evidence":evidence,
        "runtime_source":"67afe13242d7ef242b3da7f5eb48ba6a9d0647ce",
        "dll_sha256":"0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2",
        "terrain_revision":runtime.last_revision if runtime!=null else -1,
        "gpu":RenderingServer.get_video_adapter_name(),
        "ledger_exact":bool(snap.get("ledger_exact",false))}
    var root_path:String=OS.get_environment("DFL4R_T4B_JSON")
    var f:FileAccess=FileAccess.open(root_path,FileAccess.WRITE)
    if f!=null:
        f.store_string(JSON.stringify(result,"  "))
        f.close()
    if exit_code==0:
        print("DFL4R_GPU_T4B_POSITIVE_PARTIAL_FIFO_SDF_PASS ",JSON.stringify({
            "link_before":evidence.get("link_before",-1),
            "link_after":evidence.get("link_after",-1),
            "moved":evidence.get("moved_litres",-1),
            "downstream_gain":evidence.get("downstream_gain",-1),
            "still_open":evidence.get("still_open",false),
            "ledger":bool(snap.get("ledger_exact",false))}))
    else:
        push_error("DFL4R_GPU_T4B_FAIL "+status)
    quit(exit_code)
func _start()->void:
    if DisplayServer.get_name()=="headless" or OS.get_environment("DFL4_DOMAIN_MODE")!="1":
        _record("GPU_INTERACTIVE_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1920,1080))
    root.size=Vector2i(1920,1080)
    var scene:PackedScene=load("res://scenes/v3_dfl_flow_main.tscn")
    if scene==null:
        _record("SCENE_FAILED",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running:
        _record("WORLD_FAILED",4)
        return
    player=runtime.world.get_node("Player")
    control=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    control.set_process(false)
    control.set_process_unhandled_input(false)
    var cfg:Dictionary=runtime.fluid_config
    origin_x=float(cfg["lake_center_x_m"])+float(cfg["lake_radius_m"])
    origin_z=float(cfg["lake_center_z_m"])
    head=float(cfg["lake_head_m"])
    var carve:Array[Vector3]=[]
    for depth in [6.4,7.7,8.9]:carve.append(_at(10.0,float(depth)))
    for z in [-1.2,1.2]:carve.append(_at(10.0,7.8,float(z)))
    for i in range(11):carve.append(_at(9.4-0.86*float(i),6.75-0.50*float(i)))
    for rim in [[0.80,1.45],[-0.20,1.00],[-1.20,0.70]]:
        carve.append(_at(float(rim[0]),float(rim[1])))
    for point in carve:
        if not await _edit(point,false,"approved_B_fixture"):
            _record("PHYSICAL_B_EDITS_NOT_READY",5)
            return
    # No new split/rejoin or full link cut; wait for an actually filled
    # existing B and owned FIFO, both finite, on the original R5 terrain.
    var deadline:int=Time.get_ticks_msec()+115000
    var chosen:Dictionary={}
    var r:Dictionary={}
    while Time.get_ticks_msec()<deadline:
        snap=runtime.session.dfl3_snapshot()
        r=_route(snap)
        if not r.is_empty() and bool(snap.get("ledger_exact",false)) and int(
                r.get("receiver_volume_litres",0))>=3000 and int(
                r.get("volume_litres",0))>=1500 and not bool(
                r.get("capacity_dirty",true)) and int(
                r.get("receiver_domain_revision",-1))==runtime.last_revision:
            chosen=_pick_sdf_brush(r)
            if not chosen.is_empty():break
        await create_timer(1.0).timeout
    if chosen.is_empty():
        evidence["failure_state"]="NO_POSITIVE_PARTIAL_SDF_CROSS_SECTION"
        evidence["last_route"]=r
        _record("NO_CERTIFIED_POSITIVE_PARTIAL_BRUSH",6)
        return
    var target:Vector3=chosen["center"]
    # Move only the player to ensure LOD0 residency. No world mutation.
    var camera_target:Vector3=Vector3(target.x,head+11.0,target.z+8.0)
    player.global_position=camera_target
    for frame in range(16):await process_frame
    if not runtime.world.can_edit_sphere(target,RADIUS):
        _record("TARGET_SDF_NOT_EDITABLE",7)
        return
    # The fluid caller is the only paused component for an exactly
    # isolated before/after CSG transaction. VoxelTool remains live.
    runtime.set_process(false)
    snap=runtime.session.dfl3_snapshot()
    var before:Dictionary=_route(snap)
    if before.is_empty() or not bool(snap.get("ledger_exact",false)):
        _record("PRE_EDIT_LEDGER_INVALID",8)
        return
    var verified:Dictionary=_candidate_model(before,target)
    if verified.is_empty():
        evidence["candidate_first"]=chosen
        _record("CROSS_SECTION_NO_LONGER_CERTIFIED",9)
        return
    evidence["selected"]=verified
    evidence["link_id"]=before.get("id","")
    evidence["receiver_id"]=before.get("receiver_id","")
    evidence["source_id"]=before.get("owner","")
    evidence["revision_before"]=runtime.last_revision
    evidence["link_before"]=int(before.get("volume_litres",0))
    evidence["upstream_before"]=int(before.get("source_volume_litres",0))
    evidence["downstream_before"]=int(before.get("receiver_volume_litres",0))
    evidence["capacity_before"]=int(before.get("receiver_capacity_litres",0))
    evidence["source_head_before"]=float(before.get("source_head_m",0))
    evidence["downstream_head_before"]=float(before.get("receiver_head_m",0))
    # One and only one physically certified player-style solid brush.
    var old_rev:int=runtime.last_revision
    control.call("_do_edit",target,true)
    var edit_reply:String=String(control.get("last_edit_result"))
    evidence["edit_response"]=edit_reply
    evidence["edit_error"]=String(runtime.session.get_last_error())
    actions.append({"phase":"partial_positive","point":target,
        "response":edit_reply,"revision_before":old_rev,
        "revision_after":runtime.last_revision,
        "error":evidence["edit_error"]})
    snap=runtime.session.dfl3_snapshot()
    var after:Dictionary=_route(snap)
    if edit_reply!="accepted" or runtime.last_revision!=old_rev+1 or after.is_empty():
        _record("PARTIAL_EDIT_NOT_ACCEPTED",10)
        return
    evidence["revision_after"]=runtime.last_revision
    evidence["link_after"]=int(after.get("volume_litres",0))
    evidence["upstream_after"]=int(after.get("source_volume_litres",0))
    evidence["downstream_after"]=int(after.get("receiver_volume_litres",0))
    evidence["capacity_after"]=int(after.get("receiver_capacity_litres",0))
    evidence["sealed_by_terrain"]=bool(after.get("sealed_by_terrain",true))
    evidence["portal_open"]=bool(after.get("portal_open",false))
    evidence["still_open"]=bool(after.get("portal_open",false)) and not bool(
        after.get("sealed_by_terrain",true))
    evidence["segment_count_unchanged"]=int(
        before.get("fifo_segment_count",-1))==int(
        after.get("fifo_segment_count",-2))
    var moved:int=int(evidence["link_before"])-int(evidence["link_after"])
    var gain_a:int=int(evidence["upstream_after"])-int(evidence["upstream_before"])
    var gain_b:int=int(evidence["downstream_after"])-int(evidence["downstream_before"])
    evidence["moved_litres"]=moved
    evidence["upstream_gain"]=gain_a
    evidence["downstream_gain"]=gain_b
    evidence["owner_mass_delta_matches_link"]=moved==gain_a+gain_b
    evidence["ledger_exact_after"]=bool(snap.get("ledger_exact",false))
    # Physical topology continuity: every remaining centreline midpoint
    # in the downstream refuge corridor must be known free in the REAL
    # post-commit authoritative VoxelTool SDF, not just virtual preview.
    var points:PackedVector3Array=after.get("points",PackedVector3Array())
    var open_corridor:bool=true
    var checked:int=0
    for j in range(int(verified.get("first_segment",points.size()))+1,points.size()-1):
        for alpha in [0.0,0.25,0.5,0.75,1.0]:
            var sdf:Dictionary=_sdf(points[j].lerp(points[j+1],float(alpha)))
            checked+=1
            if sdf.is_empty() or float(sdf.get("sdf",-10))<=CUTOFF:
                open_corridor=false
    evidence["post_sdf_corridor_open"]=open_corridor
    evidence["post_sdf_corridor_probes"]=checked
    if not (moved>0 and (gain_a>0 or gain_b>0) and
            bool(evidence["owner_mass_delta_matches_link"]) and
            bool(evidence["ledger_exact_after"]) and bool(
            evidence["still_open"]) and bool(
            evidence["segment_count_unchanged"]) and
            int(evidence["link_after"])>0 and open_corridor):
        _record("POSITIVE_PARTIAL_CONSERVATION_OR_CORRIDOR_FAILED",11)
        return
    # A still-open physical FIFO must be capable of further advection,
    # not merely be an orphaned conserved amount after the edit.
    var admitted:int=int(after.get("admitted_litres",0))
    var delivered:int=int(after.get("delivered_litres",0))
    runtime.set_process(true)
    var continue_deadline:int=Time.get_ticks_msec()+16000
    var live:bool=false
    while Time.get_ticks_msec()<continue_deadline:
        await create_timer(0.25).timeout
        snap=runtime.session.dfl3_snapshot()
        var current:Dictionary=_route(snap)
        if not bool(snap.get("ledger_exact",false)):
            _record("LEDGER_AFTER_RESUME_FAILED",12)
            return
        if current.is_empty() or bool(current.get("sealed_by_terrain",true)):
            _record("LINK_SEALED_AFTER_RESUME",13)
            return
        if int(current.get("admitted_litres",0))>admitted or int(
                current.get("delivered_litres",0))>delivered:
            live=true
            evidence["post_resume_admitted_delta"]=int(
                current.get("admitted_litres",0))-admitted
            evidence["post_resume_delivered_delta"]=int(
                current.get("delivered_litres",0))-delivered
            break
    evidence["resumed_advection"]=live
    if not live:
        _record("REMAINING_LINK_FLOW_NOT_OBSERVED",14)
        return
    _record("POSITIVE_PARTIAL_SDF_FIFO_REFUGE_AND_FLOW_PASS",0)
