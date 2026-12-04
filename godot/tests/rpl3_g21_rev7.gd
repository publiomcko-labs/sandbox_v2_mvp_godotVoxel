extends "res://tests/rpl2_gpu_smoke.gd"
# RPL3-R14 comparative reconstruction of 7-brush G20.4 human replay. Uses ONLY the normal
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
    var blocked100:int=0
    var primary_mobile:int=0
    var inventory_litres:int=0
    var secondary_mobile:int=0
    var secondary_count:int=0
    for parcel:Dictionary in s.get("parcels",[]):
        if int(parcel.get("blocked_contact_ticks",0))>=100:
            blocked100+=int(parcel.get("litres",0))
        var litres:int=int(parcel.get("litres",0))
        inventory_litres+=litres
        if String(parcel.get("source_opening","")).begins_with("rpl:lake-opening:"):
            primary_mobile+=litres
        else:
            secondary_mobile+=litres
            secondary_count+=1
    if inventory_litres!=int(s.get("parcel_litres",-1)):
        report["reason"]="R14_LEDGER_NOT_EXACT"
        return
    var sample:Dictionary={
        "simulated_s":s.get("g20_simulated_seconds",0.0),
        "blocked100_litres":blocked100,"secondary_mobile_litres":secondary_mobile,
        "secondary_parcel_count":secondary_count,
        "primary_mobile_litres":primary_mobile,"inventory_litres":inventory_litres,
        "inventory_count":s.get("parcels",[]).size(),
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
    if edits.size()!=7 or int(fixture.get("seed",0))!=20261119:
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
    report["schema"]="rpl3_g21_human_rev7_reconstruction_v1"
    report["fixture_schema"]=fixture.get("schema","")
    report["fixture_source_runtime"]=fixture.get("runtime_sha","")
    report["fixtures_required"]=7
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
    if runtime.last_revision!=7:
        _finish("G21_REVISION_7_NOT_REACHED",14)
        return
    _last_edit_ms=Time.get_ticks_msec()
    report["camera_limitation"]="Original camera not recorded; deterministic camera follows each brush, then (90,15,68)."
    report["fixture_source_f9_sha256"]=fixture.get("source_f9_sha256","")
    report["observation_seconds_required"]=261
    report["comparison_mode"]=OS.get_environment("G21_COMPARE_MODE")
    player.global_position=Vector3(90,15,68)
    var ticks:int=0
    var frame_samples:int=0
    var sdf_queries:int=0
    var step_ms:float=0.0
    var motion_ms:float=0.0
    var native_sdf_ms:float=0.0
    var timed_ticks:int=0
    var first_formed:float=-1.0
    var common:Dictionary={}
    var common_total:Dictionary={}
    var common_windows:Dictionary={}
    var end_ms:int=_last_edit_ms+261000
    var diagnostic:bool=OS.get_environment("G21_S0_DIAGNOSTIC")=="1"
    while Time.get_ticks_msec()<end_ms:
        await process_frame
        var step:Dictionary=runtime.last_rpl2_step
        var n:int=int(step.get("ticks",0))
        ticks+=n
        if n>0:
            frame_samples+=1
            # Native SDF query counter is per frame. Subsystem times are
            # last tick only; record mean of tick-bearing frame samples.
            sdf_queries+=int(step.get("sdf_queries",0))
            step_ms+=float(step.get("rpl3_step_ms",0.0))
            motion_ms+=float(step.get("rpl3_motion_ms",0.0))
            native_sdf_ms+=float(step.get("sdf_ms",0.0))
            timed_ticks+=n
            if not bool(step.get("ledger_exact",false)):
                _finish("REV7_FRAME_LEDGER",30)
                return
            if first_formed<0 and int(step.get("basin_count",0))>0:
                first_formed=float(ticks)*0.05
        if Time.get_ticks_msec()-_last_sample_ms>=2000:
            _record_sample()
            if String(report.get("reason",""))=="R14_LEDGER_NOT_EXACT":
                _finish("REV7_LEDGER",31)
                return
            _samples.back()["simulated_after_edit_s"]=float(ticks)*0.05
            _samples.back()["terrain_data_blocks"]=runtime.terrain.debug_get_data_block_count()
            _samples.back()["engine_static_bytes"]=OS.get_static_memory_usage()
        if ticks>=2400 and common.is_empty():
            var at:Dictionary=_snap()
            common={"ticks":ticks,"mobile_litres":at.get("parcel_litres",0),"basins":at.get("basins",[]),"primary_litres":at.get("primary_litres",0),"reservoir_litres":at.get("reservoir_litres",0),"ledger_exact":at.get("ledger_exact",false)}
        # Total simulated time includes the recorded sequence of edits.
        # Capture first actual tick-bearing frame at each common horizon.
        var total_sim:float=float(runtime.last_rpl2_step.get("g20_simulated_seconds",0.0))
        # Native snapshot is authoritative; avoid a full snapshot every frame.
        if n>0 and (ticks%10<n or common_windows.is_empty()):
            var at:Dictionary=_snap()
            if diagnostic:
                for owner:Dictionary in at.get("basins",[]):
                    if String(owner.get("g21_expansion_state",""))!="NO_PROVED_LATERAL_ESCAPE_OR_OWNER":
                        continue
                    var w:Dictionary=owner.get("g21_frontier_witness",{})
                    if w.is_empty():
                        continue
                    var q:Vector3=w.get("to",Vector3.ZERO)
                    var p:Vector3=w.get("from",Vector3.ZERO)
                    var local_sdf:Array=[]
                    # Read-only witness after the terminal event.
                    for ix in range(-8,9):
                        for iz in range(-8,9):
                            for dy:float in [-0.40,-0.20,-0.10,-0.02,0.0,0.02,0.10,0.20,0.40]:
                                var pos:Vector3=q+Vector3(ix*0.375,dy,iz*0.375)
                                local_sdf.append({"p":pos,"sample":_probe(pos)})
                    var edge_sdf:Array=[]
                    for j in range(7):
                        var pos:Vector3=p.lerp(q,float(j)/6.0)
                        edge_sdf.append({"p":pos,"sample":_probe(pos)})
                    report["s0_first_terminal"]={"owner":owner,"revision":at.get("revision",0),
                        "simulated_s":at.get("g20_simulated_seconds",0.0),"owners":at.get("basins",[]),
                        "openings":at.get("openings",[]),"survey_reasons":at.get("survey_reasons",{}),
                        "edge_sdf":edge_sdf,"local_sdf":local_sdf,"ticks_after_edit":ticks}
                    print("G21_REV7_OBSERVATION S0 terminal owner=",owner.get("id","")," from=",p," to=",q," reasons=",w.get("rejections",{}))
                    _finish("G21_S0_TERMINAL_OBSERVED",0)
                    return
            total_sim=float(at.get("g20_simulated_seconds",0.0))
            for horizon:float in [120.0,180.0,240.0,277.45]:
                var key:String=str(horizon)
                if total_sim>=horizon and not common_windows.has(key):
                    common_windows[key]={"simulated_s":total_sim,"snapshot":at}
            if total_sim>=277.45 and common_total.is_empty():
                common_total={"simulated_s":total_sim,"snapshot":at}
    if diagnostic:
        _finish("G21_S0_TERMINAL_NOT_OBSERVED",33)
        return
    # Freeze hydraulic tick processing before rendering/metadata/F9. Render
    # the actual terminal state rather than a stale framebuffer from edit 1.
    runtime.set_process(false)
    var final:Dictionary=_snap()
    var primary_mobile:int=0
    var secondary_mobile:int=0
    for p:Dictionary in final.get("parcels",[]):
        if String(p.get("source_opening","")).begins_with("rpl:lake-opening:"):
            primary_mobile+=int(p.get("litres",0))
        else:
            secondary_mobile+=int(p.get("litres",0))
    if primary_mobile+secondary_mobile!=int(final.get("parcel_litres",-1)):
        _finish("REV7_FINAL_INVENTORY_INCOMPLETE",35)
        return
    report["final_inventory"]={"count":final.get("parcels",[]).size(),
        "primary_litres":primary_mobile,"secondary_litres":secondary_mobile,
        "total_litres":primary_mobile+secondary_mobile}
    var blocked:int=0
    for parcel:Dictionary in final.get("parcels",[]):
        if int(parcel.get("blocked_contact_ticks",0))>=100:
            blocked+=int(parcel.get("litres",0))
    report["reconstruction_samples"]=_samples
    report["reconstruction_observed_wall_s"]=float(Time.get_ticks_msec()-_last_edit_ms)/1000.0
    report["reconstruction_sim_ticks"]=ticks
    report["common_120s_simulated"]=common
    report["common_total_simulated"]=common_windows
    report["human_horizon_277_45"]=common_total
    report["first_basin_after_edit_sim_s"]=first_formed
    report["blocked100_litres"]=blocked
    report["frame_samples"]=frame_samples
    report["timed_ticks"]=timed_ticks
    report["native_sdf_queries"]=sdf_queries
    report["mean_last_tick_step_ms"]=step_ms/maxf(1.0,float(frame_samples))
    report["mean_last_tick_motion_ms"]=motion_ms/maxf(1.0,float(frame_samples))
    report["mean_frame_sdf_ms"]=native_sdf_ms/maxf(1.0,float(frame_samples))
    report["fixed_camera"]=player.global_position
    var folder:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
    var camera:Camera3D=root.get_camera_3d()
    if camera==null or folder.is_empty():
        _finish("REV7_FINAL_CAMERA_MISSING",36)
        return
    # Preserve the historical observation camera during the whole run;
    # orient it toward the actual B/C chain only for terminal evidence.
    camera.look_at(Vector3(99.0,0.0,51.0),Vector3.UP)
    var overlay:=CanvasLayer.new()
    root.add_child(overlay)
    var caption:=Label.new()
    caption.position=Vector2(18,48)
    caption.text="FINAL rev %d | ticks %d | mobile %d L" % [runtime.last_revision,ticks,primary_mobile+secondary_mobile]
    caption.add_theme_font_size_override("font_size",20)
    overlay.add_child(caption)
    await process_frame
    await RenderingServer.frame_post_draw
    var screen:Image=root.get_texture().get_image()
    if screen==null or screen.is_empty() or screen.save_png(folder.path_join("rev7-reconstruction.png"))!=OK:
        _finish("REV7_FINAL_CAPTURE_FAILED",37)
        return
    var frozen:Dictionary=_snap()
    if int(frozen.get("parcel_litres",-1))!=primary_mobile+secondary_mobile or frozen.get("primary_litres")!=final.get("primary_litres") or runtime.last_revision!=7:
        _finish("REV7_FINAL_CAPTURE_STATE_CHANGED",38)
        return
    report["final_capture"]={"revision":runtime.last_revision,"ticks":ticks,
        "mobile_litres":primary_mobile+secondary_mobile,"camera_position":camera.global_position,
        "target":Vector3(99.0,0.0,51.0),"file":"rev7-reconstruction.png"}
    # The last survey may be an unrelated, uninitialized candidate.
    # Show the actual certified B cut from THIS immutable final snapshot.
    # Only the diagnostic view is changed; never mutate the hydraulic state.
    var cut_owner:Dictionary={}
    for owner:Dictionary in frozen.get("basins",[]):
        var cut:Dictionary=owner.get("g20_cut",{})
        if bool(cut.get("initialized",false)) and bool(cut.get("physical_sill",false)) and not bool(owner.get("geometry_dirty",true)):
            if cut_owner.is_empty() or int(owner.get("relay_retention_litres",0))>int(cut_owner.get("relay_retention_litres",0)):
                cut_owner=owner
    if runtime.rpl_diagnostic_layer==null or cut_owner.is_empty():
        _finish("REV7_FINAL_F10_CERTIFICATE_MISSING",39)
        return
    var view:Dictionary=frozen.duplicate(false)
    view["g20_last_cut"]=cut_owner["g20_cut"]
    runtime.rpl_diagnostic_layer.toggle_g20_cuts()
    runtime.rpl_diagnostic_layer.update_snapshot(view,runtime.session,runtime.world)
    var cut_mesh:MeshInstance3D=runtime.rpl_diagnostic_layer.get_node_or_null("G20CutSearchWindow_NOT_TERRAIN") as MeshInstance3D
    if cut_mesh==null or cut_mesh.mesh==null or not cut_mesh.visible:
        _finish("REV7_FINAL_F10_MESH_MISSING",39)
        return
    report["final_f10"]={"owner":cut_owner.get("id",""),"owner_revision":cut_owner.get("revision",-1),
        "revision":runtime.last_revision,"ticks":ticks,"cut":cut_owner["g20_cut"],
        "mesh_visible":cut_mesh.visible,"file":"rev7-final-f10.png"}
    await process_frame
    await RenderingServer.frame_post_draw
    var cuts:Image=root.get_texture().get_image()
    if cuts==null or cuts.is_empty() or cuts.save_png(folder.path_join("rev7-final-f10.png"))!=OK:
        _finish("REV7_FINAL_F10_CAPTURE_FAILED",39)
        return
    if runtime.last_revision!=7 or not bool(final.get("ledger_exact",false)):
        _finish("REV7_FINAL_REVISION_OR_LEDGER",32)
        return
    var positive:int=0
    for basin:Dictionary in final.get("basins",[]):
        if int(basin.get("capacity_litres",0))>0 and int(basin.get("litres",0))>0 and not bool(basin.get("geometry_dirty",false)):
            positive+=1
    report["positive_stored_owners"]=positive
    # Baselines are observations, not retroactive approval.
    print("G21_REV7_OBSERVATION mode=",report["comparison_mode"]," owners=",positive," mobile=",final.get("parcel_litres",0)," blocked100=",blocked," ticks=",ticks)
    _finish("REV7_RECONSTRUCTION_OBSERVED",0)
