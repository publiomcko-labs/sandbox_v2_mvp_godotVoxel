extends "res://tests/rpl2_gpu_smoke.gd"
# A/B treatment starts only AFTER real UNKNOWN, with identical Clipbox
# and original normal edits. No manual streaming requests or fluid births.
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
    var mode:String=OS.get_environment("G20_HALO_WITNESS_MODE")
    if mode not in ["on","off"] or runtime.g20_halo.enabled:
        _finish("HALO_WITNESS_INVALID_CONTROL",40)
        return
    report["halo_mode"]=mode
    report["pre_displacement"]=runtime.g20_halo.get_report()
    var fixed:=Vector3(570,30,570)
    await _move(fixed,120,true)
    var rev:int=runtime.last_revision
    var initial:Dictionary={}
    var until:int=Time.get_ticks_msec()+10000
    while Time.get_ticks_msec()<until and initial.is_empty():
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("HALO_INITIAL_LEDGER",41)
            return
        for p:Dictionary in s.get("parcels",[]):
            if p.get("phase","")!="UNKNOWN":
                continue
            var at:Vector3=p.get("position",Vector3.ZERO)
            if _probe(at).is_empty():
                initial[int(p["id"])]={"point":at,"litres":int(p["litres"])}
                if initial.size()>=16:
                    break
        if initial.is_empty():
            await process_frame
    if initial.is_empty():
        _finish("HALO_INITIAL_UNKNOWN_NOT_PROVEN",42)
        return
    report["initial_unknown"]=initial
    report["fixed_camera"]=fixed
    report["fixed_revision"]=rev
    report["initial_sim_s"]=_snap().get("g20_simulated_seconds",0.0)
    report["initial_halo"]=runtime.g20_halo.get_report()
    runtime.g20_halo.set_active(mode=="on")
    var begun:int=Time.get_ticks_msec()
    var samples:Array=[]
    var resumed:Dictionary={}
    var known:Dictionary={}
    var predicted:bool=false
    var missing:bool=false
    var last_sample:int=-1000
    var bad_viewer:bool=false
    while Time.get_ticks_msec()-begun<15000:
        var s:Dictionary=_snap()
        if player.global_position!=fixed or runtime.last_revision!=rev or not bool(s.get("ledger_exact",false)):
            _finish("HALO_CAMERA_REVISION_OR_LEDGER_CHANGED",43)
            return
        for demand:Dictionary in runtime.last_rpl2_step.get("g20_halo_demands",[]):
            predicted=predicted or bool(demand.get("predicted",false))
            missing=missing or bool(demand.get("missing",false))
        for p:Dictionary in s.get("parcels",[]):
            var id:int=int(p["id"])
            if initial.has(id) and p.get("phase","")=="ACTIVE" and not resumed.has(id):
                if int(p["litres"])==int(initial[id]["litres"]):
                    resumed[id]={"latency_ms":Time.get_ticks_msec()-begun,"litres":p["litres"],"position":p["position"]}
        var elapsed:int=Time.get_ticks_msec()-begun
        if elapsed-last_sample>=500:
            last_sample=elapsed
            for id:int in initial:
                if not known.has(id):
                    var q:Dictionary=_probe(initial[id]["point"])
                    if not q.is_empty():
                        known[id]={"latency_ms":elapsed,"sdf":q["sdf"],"revision":q["revision"]}
            var halo:Dictionary=runtime.g20_halo.get_report()
            for lease:Dictionary in halo.get("leases",[]):
                if lease["requires_visuals"] or lease["requires_collisions"]:
                    bad_viewer=true
            var step:Dictionary=runtime.last_rpl2_step
            samples.append({"elapsed_ms":elapsed,"sim_s":s.get("g20_simulated_seconds",0.0),"mobile_litres":s.get("parcel_litres",0),"stored_litres":s.get("reservoir_litres",0),"fps":Engine.get_frames_per_second(),"halo":halo,"step":step})
        await process_frame
    report["known_initial_positions"]=known
    report["resumed_same_id_same_litres"]=resumed
    report["predicted_demand_seen"]=predicted
    report["missing_demand_seen"]=missing
    report["halo_samples"]=samples
    var active_report:Dictionary=runtime.g20_halo.get_report()
    report["active_report"]=active_report
    if bad_viewer or int(active_report["peak_viewers"])>2:
        _finish("HALO_VIEWER_BUDGET_OR_FLAGS",44)
        return
    # Separate idle service witness: freeze physics, submit no requests.
    # This proves lease expiry, NOT a cold reservoir physics benchmark.
    runtime.set_process(false)
    var idle_begin:int=Time.get_ticks_msec()
    while Time.get_ticks_msec()-idle_begin<3500:
        runtime.g20_halo.update_demands({})
        await process_frame
    var idle:Dictionary=runtime.g20_halo.get_report()
    report["idle_report"]=idle
    if int(idle["active_viewers"])!=0 or int(idle["pending"])!=0 or int(idle["created"])!=int(active_report["created"]):
        _finish("HALO_IDLE_LEASE_NOT_RELEASED",45)
        return
    if not missing:
        _finish("HALO_MISSING_DEMAND_NOT_OBSERVED",46)
        return
    if mode=="on":
        var causal:bool=false
        for id:int in resumed:
            if known.has(id):
                causal=true
        if not causal or int(active_report["ready_witnesses"])<=0 or int(active_report["created"])<=0:
            _finish("HALO_CAUSAL_RESUME_NOT_PROVEN",47)
            return
    elif not known.is_empty() or not resumed.is_empty() or int(active_report["created"])!=0:
        _finish("HALO_CONTROL_RECOVERED_WITHOUT_TREATMENT",48)
        return
    print("G204_CAUSAL_WITNESS_PASS mode=",mode," unknown=",initial.size()," known=",known.size()," resumed=",resumed.size()," released=",idle["released"])
    _finish("G204_CAUSAL_HALO_ONLY_"+mode,0)
