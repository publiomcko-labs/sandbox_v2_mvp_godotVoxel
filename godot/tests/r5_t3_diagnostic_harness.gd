extends SceneTree
# T3 diagnostic ONLY: unchanged R5 fixture and authoritative post-CSG SDF. No T4 changes.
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
var t3:Dictionary={}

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

    # T3 only: preserve all three original barrier centers; do not
    # attempt rejoin, link cut or repair in this diagnostic campaign.
    var wall:Array[Vector3]=[]
    for depth in [8.0,6.8,5.6]:
        wall.append(_at(10.0,float(depth),3.7))
    for p in wall:
        if not await _edit(p,true,"barrier"):
            await _t3_diagnose("BARRIER_REFUSED")
            _t3_report("BARRIER_REFUSED")
            return
    await _t3_diagnose("THREE_ACCEPTED")
    _t3_report("POST_CSG_AUDIT")
    return

func _t3_route(s:Dictionary)->Dictionary:
    for item in s.get("routes",[]):
        if String(item.get("receiver_id",""))==base_owner:
            return item
    return {}

func _t3_lite_route(r:Dictionary)->Dictionary:
    var out:Dictionary={}
    for key in ["id","owner","receiver_id","certified","certificate_state",
            "capacity_dirty","capacity_shrink_pending",
            "receiver_domain_revision","receiver_capacity_litres",
            "receiver_volume_litres","receiver_head_m",
            "receiver_center","certificate_bottom_m","receiver_spill_head_m",
            "volume_litres","sealed_by_terrain","is_spill"]:
        if r.has(key):out[key]=r[key]
    return out

func _t3_report(reason:String)->void:
    var data:Dictionary={
        "schema":"dfl4r_r5_t3_sdf_diagnostic_1",
        "status":"DIAGNOSTIC_ONLY","full_R5_gate":"NOT_EXECUTED",
        "reason":reason,"runtime_source":"94de4c86e1278c2b9ebd8bb2955c398801ebdcea",
        "terrain_revision":runtime.last_revision,
        "original_barrier_centers":[_at(10.0,8.0,3.7),_at(10.0,6.8,3.7),_at(10.0,5.6,3.7)],
        "actions":actions,"diagnostic":t3,
        "ledger_exact":bool(snap.get("ledger_exact",false)),
        "gpu":RenderingServer.get_video_adapter_name()
    }
    var path:String=OS.get_environment("DFL4R_R5_JSON")
    var f:FileAccess=FileAccess.open(path,FileAccess.WRITE)
    if f==null:
        push_error("T3_EVIDENCE_FILE_FAILURE")
        quit(21)
        return
    f.store_string(JSON.stringify(data,"  "))
    f.close()
    print("DFL4R_GPU_R5_T3_DIAGNOSTIC_ONLY ",JSON.stringify({
        "sync":t3.get("recertification_synced",false),
        "wet_components":t3.get("wet_components",{}).get("count",-1),
        "runtime_detached":t3.get("runtime_detached",-1),
        "ledger":bool(snap.get("ledger_exact",false))}))
    quit(0)

func _t3_diagnose(edit_state:String)->void:
    # The legacy harness asserted immediately while domain_revision=28,
    # terrain_revision=29, and capacity_dirty=true. Wait for revision
    # convergence before inspecting geometric connectivity.
    var begin:int=Time.get_ticks_msec()
    var deadline:int=begin+45000
    var r:Dictionary={}
    var synced:bool=false
    while Time.get_ticks_msec()<deadline:
        snap=runtime.session.dfl3_snapshot()
        r=_t3_route(snap)
        if not r.is_empty() and not bool(r.get("capacity_dirty",true)) and (
                int(r.get("receiver_domain_revision",-1))==runtime.last_revision):
            synced=true
            break
        await create_timer(0.25).timeout
    # Freeze the hydraulic caller, not the VoxelTools terrain, for a
    # revision/head-consistent read-only SDF survey; never change geometry.
    runtime.set_process(false)
    snap=runtime.session.dfl3_snapshot()
    r=_t3_route(snap)
    t3["edit_state"]=edit_state
    t3["recertification_synced"]=synced
    t3["wait_ms"]=Time.get_ticks_msec()-begin
    t3["current_revision"]=runtime.last_revision
    t3["route"]=_t3_lite_route(r)
    t3["runtime_detached"]=int(snap.get("detached_basins",0))
    t3["ledger_exact"]=bool(snap.get("ledger_exact",false))
    var basin_summaries:Array=[]
    for basin in snap.get("basins",[]):
        basin_summaries.append({
            "id":basin.get("id",""),"component":basin.get("component",""),
            "parent":basin.get("parent",""),
            "litres":basin.get("litres",0),
            "capacity_litres":basin.get("capacity_litres",0),
            "head_m":basin.get("head_m",0),
            "revision":basin.get("revision",-1)})
    t3["basins"]=basin_summaries
    if r.is_empty():
        t3["geometry_status"]="NO_RECEIVER_ROUTE"
        return
    var center:Vector3=r.get("receiver_center",Vector3(101.25,-5.25,27.0))
    var h:float=float(r.get("receiver_head_m",-3.5))
    var bottom:float=float(r.get("certificate_bottom_m",-5.25))
    var spacing:float=0.75
    var origin:Vector3=Vector3(center.x-7.5,bottom-0.75,center.z-7.5)
    var limits:Vector3i=Vector3i(21,
        maxi(1,int(floor((maxf(h+1.5,1.5)-origin.y)/spacing))+1),23)
    var air:Dictionary={}
    var unknown:int=0
    var solids:int=0
    var mismatched_revision:int=0
    var probes:int=0
    for xi in range(limits.x):
        for yi in range(limits.y):
            for zi in range(limits.z):
                var id:=Vector3i(xi,yi,zi)
                var pos:Vector3=origin+Vector3(xi,yi,zi)*spacing
                var q:Dictionary=runtime.session.dfl4_sdf_probe(runtime.world,pos)
                probes+=1
                if not bool(q.get("known",false)):
                    unknown+=1
                    continue
                if int(q.get("revision",-1))!=runtime.last_revision:
                    mismatched_revision+=1
                    continue
                if float(q.get("sdf",0.0))>0.16:
                    air[id]=float(q["sdf"])
                else:
                    solids+=1
    t3["probe_source"]="V3WorldSession.dfl4_sdf_probe -> RevisionedVoxelProbe(VoxelTool) after CSG"
    t3["grid"]={"origin":origin,"spacing_m":spacing,"dims":limits,
        "head_m":h,"bottom_m":bottom,"samples":probes,
        "unknown":unknown,"revision_mismatch":mismatched_revision,
        "solid":solids,"air":air.size(),
        "scope":"bounded receiver neighbourhood; non-global",
        "classification":"SDF>0.16m, six-face links require positive midpoint SDF"}
    t3["wet_components"]=_t3_components(air,origin,limits,spacing,h,true)
    t3["air_components"]=_t3_components(air,origin,limits,spacing,h,false)
    # Cross-section at the ORIGINAL wall, not a new proposed placement:
    # SDF signed readings reveal under/over/side bypass opportunities.
    var section:Array=[]
    for y in [-6.0,-5.25,-4.5,-3.75,-3.0,-2.25,-1.5,-0.75,0.0,0.75,1.5]:
        var samples:Array=[]
        for x in [99.5,101.0,102.5]:
            for z in [29.95,30.7,31.45]:
                var q:Dictionary=runtime.session.dfl4_sdf_probe(
                    runtime.world,Vector3(x,float(y),z))
                samples.append({"x":x,"z":z,"known":q.get("known",false),
                    "sdf":q.get("sdf",null)})
        section.append({"y":y,"samples":samples})
    t3["original_barrier_xz_section"]=section
    t3["geometry_status"]="SDF_GRID_CAPTURED" if unknown==0 else "SDF_GRID_HAS_UNKNOWN"

func _t3_components(air:Dictionary,origin:Vector3,limits:Vector3i,
        step:float,h:float,wet_only:bool)->Dictionary:
    var seen:Dictionary={}
    var pieces:Array=[]
    var unknown_edges:int=0
    var dims:Array[Vector3i]=[
        Vector3i(1,0,0),Vector3i(-1,0,0),
        Vector3i(0,1,0),Vector3i(0,-1,0),
        Vector3i(0,0,1),Vector3i(0,0,-1)]
    for start in air.keys():
        if seen.has(start):continue
        var first_pos:Vector3=origin+Vector3(start)*step
        if wet_only and first_pos.y>h:continue
        var queue:Array[Vector3i]=[start]
        seen[start]=true
        var index:int=0
        var wet_cells:int=0
        var left:int=0
        var right:int=0
        var boundary:int=0
        var min_y:float=100000.0
        var max_y:float=-100000.0
        var min_z:float=100000.0
        var max_z:float=-100000.0
        while index<queue.size():
            var at:Vector3i=queue[index]
            index+=1
            var p:Vector3=origin+Vector3(at)*step
            if p.y<=h:wet_cells+=1
            if p.z<29.95:left+=1
            if p.z>31.45:right+=1
            min_y=minf(min_y,p.y)
            max_y=maxf(max_y,p.y)
            min_z=minf(min_z,p.z)
            max_z=maxf(max_z,p.z)
            if at.x==0 or at.x==limits.x-1 or at.y==0 or (
                    at.y==limits.y-1) or at.z==0 or at.z==limits.z-1:
                boundary+=1
            for delta in dims:
                var nb:Vector3i=at+delta
                if not air.has(nb) or seen.has(nb):continue
                var other:Vector3=origin+Vector3(nb)*step
                if wet_only and other.y>h:continue
                var mid:Dictionary=runtime.session.dfl4_sdf_probe(
                    runtime.world,(p+other)*0.5)
                if not bool(mid.get("known",false)) or int(
                        mid.get("revision",-1))!=runtime.last_revision:
                    unknown_edges+=1
                    continue
                if float(mid.get("sdf",0.0))<=0.16:continue
                seen[nb]=true
                queue.append(nb)
        pieces.append({
            "cells":queue.size(),"wet_cells":wet_cells,
            "wet_volume_grid_litres_estimate":roundi(wet_cells*step*step*step*1000.0),
            "left_cells":left,"right_cells":right,
            "spans_original_barrier":left>0 and right>0,
            "touches_survey_boundary":boundary>0,
            "boundary_cells":boundary,"min_y":min_y,"max_y":max_y,
            "min_z":min_z,"max_z":max_z,
            "representative":first_pos})
    pieces.sort_custom(func(a:Dictionary,b:Dictionary)->bool:
        return int(a["cells"])>int(b["cells"]))
    return {"count":pieces.size(),"components":pieces.slice(0,24),
        "unknown_midpoint_edges":unknown_edges,
        "sampled_grid_not_exact_owner_capacity":true}
