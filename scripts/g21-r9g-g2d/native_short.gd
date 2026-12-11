extends "res://tests/rpl2_gpu_smoke.gd"
# R9-G1 R6 diagnostic-only: real Voxel Tools terrain, normal edit controller.
# Same 19 real edits and seed in OFF, G2A and G2A+G2D. No synthetic water.
var seen:Dictionary={}
var spans:Dictionary={}
var totals:Dictionary={}
func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("R9G_R6_INTERACTIVE_GPU_REQUIRED",2)
        return
    var mode:String=OS.get_environment("R9G_R6_TRACE")
    if mode!="ON" and mode!="OFF" and mode!="PAIR":
        _finish("R9G_R6_MODE_INVALID",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        _finish("R9G_R6_SCENE_ABSENT",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("R9G_R6_NATIVE_DISABLED",3)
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
        _finish("R9G_R6_MISSING_SOURCE",4)
        return
    report["schema"]="r9g_r6_native_trace_v1"
    report["trace_mode"]=mode
    report["g2a_mode"]=OS.get_environment("R9G_G2A_FAST_SWEEP")
    report["g2d_mode"]=OS.get_environment("R9G_G2D_CORRIDOR_CACHE")
    report["source_sha"]=OS.get_environment("RPL2_RUNTIME_SHA")
    report["dll_sha256"]=OS.get_environment("RPL2_NATIVE_SHA256")
    report["engine_sha256"]=OS.get_environment("RPL2_GODOT_SHA256")
    report["observations"]=[]
    report["paired_snapshots"]=[]
    report["trace_limit"]="native snapshot(true) + per-parcel aggregation ON, snapshot(false) OFF. The observed first-seen ID is not exact birth time."
    # Keep all brushes physical. Identical seed, positions, radius and order.
    var edits:Array[Vector3]=[]
    for i in range(15):
        var x:float=102.0-float(i)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    edits.append_array([Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
        Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5)])
    var edits_accepted:int=0
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            _finish("R9G_R6_EDIT_FAIL",5)
            return
        var last:Dictionary=report["edits"].back()
        if last.has("revision"):
            edits_accepted+=1
        if not bool(_snap().get("ledger_exact",false)):
            _finish("R9G_R6_EDIT_LEDGER_FAIL",6)
            return
    if edits_accepted<12:
        _finish("R9G_R6_INSUFFICIENT_PHYSICAL_EDITS",7)
        return
    await _move(Vector3(102,17,33),15)
    var start:Dictionary=_snap()
    var initial_sim:float=float(start.get("g20_simulated_seconds",0))
    var stop_sim:float=initial_sim+10.0
    var next:float=initial_sim
    var max_wall_usec:int=Time.get_ticks_usec()+240000000
    var sample_count:int=0
    var total_fetch_usec:int=0
    var total_trace_usec:int=0
    var peak_parcels:int=0
    var peak_blocked:int=0
    var positive_relay_steps:int=0
    var g2a_positive_frames:int=0
    var g2a_total_accepted_observed:int=0
    var g2a_total_trials_observed:int=0
    var g2a_max_accepted_in_frame:int=0
    var g2a_rejected_causes:Dictionary={
        "invalid":0,"large_roi":0,"tile_missing":0,
        "tile_seam":0,"residency_missing":0,"clearance_rejected":0,
        "free":0
    }
    var max_emitted:int=0
    var measured_sdf:int=0
    var g2a_proof_interpolations:int=0
    var g2d_observed_hits:int=0
    var g2d_observed_misses:int=0
    var g2d_observed_evictions:int=0
    var g2d_observed_stale:int=0
    var g2d_observed_residency:int=0
    var g2d_positive_frames:int=0
    var final_sim:float=initial_sim
    var latest:Dictionary=start
    while Time.get_ticks_usec()<max_wall_usec:
        var observed_step:Dictionary=runtime.last_rpl2_step
        var accepted:int=int(observed_step.get("g2a_fast_sweep_accepted",0))
        g2a_total_trials_observed+=int(observed_step.get("g2a_fast_sweep_trials",0))
        g2a_total_accepted_observed+=accepted
        g2a_max_accepted_in_frame=maxi(g2a_max_accepted_in_frame,accepted)
        for reason in g2a_rejected_causes.keys():
            g2a_rejected_causes[reason]+=int(
                observed_step.get("g2a_proof_"+reason,0))
        if accepted>0:
            g2a_positive_frames+=1
        var g2d_frame_hits:int=int(observed_step.get("g2d_cache_hits",0))
        g2d_observed_hits+=g2d_frame_hits
        g2d_observed_misses+=int(observed_step.get("g2d_cache_misses",0))
        g2d_observed_evictions+=int(observed_step.get("g2d_cache_evictions",0))
        g2d_observed_stale+=int(observed_step.get("g2d_cache_stale",0))
        g2d_observed_residency+=int(observed_step.get("g2d_residency_checks",0))
        g2a_proof_interpolations+=int(observed_step.get("g2a_proof_interpolations",0))
        if g2d_frame_hits>0:
            g2d_positive_frames+=1
        var now_sim:float=float(runtime.session.rpl2_snapshot().get("g20_simulated_seconds",0))
        if now_sim>=next or now_sim>=stop_sim:
            var fetch_start:int=Time.get_ticks_usec()
            var s:Dictionary={}
            if mode=="PAIR":
                # No frame yield between snapshots; compare identical actual Native state.
                # Alternate read order to reduce first-reader cache bias.
                var standard:Dictionary={}
                var detailed:Dictionary={}
                var off_us:int=0
                var on_us:int=0
                var t0:int=Time.get_ticks_usec()
                if sample_count%2==0:
                    standard=runtime.session.rpl2_snapshot(false)
                    off_us=Time.get_ticks_usec()-t0
                    t0=Time.get_ticks_usec()
                    detailed=runtime.session.rpl2_snapshot(true)
                    on_us=Time.get_ticks_usec()-t0
                else:
                    detailed=runtime.session.rpl2_snapshot(true)
                    on_us=Time.get_ticks_usec()-t0
                    t0=Time.get_ticks_usec()
                    standard=runtime.session.rpl2_snapshot(false)
                    off_us=Time.get_ticks_usec()-t0
                var same:bool=true
                for key:String in ["revision","g20_simulated_seconds","primary_litres",
                    "reservoir_litres","parcel_litres","ledger_exact"]:
                    same=same and standard.get(key)!=null and standard.get(key)==detailed.get(key)
                same=same and standard.get("parcels",[]).size()==detailed.get("parcels",[]).size()
                same=same and standard.get("basins",[]).size()==detailed.get("basins",[]).size()
                report["paired_snapshots"].append({"sim_s":detailed.get("g20_simulated_seconds",0),
                    "order":"OFF_ON" if sample_count%2==0 else "ON_OFF",
                    "off_snapshot_us":off_us,"on_snapshot_us":on_us,
                    "same_tick_state":same,
                    "parcel_count":detailed.get("parcels",[]).size()})
                if not same:
                    _finish("R9G_R6_SAME_TICK_MISMATCH",12)
                    return
                s=detailed
            else:
                s=runtime.session.rpl2_snapshot(mode=="ON")
            total_fetch_usec+=Time.get_ticks_usec()-fetch_start
            var capture_start:int=Time.get_ticks_usec()
            if not bool(s.get("ledger_exact",false)):
                _finish("R9G_R6_LEDGER_FAIL",8)
                return
            if int(s.get("revision",-1))!=runtime.last_revision:
                _finish("R9G_R6_REVISION_FAIL",9)
                return
            var sim:float=float(s.get("g20_simulated_seconds",0))
            final_sim=sim
            latest=s
            var step:Dictionary=runtime.last_rpl2_step
            var parcels:Array=s.get("parcels",[])
            var class_counts:Dictionary={}
            var volume_bins:Dictionary={"1-5":0,"6-20":0,">20":0}
            var age_upper:float=0.0
            var age_repeat:int=0
            if mode=="ON" or mode=="PAIR":
                for parcel:Dictionary in parcels:
                    var id:int=int(parcel.get("id",-1))
                    var volume:int=int(parcel.get("litres",0))
                    var state:String=String(parcel.get("phase",""))
                    class_counts[state]=int(class_counts.get(state,0))+1
                    var key:String="1-5" if volume<=5 else ("6-20" if volume<=20 else ">20")
                    volume_bins[key]=int(volume_bins.get(key,0))+1
                    if not seen.has(id):
                        seen[id]=sim
                    else:
                        age_repeat+=1
                        age_upper=maxf(age_upper,sim-float(seen[id]))
                    spans[id]=maxf(float(spans.get(id,0.0)),sim-float(seen[id]))
            var owners:Array=s.get("basins",[])
            var headroom_sum:int=0
            var full_owners:int=0
            var owner_rejections:Dictionary={}
            for owner:Dictionary in owners:
                var headroom:int=maxi(0,int(owner.get("capacity_litres",0))-int(owner.get("litres",0)))
                headroom_sum+=headroom
                if headroom==0:
                    full_owners+=1
            var survey_reasons:Dictionary=s.get("survey_reasons",{})
            for key:Variant in survey_reasons.keys():
                if String(key).contains("intake") or String(key).contains("contact") or String(key).contains("capacity"):
                    owner_rejections[key]=survey_reasons[key]
            var emitted:int=0
            for opening:Dictionary in s.get("openings",[]):
                if String(opening.get("source",""))==String(s.get("primary_owner","")):
                    emitted+=int(opening.get("emitted_litres",0))
            max_emitted=maxi(max_emitted,emitted)
            var blocked:int=int(s.get("last_step_blocked_contacts",0))
            peak_parcels=maxi(peak_parcels,parcels.size())
            peak_blocked=maxi(peak_blocked,blocked)
            measured_sdf+=int(step.get("sdf_queries",0))
            if int(step.get("relay_litres",0))>0:
                positive_relay_steps+=1
            var row:Dictionary={"sim_s":sim,"revision":runtime.last_revision,
                "ledger_exact":true,"parcel_count":parcels.size(),
                "parcel_litres":int(s.get("parcel_litres",0)),"source_emitted_litres":emitted,
                "owner_count":owners.size(),"owner_capacity_headroom_litres":headroom_sum,
                "full_capacity_owners":full_owners,"last_blocked_contacts":blocked,
                "last_collisions":int(s.get("last_step_collisions",0)),
                "last_birth_blocked":int(s.get("last_step_birth_blocked",0)),
                "last_coalesce_attempts":int(s.get("last_step_coalesce_attempts",0)),
                "step_ms":float(step.get("rpl3_step_ms",0.0)),
                "motion_ms":float(step.get("rpl3_motion_ms",0.0)),
                "sdf_queries":int(step.get("sdf_queries",0)),
                "relay_litres_tick":int(step.get("relay_litres",0)),
                "g2a_fast_sweep_trials":int(step.get("g2a_fast_sweep_trials",0)),
                "g2a_fast_sweep_accepted":int(step.get("g2a_fast_sweep_accepted",0)),
                "g2a_fast_sweep_fallbacks":int(step.get("g2a_fast_sweep_fallbacks",0)),
                "g2a_proof_tile_missing":int(step.get("g2a_proof_tile_missing",0)),
                "g2a_proof_tile_seam":int(step.get("g2a_proof_tile_seam",0)),
                "g2a_proof_residency_missing":int(step.get("g2a_proof_residency_missing",0)),
                "g2a_proof_clearance_rejected":int(step.get("g2a_proof_clearance_rejected",0)),
                "g2a_proof_free":int(step.get("g2a_proof_free",0)),
                "g2a_proof_interpolations":int(step.get("g2a_proof_interpolations",0)),
                "g2d_cache_enabled":bool(step.get("g2d_cache_enabled",false)),
                "g2d_cache_lookups":int(step.get("g2d_cache_lookups",0)),
                "g2d_cache_hits":int(step.get("g2d_cache_hits",0)),
                "g2d_cache_misses":int(step.get("g2d_cache_misses",0)),
                "g2d_cache_fallbacks":int(step.get("g2d_cache_fallbacks",0)),
                "g2d_cache_invalidations":int(step.get("g2d_cache_invalidations",0)),
                "g2d_cache_evictions":int(step.get("g2d_cache_evictions",0)),
                "g2d_cache_stale":int(step.get("g2d_cache_stale",0)),
                "g2d_residency_checks":int(step.get("g2d_residency_checks",0)),
                "g2d_residency_ns":int(step.get("g2d_residency_ns",0)),
                "fps":Engine.get_frames_per_second()}
            if mode=="ON" or mode=="PAIR":
                row["classes"]=class_counts
                row["litre_bins"]=volume_bins
                row["repeat_observed_ids"]=age_repeat
                row["max_observed_age_lower_bound_s"]=age_upper
                row["owner_rejections"]=owner_rejections
            report["observations"].append(row)
            sample_count+=1
            total_trace_usec+=Time.get_ticks_usec()-capture_start
            next=sim+0.25
            if sim>=stop_sim-0.0001:
                break
        await process_frame
    report["r6_metrics"]={"start_sim_s":initial_sim,"end_sim_s":final_sim,
        "samples":sample_count,"edits_accepted":edits_accepted,"peak_parcels":peak_parcels,
        "peak_blocked_contacts":peak_blocked,"positive_relay_samples":positive_relay_steps,
        "g2a_positive_frames":g2a_positive_frames,
        "g2a_trials_observed_frames_sum":g2a_total_trials_observed,
        "g2a_accepted_observed_frames_sum":g2a_total_accepted_observed,
        "g2a_max_accepted_in_frame":g2a_max_accepted_in_frame,
        "g2a_proof_reason_counts_per_observed_frame":g2a_rejected_causes,
        "source_emitted_litres":max_emitted,
        "total_snapshot_fetch_usec":total_fetch_usec,
        "total_trace_analysis_usec":total_trace_usec,
        "sampled_sdf_queries_sum_not_total":measured_sdf,
        "g2a_proof_interpolations_per_frame_sum":g2a_proof_interpolations,
        "g2d_hits_per_frame_sum":g2d_observed_hits,
        "g2d_misses_per_frame_sum":g2d_observed_misses,
        "g2d_evictions_per_frame_sum":g2d_observed_evictions,
        "g2d_stale_per_frame_sum":g2d_observed_stale,
        "g2d_residency_per_frame_sum":g2d_observed_residency,
        "g2d_positive_frames":g2d_positive_frames,
        "first_seen_ids":seen.size(),"observed_repeat_ids":spans.size(),
        "paired_same_tick_samples":report["paired_snapshots"].size()}
    if final_sim<stop_sim-0.01:
        _finish("R9G_R6_SHORT_HORIZON_NOT_REACHED",10)
        return
    if sample_count<8 or max_emitted<=0 or peak_parcels<=0:
        _finish("R9G_R6_NO_EFFECTIVE_REAL_FLOW",11)
        return
    if report["g2a_mode"]=="1" and g2a_total_accepted_observed==0:
        _finish("R9G_G2A_NO_REAL_FREE_SWEEP_CERTIFICATE",12)
        return
    if report["g2a_mode"]!="1" and g2a_total_accepted_observed!=0:
        _finish("R9G_G2A_DISABLED_BUT_CERTIFICATE_ACCEPTED",13)
        return
    if report["g2d_mode"]=="1" and report["g2a_mode"]!="1":
        _finish("R9G_G2D_ENABLED_WITHOUT_G2A",14)
        return
    if report["g2d_mode"]!="1" and g2d_observed_hits!=0:
        _finish("R9G_G2D_CACHE_ACTIVE_WHEN_DISABLED",15)
        return
    print("R9G_R6_REAL_NATIVE_TRACE_PASS mode=",mode,
        " samples=",sample_count," peak_parcels=",peak_parcels,
        " emitted=",max_emitted," blocked=",peak_blocked)
    _finish("R9G_R6_REAL_NATIVE_TRACE_PASS",0)
