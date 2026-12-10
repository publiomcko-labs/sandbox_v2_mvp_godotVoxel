extends SceneTree
# Terrain-only reconstruction. Exact runtime, authoritative VoxelTool, no fluid steps.
func _initialize() -> void:
    call_deferred("_boot")
func _fail(msg:String)->void:
    push_error("R9_LOCAL_TERRAIN_FAIL "+msg)
    quit(2)
func _boot()->void:
    var folder:String=OS.get_environment("R9_EVIDENCE")
    var spec:Dictionary=JSON.parse_string(FileAccess.get_file_as_string(folder.path_join("probe-input.json")))
    var fixture:Dictionary=JSON.parse_string(FileAccess.get_file_as_string("res://../docs/fixtures/rpl3_human_20261204_rev37_edits.json"))
    if fixture.get("seed",0)!=20261119 or fixture.get("edits",[]).size()!=37:
        _fail("fixture");return
    var runtime=load("res://scenes/v3_rpl2_main.tscn").instantiate()
    runtime.dfl_water_visible=false
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _fail("runtime");return
    runtime.set_process(false)
    runtime.player.set_process(false)
    runtime.player.set_physics_process(false)
    var controller:Node=runtime.world.get_node("EditController")
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    var applied:Array=[]
    for e:Dictionary in fixture["edits"]:
        var p:Array=e["center"]
        var at:=Vector3(p[0],p[1],p[2])
        runtime.player.global_position=at+Vector3(0,11,7)
        var deadline:int=Time.get_ticks_msec()+60000
        var accepted:bool=false
        while Time.get_ticks_msec()<deadline:
            runtime.session.update_interest(runtime.player.global_position)
            if runtime.world.can_edit_sphere(at,1.5):
                controller.call("_do_edit",at,false)
                if String(controller.get("last_edit_result"))=="accepted" and runtime.last_revision==int(e["revision"]):
                    accepted=true
                    break
                if String(controller.get("last_edit_result"))!="deferred":
                    break
            await process_frame
        applied.append({"revision":runtime.last_revision,"expected":e["revision"],"center":p,"accepted":accepted,"result":controller.get("last_edit_result")})
        var rec:=FileAccess.open(folder.path_join("edits.json"),FileAccess.WRITE)
        rec.store_string(JSON.stringify(applied));rec.close()
        if not accepted:
            _fail("edit "+str(e["revision"]));return
    var focus:Array=spec["focus"]
    runtime.player.global_position=Vector3(focus[0],focus[1],focus[2])+Vector3(0,5,0)
    var lo:Array=spec["lo"]
    var hi:Array=spec["hi"]
    var deadline:int=Time.get_ticks_msec()+60000
    var samples:Array=[]
    var unknown:int=0
    # The integer samples are read from the same production probe as live
    # terrain. A missing corner is never converted to free or solid.
    while Time.get_ticks_msec()<deadline:
        runtime.session.update_interest(runtime.player.global_position)
        samples.clear()
        unknown=0
        for x in range(int(lo[0]),int(hi[0])+1):
            for y in range(int(lo[1]),int(hi[1])+1):
                for z in range(int(lo[2]),int(hi[2])+1):
                    var q:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,Vector3(x,y,z))
                    var known:bool=bool(q.get("known",false)) and int(q.get("revision",-1))==37
                    if not known:unknown+=1
                    samples.append([x,y,z,float(q["sdf"]) if known else null])
        if unknown==0:break
        await process_frame
    var out:=FileAccess.open(folder.path_join("terrain.json"),FileAccess.WRITE)
    var snap:Dictionary=runtime.session.rpl2_snapshot()
    out.store_string(JSON.stringify({"revision":runtime.last_revision,"unknown":unknown,"samples":samples,"edits":applied,"sim_s":snap.get("g20_simulated_seconds"),"ledger_exact":snap.get("ledger_exact"),"seed":20261119}))
    out.close()
    print("R9_LOCAL_TERRAIN revision=",runtime.last_revision," corners=",samples.size()," unknown=",unknown," sim=",snap.get("g20_simulated_seconds"))
    quit(0 if runtime.last_revision==37 and unknown==0 else 3)
