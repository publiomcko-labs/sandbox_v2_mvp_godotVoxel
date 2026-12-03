extends "res://tests/rpl2_gpu_smoke.gd"
# G20.3 focal: real VoxelTool brushes create a broad adjacent valley.
# No injected reservoirs, source parcels, fake SDF or topology commands.
func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("GPU_DESKTOP_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        _finish("SCENE_MISSING",3)
        return
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("RPL2_RUNTIME_NOT_READY",4)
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
        _finish("NO_INITIAL_LAKE",5)
        return
    var edits:Array[Vector3]=[]
    # Cut the receiving trough BEFORE opening the source, to avoid
    # granting a certificate for half-excavated terrain.
    for x in range(119,143):
        for z in range(24,31):
            edits.append(Vector3(float(x),0.5,float(z)))
    for n in range(13):
        var x:float=121.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for n in range(20):
        var x:float=108.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for p in [Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
            Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5),
            Vector3(121,1.0,27),Vector3(120,1.3,27)]:
        edits.append(p)
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            _finish(String(report["reason"]),10)
            return
        if not bool(_snap().get("ledger_exact",false)):
            _finish("LEDGER_AFTER_EDIT",11)
            return
    var revision:int=runtime.last_revision
    await _move(Vector3(126,18,35),60)
    var start:float=float(_snap().get("g20_simulated_seconds",0.0))
    var deadline:int=Time.get_ticks_msec()+360000
    var event:=InputEventKey.new()
    event.keycode=KEY_F10
    event.pressed=true
    runtime.call("_input",event)
    var seen:Dictionary={}
    report["g20_merge_seen"]=false
    report["g20_transfer_seen"]=false
    report["g20_surface_seen"]=false
    report["g20_screenshot"]=false
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)) or runtime.last_revision!=revision:
            _finish("G20_3_LEDGER_OR_REVISION",12)
            return
        _inspect(s)
        for basin:Dictionary in s.get("basins",[]):
            var id:String=String(basin.get("id",""))
            if bool(basin.get("g20_cut",{}).get("virtual_partition",false)):
                seen[id]=basin
            if int(basin.get("g20_partition_count",1))<2:
                continue
            if int(s.get("g20_automatic_merges",0))<=0:
                _finish("G20_3_UNPROVEN_MERGE",13)
                return
            report["g20_merge_seen"]=true
            report["g20_merged_owner"]=basin
            var mesh:MeshInstance3D=runtime.rpl_diagnostic_layer.get_node_or_null(
                "RPL3Surface_"+id.replace(":","_")) as MeshInstance3D
            var cells:Dictionary=runtime.session.rpl3_surface_cells(id)
            if mesh!=null and mesh.mesh!=null and bool(cells.get("known",false)) and not bool(cells.get("truncated",false)):
                var coords:Array=cells.get("cells",[])
                var left:float=INF
                var right:float=-INF
                for coord:Vector2 in coords:
                    left=minf(left,coord.x)
                    right=maxf(right,coord.x)
                if right-left>9.0:
                    report["g20_surface_seen"]=true
                    report["g20_surface_span_m"]=right-left
        report["g20_transfer_seen"]=int(s.get("g20_direct_transfer_litres",0))>0
        report["g20_direct_transfer_litres"]=s.get("g20_direct_transfer_litres",0)
        report["g20_automatic_merges"]=s.get("g20_automatic_merges",0)
        report["g20_partition_history"]=seen
        report["g20_virtual_interfaces"]=s.get("g20_virtual_interfaces",[])
        if bool(report["g20_merge_seen"]) and bool(report["g20_transfer_seen"]) and bool(report["g20_surface_seen"]):
            var dest:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
            if not dest.is_empty():
                await RenderingServer.frame_post_draw
                var shot:Image=root.get_texture().get_image()
                report["g20_screenshot"]=shot.save_png(dest.path_join("g20-partition.png"))==OK
            print("G20_3_REAL_GPU_PASS direct=",report["g20_direct_transfer_litres"],
                " merges=",report["g20_automatic_merges"]," span=",report["g20_surface_span_m"])
            _finish("G20_3_REAL_GPU_PARTITION_MERGE",0)
            return
        if float(s.get("g20_simulated_seconds",0.0))-start>=180.0:
            break
        await create_timer(0.15).timeout
    print("G20_3_GPU_DIAG owners=",seen," direct=",report["g20_direct_transfer_litres"],
        " merges=",report["g20_automatic_merges"]," surface=",report["g20_surface_seen"])
    _finish("G20_3_REAL_PARTITION_MERGE_NOT_PROVEN",17)
