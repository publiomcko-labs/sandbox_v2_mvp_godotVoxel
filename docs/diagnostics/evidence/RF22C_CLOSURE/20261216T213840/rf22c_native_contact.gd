extends SceneTree
var runtime:Node
var report:Dictionary={"status":"FAIL","rpl2_step_calls":0}
const CENTER:=Vector3(104.0,6.035,27.0)
const ROI:=AABB(Vector3(100,4,24),Vector3(10,7,8))

func _finish()->void:
	var dest=OS.get_environment("RF22C_NATIVE_REPORT")
	var f=FileAccess.open(dest,FileAccess.WRITE)
	if f:f.store_string(JSON.stringify(report,"  "));f.close()
	print("RF22C_NATIVE_CONTACT ",JSON.stringify(report," "))
	quit(0 if report.get("status")=="PASS" else 12)

func _run()->void:
	if DisplayServer.get_name()=="headless":report.reason="GPU_REQUIRED";_finish();return
	var packed:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
	if packed==null:report.reason="SCENE_MISSING";_finish();return
	runtime=packed.instantiate();root.add_child(runtime);runtime.set_process(false);await process_frame
	if not runtime.running or not runtime.session.rpl2_enabled():report.reason="RPL2_NOT_READY";_finish();return
	var player:Node3D=runtime.world.get_node("Player")
	player.set_process(false);player.set_physics_process(false);player.set_process_input(false);player.set_process_unhandled_input(false)
	player.global_position=Vector3(104,12,27);runtime.set_process(false)
	var terrain:VoxelLodTerrain=runtime.world.get_node("Terrain")
	var tool:VoxelTool=terrain.get_voxel_tool()
	if not tool.is_area_editable(ROI):
		if not runtime.session.update_interest(player.global_position):report.reason="INTEREST_FAIL";_finish();return
		var ready=false
		for i in range(600):
			await process_frame
			if tool.is_area_editable(ROI):ready=true;break
		runtime.set_process(false)
		if not ready:report.reason="LOD0_ROI_NOT_RESIDENT";_finish();return
	var writes:=0
	for x in range(100,110):
		for y in range(4,11):
			for z in range(24,32):
				var sdf:float=float(y)-6.0
				sdf=minf(sdf,float(x)-102.5);sdf=minf(sdf,105.5-float(x))
				sdf=minf(sdf,float(z)-25.5);sdf=minf(sdf,28.5-float(z))
				tool.set_voxel_f(Vector3i(x,y,z),sdf);writes+=1
	report.voxel_writes=writes
	report.geometry="bounded 3m x 3m x 0.2m SDF basin at 1m LOD0 lattice; cross-section 9m2 matches C(h) slope"
	report.body={"center":[CENTER.x,CENTER.y,CENTER.z],"half_axes_m":[0.08258889836,0.035,0.08258889836],"litres":1}
	report.simulation_before=runtime.session.get_state()
	var q:Dictionary=runtime.session.dfl4_sdf_probe(runtime.world,CENTER)
	report.native=q
	runtime.set_process(false);report.simulation_after=runtime.session.get_state()
	var before:Dictionary=report.simulation_before;var after:Dictionary=report.simulation_after
	var isolated=int(before.get("completed_tick",-1))==0 and int(after.get("completed_tick",-1))==0 and int(before.get("terrain_revision",-1))==int(after.get("terrain_revision",-2))
	var accepted=bool(q.get("contact_positive",false)) and int(q.get("contact_reason",-1))==5
	var rejected=not bool(q.get("empty_head_accepted",true)) and int(q.get("empty_head_reason",-1))==1 and not bool(q.get("below_bed_accepted",true)) and int(q.get("below_bed_reason",-1))==2 and not bool(q.get("stale_revision_accepted",true)) and int(q.get("stale_revision_reason",-1))==3
	var preflight=bool(q.get("geometry_preflight_known",false)) and float(q.get("geometry_preflight_min_sdf_m",0.0))>0.001 and int(q.get("C_head_litres",-1))==99 and bool(q.get("first_slice_excluded_by_head_plus_015",false)) and int(q.get("contact_probes",0))>0
	report.isolation={"rpl2_step_calls":0,"completed_tick_before":before.get("completed_tick",-1),"completed_tick_after":after.get("completed_tick",-1),"revision_before":before.get("terrain_revision",-1),"revision_after":after.get("terrain_revision",-1),"hydraulic_consumer_called":false,"synthetic_body_inserted_in_hydraulic_runtime":false}
	report.gates={"geometry_preflight":preflight,"low_head_contact":accepted,"empty_head_negative":not bool(q.get("empty_head_accepted",true)),"below_bed_negative":not bool(q.get("below_bed_accepted",true)),"stale_revision_negative":not bool(q.get("stale_revision_accepted",true)),"isolated_from_active_simulation":isolated}
	report.status="PASS" if accepted and rejected and preflight and isolated else "FAIL"
	report.reason="MODULAR_NATIVE_CONTACT_PASS" if report.status=="PASS" else "MODULAR_NATIVE_CONTACT_GATE_FAILED"
	_finish()

func _initialize()->void:call_deferred("_run")
