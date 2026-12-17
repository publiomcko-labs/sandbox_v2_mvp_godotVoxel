extends SceneTree
var runtime:Node
var player:Node3D
var controller:Node
var report:Dictionary={"schema":"rf22b_native_predicate_diagnostic_v1","mode":"","status":"FAIL","reason":"unfinished","edits":[],"timeline":[],"physical_gates":{},"trace_enabled":false}
func _initialize()->void:
    call_deferred("_run")
func _safe(v:Variant)->Variant:
    if v is Vector3:
        return [v.x,v.y,v.z]
    if v is Vector2:
        return [v.x,v.y]
    if v is Dictionary:
        var d:Dictionary={}
        for k in v:
            d[str(k)]=_safe(v[k])
        return d
    if v is Array:
        var a:Array=[]
        for x in v:a.append(_safe(x))
        return a
    return v
func _physical(s:Dictionary,step:Dictionary)->Dictionary:
    var parcels:Array=[]
    for p:Dictionary in s.get("parcels",[]):
        parcels.append({"id":p.get("id"),"phase":p.get("phase"),"blocked_contact_ticks":p.get("blocked_contact_ticks"),"g20_floor_contact":p.get("g20_floor_contact"),"g20_current_known":p.get("g20_current_known"),"g20_current_lower":_safe(p.get("g20_current_lower",Vector3.ZERO)),"g20_candidate":p.get("g20_candidate"),"litres":p.get("litres"),"position":_safe(p.get("position",Vector3.ZERO)),"velocity":_safe(p.get("velocity",Vector3.ZERO)),"energy_head_m":p.get("rf_energy_head_m"),"terrain_revision":p.get("terrain_revision"),"source_opening":p.get("source_opening")})
    var openings:Array=[]
    for o:Dictionary in s.get("openings",[]):
        openings.append({"id":o.get("id"),"source":o.get("source"),"emitted_litres":o.get("emitted_litres"),"reason":o.get("reason"),"g21_requested_lps":o.get("g21_requested_lps")})
    var basins:Array=[]
    for b:Dictionary in s.get("basins",[]):
        basins.append({"id":b.get("id"),"litres":b.get("litres"),"capacity_litres":b.get("capacity_litres"),"head_m":b.get("head_m"),"received_litres":b.get("received_litres")})
    var mechanisms:Dictionary={}
    for k in ["rf22a_contact_sweep_trials","rf22a_contact_sweep_accepted","g20_temporal_candidate_selected","g20_direct_transfer_litres","g21_physical_direct_transfer_litres","g21_interface_relay_litres","g20_automatic_merges","g20_virtual_splits","r14_active_incremental_components","r14_pending_frontier_queue_cells","g20_sdf_queries","g20_intake_sdf_queries","ledger_exact"]:
        mechanisms[k]=s.get(k,null)
    var basin_mechanisms:Array=[]
    for b:Dictionary in s.get("basins",[]):
        basin_mechanisms.append({"id":b.get("id"),"litres":b.get("litres"),"capacity_litres":b.get("capacity_litres"),"head_m":b.get("head_m"),"g20_intake_attempts":b.get("g20_intake_attempts"),"g20_intake_sdf_queries":b.get("g20_intake_sdf_queries"),"r14_sdf_queries":b.get("r14_sdf_queries"),"g20_capacity_certified_litres":b.get("g20_capacity_certified_litres"),"g20_capacity_operational_litres":b.get("g20_capacity_operational_litres"),"g20_formation_latency_s":b.get("g20_formation_latency_s"),"capacity_state":b.get("g20_capacity_limit_state")} )
    mechanisms["basins"]=basin_mechanisms
    mechanisms["openings"]=openings
    mechanisms["step"]=step
    return {"mechanisms":mechanisms,"survey_reasons":_safe(s.get("survey_reasons",{})),"last_survey_reason":s.get("last_survey_reason",""),"last_survey_position":_safe(s.get("last_survey_position",Vector3.ZERO)),"last_survey_probes":s.get("last_survey_probes",0),"last_step_surveys":s.get("last_step_surveys",0),"revision":runtime.last_revision,"simulated_seconds":s.get("g20_simulated_seconds",0.0),"primary_litres":s.get("primary_litres",0),"reservoir_litres":s.get("reservoir_litres",0),"parcel_litres":s.get("parcel_litres",0),"ledger_exact":s.get("ledger_exact",false),"ledger":_safe(s.get("ledger",{})),"parcels":parcels,"openings":openings,"basins":basins,"step_ticks":step.get("ticks",0),"floor_attempts":step.get("rf22b_floor_attempts",0),"floor_accepted":step.get("rf22b_floor_accepted",0),"floor_samples":step.get("rf22b_floor_samples",0),"floor_deferred":step.get("rf22b_floor_deferred",0),"floor_waiting":step.get("rf22b_floor_waiting",0),"floor_grants":step.get("rf22b_floor_grants",0)}
func _snapshot(label:String)->Dictionary:
    var s:Dictionary=runtime.session.rpl2_snapshot()
    var physical:Dictionary=_physical(s,runtime.last_rpl2_step)
    physical["label"]=label
    report["timeline"].append(physical)
    if int(physical.get("floor_accepted",0))>0 and not report.has("first_accept_sim"):
        report["first_accept_sim"]=physical.get("simulated_seconds",0.0)
    if not bool(s.get("ledger_exact",false)):
        report["reason"]="LEDGER_NOT_EXACT_"+label
    return s
func _tick(label:String)->bool:
    var ns:int=50000000
    if not runtime.session.update_interest(player.global_position):
        report["reason"]="UPDATE_INTEREST_FAILED"
        return false
    if runtime.session.advance_ticks(ns,4)<0:
        report["reason"]="SCHEDULER_FAILED_"+str(runtime.session.get_last_error())
        return false
    runtime.last_rpl2_step=runtime.session.rpl2_step(runtime.world,ns)
    if not bool(runtime.last_rpl2_step.get("ok",false)):
        report["reason"]="RPL2_STEP_FAILED_"+str(runtime.session.get_last_error())
        return false
    var s:Dictionary=_snapshot(label)
    return bool(s.get("ledger_exact",false))
func _frames(n:int,label:String)->bool:
    for i in range(n):
        await process_frame
        if not _tick(label):return false
    return true
func _move(where:Vector3,frames:int=12)->bool:
    player.global_position=where
    return await _frames(frames,"move")
func _edit(p:Vector3,i:int)->bool:
    if not await _move(p+Vector3(0,11,7),12):return false
    var until:int=Time.get_ticks_msec()+20000
    while Time.get_ticks_msec()<until:
        if runtime.world.can_edit_sphere(p,1.5):
            var original:int=runtime.last_revision
            controller.call("_do_edit",p,false)
            var result:String=String(controller.get("last_edit_result"))
            if result=="accepted" and runtime.last_revision==original+1:
                report["edits"].append({"n":i,"p":_safe(p),"revision":runtime.last_revision,"result":result})
                report["revision_edit_observed"]=true
                return await _tick("edit_"+str(i))
            if result=="no_effect":
                report["edits"].append({"n":i,"p":_safe(p),"revision":runtime.last_revision,"result":result})
                return await _tick("edit_no_effect_"+str(i))
            if result!="deferred":
                report["reason"]="EDIT_"+str(i)+"_"+result
                return false
        if not await _frames(3,"edit_wait"):return false
    report["reason"]="EDIT_"+str(i)+"_TIMEOUT"
    return false
func _edit_add(p:Vector3,i:int)->bool:
    if not await _move(p+Vector3(0,11,7),12):return false
    var until:int=Time.get_ticks_msec()+20000
    while Time.get_ticks_msec()<until:
        if runtime.world.can_edit_sphere(p,1.5):
            var original:int=runtime.last_revision
            controller.call("_do_edit",p,true)
            var result:String=String(controller.get("last_edit_result"))
            if result=="accepted" and runtime.last_revision==original+1:
                report["edits"].append({"n":i,"p":_safe(p),"result":result,"tool":"ADD"})
                report["revision_edit_observed"]=true
                return await _tick("edit_add_"+str(i))
            if result!="deferred" and result!="no_effect":report["reason"]="EDIT_ADD_"+str(i)+"_"+result;return false
        if not await _frames(3,"edit_add_wait"):return false
    report["reason"]="EDIT_ADD_"+str(i)+"_TIMEOUT"
    return false
func _finish(code:int,reason:String)->void:
    var final:Dictionary={}
    if runtime!=null and runtime.session!=null and runtime.running:
        var s:Dictionary=runtime.session.rpl2_snapshot()
        final=_physical(s,runtime.last_rpl2_step)
        final["revision"]=runtime.last_revision
        report["final"]=final
    report["status"]="PASS" if code==0 else "FAIL"
    report["reason"]=reason
    report["renderer"]=RenderingServer.get_current_rendering_method()
    report["adapter"]=RenderingServer.get_video_adapter_name()
    var dest:String=OS.get_environment("RF22B_NATIVE_REPORT")
    if not dest.is_empty():
        var f:=FileAccess.open(dest,FileAccess.WRITE)
        if f!=null:f.store_string(JSON.stringify(report,"  "));f.close()
    if code==0:print("RF22B_NATIVE_PRODUCER_FOCAL_PASS mode=",report["mode"])
    else:push_error("RF22B_NATIVE_PRODUCER_FOCAL_FAIL mode="+str(report["mode"])+" reason="+reason)
    quit(code)
func _geometry_probe(label:String,p:Vector3)->Dictionary:
    var q:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,p)
    return {"label":label,"p":_safe(p),"known":q.get("known",false),"sdf":q.get("sdf",0.0),"revision":q.get("revision",-1)}
func _geometry_preflight()->void:
    # Reused coordinates from the nine authenticated offcentre_flank decisions.
    var contact:=Vector3(105.08291339874329,1.9850825249424593,27.570249412408124)
    var normal:=Vector3(-0.03765199238921684,0.9946857985107854,0.09582530829631324)
    if OS.get_environment("RF22_ADAPT_ROUND")=="3":
        # Refined probe on the SDF wall crossing found by the prior lateral samples.
        contact=Vector3(106.229,1.6020,27.5702)
        normal=Vector3(-1.0,0.0,0.0)
    if OS.get_environment("RF22_ADAPT_ROUND")=="4":
        contact=Vector3(100.10,2.0327,31.6566)
        normal=Vector3(1.0,0.0,0.0)
    var rows:Array=[]
    for offset in [-0.02,-0.01,0.0,0.01,0.02]:
        rows.append(_geometry_probe("support_normal_%+.2f"%offset,contact+normal*offset))
    for i in range(6):
        rows.append(_geometry_probe("central_column_%d"%i,contact+Vector3(0,-0.05*float(i),0)))
    for i in range(6):
        rows.append(_geometry_probe("descend_%d"%i,contact+Vector3(0.20*float(i),-0.25*float(i),0)))
        rows.append(_geometry_probe("descend_away_%d"%i,contact+Vector3(-0.20*float(i),-0.25*float(i),0)))
    rows.append(_geometry_probe("lateral_support_inward",contact+Vector3(1.45 if OS.get_environment("RF22_ADAPT_ROUND")!="4" else -1.45,0,0)))
    rows.append(_geometry_probe("lateral_clearance_outward",contact+Vector3(-0.50 if OS.get_environment("RF22_ADAPT_ROUND")!="4" else 0.50,0,0)))
    for i in range(1,9):
        rows.append(_geometry_probe("route_inward_%d"%i,contact+normal*(0.25*float(i))))
    rows.append(_geometry_probe("route_beyond_notch",contact+normal*3.0))
    var microparcel:=Vector3(101.4479,2.0327,31.6566)
    var axes:Array[Vector3]=[Vector3.RIGHT,Vector3.UP,Vector3.BACK]
    for axis_index in range(3):
        rows.append(_geometry_probe("microparcel_axis_%d_plus"%axis_index,microparcel+axes[axis_index]*0.20))
        rows.append(_geometry_probe("microparcel_axis_%d_minus"%axis_index,microparcel-axes[axis_index]*0.20))
    rows.append(_geometry_probe("microparcel_target",microparcel))
    for i in range(1,7):
        rows.append(_geometry_probe("microparcel_down_%d"%i,microparcel+Vector3(0,-0.05*float(i),0)))
        rows.append(_geometry_probe("microparcel_xminus_down_%d"%i,microparcel+Vector3(-0.20*float(i),-0.10*float(i),0)))
    if OS.get_environment("RF22_ADAPT_ROUND")=="4":
        var rim:=microparcel-Vector3(1.30,0,0)
        for offset in [-0.02,-0.01,0.0,0.01,0.02]:
            rows.append(_geometry_probe("microparcel_rim_normal_%+.2f"%offset,rim+Vector3(offset,0,0)))
        for i in range(6):
            rows.append(_geometry_probe("microparcel_rim_column_%d"%i,rim+Vector3(0,-0.05*float(i),0)))
            rows.append(_geometry_probe("microparcel_rim_descend_inward_%d"%i,rim+Vector3(0.20*float(i),-0.10*float(i),0)))
        rows.append(_geometry_probe("microparcel_rim_inside",rim+Vector3(0.20,0,0)))
        rows.append(_geometry_probe("microparcel_rim_outside",rim+Vector3(-0.20,0,0)))
    report["geometry_preflight"]={"fixture":"95 accepted/rejected existing brushes only","revision":runtime.last_revision,"voxel_spacing_m":1.0,"contact":_safe(contact),"expected_normal":_safe(normal),"samples":rows}
func _run()->void:
    report["mode"]=OS.get_environment("RF22B_MODE")
    report["fixture_id"]="real_95_edit_RF22DE_paired_scenario"
    report["fixture_hypothesis"]="Reuse the authenticated 95 ordinary edits at 1m voxel LOD0 and test the first known offcentre_flank contact; no additional geometry change is applied."
    report["trace_enabled"]=not OS.get_environment("RF22B_NATIVE_TRACE_PATH").is_empty()
    if DisplayServer.get_name()=="headless":
        _finish(2,"GPU_DESKTOP_REQUIRED");return
    DisplayServer.window_set_size(Vector2i(1280,720));root.size=Vector2i(1280,720)
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:_finish(3,"SCENE_MISSING");return
    runtime=scene.instantiate();root.add_child(runtime)
    if runtime.get_script()==null:
        _finish(4,"RUNTIME_SCRIPT_OR_EXTENSION_UNAVAILABLE");return
    if not runtime.running or not runtime.session.rpl2_enabled():_finish(4,"RPL2_RUNTIME_NOT_READY");return
    player=runtime.world.get_node("Player");controller=runtime.world.get_node("EditController")
    player.set_process(false);player.set_physics_process(false);player.set_process_input(false);player.set_process_unhandled_input(false)
    controller.set_process(false);controller.set_process_unhandled_input(false)
    runtime.set_process(false)
    var first:Dictionary=runtime.session.rpl2_snapshot()
    if int(first.get("primary_litres",0))<=0:_finish(5,"NO_INITIAL_LAKE");return
    # Hypothesis: the full real edit chain opens both downstream depressions
    # and allows the already implemented adaptive one-litre lateral outlet to
    # emit naturally after certification; jammed parcels may also be split by
    # the existing blocked-contact rule. No fluid, parcel, or grant is injected.
    var edits:Array[Vector3]=[]
    for n in range(20):
        var x:float=108.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for n in range(13):
        var x:float=109.0+float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for p in [Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5)]: edits.append(p)
    for i in range(18): edits.append(Vector3(85.0+float(i),4.10,33))
    for p in [Vector3(100,3.25,33),Vector3(101,3.20,32),Vector3(102,3.20,31),Vector3(103,3.25,30),Vector3(104,3.30,29),Vector3(105,3.35,28),Vector3(106,3.40,27)]: edits.append(p)
    for p in [Vector3(121,1.6,27),Vector3(122,1.3,27),Vector3(123,1.3,27),Vector3(124,1.6,27),Vector3(123,0.3,27),Vector3(123,0.3,28)]: edits.append(p)
    for i in range(21):
        var x:float=125.0+float(i)
        edits.append(Vector3(x,3.05-0.035*(x-125.0),27))
    for p in [Vector3(145,1.5,27),Vector3(146,1.3,27),Vector3(147,1.3,27),Vector3(148,1.5,27),Vector3(147,0.3,27),Vector3(147,0.3,28)]: edits.append(p)
    for i in range(edits.size()):
        if not await _edit(edits[i],i):_finish(10,String(report["reason"]));return
    # The adaptation is one ordinary REMOVE brush through the gameplay edit controller.
    var adaptation_round:=OS.get_environment("RF22_ADAPT_ROUND")
    if adaptation_round=="1" or adaptation_round=="2" or adaptation_round=="3" or adaptation_round=="4":
        if not await _edit(Vector3(105.0829,0.4851,27.5702),95):_finish(10,"ADAPT_ROUND_1_"+String(report["reason"]));return
        report["fixture_id"]="real_95_edit_plus_round1_tangent_floor_opening"
        report["adaptation"]={"round":1 if adaptation_round!="3" else 3,"tool":"normal UI REMOVE brush","center":[105.0829,0.4851,27.5702],"revision_after":runtime.last_revision}
        if adaptation_round=="3":report["adaptation"]["contact_on_rim"]=[106.0829,1.6020,27.5702]
        if adaptation_round=="4":
            if not await _edit(Vector3(101.4479,2.00,31.6566),96):_finish(10,"ADAPT_ROUND_4_"+String(report["reason"]));return
            report["fixture_id"]="real_95_edit_plus_round4_microparcel_path_opening"
            report["adaptation"]={"round":4,"tool":"two normal UI REMOVE brushes","microparcel_path_center":[101.4479,2.00,31.6566],"revision_after":runtime.last_revision}
    if adaptation_round=="2":
        if not await _edit_add(Vector3(106.5829,1.9851,27.5702),96):_finish(10,"ADAPT_ROUND_2_"+String(report["reason"]));return
        report["fixture_id"]="real_95_edit_plus_round2_lateral_support_and_floor_opening"
        report["adaptation"]["round"]=2
        report["adaptation"]["add_center"]=[106.5829,1.9851,27.5702]
        report["adaptation"]["revision_after"]=runtime.last_revision
    _geometry_preflight()
    if OS.get_environment("RF22_PREFLIGHT_ONLY")=="1":
        _finish(0,"GEOMETRY_PREFLIGHT_ONLY");return
    var starting_s:Dictionary=runtime.session.rpl2_snapshot()
    var start_sim:float=float(starting_s.get("g20_simulated_seconds",0.0))
    var seen_accept:=report.has("first_accept_sim")
    var accept_sim:float=float(report.get("first_accept_sim",-1.0))
    var revision_change_sim:float=-1.0
    var prior_rev:int=runtime.last_revision
    for n in range(900):
        if not await _frames(1,"observe"): _finish(11,String(report["reason"]));return
        var s:Dictionary=runtime.session.rpl2_snapshot()
        var sim:float=float(s.get("g20_simulated_seconds",0.0))
        if runtime.last_revision!=prior_rev:
            revision_change_sim=sim;prior_rev=runtime.last_revision
        var step:Dictionary=runtime.last_rpl2_step
        var accepted:int=int(step.get("rf22b_floor_accepted",0))
        if accepted>0 and not seen_accept:
            seen_accept=true;accept_sim=sim
        if sim-start_sim>=30.0 and (not seen_accept or sim-accept_sim>=2.0):
            _snapshot("observe_end");break
    var any_attempt:=false
    var max_attempts_per_step:=0
    for row:Dictionary in report["timeline"]:
        var count:=int(row.get("floor_attempts",0))
        if count>0:any_attempt=true
        max_attempts_per_step=maxi(max_attempts_per_step,count)
    report["final"]=_physical(runtime.session.rpl2_snapshot(),runtime.last_rpl2_step)
    report["final"]["revision"]=runtime.last_revision
    var small_observations:Array=[]
    for row:Dictionary in report["timeline"]:
        for parcel:Dictionary in row.get("parcels",[]):
            if int(parcel.get("litres",0))>=1 and int(parcel.get("litres",0))<=5:
                small_observations.append({"simulated_seconds":row.get("simulated_seconds"),"revision":row.get("revision"),"parcel":parcel})
    report["small_parcel_observations"]=small_observations
    report["physical_gates"]["real_small_parcel_1_5L"]= "OBSERVED" if not small_observations.is_empty() else "NOT_REACHED"
    report["physical_gates"]["producer_attempt"]= "OBSERVED" if any_attempt else "NOT_REACHED"
    report["physical_gates"]["consumer_accept"]= "OBSERVED" if seen_accept else "NOT_REACHED"
    report["physical_gates"]["continuity_2s"]= "PASS" if seen_accept and float(report["final"].get("simulated_seconds",0.0))-accept_sim>=2.0 else "NOT_REACHED"
    report["physical_gates"]["edit_revision_observed"]= "OBSERVED" if bool(report.get("revision_edit_observed",false)) else "NOT_REACHED"
    report["physical_gates"]["limit_32_per_tick"]= "PASS" if any_attempt and max_attempts_per_step<=32 else "NOT_REACHED" if not any_attempt else "FAIL"
    report["physical_gates"]["max_attempts_per_step_observed"]=max_attempts_per_step
    report["physical_gates"]["survey_1_per_tick"]= "NOT_OBSERVABLE_IN_AUTHORIZED_OVERLAY"
    report["physical_gates"]["ledger_exact"]= "PASS" if bool(report.get("final",{}).get("ledger_exact",false)) else "FAIL"
    var reached:bool=any_attempt and seen_accept and float(report["final"].get("simulated_seconds",0.0))-accept_sim>=2.0
    _finish(0 if reached and bool(report["final"].get("ledger_exact",false)) else 12,"FOCAL_OBSERVED" if reached else "FOCAL_NOT_REACHED_OR_GATE_FAILED")
