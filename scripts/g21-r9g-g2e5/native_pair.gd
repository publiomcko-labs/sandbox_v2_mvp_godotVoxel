extends "res://tests/rpl2_gpu_smoke.gd"
# G2d-3c real-density R9-G screen: only ordinary SDF brush edits.
# Reproduce exactly the 95-edit G21 A/B/C baseline, then add 48 radial
# 1.5 m brush excavation points through two NEW independent sectors of
# the actual static lake shoreline (center=45,20; radius=45, rim=8).
# No extra water source, fake mouths, injected parcels, or physics changes.
# G2e5: both modes use G2e2 prefetch+early, only fair loan differs.
# Interleave the two radial sectors, with fixed simulated feed pauses after
# the historical 95 edits and halfway through the radial edits.
# Same real brushes, no injected water/geometry or manipulated scheduler.
func _record_step(s:Dictionary,phase:String,index:int)->void:
    var step:Dictionary=runtime.last_rpl2_step
    var row:Dictionary={"phase":phase,"index":index,
        "sim_s":float(s.get("g20_simulated_seconds",0.0)),
        "parcels":s.get("parcels",[]).size(),
        "parcel_litres":int(s.get("parcel_litres",0)),
        "revision":runtime.last_revision,"ledger_exact":bool(s.get("ledger_exact",false))}
    for key:String in ["rpl3_step_ms","rpl3_motion_ms","rpl3_owner_turn_ms","rpl3_intake_contact_ms","sdf_queries","g2a_fast_sweep_enabled","g2d_cache_requested","g2c_enabled","g2c_profile_enabled","g2b_enabled","g2b_profile_enabled","g2e_enabled","g2e_early_enabled","g2e_profile_enabled","g2e_ticks_total","g2e_parcel_ticks_total","g2e_mobile_litre_ticks_total","g2e_emitted_litres_total","g2e_absorbed_litres_total","g2e_relay_litres_total","g2e_contact_limited_events_total","g2e_contact_residual_litres_total","g2e_target_limited_events_total","g2e_target_residual_litres_total","g2e_ready_owner_ticks_total","g2e_idle_owner_ticks_total","g2e_idle_arrival_owner_ticks_total","g2e_matched_owner_revisions_total","g2e_predictive_turns_total","g2e_private_bands_total","g2e_early_eligible_total","g2e_early_deferred_total","g2e_early_publications_total","g2e_added_capacity_litres_total","g2e_prior_headroom_litres_total","g2e_owner_sdf_calls_total","g2e_native_sdf_calls_total","g2e_motion_ms_total","g2e_step_ms_total","g2e_owner_turn_ms_total","g2e_intake_ms_total","g2e_fair_enabled","g2e_owners","g2e_fair_matched_owner_revisions_total","g2e_loan_possible_ticks_total","g2e_loan_turns_total","g2e_ordinary_demand_turns_total","g2e_loan_credit_violations_total","g2e_ready_current_arrival_ticks_total","g2e_veto_idle_cadence_total","g2e_veto_idle_full_total","g2e_veto_idle_demand_total","g2e_veto_idle_region_total","g2e_veto_loan_mobile_total","g2e_veto_loan_protected_total","g2e_veto_loan_credit_total"]:
        if step.has(key):
            row[key]=step[key]
    report["benchmark_steps"].append(row)
    report["g2e_rejection_histogram"]=s.get("r14_merge_rejections",{})
func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("R9G_G2D3C_INTERACTIVE_GPU_REQUIRED",2)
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
    report["schema"]="r9g-g2e5-interleaved-feed-v1"
    report["source_sha"]=OS.get_environment("RPL2_RUNTIME_SHA")
    report["candidate_sha"]=OS.get_environment("G20_RUNTIME_SHA")
    report["dll_sha256"]=OS.get_environment("RPL2_NATIVE_SHA256")
    report["engine_sha256"]=OS.get_environment("RPL2_GODOT_SHA256")
    report["evidence_class"]="REAL_NORMAL_EDITS_DENSITY_ONLY_NOT_PERFORMANCE"
    report["trials"]=[]
    report["benchmark_steps"]=[]
    report["g2a_mode"]=OS.get_environment("R9G_G2A_FAST_SWEEP")
    report["g2d_mode"]=OS.get_environment("R9G_G2D_CORRIDOR_CACHE")
    report["initial_source_litres"]=baseline
    report["evidence_class"]="G2E5_FAIR_LOAN_OPPORTUNITY"
    report["scenario"]="interleaved_radial_feed_pauses_v1"
    report["g2e_fair_mode"]=OS.get_environment("R9G_G2E_FAIR_LOAN")
    report["g2e_mode"]=OS.get_environment("R9G_G2E_PREFETCH")
    report["g2e_early_mode"]=OS.get_environment("R9G_G2E_EARLY_PUBLICATION")
    report["g2b_mode"]=OS.get_environment("R9G_G2B_SMALL_PARCELS")
    report["g2c_mode"]=OS.get_environment("R9G_G2C_LAZY_MERGE_BRIDGE")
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
        _finish("R9G_G2D3C_ORIGINAL_95_EDIT_SCHEDULE_WRONG",6)
        return
    var original_edits:int=edits.size()
    # Two physically independent radial lake-rim sectors roughly at
    # ±24 degrees from the +X axis. At radius 53 m they intersect
    # (94,42) and (94,-2). Fixed 1m brush spacing overlaps the actual
    # radial shoreline segment, with a mild downward excavation slope.
    # Last 10 points were in proven-open space on first run, so they
    # performed no physical edits. Replace those by an adjacent north
    # bank-widening strip, 2.1m lateral offset (still normal brushes).
    for i in range(24):
        var x:float=84.0+float(i)
        var side_shift:float=0.0
        if i>=14:
            x=88.0+float(i-14)
            side_shift=2.1
        edits.append(Vector3(x,4.20-0.055*(x-84.0),
            20.0+0.435*(x-45.0)+side_shift))
    for i in range(24):
        var x:float=84.0+float(i)
        edits.append(Vector3(x,4.20-0.055*(x-84.0),
            20.0-0.435*(x-45.0)))
    if edits.size()!=143:
        _finish("R9G_G2D3C_EXTENDED_143_EDIT_SCHEDULE_WRONG",6)
        return
    var interleaved:Array[Vector3]=[]
    for i in range(95):
        interleaved.append(edits[i])
    for i in range(24):
        interleaved.append(edits[95+i])
        interleaved.append(edits[119+i])
    edits=interleaved
    report["feed_pauses"]=[]
    report["edit_plan_count"]=edits.size()
    report["original_edit_plan_count"]=original_edits
    report["extra_radial_edits"]=48
    report["physical_sectors"]=["north_24_degrees","south_24_degrees"]
    var accepted:int=0
    var original_accepted:int=0
    var north_accepted:int=0
    var south_accepted:int=0
    var peak:int=0
    var peak_post_edit:int=0
    var source_outlets_peak:int=0
    var dense_edit_samples:int=0
    var dense_edit_first_s:float=-1.0
    var dense_edit_last_s:float=-1.0
    var dense_current_run:int=0
    var dense_best_run:int=0
    var dense_current_start_s:float=-1.0
    var dense_longest_run_s:float=0.0
    var dense_edit_shared_pairs_peak:int=0
    var dense_edit_sources_peak:int=0
    report["dense_edit_witnesses"]=[]
    for i in range(edits.size()):
        if i==95 or i==119:
            await _move(Vector3(107,18,35),45)
            var pause_start:float=float(_snap().get("g20_simulated_seconds",0.0))
            var pause_end:float=pause_start+15.0
            var pause_deadline:int=Time.get_ticks_msec()+180000
            var pause_index:int=0
            var pause_next:float=pause_start
            while Time.get_ticks_msec()<pause_deadline:
                var feed:Dictionary=_snap()
                if not bool(feed.get("ledger_exact",false)):
                    _finish("G2E5_FEED_PAUSE_LEDGER_FAIL",11)
                    return
                var now_sim:float=float(feed.get("g20_simulated_seconds",0.0))
                if now_sim>=pause_next:
                    _record_step(feed,"feed_"+str(i),pause_index)
                    pause_index+=1
                    pause_next=now_sim+1.0
                if now_sim>=pause_end:
                    break
                await create_timer(.12).timeout
            var pause_final:float=float(_snap().get("g20_simulated_seconds",0.0))
            report["feed_pauses"].append({"before_edit":i,"start_sim_s":pause_start,"end_sim_s":pause_final})
            if pause_final<pause_end:
                _finish("G2E5_FEED_PAUSE_TIMEOUT",12)
                return
        if not await _edit(edits[i],i):
            _finish("R9G_G2D3B_EDIT_FAILED",7)
            return
        var last:Dictionary=report["edits"].back()
        if last.has("revision"):
            accepted+=1
            if i<95:
                original_accepted+=1
            elif (i-95)%2==0:
                north_accepted+=1
            else:
                south_accepted+=1
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("R9G_G2D3C_EDIT_LEDGER_FAILED",8)
            return
        _record_step(s,"edit",i)
        var edit_parcels:int=s.get("parcels",[]).size()
        peak=maxi(peak,edit_parcels)
        var n_openings:int=0
        for o:Dictionary in s.get("openings",[]):
            if String(o.get("id","")).begins_with("rpl:lake-opening:") and (
                    int(o.get("emitted_litres",0))>0):
                n_openings+=1
        source_outlets_peak=maxi(source_outlets_peak,n_openings)
        if edit_parcels>=128:
            var edit_sim:float=float(s.get("g20_simulated_seconds",0.0))
            var bins:Dictionary={}
            for p:Dictionary in s.get("parcels",[]):
                var v:Vector3=p.get("position",Vector3.ZERO)
                var cell:=Vector3i(floori(v.x),floori(v.y),floori(v.z))
                bins[cell]=int(bins.get(cell,0))+1
            var edit_pairs:int=0
            for raw in bins.values():
                var n:int=int(raw)
                edit_pairs+=n*(n-1)/2
            dense_edit_shared_pairs_peak=maxi(
                dense_edit_shared_pairs_peak,edit_pairs)
            dense_edit_sources_peak=maxi(dense_edit_sources_peak,n_openings)
            dense_edit_samples+=1
            if dense_current_run==0:
                dense_current_start_s=edit_sim
            dense_current_run+=1
            dense_best_run=maxi(dense_best_run,dense_current_run)
            dense_longest_run_s=maxf(dense_longest_run_s,
                edit_sim-dense_current_start_s)
            if dense_edit_first_s<0.0:
                dense_edit_first_s=edit_sim
            dense_edit_last_s=edit_sim
            report["dense_edit_witnesses"].append({"edit":i,
                "sim_s":edit_sim,"parcels":edit_parcels,
                "source_openings":n_openings,
                "shared_center_cell_pairs_heuristic":edit_pairs,
                "revision":runtime.last_revision,"ledger_exact":true})
        else:
            dense_current_run=0
    await _move(Vector3(107,18,35),45)
    var start:Dictionary=_snap()
    var sim0:float=float(start.get("g20_simulated_seconds",0.0))
    var end_sim:float=sim0+90.0
    var deadline:int=Time.get_ticks_msec()+480000
    var next:float=sim0
    var final_sim:float=sim0
    var observations:int=0
    var dense_post_edit_samples:int=0
    var dense_post_current_run:int=0
    var dense_post_best_run:int=0
    var shared_cell_pair_peak:int=0
    var source_openings_seen:Dictionary={}
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)):
            _finish("R9G_G2D3B_FEED_LEDGER_FAILED",9)
            return
        var sim:float=float(s.get("g20_simulated_seconds",0.0))
        final_sim=sim
        var live_parcels:int=s.get("parcels",[]).size()
        peak=maxi(peak,live_parcels)
        peak_post_edit=maxi(peak_post_edit,live_parcels)
        if sim>=next:
            observations+=1
            _record_step(s,"post",observations-1)
            # A purely descriptive clustering indicator: same integer
            # position cell is NOT a G2a/G2d swept-volume Free proof.
            var center_bins:Dictionary={}
            for p:Dictionary in s.get("parcels",[]):
                var pos:Vector3=p.get("position",Vector3.ZERO)
                var cell:=Vector3i(floori(pos.x),floori(pos.y),floori(pos.z))
                center_bins[cell]=int(center_bins.get(cell,0))+1
            var shared_pairs:int=0
            for count in center_bins.values():
                var n:int=int(count)
                shared_pairs+=n*(n-1)/2
            shared_cell_pair_peak=maxi(shared_cell_pair_peak,shared_pairs)
            if live_parcels>=128:
                dense_post_edit_samples+=1
                dense_post_current_run+=1
                dense_post_best_run=maxi(
                    dense_post_best_run,dense_post_current_run)
            else:
                dense_post_current_run=0
            var sources:int=0
            for o:Dictionary in s.get("openings",[]):
                if String(o.get("id","")).begins_with("rpl:lake-opening:") and (
                        int(o.get("emitted_litres",0))>0):
                    sources+=1
                    source_openings_seen[String(o.get("id",""))]=true
            source_outlets_peak=maxi(source_outlets_peak,sources)
            report["trials"].append({"sim_s":sim,
                "parcels":s.get("parcels",[]).size(),
                "source_openings":sources,
                "shared_center_cell_pairs_heuristic":shared_pairs,
                "ledger_exact":true,
                "revision":runtime.last_revision})
            next=sim+1.0
        if sim>=end_sim:
            break
        await create_timer(.12).timeout
    # A transient 156-particle edit-time spike alone is not evidence
    # for a useful Native runtime benchmark. Require a real contiguous
    # physics time window OR a sustained post-edit density sample window.
    var dense_span_s:float=0.0
    if dense_edit_first_s>=0.0:
        dense_span_s=dense_edit_last_s-dense_edit_first_s
    var during_edits_eligible:bool=dense_best_run>=6 and (
        dense_longest_run_s>=2.0 and dense_edit_shared_pairs_peak>0 and (
        dense_edit_sources_peak>=3))
    var after_edits_eligible:bool=dense_post_best_run>=3 and (
        shared_cell_pair_peak>0)
    var density_window_eligible:bool=(
        during_edits_eligible or after_edits_eligible)
    report["density"]={"peak_parcels":peak,
        "peak_post_edit_parcels":peak_post_edit,
        "minimum_for_native":128,
        "dense_edit_samples":dense_edit_samples,
        "dense_edit_window_s":dense_span_s,
        "dense_edit_consecutive_samples_peak":dense_best_run,
        "dense_edit_consecutive_window_s":dense_longest_run_s,
        "dense_edit_shared_center_cell_pairs":dense_edit_shared_pairs_peak,
        "dense_edit_source_outlets_peak":dense_edit_sources_peak,
        "dense_post_edit_samples":dense_post_edit_samples,
        "dense_post_consecutive_samples_peak":dense_post_best_run,
        "density_window_eligible":density_window_eligible,
        "accepted_edits":accepted,
        "original_accepted_edits":original_accepted,
        "north_accepted_edits":north_accepted,
        "south_accepted_edits":south_accepted,
        "planned_edits":edits.size(),
        "observations":observations,
        "start_sim_s":sim0,"end_sim_s":final_sim,
        "physical_source_outlets_peak":source_outlets_peak,
        "physical_source_opening_ids":source_openings_seen.keys(),
        "shared_center_cell_pair_peak_heuristic":shared_cell_pair_peak,
        "native_candidate_built":false,
        "performance_qualified":false}
    if original_accepted<80 or north_accepted<16 or south_accepted<16 or (
            observations<40 or final_sim<end_sim-.1):
        _finish("R9G_G2D3C_DENSITY_INSTRUMENT_INCOMPLETE",10)
        return
    if not density_window_eligible:
        print("R9G_G2D3C_REAL_DENSITY_INSUFFICIENT peak=",peak,
            " post_edit_peak=",peak_post_edit,
            " dense_edits=",dense_edit_samples,
            " dense_window_s=",dense_span_s,
            " dense_post=",dense_post_edit_samples,
            " outlets=",source_outlets_peak)
        _finish("R9G_G2D3C_REAL_DENSITY_INSUFFICIENT",0)
        return
    print("R9G_G2D3C_REAL_DENSITY_REACHED peak=",peak,
        " post_edit_peak=",peak_post_edit,
        " dense_edits=",dense_edit_samples,
        " dense_window_s=",dense_span_s,
        " dense_post=",dense_post_edit_samples,
        " outlets=",source_outlets_peak)
    _finish("R9G_G2D3C_REAL_DENSITY_REACHED",0)
