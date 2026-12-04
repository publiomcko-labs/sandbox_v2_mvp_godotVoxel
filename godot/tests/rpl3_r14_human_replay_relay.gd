extends "res://tests/rpl2_gpu_smoke.gd"
# RPL3-R14 reproducible 36-brush human edit replay. Uses ONLY the normal
# EditController + revisioned authoritative VoxelTools terrain. No invented
# outlet, receiver, target water, head, cave flood or parcel trajectory.
var _samples:Array=[]
var _basin_history:Dictionary={}
var _replay_started_ms:int=0
var _last_edit_ms:int=0
var _first_sample_ms:int=0
var _last_sample_ms:int=0

func _record_sample() -> void:
    var s:Dictionary=_snap()
    if not bool(s.get("ledger_exact",false)):
        report["reason"]="R14_LEDGER_NOT_EXACT"
        return
    var now:int=Time.get_ticks_msec()
    var delta:int=now-_last_edit_ms
    var blocked_volume:int=0
    var blocked_owners:int=0
    for parcel:Dictionary in s.get("parcels",[]):
        if int(parcel.get("blocked_contact_ticks",0))>=20:
            blocked_volume+=int(parcel.get("litres",0))
            blocked_owners+=1
    var sample:Dictionary={
        "elapsed_after_edit_s":float(delta)/1000.0,
        "fps":Engine.get_frames_per_second(),
        "revision":s.get("revision",0),
        "primary_litres":s.get("primary_litres",0),
        "reservoir_litres":s.get("reservoir_litres",0),
        "parcel_litres":s.get("parcel_litres",0),
        "moving":s.get("parcels",[]).size(),
        "blocked_mobile_litres":blocked_volume,
        "blocked_mobile_owners":blocked_owners,
        "r14_revision_cache_evictions":s.get(
            "r14_revision_cache_evictions",0),
        "r14_revision_cache_samples":s.get(
            "r14_revision_cache_samples",0),
        "r14_retained_visited_cells":s.get(
            "r14_retained_visited_cells",0),
        "r14_active_incremental_components":s.get(
            "r14_active_incremental_components",0),
        "last_step_coalesced":s.get("last_step_coalesced",0),
        "last_step_sdf_narrowing_morphs":s.get(
            "last_step_sdf_narrowing_morphs",0),
        "basins":s.get("basins",[]),
        "openings":s.get("openings",[]),
        "self_return_ratio":s.get("secondary_self_return_ratio",0),
        "cross_owner_litres":s.get(
            "secondary_distinct_owner_received_litres",0),
        "last_step_total_ms":s.get("last_step_total_ms",0),
        "last_step_motion_ms":s.get("last_step_motion_ms",0),
        "last_step_sdf_queries":s.get("last_step_sdf_queries",0),
        "r14_last_reason":s.get("last_survey_reason",""),
        "r14_pending_owners":s.get("cold_basin_revisions_pending",0)}
    for basin:Dictionary in s.get("basins",[]):
        var id:String=String(basin.get("id",""))
        var prior:Dictionary=_basin_history.get(id,{
            "initial_litres":int(basin.get("litres",0)),
            "initial_head":float(basin.get("head_m",0.0)),
            "min_head":float(basin.get("head_m",0.0)),
            "max_head":float(basin.get("head_m",0.0)),
            "max_litres":int(basin.get("litres",0)),
            "first_s":float(delta)/1000.0})
        prior["max_head"]=maxf(float(prior["max_head"]),
                               float(basin.get("head_m",0.0)))
        prior["min_head"]=minf(float(prior["min_head"]),
                               float(basin.get("head_m",0.0)))
        prior["max_litres"]=maxi(int(prior["max_litres"]),
                                 int(basin.get("litres",0)))
        prior["last_s"]=float(delta)/1000.0
        prior["r14_status"]=basin.get("r14_certification_state","")
        prior["r14_bed"]=basin.get("r14_real_bed_m",0.0)
        prior["r14_sills"]=basin.get("r14_sill_candidates",[])
        _basin_history[id]=prior
    _samples.append(sample)
    _last_sample_ms=now

func _run() -> void:
    if DisplayServer.get_name()=="headless":
        _finish("R14_INTERACTIVE_GPU_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var fixture_path:String=OS.get_environment("RPL3_R14_FIXTURE")
    if fixture_path.is_empty() or not FileAccess.file_exists(fixture_path):
        _finish("R14_HUMAN_FIXTURE_NOT_PRESENT",3)
        return
    var fixture=JSON.parse_string(FileAccess.get_file_as_string(fixture_path))
    if not fixture is Dictionary:
        _finish("R14_HUMAN_FIXTURE_INVALID",4)
        return
    if String(fixture.get("schema",""))!="rpl3_human_edit_replay_v1":
        _finish("R14_HUMAN_FIXTURE_SCHEMA_MISMATCH",5)
        return
    var edits:Array=fixture.get("edits",[])
    if edits.size()!=36 or int(fixture.get("seed",0))!=20261119:
        _finish("R14_HUMAN_FIXTURE_EDITS_OR_SEED_MISMATCH",6)
        return
    var packed:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if packed==null:
        _finish("R14_SCENE_MISSING",7)
        return
    runtime=packed.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("R14_NATIVE_NOT_READY",8)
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
    report["schema"]="rpl3_r14_human_rev36_replay_v1"
    report["fixture_schema"]=fixture.get("schema","")
    report["fixture_source_runtime"]=fixture.get("runtime_sha","")
    report["fixtures_required"]=36
    report["replayed_edit_count"]=0
    report["timing_deviation_s"]=[]
    _replay_started_ms=Time.get_ticks_msec()
    for i in range(edits.size()):
        var edit:Dictionary=edits[i]
        if int(edit.get("revision",-1))!=i+1 or bool(edit.get("add",true)):
            _finish("R14_FIXTURE_REVISION_OR_BRUSH_TYPE",9)
            return
        var point:Array=edit.get("center",[])
        if point.size()!=3 or absf(float(edit.get("radius_m",0))-1.5)>0.0001:
            _finish("R14_FIXTURE_BRUSH_INVALID",10)
            return
        var first_us:int=int(edits[0].get("event_monotonic_usec",0))
        var scheduled:int=int(edit.get("event_monotonic_usec",0))-first_us
        scheduled=maxi(0,scheduled/1000)
        var elapsed:int=Time.get_ticks_msec()-_replay_started_ms
        if scheduled>elapsed:
            await create_timer(float(scheduled-elapsed)/1000.0).timeout
        var where:=Vector3(float(point[0]),float(point[1]),
                           float(point[2]))
        var target_rev:int=runtime.last_revision+1
        var okay:bool=await _edit(where,i)
        if not okay or runtime.last_revision!=target_rev:
            _finish("R14_REPLAY_EDIT_REJECTED_"+str(i+1),11)
            return
        var last:Dictionary=report["edits"].back()
        if last.has("result") and String(last["result"])=="no_effect":
            _finish("R14_REPLAY_BRUSH_NO_EFFECT_"+str(i+1),12)
            return
        report["replayed_edit_count"]=i+1
        report["timing_deviation_s"].append(
            float(Time.get_ticks_msec()-_replay_started_ms-scheduled)/1000.0)
        if not bool(_snap().get("ledger_exact",false)):
            _finish("R14_REPLAY_LEDGER_AFTER_BRUSH_"+str(i+1),13)
            return
    if runtime.last_revision!=36:
        _finish("R14_REVISION_36_NOT_REACHED",14)
        return
    _last_edit_ms=Time.get_ticks_msec()
    report["observation_seconds_required"]=233
    report["last_revision"]=runtime.last_revision
    report["baseline_human_note"]="Human 1x rev36 C: 99536L, self-return 5225/6300L. Camera path unavailable."
    await _move(Vector3(116,12,57),80,true)
    _record_sample()
    _first_sample_ms=Time.get_ticks_msec()
    var until:int=_last_edit_ms+233000
    while Time.get_ticks_msec()<until:
        if Time.get_ticks_msec()-_last_sample_ms>=2000:
            _record_sample()
            if String(report.get("reason",""))=="R14_LEDGER_NOT_EXACT":
                _finish("R14_LEDGER_NOT_EXACT",15)
                return
        await create_timer(0.25).timeout
    _record_sample()
    var final:Dictionary=_snap()
    report["r14_samples"]=_samples
    report["r14_basin_history"]=_basin_history
    report["r14_observed_seconds"]=float(
        Time.get_ticks_msec()-_last_edit_ms)/1000.0
    report["r14_final_self_return_ratio"]=final.get(
        "secondary_self_return_ratio",0)
    report["r14_final_cross_owner_litres"]=final.get(
        "secondary_distinct_owner_received_litres",0)
    report["r14_final_survey_reasons"]=final.get("survey_reasons",{})
    report["r14_end_state"]=[]
    var certified:int=0
    for basin:Dictionary in final.get("basins",[]):
        var state:String=String(basin.get("r14_certification_state",""))
        var valid:bool=state=="CLOSED" or state=="SPILL_CERTIFIED"
        if valid:
            certified+=1
        report["r14_end_state"].append({
            "id":basin.get("id",""),"state":state,
            "head":basin.get("head_m",0),"litres":basin.get("litres",0),
            "sill":basin.get("spill_m",0),
            "litres_to_spill":basin.get("litres_to_spill",0),
            "sill_candidates":basin.get("r14_sill_candidates",[]),
            "bed":basin.get("r14_real_bed_m",0)})
    report["r14_certified_owners"]=certified
    var now:int=Time.get_ticks_msec()
    var end_window:Array=[]
    var start_window:Array=[]
    for v:Dictionary in _samples:
        if float(v["elapsed_after_edit_s"])<20:
            start_window.append(v)
        if float(v["elapsed_after_edit_s"])>=200:
            end_window.append(v)
    var early:float=0.0
    var late:float=1.0e9
    for v:Dictionary in start_window:
        early=maxf(early,float(v.get("fps",0)))
    for v:Dictionary in end_window:
        late=minf(late,float(v.get("fps",0)))
    report["r14_fps_early"]=early
    report["r14_fps_late_min"]=late
    report["r14_stalled_mobile_litres_early"]=start_window[0].get(
        "blocked_mobile_litres",0) if not start_window.is_empty() else 0
    report["r14_stalled_mobile_litres_final"]=end_window.back().get(
        "blocked_mobile_litres",0) if not end_window.is_empty() else 0
    report["r14_fps_late_over_early"]=late/maxf(1.0,early)
    var out_dir:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
    if not out_dir.is_empty():
        var screen:Image=root.get_texture().get_image()
        if screen!=null and not screen.is_empty():
            report["r14_final_screenshot"]=out_dir.path_join(
                "rpl3-r14-human-rev36-final.png")
            screen.save_png(String(report["r14_final_screenshot"]))
    if not bool(final.get("ledger_exact",false)):
        _finish("R14_FINAL_LEDGER",16)
        return
    if float(report["r14_observed_seconds"])<233.0:
        _finish("R14_INSUFFICIENT_OBSERVATION",17)
        return
    if final.get("basins",[]).is_empty() or certified==0:
        _finish("R14_NO_CERTIFIED_BASIN",18)
        return
    if end_window.size()<10 or late<20 or late/maxf(1.0,early)<0.6:
        _finish("R14_PROGRESSIVE_PERFORMANCE",19)
        return
    # No artificial destination is demanded: a closed/underfilled C is
    # allowed to retain water. An actively issuing outlet must have a known
    # independent certified physical profile; the F9 records every candidate.
    for opening:Dictionary in final.get("openings",[]):
        if int(opening.get("transported_litres",0))<=0:
            continue
        for basin:Dictionary in final.get("basins",[]):
            if opening.get("source","")!=basin.get("id",""):
                continue
            var proved:bool=false
            for lip:Dictionary in basin.get("r14_sill_candidates",[]):
                if bool(lip.get("accepted",false)) and float(
                        lip.get("external_drop_m",0))>0.0:
                    proved=true
            if not proved:
                _finish("R14_EMISSION_WITHOUT_EXTERNAL_PROFILE",20)
                return
    # Reuse the previously verified isolated karst fixture. The final
    # rev36 cavity must remain real known air, rock-sealed in six directions
    # and free from all physical parcel and reservoir ownership. Residency
    # is established by moving the real camera, not by inventing a cave.
    var cave:=Vector3(112,-80,48)
    await _move(cave+Vector3(0,6,0),100)
    var cave_air:Dictionary=_probe(cave)
    var rock_shell:bool=not cave_air.is_empty() and float(
        cave_air.get("sdf",-1.0))>0.6
    var shell_samples:Array=[]
    for axis in [Vector3.RIGHT,Vector3.LEFT,Vector3.UP,
            Vector3.DOWN,Vector3.FORWARD,Vector3.BACK]:
        var shell:Dictionary=_probe(cave+axis*11.0)
        shell_samples.append(shell.get("sdf","UNKNOWN"))
        if shell.is_empty() or float(shell.get("sdf",1.0))>0.16:
            rock_shell=false
    var cave_dry:bool=true
    var cave_after:Dictionary=_snap()
    for parcel:Dictionary in cave_after.get("parcels",[]):
        if Vector3(parcel.get("position",Vector3.ZERO)).distance_to(cave)<12:
            cave_dry=false
    for basin:Dictionary in cave_after.get("basins",[]):
        if Vector3(basin.get("center",Vector3.ZERO)).distance_to(cave)<12:
            cave_dry=false
    report["r14_cave"]={
        "position":cave,"known_air":not cave_air.is_empty(),
        "rock_shell":rock_shell,"dry":cave_dry,
        "shell_sdf":shell_samples}
    if not rock_shell or not cave_dry:
        _finish("R14_DRY_CAVE_SDF_ISOLATION_FAILED",21)
        return
    if not bool(cave_after.get("ledger_exact",false)):
        _finish("R14_CAVE_VISIT_LEDGER",22)
        return
    report["r14_ending_survey"]="PHYSICAL_FINITE_OR_CERTIFIED_SILL"
    super._finish("R14_REPLAY_36_EDITS_233_SECONDS",0)
