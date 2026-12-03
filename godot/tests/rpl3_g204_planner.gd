extends "res://tests/rpl2_gpu_smoke.gd"
# Isolated planner contract on real VoxelTools data. No synthetic SDF or
# liquid injection. Synthetic demand hints test scheduler only, separately
# from the actual hydraulic causal replay.
func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("G204_PLANNER_GPU_REQUIRED",2)
        return
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.g20_halo.enabled:
        _finish("G204_PLANNER_RUNTIME_NOT_READY",3)
        return
    player=runtime.world.get_node("Player")
    player.set_process(false)
    player.set_physics_process(false)
    var fixed:Vector3=player.global_position
    var rev:int=runtime.last_revision
    var cold_begin:int=Time.get_ticks_msec()
    var cold_ticks:int=0
    var cold_queries:int=0
    var cold_requests:int=0
    while Time.get_ticks_msec()-cold_begin<3500:
        await process_frame
        var step:Dictionary=runtime.last_rpl2_step
        if int(step.get("ticks",0))>0:
            cold_ticks+=int(step.get("ticks",0))
            cold_queries+=int(step.get("sdf_queries",0))
            cold_requests+=step.get("g20_halo_demands",[]).size()
    var cold:Dictionary=runtime.g20_halo.get_report()
    report["cold_world"]={"ticks":cold_ticks,"sdf_queries":cold_queries,"requests":cold_requests,"halo":cold}
    if cold_ticks<20 or cold_queries!=0 or cold_requests!=0 or int(cold["created"])!=0 or int(cold["pending"])!=0:
        _finish("G204_COLD_WORLD_RESIDENCY_WORK",4)
        return
    # Freeze the simulation only for the independent scheduler test.
    runtime.set_process(false)
    var priority_point:=Vector3(336,16,16)
    var predicted_point:=Vector3(-304,16,16)
    var waiting_point:=Vector3(16,16,336)
    for at:Vector3 in [priority_point,predicted_point,waiting_point]:
        if not _probe(at).is_empty():
            _finish("G204_PLANNER_POINT_ALREADY_RESIDENT",5)
            return
    var high:Dictionary={"point":priority_point,"center":priority_point,"missing":true,"predicted":false,"reach_m":0.0}
    var forecast:Dictionary={"point":predicted_point,"center":predicted_point,"missing":false,"predicted":true,"reach_m":8.0}
    var waiting:Dictionary={"point":waiting_point,"center":waiting_point,"missing":true,"predicted":false,"reach_m":0.0}
    var first:Vector3=Vector3.ZERO
    var forecast_loaded:bool=false
    var waiting_admitted:bool=false
    var samples:Array=[]
    var start:int=Time.get_ticks_msec()
    var last_sample:int=-500
    while Time.get_ticks_msec()-start<8500:
        var elapsed:int=Time.get_ticks_msec()-start
        var requests:Array=[forecast,high]
        if elapsed>=1500:
            requests.append(waiting)
        runtime.g20_halo.update_demands({"g20_halo_demands":requests})
        var h:Dictionary=runtime.g20_halo.get_report()
        if first==Vector3.ZERO and not h["leases"].is_empty():
            first=h["leases"][0]["center"]
        for lease:Dictionary in h["leases"]:
            if lease["requires_visuals"] or lease["requires_collisions"] or int(h["active_viewers"])>2:
                _finish("G204_PLANNER_VIEWER_FLAGS_OR_BUDGET",6)
                return
            if lease["center"]==predicted_point and lease["ready"] and not _probe(predicted_point).is_empty():
                forecast_loaded=true
            if lease["center"]==waiting_point and lease["ready"] and not _probe(waiting_point).is_empty():
                waiting_admitted=true
        if elapsed-last_sample>=500:
            samples.append({"elapsed_ms":elapsed,"halo":h})
            last_sample=elapsed
        if first!=Vector3.ZERO and first!=priority_point:
            _finish("G204_MISSING_PRIORITY_NOT_HONOURED",7)
            return
        if forecast_loaded and waiting_admitted:
            break
        await process_frame
    report["planner_samples"]=samples
    report["first_center"]=first
    report["predicted_only_loaded"]=forecast_loaded
    report["waiting_missing_served_after_rotation"]=waiting_admitted
    report["planner_active"]=runtime.g20_halo.get_report()
    if not forecast_loaded or not waiting_admitted or first!=priority_point:
        _finish("G204_PREFETCH_OR_ROTATION_NOT_PROVEN",8)
        return
    runtime.g20_halo.toggle_overlay()
    report["overlay_visible"]=runtime.g20_halo._overlay!=null and runtime.g20_halo._overlay.visible and runtime.g20_halo._overlay.mesh!=null
    if not report["overlay_visible"]:
        _finish("G204_HALO_F10_OVERLAY_MISSING",9)
        return
    var until:int=Time.get_ticks_msec()+3500
    var created:int=int(report["planner_active"]["created"])
    while Time.get_ticks_msec()<until:
        runtime.g20_halo.update_demands({})
        await process_frame
    var idle:Dictionary=runtime.g20_halo.get_report()
    report["planner_idle"]=idle
    if int(idle["active_viewers"])!=0 or int(idle["pending"])!=0 or int(idle["created"])!=created:
        _finish("G204_PLANNER_IDLE_LEASE",10)
        return
    if player.global_position!=fixed or runtime.last_revision!=rev or not bool(_snap().get("ledger_exact",false)):
        _finish("G204_PLANNER_PHYSICS_INVARIANT",11)
        return
    print("G204_PLANNER_PASS cold_ticks=",cold_ticks," cold_queries=",cold_queries," priority=",first," prefetch=",forecast_loaded," rotation=",waiting_admitted," released=",idle["released"])
    _finish("G204_PLANNER_CONTRACT_ONLY",0)
