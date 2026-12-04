extends SceneTree
# RPL2 physical integration gate. Only Godot's normal edit controller and
# authoritative revisioned Voxel Tools SDF; no injected routes or receivers.
var runtime:Node
var player:Node3D
var controller:Node
var baseline:int=0
var _unknown_ids:Dictionary={}
# Explicit availability fault injection only in the historical unload phase.
# Normal flow, edits, 45s deadline and all original gates are unchanged.
var _g204_fault_observing:bool=false
var _g204_fault_revision:int=-1
var _g204_fault_initial:Dictionary={}
var _g204_fault_resumed:Dictionary={}
var report:Dictionary={
    "schema":"rpl2_real_gpu_1","status":"FAIL","reason":"unfinished",
    "edits":[],"ledger_checks":0,"emission_seen":false,
    "basin_seen":false,"spill_seen":false,"chain_seen":false,
    "b_emitted_litres":0,"c_received_litres":0,"c_basin_id":"",
    "b_basin_id":"","caves":[],
    "multiple_source_outlets":false,"source_outlet_count":0,
    "unknown_seen":false,"resume_without_edit":false,
    "same_id_resumed":false,"F9":false}
func _initialize()->void:
    call_deferred("_run")
func _move(where:Vector3,frames:int=18,observe:bool=false)->void:
    player.global_position=where
    for i in range(frames):
        await process_frame
        if observe and runtime!=null and runtime.running:
            _inspect(_snap())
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
    var source:String=String(s.get("primary_owner",""))
    var live_source:Array=[]
    for o in s.get("openings",[]):
        if String(o.get("source",""))==source and int(
                o.get("emitted_litres",0))>0:
            report["emission_seen"]=true
            live_source.append(o)
    report["source_outlet_count"]=maxi(
        int(report.get("source_outlet_count",0)),live_source.size())
    for i in range(live_source.size()):
        for k in range(i+1,live_source.size()):
            if Vector3(live_source[i].get("exit",Vector3.ZERO)).distance_to(
                    Vector3(live_source[k].get("exit",Vector3.ZERO)))>2.0:
                report["multiple_source_outlets"]=true
    var basins:Array=s.get("basins",[])
    var basin_by_id:Dictionary={}
    for b in basins:
        var bid:String=String(b.get("id",""))
        basin_by_id[bid]=b
        if int(b.get("received_litres",0))>0:
            report["basin_seen"]=true
    for o in s.get("openings",[]):
        var bid:String=String(o.get("source",""))
        if not basin_by_id.has(bid):
            continue
        # A secondary transport event can now reuse a parcel instead
        # of emitting a new one. The physical arrival gate is unchanged.
        var transported:int=int(o.get("transported_litres",0))
        if transported<=0:
            continue
        report["b_emitted_litres"]=maxi(int(report.get("b_emitted_litres",0)),int(o.get("emitted_litres",0)))
        report["b_relay_litres"]=maxi(int(report.get("b_relay_litres",0)),int(o.get("relay_litres",0)))
        var current:int=int(report.get("b_transported_litres",0))
        if transported>current:
            report["b_transported_litres"]=transported
            report["b_basin_id"]=bid
        # A rim and high head alone are NOT a delivered overflow.
        report["spill_seen"]=true
        for receiver in basins:
            var rid:String=String(receiver.get("id",""))
            if rid==bid:
                continue
            var from:Dictionary=receiver.get("received_from_outlet_litres",{})
            var arrived:int=int(from.get(o.get("id",""),0))
            if arrived>0:
                report["chain_seen"]=true
                report["b_basin_id"]=bid
                report["c_basin_id"]=rid
                report["c_received_litres"]=arrived
    for p in s.get("parcels",[]):
        var id:int=int(p.get("id",-1))
        var phase:String=String(p.get("phase",""))
        if _g204_fault_observing and runtime.last_revision==_g204_fault_revision:
            if phase=="UNKNOWN" and _g204_fault_initial.size()<16 and not _g204_fault_initial.has(id):
                var at:Vector3=p.get("position",Vector3.ZERO)
                if _probe(at).is_empty():
                    _g204_fault_initial[id]={"point":at,"litres":int(p.get("litres",0))}
            elif phase=="ACTIVE" and _g204_fault_initial.has(id) and not _g204_fault_resumed.has(id):
                if int(p.get("litres",0))==int(_g204_fault_initial[id]["litres"]):
                    var known:Dictionary=_probe(_g204_fault_initial[id]["point"])
                    if not known.is_empty() and int(known.get("revision",-1))==_g204_fault_revision:
                        _g204_fault_resumed[id]={"litres":int(p["litres"]),"revision":_g204_fault_revision,"sdf":known["sdf"]}
        if phase=="UNKNOWN":
            report["unknown_seen"]=true
            _unknown_ids[id]=true
        elif phase=="ACTIVE" and _unknown_ids.has(id):
            report["same_id_resumed"]=true
    # RPL1 only increments this counter on SuspendedUnknown->Active for
    # the SAME ID. Observe it per rendered frame across the GPU residency
    # transition, including parcels absorbed before the next JSON snapshot.
    if bool(report["unknown_seen"]) and int(
            s.get("last_step_resumed",0))>0:
        report["same_id_resumed"]=true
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
            "openings":snap.get("openings",[]),
            "survey_reasons":snap.get("survey_reasons",{}),
            "last_survey_reason":snap.get("last_survey_reason","none"),
            "last_survey_position":snap.get("last_survey_position",Vector3.ZERO),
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
    # Separate physical margin breach in another polar sector, connected
    # to the original trench by an ordinary diagonal brush. No solver
    # emitter is injected: on_edit must discover and certify the second lip
    # in revisioned VoxelTools SDF; both must actually emit positive litres.
    for i in range(18):
        edits.append(Vector3(85.0+float(i),4.10,33))
    for p in [Vector3(100,3.25,33),Vector3(101,3.20,32),
            Vector3(102,3.20,31),Vector3(103,3.25,30),
            Vector3(104,3.30,29),Vector3(105,3.35,28),
            Vector3(106,3.40,27)]:
        edits.append(p)
    # A shallow excavated depression at the end is a *real edit*, not a
    # seeded RPL recipient. Geometric certification decides whether it
    # deserves reservoir ownership.
    for p in [Vector3(121,1.6,27),Vector3(122,1.3,27),
            Vector3(123,1.3,27),Vector3(124,1.6,27),
            Vector3(123,0.3,27),Vector3(123,0.3,28)]:
        edits.append(p)
    # C is NOT an injected owner. The second downstream depression and
    # connecting saddle are only ordinary VoxelTool player brush edits.
    # The native RPL alone decides whether B has a certified crest and
    # whether any physically transported litres can actually arrive in C.
    for i in range(21):
        var x:float=125.0+float(i)
        edits.append(Vector3(x,3.05-0.035*(x-125.0),27))
    for p in [Vector3(145,1.5,27),Vector3(146,1.3,27),
            Vector3(147,1.3,27),Vector3(148,1.5,27),
            Vector3(147,0.3,27),Vector3(147,0.3,28)]:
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
        if bool(report["chain_seen"]):
            break
        await create_timer(0.35).timeout
    if not bool(report["emission_seen"]):
        _finish("NO_REAL_SHORE_EMISSION",13)
        return
    # UNKNOWN by real camera/terrain streaming displacement, never a fake SDF.
    # Reset earlier survey transient UNKNOWNs: the gate is specifically
    # unloading and resuming a parcel with no terrain edit during this test.
    # G20.4's prefetch can prevent the camera displacement from ever
    # unloading the active data. Release ONLY the extra test-time leases,
    # then let Voxel Tools itself unload; never synthesize UNKNOWN.
    if runtime.g20_halo==null or not runtime.g20_halo.enabled:
        _finish("G204_NORMAL_HALO_NOT_ACTIVE",40)
        return
    _g204_fault_revision=runtime.last_revision
    report["g204_pre_fault_halo"]=runtime.g20_halo.get_report()
    report["g204_pre_fault_chain"]={"chain_seen":report["chain_seen"],"sim_s":_snap().get("g20_simulated_seconds",0.0)}
    runtime.g20_halo.set_active(false)
    if int(runtime.g20_halo.get_report()["active_viewers"])!=0:
        _finish("G204_FAULT_LEASE_RELEASE_FAILED",41)
        return
    _g204_fault_observing=true
    _unknown_ids.clear()
    report["unknown_seen"]=false
    report["same_id_resumed"]=false
    await _move(Vector3(570,30,570),120,true)
    var unknown_time:int=Time.get_ticks_msec()+10000
    while Time.get_ticks_msec()<unknown_time:
        _inspect(_snap())
        if bool(report["unknown_seen"]) and not _g204_fault_initial.is_empty():
            break
        await create_timer(0.3).timeout
    report["g204_fault_initial"]=_g204_fault_initial
    if _g204_fault_initial.is_empty() or runtime.last_revision!=_g204_fault_revision:
        runtime.g20_halo.set_active(true)
        _finish("G204_REAL_UNLOAD_NOT_PROVEN",42)
        return
    runtime.g20_halo.set_active(true)
    await _move(Vector3(107,18,35),120,true)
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
        if active and bool(report["unknown_seen"]) and bool(
                report["same_id_resumed"]) and not _g204_fault_resumed.is_empty():
            report["resume_without_edit"]=true
            break
        await process_frame
    _g204_fault_observing=false
    report["g204_fault_resumed"]=_g204_fault_resumed
    report["g204_fault_revision"]=_g204_fault_revision
    report["g204_post_fault_halo"]=runtime.g20_halo.get_report()
    if _g204_fault_resumed.is_empty() or runtime.last_revision!=_g204_fault_revision or not runtime.g20_halo.enabled:
        _finish("G204_REAL_SAME_ID_MASS_RESUME_NOT_PROVEN",43)
        return
    # Isolated dry karst: no actual RPL parcel or reservoir may enter the
    # pre-existing sealed deep cave solely because X/Z coordinates match.
    var cave:Vector3=Vector3(112,-80,48)
    await _move(cave+Vector3(0,6,0),100)
    var air:Dictionary=_probe(cave)
    var dry:bool=true
    var rock_shell:bool=not air.is_empty() and float(
        air.get("sdf",-1.0))>0.6
    var shell_samples:Array=[]
    for axis in [Vector3.RIGHT,Vector3.LEFT,Vector3.UP,
            Vector3.DOWN,Vector3.FORWARD,Vector3.BACK]:
        var shell:Dictionary=_probe(cave+axis*11.0)
        shell_samples.append(shell.get("sdf","UNKNOWN"))
        if shell.is_empty() or float(shell.get("sdf",1.0))>0.16:
            rock_shell=false
    for p in _snap().get("parcels",[]):
        if Vector3(p.get("position",Vector3.ZERO)).distance_to(cave)<12:
            dry=false
    for b in _snap().get("basins",[]):
        if Vector3(b.get("center",Vector3.ZERO)).distance_to(cave)<12:
            dry=false
    report["caves"].append({"location":cave,"air_known":not air.is_empty(),
                           "dry":dry,"rock_shell":rock_shell,
                           "shell_sdf":shell_samples})
    if not dry or not rock_shell:
        _finish("DRY_CAVE_OPEN_OR_WET",16)
        return
    # Final authoritative observation must be consumed before the
    # delivered-volume gates. In RPL3 10x a real B2 -> C1 intake of 10 L
    # appeared after the last periodic _inspect, while final F9 correctly
    # recorded the provenance. Do not fail on a stale boolean when an
    # exact, positive, cross-owner receipt is present in the SAME snapshot.
    # This does not inject a receiver, change thresholds or extend time.
    _inspect(_snap())
    if not bool(report["basin_seen"]):
        _finish("NO_CERTIFIED_RECEIVING_BASIN",17)
        return
    if not bool(report["multiple_source_outlets"]):
        _finish("NO_TWO_DISTINCT_POSITIVE_SOURCE_OUTLETS",21)
        return
    if not bool(report["spill_seen"]):
        _finish("NO_EFFECTIVE_B_OUTFLOW",18)
        return
    if not bool(report["chain_seen"]) or int(report["c_received_litres"])<=0:
        _finish("NO_POSITIVE_B_TO_C_TRANSFER",20)
        return
    if not bool(report["unknown_seen"]) or not bool(report["resume_without_edit"]):
        _finish("UNKNOWN_RESUME_NOT_PROVEN",19)
        return
    _finish("RPL2_FOCAL_REAL_GPU",0)
