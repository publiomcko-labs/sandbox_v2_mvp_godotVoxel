extends SceneTree
# R5 true native-GPU SDF split/merge: one WorldCore & VoxelTool.
# All edits are ordinary 1.5m radius player-style brushes.
# Neither a detached owner nor SDF cells/portal links are pre-registered.
var runtime:Node
var player:Node3D
var control:Node
var cfg:Dictionary={}
var actions:Array[Dictionary]=[]
var snap:Dictionary={}
var base_owner:=""
var base_capacity:int=0
var side_capacity:int=0
var child_litres:int=0
var split_seen:=false
var merge_seen:=false
var link_result:=""
var link_old:int=0
var link_new:int=0
var capture_paths:Array[String]=[]
var _origin_x:=0.0
var _origin_z:=0.0
var _head:=0.0
var _started_ms:=0
func _initialize()->void:
    call_deferred("_start")
func _at(outward:float,depth:float,lateral:float=0.0)->Vector3:
    return Vector3(_origin_x+outward,_head-depth,_origin_z+lateral)
func _report(reason:String,exit_code:int)->void:
    var data={
        "schema":"dfl4r_gpu_r5_topology_1",
        "status":"PASS" if exit_code==0 else "FAIL",
        "reason":reason,"actions":actions,
        "source_commit":"ca874bf322a36aa599f4fbc84151e89737c99bdf",
        "base_owner":base_owner,"base_capacity_litres":base_capacity,
        "side_capacity_litres":side_capacity,"child_litres":child_litres,
        "split_seen":split_seen,"merge_seen":merge_seen,
        "occupied_link_cut_status":link_result,
        "link_before_litres":link_old,"link_after_litres":link_new,
        "snap":snap,"images":capture_paths,
        "gpu":RenderingServer.get_video_adapter_name()
    }
    var path=OS.get_environment("DFL4R_R5_JSON")
    if not path.is_empty():
        var f=FileAccess.open(path,FileAccess.WRITE)
        if f!=null:
            f.store_string(JSON.stringify(data,"  "))
            f.close()
    if exit_code==0:
        print("DFL4R_GPU_R5_SPLIT_MERGE_CONSERVATIVE_PASS ",JSON.stringify({
            "split":split_seen,"merge":merge_seen,
            "child":child_litres,"link_edit":link_result,
            "ledger":snap.get("ledger_exact",false)}))
    else:
        push_error("DFL4R_GPU_R5_FAIL "+reason)
    quit(exit_code)
func _edit(p:Vector3,solid:bool,stage:String)->bool:
    # Player moves solely to stream LOD0; edit locations are fixed geometrically.
    var head_target:=Vector3(p.x,_head+11.0,p.z+8.0)
    if player.global_position.distance_to(head_target)>10:
        player.global_position=head_target
        for frame in range(10):
            await process_frame
    var deadline:=Time.get_ticks_msec()+25000
    while Time.get_ticks_msec()<deadline:
        if not runtime.world.can_edit_sphere(p,1.5):
            await create_timer(0.10).timeout
            continue
        var before:int=runtime.last_revision
        control.call("_do_edit",p,solid)
        var response:String=String(control.get("last_edit_result"))
        var changed:int=runtime.last_revision
        var error:String=String(runtime.session.get_last_error())
        if response=="deferred" and before==changed:
            # Previous scenario prematurely treated a legitimate G4
            # "wet construction awaits current SDF domain" as permanent.
            # Retry SAME physical stroke only after background revision
            # survey has reconciled wet owner; never move the barrier or
            # reinterpret structural refusal as success.
            if stage=="barrier" and error.find(
                    "wet construction awaits current SDF domain")>=0:
                await create_timer(0.40).timeout
                continue
            if stage=="barrier" or stage=="link":
                actions.append({"stage":stage,"pos":p,"result":response,
                    "reason":error,"revision":changed})
                return false
            await create_timer(0.20).timeout
            continue
        if (response=="accepted" and changed==before+1) or (
            response=="no_effect" and changed==before):
            actions.append({"stage":stage,"pos":p,"result":response,
                "revision":changed})
            snap=runtime.session.dfl3_snapshot()
            if not bool(snap.get("ledger_exact",false)):
                _report("LEDGER_"+stage,6)
                return false
            await create_timer(0.08).timeout
            return true
        actions.append({"stage":stage,"result":response,
            "reason":error,"revision":changed})
        return false
    actions.append({"stage":stage,"result":"timeout",
        "reason":"TERRAIN_UNKNOWN","pos":p})
    return false
func _view(label:String,target:Vector3)->void:
    var cam:Camera3D=player.get_node("Camera3D")
    cam.global_position=target+Vector3(2.5,3.0,2.5)
    cam.look_at(target,Vector3.UP)
    cam.current=true
    for i in range(5):await process_frame
    var path:=OS.get_environment("DFL4R_R5_ROOT").path_join(label+".png")
    if root.get_texture().get_image().save_png(path)==OK:
        capture_paths.append(path)
func _start()->void:
    if DisplayServer.get_name()=="headless" or OS.get_environment("DFL4_DOMAIN_MODE")!="1":
        _report("INTERACTIVE_GPU_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1920,1080))
    root.size=Vector2i(1920,1080)
    var scene:PackedScene=load("res://scenes/v3_dfl_flow_main.tscn")
    if scene==null:
        _report("SCENE_LOAD",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running:
        _report("WORLD_START",4)
        return
    player=runtime.world.get_node("Player")
    control=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    control.set_process(false)
    control.set_process_unhandled_input(false)
    cfg=runtime.fluid_config
    _origin_x=float(cfg["lake_center_x_m"])+float(cfg["lake_radius_m"])
    _origin_z=float(cfg["lake_center_z_m"])
    _head=float(cfg["lake_head_m"])
    _started_ms=Time.get_ticks_msec()
    # Approved 19-stroke real-GPU physically bounded B fixture, unchanged.
    var carve:Array[Vector3]=[]
    for depth in [6.4,7.7,8.9]:carve.append(_at(10.0,float(depth)))
    for z in [-1.2,1.2]:carve.append(_at(10.0,7.8,float(z)))
    for i in range(11):carve.append(_at(9.4-0.86*float(i),6.75-0.50*float(i)))
    for rim in [[0.80,1.45],[-0.20,1.00],[-1.20,0.70]]:
        carve.append(_at(float(rim[0]),float(rim[1])))
    for p in carve:
        if not await _edit(p,false,"initial"):
            _report("INITIAL_B_PHYSICAL_EDIT_DEFERRED",5)
            return
    # Need real water in B before editing wet side arm.
    var deadline:=Time.get_ticks_msec()+75000
    while Time.get_ticks_msec()<deadline:
        snap=runtime.session.dfl3_snapshot()
        for route in snap.get("routes",[]):
            if bool(route.get("certified",false)) and not bool(route.get("is_spill",false)):
                base_owner=String(route.get("receiver_id",""))
                base_capacity=int(route.get("receiver_capacity_litres",0))
                if int(route.get("receiver_volume_litres",0))>3000:
                    break
        if not base_owner.is_empty():
            for route in snap.get("routes",[]):
                if String(route.get("receiver_id",""))==base_owner and int(
                    route.get("receiver_volume_litres",0))>3000:
                    break
            if int(snap.get("total_delivered",0))>3000:break
        await create_timer(0.3).timeout
    if base_owner.is_empty() or base_capacity<=0 or int(snap.get("total_delivered",0))<=3000:
        _report("CERTIFIED_WET_B_NOT_AVAILABLE",7)
        return
    print("DFL4R_GPU_R5_B_INIT cap=",base_capacity,
        " litres=",int(snap.get("total_delivered",0)))
    # Distinct side lobe, 5.5m from the initial B, ordinary SDF carves;
    # connected wet shoulder (z+2..+5.6) from one physical basin.
    for z in [2.0,3.2,4.4,5.6]:
        if not await _edit(_at(10.0,8.0,float(z)),false,"side"):
            _report("R5_SIDE_ARM_NOT_EDITABLE",8)
            return
    for z in [2.0,3.3,4.7]:
        if not await _edit(_at(10.0,6.8,float(z)),false,"side"):
            _report("R5_SIDE_VOLUME_NOT_EDITABLE",9)
            return
    deadline=Time.get_ticks_msec()+35000
    while Time.get_ticks_msec()<deadline:
        snap=runtime.session.dfl3_snapshot()
        for route in snap.get("routes",[]):
            if String(route.get("receiver_id",""))==base_owner:
                side_capacity=maxi(side_capacity,int(route.get("receiver_capacity_litres",0)))
        if side_capacity>base_capacity+1000:break
        await create_timer(0.3).timeout
    if side_capacity<=base_capacity+1000:
        _report("R5_WET_SIDE_CAPACITY_UNPROVEN",10)
        return
    print("DFL4R_GPU_R5_SIDE_PASS capacity_before=",base_capacity,
        " capacity_after=",side_capacity)
    var wall:Array[Vector3]=[]
    for depth in [8.0,6.8,5.6]:
        wall.append(_at(10.0,float(depth),3.7))
    for p in wall:
        if not await _edit(p,true,"barrier"):
            _report("R5_FULL_BARRIER_UNCERTIFIED",11)
            return
        snap=runtime.session.dfl3_snapshot()
        if int(snap.get("detached_basins",0))>0:
            split_seen=true
            for basin in snap.get("basins",[]):
                if String(basin.get("component",""))=="detached_partition":
                    child_litres=maxi(child_litres,int(basin.get("litres",0)))
            break
    if not split_seen or child_litres<=0:
        _report("R5_TRUE_WET_SPLIT_NOT_OBSERVED",12)
        return
    await _view("r5_split",_at(10.0,7.5,4.0))
    # Reverse only the actual accepted wall brushes, plus two ordinary
    # opening-widening strokes, to overcome noninverse MIN/MAX SDF.
    var built:Array[Vector3]=[]
    for event in actions:
        if String(event.get("stage",""))=="barrier" and String(event.get("result",""))=="accepted":
            built.append(event["pos"])
    built.reverse()
    for p in built:
        if not await _edit(p,false,"rejoin"):
            _report("R5_BARRIER_REMOVAL_NOT_EDITABLE",13)
            return
    for dx in [-0.75,0.75]:
        if not await _edit(_at(10.0+float(dx),7.0,3.7),false,"rejoin"):
            _report("R5_REJOIN_WIDENING_NOT_EDITABLE",14)
            return
    deadline=Time.get_ticks_msec()+30000
    while Time.get_ticks_msec()<deadline:
        snap=runtime.session.dfl3_snapshot()
        if int(snap.get("detached_basins",0))==0:
            merge_seen=true
            break
        await create_timer(0.25).timeout
    if not merge_seen:
        _report("R5_PHYSICAL_REJOIN_NOT_OBSERVED",15)
        return
    await _view("r5_rejoin",_at(10.0,7.5,4.0))
    # A physically occupied wet link must be either conservatively sealed
    # or atomically REJECTED if same-side refuge is not SDF certified.
    var target:=Vector3.ZERO
    var route_id:=""
    snap=runtime.session.dfl3_snapshot()
    for route in snap.get("routes",[]):
        if bool(route.get("is_spill",false)) or not bool(route.get("certified",false)):
            continue
        var points:PackedVector3Array=route.get("points",PackedVector3Array())
        if points.size()<10 or int(route.get("volume_litres",0))<=0:continue
        target=points[int(points.size()/2)]
        route_id=String(route.get("id",""))
        link_old=int(route.get("volume_litres",0))
        break
    if route_id.is_empty():
        _report("R5_OCCUPIED_LINK_NOT_PRESENT",16)
        return
    var prev_revision:int=runtime.last_revision
    var link_accepted:bool=await _edit(target,true,"link")
    snap=runtime.session.dfl3_snapshot()
    for route in snap.get("routes",[]):
        if String(route.get("id",""))==route_id:
            link_new=int(route.get("volume_litres",0))
            if link_accepted and bool(route.get("sealed_by_terrain",false)) and link_new==0:
                link_result="SEALED_WITH_CONSERVATION"
            elif not link_accepted and prev_revision==runtime.last_revision and link_new==link_old:
                link_result="ATOMICALLY_REJECTED_NO_SDF_REFUGE"
            break
    if link_result.is_empty() or not bool(snap.get("ledger_exact",false)):
        _report("R5_OCCUPIED_LINK_FAILED_ATOMICITY",17)
        return
    _report("R5_CONSERVATIVE_SPLIT_REJOIN_AND_LINK_GUARD",0)
