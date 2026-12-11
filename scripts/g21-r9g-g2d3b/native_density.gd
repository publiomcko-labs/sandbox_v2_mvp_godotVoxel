extends "res://tests/rpl2_gpu_smoke.gd"
# G2d-3b preflight: NORMAL physical VoxelTool edit controller, never
# synthetic water, owner, route, or parcel. Replays documented G21 A/B/C
# excavations. Uses PREVIOUS pinned Native DLL only to determine whether
# an actual >=128 parcel workload is reachable; does NOT qualify new DLL.
func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("R9G_G2D3B_INTERACTIVE_GPU_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        _finish("R9G_G2D3B_SCENE_MISSING",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("R9G_G2D3B_NATIVE_DISABLED",4)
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
        _finish("R9G_G2D3B_SOURCE_ABSENT",5)
        return
    report["schema"]="r9g-g2d3b-density-probe-v1"
    report["source_sha"]=OS.get_environment("RPL2_RUNTIME_SHA")
    report["candidate_sha"]=OS.get_environment("G20_RUNTIME_SHA")
    report["dll_sha256"]=OS.get_environment("RPL2_NATIVE_SHA256")
    report["engine_sha256"]=OS.get_environment("RPL2_GODOT_SHA256")
    report["evidence_class"]="DENSITY_ONLY_NOT_PERFORMANCE"
    report["trials"]=[]
    # Historical, normal G21 shoreline/saddle/cavern edits; 95 brushes.
    var edits:Array[Vector3]=[]
    for n in range(20):
        var x:float=108.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for n in range(13):
        var x:float=109.0+float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    edits.append_array([Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
        Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5)])
    for i in range(18):
        edits.append(Vector3(85.0+float(i),4.10,33))
    edits.append_array([Vector3(100,3.25,33),Vector3(101,3.20,32),
        Vector3(102,3.20,31),Vector3(103,3.25,30),
        Vector3(104,3.30,29),Vector3(105,3.35,28),Vector3(106,3.40,27)])
    edits.append_array([Vector3(121,1.6,27),Vector3(122,1.3,27),
        Vector3(123,1.3,27),Vector3(124,1.6,27),
        Vector3(123,0.3,27),Vector3(123,0.3,28)])
    for i in range(21):
        var x:float=125.0+float(i)
        edits.append(Vector3(x,3.05-0.035*(x-125.0),27))
    edits.append_array([Vector3(145,1.5,27),Vector3(146,1.3,27),
        Vector3(147,1.3,27),Vector3(148,1.5,27),
        Vector3(147,0.3,27),Vector3(147,0.3,28)])
    if edits.size()!=95:
        _finish("R9G_G2D3B_EDIT_SCHEDULE_WRONG",6)
        return
    report["edit_plan_count"]=edits.size()
    var accepted:int=0
    var peak:int=0
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            _finish("R9G_G2D3B_EDIT_FAILED",7)
            return
        var last:Dictionary=report["edits"].back()
        if last.has("revision"):
            accepted+=1
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("R9G_G2D3B_EDIT_LEDGER_FAILED",8)
            return
        peak=maxi(peak,s.get("parcels",[]).size())
    await _move(Vector3(107,18,35),45)
    var start:Dictionary=_snap()
    var sim0:float=float(start.get("g20_simulated_seconds",0.0))
    var end_sim:float=sim0+30.0
    var deadline:int=Time.get_ticks_msec()+120000
    var next:float=sim0
    var final_sim:float=sim0
    var observations:int=0
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("R9G_G2D3B_FEED_LEDGER_FAILED",9)
            return
        var sim:float=float(s.get("g20_simulated_seconds",0.0))
        final_sim=sim
        peak=maxi(peak,s.get("parcels",[]).size())
        if sim>=next:
            observations+=1
            report["trials"].append({"sim_s":sim,
                "parcels":s.get("parcels",[]).size(),
                "ledger_exact":true,
                "revision":runtime.last_revision})
            next=sim+1.0
        if sim>=end_sim:
            break
        await create_timer(.12).timeout
    report["density"]={"peak_parcels":peak,
        "minimum_for_native":128,
        "accepted_edits":accepted,
        "planned_edits":edits.size(),
        "observations":observations,
        "start_sim_s":sim0,"end_sim_s":final_sim,
        "native_candidate_built":false,
        "performance_qualified":false}
    if accepted<80 or observations<10 or final_sim<end_sim-.1:
        _finish("R9G_G2D3B_DENSITY_INSTRUMENT_INCOMPLETE",10)
        return
    if peak<128:
        print("R9G_G2D3B_DENSITY_INSUFFICIENT peak=",peak,
            " edits=",accepted," samples=",observations)
        _finish("R9G_G2D3B_DENSITY_INSUFFICIENT",0)
        return
    print("R9G_G2D3B_REAL_DENSITY_REACHED peak=",peak,
        " edits=",accepted," samples=",observations)
    _finish("R9G_G2D3B_REAL_DENSITY_REACHED",0)
