extends "res://tests/rpl2_gpu_smoke.gd"
# G20.2 focal: normal brush source and a smaller real catchment with a
# lower downstream cut. No injected recipients, fluids, SDF or emitters.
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
    for n in range(20):
        var x:float=108.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for n in range(13):
        var x:float=109.0+float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for p in [Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
            Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5),
            Vector3(121,1.6,27),Vector3(122,1.3,27),
            Vector3(123,1.0,27),Vector3(124,1.3,27),Vector3(123,1.0,28)]:
        edits.append(p)
    # Real shallow lower outlet, not the 2.5m depth of the legacy B.
    for n in range(13):
        var x:float=125.0+float(n)
        edits.append(Vector3(x,1.7-0.09*float(n),27))
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            _finish(String(report["reason"]),10)
            return
        if not bool(_snap().get("ledger_exact",false)):
            _finish("LEDGER_AFTER_EDIT",11)
            return
    var revision:int=runtime.last_revision
    await _move(Vector3(114,18,35),60)
    var start_sim:float=float(_snap().get("g20_simulated_seconds",0.0))
    var deadline:int=Time.get_ticks_msec()+240000
    var seen:Dictionary={}
    var max_received:int=0
    var selected:String=""
    var surface_seen:bool=false
    var outlet_proven:bool=false
    var departure_seen:bool=false
    var overlay_seen:bool=false
    var first_snapshot:Dictionary={}
    var event:=InputEventKey.new()
    event.keycode=KEY_F10
    event.pressed=true
    runtime.call("_input",event)
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        if not bool(s.get("ledger_exact",false)) or runtime.last_revision!=revision:
            _finish("G20_2_LEDGER_OR_REVISION",12)
            return
        _inspect(s)
        var elapsed:float=float(s.get("g20_simulated_seconds",0.0))-start_sim
        for b:Dictionary in s.get("basins",[]):
            var id:String=String(b.get("id",""))
            var cut:Dictionary=b.get("g20_cut",{})
            if not bool(cut.get("initialized",false)):
                continue
            var cap:int=int(b.get("capacity_litres",0))
            var received:int=int(b.get("received_litres",0))
            if cap<=0 or int(b.get("litres",0))>cap:
                _finish("G20_2_INVALID_CAPACITY",13)
                return
            if not seen.has(id):
                seen[id]={"first_cap":cap,"max_cap":cap,"first_received":received,
                    "max_received":received,"expansions":0,"first_sim_s":elapsed}
            var entry:Dictionary=seen[id]
            if cap<int(entry["max_cap"]):
                _finish("G20_2_CAPACITY_SHRANK_WITHOUT_EDIT",14)
                return
            if cap>int(entry["max_cap"]):
                entry["expansions"]=int(entry["expansions"])+1
                entry["max_cap"]=cap
            entry["max_received"]=maxi(received,int(entry["max_received"]))
            seen[id]=entry
            max_received=maxi(received,max_received)
            var mesh:MeshInstance3D=runtime.rpl_diagnostic_layer.get_node_or_null(
                "RPL3Surface_"+id.replace(":","_")) as MeshInstance3D
            if mesh!=null and mesh.mesh!=null:
                surface_seen=true
            if first_snapshot.is_empty():
                first_snapshot=b.duplicate(true)
        var renderer:Dictionary=runtime.rpl_diagnostic_layer.get_report()
        var overlay:MeshInstance3D=runtime.rpl_diagnostic_layer.get_node_or_null(
            "G20CutSearchWindow_NOT_TERRAIN") as MeshInstance3D
        if bool(renderer.get("g20_cut_overlay",false)) and overlay!=null and overlay.mesh!=null and overlay.visible:
            overlay_seen=true
        for o:Dictionary in s.get("openings",[]):
            var source:String=String(o.get("source",""))
            if not seen.has(source) or int(o.get("emitted_litres",0))<=0:
                continue
            for b:Dictionary in s.get("basins",[]):
                if String(b.get("id",""))!=source:
                    continue
                var cut:Dictionary=b.get("g20_cut",{})
                if not bool(cut.get("physical_sill",false)) or not bool(cut.get("bracket_refined",false)):
                    _finish("G20_2_UNCERTIFIED_EMISSION",15)
                    return
                if int(cut.get("open_cm",-1))-int(cut.get("closed_cm",0))>1:
                    _finish("G20_2_INVALID_BRACKET",16)
                    return
                for proof:Dictionary in b.get("r14_sill_candidates",[]):
                    if not bool(proof.get("accepted",false)) or float(proof.get("flow_area_m2",0.0))<=0.0:
                        continue
                    var throat:Vector3=o.get("throat",Vector3.ZERO)
                    var exit:Vector3=o.get("exit",Vector3.ZERO)
                    var a:Dictionary=_probe(throat)
                    var z:Dictionary=_probe(exit)
                    if a.is_empty() or z.is_empty() or float(a.get("sdf",0.0))<=0.0 or float(z.get("sdf",0.0))<=0.0:
                        continue
                    outlet_proven=true
                    selected=source
                    report["g20_physical_opening"]=o
                    report["g20_physical_proof"]=proof
                    report["g20_physical_cut"]=cut
                    for p:Dictionary in s.get("parcels",[]):
                        if String(p.get("source_opening",""))!=String(o.get("id","")):
                            continue
                        var position:Vector3=p.get("position",Vector3.ZERO)
                        var dir:Vector3=(exit-throat).normalized()
                        if (position-exit).dot(dir)>0.5:
                            departure_seen=true
        report["g20_owner_history"]=seen
        report["g20_first_owner"]=first_snapshot
        report["g20_post_edit_sim_s"]=elapsed
        report["g20_last_cut"]=s.get("g20_last_cut",{})
        report["g20_surface_seen"]=surface_seen
        report["g20_overlay_seen"]=overlay_seen
        report["g20_outlet_proven"]=outlet_proven
        report["g20_departure_seen"]=departure_seen
        report["g20_max_received"]=max_received
        if not selected.is_empty() and departure_seen and surface_seen and overlay_seen:
            var evidence:Dictionary=seen[selected]
            if int(evidence["expansions"])>=1 and int(evidence["max_received"])>int(evidence["first_received"]):
                var dest:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
                if not dest.is_empty():
                    await RenderingServer.frame_post_draw
                    var shot:Image=root.get_texture().get_image()
                    report["g20_screenshot"]=shot.save_png(dest.path_join("g20-cut.png"))==OK
                print("G20_2_REAL_GPU_PASS owner=",selected," evidence=",evidence,
                    " emitted=",report["b_emitted_litres"]," elapsed=",elapsed)
                _finish("G20_2_REAL_GPU_DEMAND_OVERFLOW",0)
                return
        if elapsed>=90.0:
            break
        await create_timer(0.10).timeout
    print("G20_2_GPU_DIAG owners=",seen," cut=",report.get("g20_last_cut",{}),
        " surface=",surface_seen," overlay=",overlay_seen," outlet=",outlet_proven,
        " departure=",departure_seen)
    _finish("G20_2_DEMAND_OR_PHYSICAL_OVERFLOW_NOT_PROVEN",17)
