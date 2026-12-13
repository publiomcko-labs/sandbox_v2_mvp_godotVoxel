extends "res://tests/rpl2_gpu_smoke.gd"
# G2f phase 1: original 95 physical brushes, 60 simulated seconds after edits.
# No feed pauses/radials, no G2e flags, no synthetic water or geometry.
func _record(s:Dictionary,phase:String,index:int)->void:
    var step:Dictionary=runtime.last_rpl2_step
    var heads:Array=[]
    for b:Dictionary in s.get("basins",[]):
        heads.append({"id":b.get("id",""),"revision":b.get("revision",-1),
            "generation":b.get("surface_generation",0),"physical_head_m":b.get("head_m",0.0),
            "litres":b.get("litres",0),"dirty":b.get("geometry_dirty",false)})
    var row:Dictionary={"phase":phase,"index":index,"sim_s":s.get("g20_simulated_seconds",0.0),
        "revision":runtime.last_revision,"ledger_exact":s.get("ledger_exact",false),
        "basins":s.get("basins",[]).size(),"parcel_count":s.get("parcels",[]).size(),
        "physical_heads":heads,"profile":step.get("g2f_profile",{}),
        "enabled":step.get("g2f_enabled",false),"profile_enabled":step.get("g2f_profile_enabled",false),
        "other_flags":[step.get("g2a_fast_sweep_enabled",false),step.get("g2d_cache_requested",false),
            step.get("g2c_enabled",false),step.get("g2c_profile_enabled",false),
            step.get("g2b_enabled",false),step.get("g2b_profile_enabled",false),
            step.get("g2e_enabled",false),step.get("g2e_early_enabled",false),
            step.get("g2e_fair_enabled",false),step.get("g2e_profile_enabled",false)]}
    report["samples"].append(row)

func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("G2F_INTERACTIVE_GPU_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        _finish("G2F_SCENE_MISSING",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("G2F_NATIVE_DISABLED",4)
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
        _finish("G2F_SOURCE_ABSENT",5)
        return
    report["schema"]="r9g-g2f-phase1-native-v1"
    report["source_sha"]=OS.get_environment("RPL2_RUNTIME_SHA")
    report["dll_sha256"]=OS.get_environment("RPL2_NATIVE_SHA256")
    report["engine_sha256"]=OS.get_environment("RPL2_GODOT_SHA256")
    report["g2f_mode"]=OS.get_environment("R9G_G2F_INTAKE")
    report["initial_source_litres"]=baseline
    report["samples"]=[]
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
        _finish("G2F_EDIT_PLAN_WRONG",6)
        return
    var accepted:int=0
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            _finish("G2F_EDIT_FAILED",7)
            return
        if report["edits"].back().has("revision"):
            accepted+=1
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("G2F_EDIT_LEDGER_FAIL",8)
            return
        _inspect(s)
        _record(s,"edit",i)
    await _move(Vector3(107,18,35),45)
    var start:float=float(_snap().get("g20_simulated_seconds",0.0))
    var target:float=start+60.0
    var next:float=start
    var final_sim:float=start
    var deadline:int=Time.get_ticks_msec()+360000
    var observations:int=0
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("G2F_POST_LEDGER_FAIL",9)
            return
        final_sim=float(s.get("g20_simulated_seconds",0.0))
        _inspect(s)
        if final_sim>=next or final_sim>=target:
            _record(s,"post",observations)
            observations+=1
            next=final_sim+1.0
        if final_sim>=target:
            break
        await create_timer(.12).timeout
    report["coverage"]={"accepted_edits":accepted,"observations":observations,
        "start_sim_s":start,"end_sim_s":final_sim}
    if accepted<80 or observations<30 or final_sim<target-.05 or not bool(report["emission_seen"]) or not bool(report["basin_seen"]):
        _finish("G2F_PHYSICAL_COVERAGE_FAIL",10)
        return
    report["visual"]=runtime.rpl_diagnostic_layer.get_report()
    _finish("G2F_REAL_INTAKE_COMPLETE",0)
