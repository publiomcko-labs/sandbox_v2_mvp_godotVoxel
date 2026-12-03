extends "res://tests/rpl2_gpu_smoke.gd"
# G20.1 only: real interactive GPU, normal edits, actual temporal receipt.
# No requirement to create a secondary owner, spill or complete R14.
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
    var edits:Array[Vector3]=[]
    # Same source trench and receiving depression as the established smoke
    # fixture; omit the independent outlet and B->C spill campaign.
    for n in range(20):
        var x:float=108.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for n in range(13):
        var x:float=109.0+float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for p in [Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
            Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5),
            Vector3(121,1.6,27),Vector3(122,1.3,27),
            Vector3(123,1.3,27),Vector3(124,1.6,27),
            Vector3(123,0.3,27),Vector3(123,0.3,28)]:
        edits.append(p)
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            _finish(String(report["reason"]),10)
            return
        if not bool(_snap().get("ledger_exact",false)):
            _finish("LEDGER_AFTER_EDIT",11)
            return
    var revision:int=runtime.last_revision
    var initial:Dictionary=_snap()
    var t0:float=float(initial.get("g20_simulated_seconds",-1.0))
    if t0<0 or absf(float(initial.get("g20_retention_seconds",0))-2.0)>0.0001 or absf(float(initial.get("g20_tolerance_m",0))-0.05)>0.0001:
        _finish("G20_MISSING_CONFIG",22)
        return
    await _move(Vector3(107,18,35),60)
    var deadline:int=Time.get_ticks_msec()+120000
    var verified:bool=false
    var max_age:float=0.0
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)) or runtime.last_revision!=revision:
            _finish("G20_LEDGER_OR_REVISION",23)
            return
        _inspect(s)
        var receipt:Dictionary=s.get("g20_last_candidate",{})
        var elapsed:float=float(s.get("g20_simulated_seconds",0))-t0
        for p in s.get("parcels",[]):
            max_age=maxf(max_age,float(p.get("g20_retention_s",0)))
            if bool(p.get("g20_candidate",false)):
                if float(p.get("g20_retention_s",0))<1.999999 or not bool(p.get("g20_floor_contact",false)) or not bool(p.get("g20_current_known",false)):
                    _finish("G20_INVALID_CANDIDATE",24)
                    return
        if int(receipt.get("id",0))>0 and int(receipt.get("revision",-1))==revision and float(receipt.get("age_s",0))>=1.999999 and elapsed>=2.0:
            var floor:Vector3=receipt.get("floor",Vector3.ZERO)
            var above:Dictionary=_probe(floor+Vector3(0,0.03,0))
            var below:Dictionary=_probe(floor-Vector3(0,0.03,0))
            if not above.is_empty() and not below.is_empty() and float(above.get("sdf",0))>0.0 and float(below.get("sdf",0))<0.0:
                report["g20_receipt"]=receipt
                report["g20_floor_above_sdf"]=above.get("sdf")
                report["g20_floor_below_sdf"]=below.get("sdf")
                report["g20_elapsed_simulated_s"]=elapsed
                report["g20_selected"]=int(s.get("survey_reasons",{}).get("g20_temporal_candidate_selected",0))
                verified=true
                break
        await create_timer(0.15).timeout
    report["g20_max_age_s"]=max_age
    report["g20_floor_verified"]=verified
    if not verified or not bool(report["emission_seen"]) or int(report.get("g20_selected",0))<=0:
        _finish("G20_TEMPORAL_FLOOR_NOT_PROVEN",25)
        return
    print("G20_1_REAL_GPU_PASS receipt=",report["g20_receipt"]," age=",report["g20_elapsed_simulated_s"])
    _finish("G20_1_REAL_GPU_TEMPORAL_FOCAL",0)
