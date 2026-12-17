extends SceneTree
var runtime:Node
var report:Dictionary={"status":"FAIL","cases":[],"rpl2_step_calls":0}
const CREST_X:=104.0
const BED_Y:=6.0
const Z_LO:=26.0
const Z_HI:=29.0
const AXIS:=0.0825888961553574
const BODY_Y:=6.0+4.0*AXIS+0.035+0.0242
const TARGET:=Vector3(104.0,BODY_Y,27.32)
func _finish()->void:
    var dest=OS.get_environment("RF22B_NATIVE_REPORT")
    var f=FileAccess.open(dest,FileAccess.WRITE)
    if f:f.store_string(JSON.stringify(report,"  "));f.close()
    print("RF22B_NATIVE_MODULAR ",JSON.stringify({"status":report.get("status"),"reason":report.get("reason"),"case":report.get("case"),"result":report.get("cases",[]),"storage":report.get("storage"),"isolation":report.get("isolation"),"consumer_called":false}," "))
    quit(0 if report.get("status")=="PASS" else 12)
func _run_case(name:String)->Dictionary:
    return runtime.session.rpl2_sdf_probe(runtime.world,TARGET)
func _run()->void:
    if DisplayServer.get_name()=="headless":report.reason="GPU_REQUIRED";_finish();return
    var mode=OS.get_environment("RF22B_MODULAR_CASE")
    if mode.is_empty():report.reason="CASE_ENV_MISSING";_finish();return
    var packed:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if packed==null:report.reason="SCENE_MISSING";_finish();return
    runtime=packed.instantiate();root.add_child(runtime);runtime.set_process(false);await process_frame
    if not runtime.running or not runtime.session.rpl2_enabled():report.reason="RPL2_NOT_READY";_finish();return
    var player:Node3D=runtime.world.get_node("Player")
    player.set_process(false);player.set_physics_process(false);player.set_process_input(false);player.set_process_unhandled_input(false);player.global_position=Vector3(105,22,27);runtime.set_process(false)
    var terrain:VoxelLodTerrain=runtime.world.get_node("Terrain");var tool:VoxelTool=terrain.get_voxel_tool()
    var roi:=AABB(Vector3(101,4,24),Vector3(7,6,7))
    if not tool.is_area_editable(roi):
        if not runtime.session.update_interest(player.global_position):report.reason="INTEREST_FAIL";_finish();return
        var ready=false
        for i in range(600):
            await process_frame
            if tool.is_area_editable(roi):ready=true;break
        runtime.set_process(false)
        if not ready:report.reason="LOD0_ROI_NOT_RESIDENT";_finish();return
    var writes:=0
    for x in range(101,109):
        for y in range(4,11):
            for z in range(24,32):
                var sdf:float=(float(y)-BED_Y-4.0*absf(float(x)-CREST_X))/sqrt(17.0)
                sdf=minf(sdf,float(z)-Z_LO);sdf=minf(sdf,Z_HI-float(z))
                tool.set_voxel_f(Vector3i(x,y,z),sdf);writes+=1
    report.voxel_writes=writes;report.fixture_source="Core B valley sampled into real 1m LOD0 VoxelTool SDF; producer reads authoritative VoxelTool copy"
    if mode=="absent_bed":
        for z in [27,28]:tool.set_voxel_f(Vector3i(104,5,z),0.5)
    report.simulation_before=runtime.session.get_state()
    var q=_run_case(mode);q["requested_case"]=mode;report.cases=[q]
    var bed:Dictionary={"known":true,"sdf":tool.get_voxel_f(Vector3i(104,5,27)),"source":"VoxelTool.get_voxel_f at central storage-bed lattice sample"}
    if mode=="absent_bed":report.storage={"bed_probe":bed,"bed_is_absent":bool(bed.get("known",false)) and float(bed.get("sdf",0.0))>0.0,"producer_still_local_only":String(q.get("producer_status",""))=="Certified"}
    runtime.set_process(false);report.simulation_after=runtime.session.get_state()
    var expected=false
    match mode:
        "positive":expected=String(q.get("producer_status",""))=="Certified" and bool(q.get("observation_present",false)) and bool(q.get("observation_floor",false))
        "blocked_envelope":expected=String(q.get("producer_status",""))=="BodyUnproved"
        "unknown_revision":expected=String(q.get("producer_status",""))=="Unknown" and int(q.get("sdf_samples",-1))==0
        "unknown_roi":expected=String(q.get("producer_status",""))=="Unknown"
        "stale_edit_epoch":expected=String(q.get("producer_status",""))=="Unknown" and bool(q.get("stale_edit_applied",false)) and int(q.get("edit_epoch_after",0))>int(q.get("edit_epoch_before",0))
        "absent_bed":expected=String(q.get("producer_status",""))=="Certified" and bool(report.storage.get("bed_is_absent",false))
        _:expected=false
    var before:Dictionary=report.simulation_before;var after:Dictionary=report.simulation_after
    var isolated=int(before.get("completed_tick",-1))==0 and int(after.get("completed_tick",-1))==0 and int(before.get("terrain_revision",-1))==int(after.get("terrain_revision",-2))
    report.case=mode;report.isolation={"rpl2_step_calls":0,"completed_tick_before":before.get("completed_tick",-1),"completed_tick_after":after.get("completed_tick",-1),"revision_before":before.get("terrain_revision",-1),"revision_after":after.get("terrain_revision",-1),"synthetic_body_inserted_in_hydraulic_runtime":false,"consumer_called":false}
    report.status="PASS" if expected and isolated else "FAIL";report.reason="MODULAR_NATIVE_CONTROL_PASS" if report.status=="PASS" else "MODULAR_NATIVE_ASSERTION_FAILED"
    _finish()
func _initialize()->void:call_deferred("_run")
