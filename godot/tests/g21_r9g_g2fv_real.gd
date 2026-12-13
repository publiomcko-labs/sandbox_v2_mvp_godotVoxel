extends "res://tests/rpl2_gpu_smoke.gd"
# One real Voxel Tools world. The visual layer is tested twice on one input,
# never a second hydraulic trajectory. Controlled head sweeps are read-only.
const Layer=preload("res://scripts/rpl2_diagnostic_layer.gd")
class ReadOnlyView extends RefCounted:
    var native: Object
    var geometry: Dictionary={}
    func rpl3_surface_cells(id:String)->Dictionary:
        return geometry.get(id,{}).duplicate(true)
    func rpl3_batch_probe(world:Node,points:PackedVector3Array)->PackedFloat32Array:
        return native.rpl3_batch_probe(world,points)

var off:Node3D
var on:Node3D
var reference_layer:Node3D
var reference_mesh:MeshInstance3D
var view:=ReadOnlyView.new()
var camera:Camera3D
var label:Label
var rows:Array=[]
var frames:Array=[]
var issues:Array=[]
var output:String
var owner:String=""
var prior_head:=NAN
var last_present:=NAN
var last_key:Array=[]
var last_snap_count:=0
var max_sdf_error:=0.0
var probe_pairs:=0
var max_area_error:=0.0
var max_vertex_error:=0.0
var max_head_error:=0.0
var max_overshoot:=0.0
var coverage:=0
var native_rises:=0
var native_descents:=0
var mixed_planes:=0
var visible_pairs:=0
var unload_proved:=false
var reload_proved:=false
var edit_proved:=false
var actual_edit:=false
var causes:Dictionary={}
var measured:Dictionary={}
var stage:="native"
var native_head:=0.0

func fail_if(condition:bool,reason:String)->void:
    if condition and not issues.has(reason):
        issues.append(reason)

func select_basin(s:Dictionary)->Dictionary:
    for item:Dictionary in s.get("basins",[]):
        if bool(item.get("geometry_dirty",false)):
            continue
        var g:Dictionary=runtime.session.rpl3_surface_cells(String(item["id"]))
        if bool(g.get("known",false)) and not bool(g.get("truncated",false)) and g.get("cells",[]).size()>0 and g.get("cells",[]).size()<=512:
            return item
    return {}

func point_for(g:Dictionary)->Vector3:
    var cells:Array=g["cells"]
    var c:=Vector2.ZERO
    for p:Vector2 in cells:
        c+=p
    c/=float(cells.size())
    return Vector3(c.x,float(g["head_m"]),c.y)

func setup_layers()->void:
    view.native=runtime.session
    runtime.rpl_diagnostic_layer.visible=false
    off=Layer.new()
    on=Layer.new()
    reference_layer=Layer.new()
    for layer:Node3D in [off,on,reference_layer]:
        runtime.world.add_child(layer)
    off.configure(runtime.fluid_layer.lake_material(),false)
    on.configure(runtime.fluid_layer.lake_material(),true)
    reference_layer.configure(null,false)
    reference_layer.visible=false
    reference_mesh=MeshInstance3D.new()
    reference_layer.add_child(reference_mesh)
    on.visible=false
    camera=Camera3D.new()
    runtime.world.add_child(camera)
    camera.current=true
    var hud:=CanvasLayer.new()
    root.add_child(hud)
    label=Label.new()
    label.position=Vector2(16,16)
    label.add_theme_font_size_override("font_size",22)
    label.add_theme_color_override("font_shadow_color",Color.BLACK)
    label.add_theme_constant_override("shadow_offset_x",2)
    label.add_theme_constant_override("shadow_offset_y",2)
    hud.add_child(label)

func orient(g:Dictionary)->void:
    var p:Vector3=point_for(g)
    camera.global_position=p+Vector3(6,5,8)
    camera.look_at(p,Vector3.UP)

func counter(layer:Node3D)->Dictionary:
    var p:Dictionary=layer.get_report()
    var v:Dictionary=p["visual_g2fv"]
    return {"rebuilds":p["surface_rebuilds"],"sdf":p["surface_sdf_queries"],
        "cpu_us":v["cpu_update_us"],"probe_us":v["probe_us"],"mesh_us":v["mesh_submit_us"],
        "frames":v["frames"],"max_frame_us":v["max_frame_us"]}

func capture_pair(row:Dictionary)->void:
    var was_running:bool=runtime.is_processing()
    runtime.set_process(false)
    var index:int=int(row["index"])
    for mode:String in ["OFF","ON"]:
        off.visible=mode=="OFF"
        on.visible=mode=="ON"
        var m:Dictionary=row[mode.to_lower()]
        label.text="%s | %s | sample %04d | revision %d\ninput head %.4f m | visible %.4f m | area %.3f m2\n%s | native head %.4f m" % [
            mode,String(row["stage"]),index,int(row["revision"]),float(row["head"]),
            float(m.get("visual_head_m",0.0)),float(m.get("area_m2",0.0)),
            String(row["cause"]),float(row["native_head"])]
        await process_frame
        await RenderingServer.frame_post_draw
        var path:String="%s_%04d_%s.png" % [String(row["stage"]),index,mode]
        var img:Image=root.get_texture().get_image()
        if img==null or img.is_empty() or img.save_png(output.path_join(path))!=OK:
            fail_if(true,"capture_failed")
        else:
            frames.append({"index":index,"mode":mode,"path":path,"stage":row["stage"],
                "revision":row["revision"],"camera":camera.global_position,
                "camera_basis":camera.global_transform.basis,"snapshot_sha256":row["snapshot_sha256"]})
    off.visible=true
    on.visible=false
    runtime.set_process(was_running)

func vertices(node:MeshInstance3D)->PackedVector3Array:
    if node==null or node.mesh==null:
        return PackedVector3Array()
    return node.mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX]

func audit_lattice(entry:Dictionary,g:Dictionary,head:float)->void:
    var proof:Dictionary=entry.get("proof",{})
    if proof.is_empty():
        return
    var lattice:Dictionary=proof["lattice"]
    var lo:Vector3i=proof["lo"]
    var hi:Vector3i=proof["hi"]
    var points:=PackedVector3Array()
    var cells:Array=g["cells"]
    for idx in range(mini(cells.size(),4)):
        var c:Vector2=cells[idx]
        points.append(Vector3(c.x,head,c.y))
    points.append(Vector3(lo)+Vector3(0.001,0.001,0.001))
    points.append(Vector3(lo)+Vector3(0.999,0.999,0.999))
    points.append(Vector3(lo)+Vector3(0.5,0.0,0.5))
    points.append(Vector3(hi)-Vector3(0.01,0.01,0.01))
    var fresh:PackedFloat32Array=runtime.session.rpl3_batch_probe(runtime.world,points)
    fail_if(fresh.size()!=points.size(),"fresh_probe_contract")
    if fresh.size()!=points.size():
        return
    for i in range(points.size()):
        if not is_finite(fresh[i]):
            fail_if(true,"cached_proof_fresh_unknown")
            continue
        var v:float=on._v_interpolated(points[i],lattice)
        var error:float=absf(v-fresh[i])
        max_sdf_error=maxf(max_sdf_error,error)
        probe_pairs+=1
        fail_if(error>0.0001,"native_lattice_disagreement")

func audit_geometry(g:Dictionary,head:float,presented:float,entry:Dictionary)->Dictionary:
    var node:MeshInstance3D=entry.get("node")
    var active:bool=node!=null and node.mesh!=null
    var h:float=presented if active else head
    var exact:Dictionary=reference_layer._build(owner,reference_mesh,view,runtime.world,h)
    var ref_vertices:PackedVector3Array=vertices(reference_mesh)
    var actual:PackedVector3Array=vertices(node)
    var area:float=float(entry.get("area",0.0)) if active else 0.0
    var expected:float=float(exact.get("area",0.0))
    max_area_error=maxf(max_area_error,absf(area-expected))
    fail_if(absf(area-expected)>0.0001,"candidate_area_disagreement")
    fail_if(actual.size()!=ref_vertices.size(),"candidate_triangle_disagreement")
    if actual.size()==ref_vertices.size():
        for i in range(actual.size()):
            var error:float=Vector2(actual[i].x,actual[i].z).distance_to(Vector2(ref_vertices[i].x,ref_vertices[i].z))
            max_vertex_error=maxf(max_vertex_error,error)
            fail_if(error>0.0001,"candidate_contour_disagreement")
    var physical:Dictionary=reference_layer._build(owner,reference_mesh,view,runtime.world,head)
    var full_area:float=float(g.get("spacing_m",0.75))*float(g.get("spacing_m",0.75))*float(g.get("cells",[]).size())
    if expected>0.0 and expected<full_area-0.0001:
        mixed_planes+=1
    if active:
        coverage+=1
        max_head_error=maxf(max_head_error,absf(h-head))
        max_overshoot=maxf(max_overshoot,h-head)
        fail_if(absf(h-head)>0.020001 or h>head+0.000001,"head_contract")
    return {"ref_area_presented":expected,"ref_area_physical":physical.get("area",0.0),
        "full_footprint_area":full_area,"candidate_area":area,"candidate_visible":active,
        "reference_visible":ref_vertices.size()>0}

func measure(data:Dictionary,g:Dictionary,dt:float,update:bool,photo:bool=false)->void:
    var start_off:Dictionary=counter(off)
    var start_on:Dictionary=counter(on)
    var before:PackedByteArray=var_to_bytes(data)
    var head:float=float(data["basins"][0]["head_m"])
    var old_entry:Dictionary=on._meshes.get(owner,{})
    var old_proof:bool=not old_entry.get("proof",{}).is_empty()
    var old_full:bool=bool(old_entry.get("full",false))
    var old_key:Array=old_entry.get("shape_key",[]).duplicate(true)
    # Alternate order to mitigate CPU cache warm-up. No await between variants.
    if update:
        if rows.size()%2==0:
            off.update_snapshot(data,view,runtime.world,dt)
            on.update_snapshot(data,view,runtime.world,dt)
        else:
            on.update_snapshot(data,view,runtime.world,dt)
            off.update_snapshot(data,view,runtime.world,dt)
    else:
        on.advance_visual(dt)
    fail_if(before!=var_to_bytes(data),"snapshot_mutated")
    var off_report:Dictionary=off.get_report()["visual_g2fv"]
    var on_report:Dictionary=on.get_report()["visual_g2fv"]
    var a:Dictionary=off_report["active"].get(owner,{})
    var c:Dictionary=on_report["active"].get(owner,{})
    var entry:Dictionary=on._meshes.get(owner,{})
    var new_key:Array=entry.get("shape_key",[])
    var snaps:int=int(on_report["owners"].get(owner,{}).get("snaps",0))
    var presented:float=float(c.get("visual_head_m",head))
    var cause:="none"
    if snaps>last_snap_count:
        if not is_nan(last_present) and head<last_present:
            cause="descent_no_overshoot"
        elif old_key!=new_key:
            cause="identity_or_slab_change"
        elif entry.get("proof",{}).is_empty():
            cause="no_resident_proof"
        elif not bool(entry.get("full",false)):
            cause="partial_contour"
        elif not old_proof or not old_full:
            cause="new_full_proof"
        else:
            cause="lag_budget"
        causes[cause]=int(causes.get(cause,0))+snaps-last_snap_count
    if not bool(c.get("visible",false)) and bool(a.get("visible",false)):
        cause="candidate_hidden_baseline_visible"
    if stage=="native" and update and not is_nan(prior_head):
        if head>prior_head+0.000001:
            native_rises+=1
        elif head<prior_head-0.000001:
            native_descents+=1
    if update:
        prior_head=head
    last_present=presented if bool(c.get("visible",false)) else NAN
    last_snap_count=snaps
    last_key=new_key.duplicate(true)
    var end_off:Dictionary=counter(off)
    var end_on:Dictionary=counter(on)
    var cost:Dictionary={}
    for metric:String in ["cpu_us","probe_us","mesh_us","rebuilds","sdf","frames"]:
        cost[metric]={"off":int(end_off[metric])-int(start_off[metric]),
            "on":int(end_on[metric])-int(start_on[metric])}
    var geom:Dictionary=audit_geometry(g,head,presented,entry)
    if update:
        audit_lattice(entry,g,head)
    if bool(a.get("visible",false)) and bool(c.get("visible",false)):
        visible_pairs+=1
    var row:Dictionary={"index":rows.size(),"stage":stage,"update":update,
        "dt":dt,"owner":owner,"head":head,"native_head":native_head,
        "revision":data["revision"],"generation":g.get("surface_generation",-1),
        "knots":g.get("capacity_knots",-1),"snapshot_sha256":before.hex_encode().sha256_text(),
        "off":a,"on":c,"cost":cost,"coverage":geom,"cause":cause,
        "snap_count":snaps,"proof_full":entry.get("full",false),
        "proof_present":not entry.get("proof",{}).is_empty()}
    rows.append(row)
    if photo:
        await capture_pair(row)

func input_for(item:Dictionary,g:Dictionary,revision:int)->Dictionary:
    view.geometry={owner:g.duplicate(true)}
    return {"revision":revision,"basins":[item.duplicate(true)],"parcels":[],
        "ledger_exact":true}

func capture_native()->void:
    stage="native"
    for i in range(36):
        await process_frame
        var s:Dictionary=_snap()
        fail_if(not bool(s.get("ledger_exact",false)),"native_ledger")
        var item:Dictionary={}
        for b:Dictionary in s.get("basins",[]):
            if String(b["id"])==owner:
                item=b
                break
        if item.is_empty():
            break
        var g:Dictionary=runtime.session.rpl3_surface_cells(owner)
        if not bool(g.get("known",false)) or bool(g.get("truncated",false)) or g.get("cells",[]).is_empty():
            continue
        native_head=float(item["head_m"])
        var data:Dictionary=input_for(item,g,runtime.last_revision)
        if i==0:
            orient(g)
        await measure(data,g,1.0/60.0,true,i%12==0)

func controlled(item:Dictionary,g:Dictionary)->void:
    # Visual input only: freeze one captured footprint and Native ledger.
    # No claim that the substituted head is an attainable physical state.
    native_head=float(item["head_m"])
    var ledger_before:PackedByteArray=var_to_bytes(runtime.session.rpl2_snapshot())
    var heights:Array=[]
    var base_head:float=native_head
    for i in range(13):
        heights.append(base_head+0.005*i)
    for i in range(4):
        heights.append(base_head+0.06)
    for i in range(12):
        heights.append(base_head+0.06-0.005*(i+1))
    heights.append_array([base_head+0.12,base_head-0.08,base_head])
    stage="controlled_real_basin"
    var frozen_revision:int=runtime.last_revision
    orient(g)
    for i in range(heights.size()):
        var h:float=heights[i]
        var b:Dictionary=item.duplicate(true)
        var gg:Dictionary=g.duplicate(true)
        b["head_m"]=h
        gg["head_m"]=h
        var data:Dictionary=input_for(b,gg,frozen_revision)
        await measure(data,gg,1.0/60.0,true,i%4==0)
        for j in range(2):
            await measure(data,gg,1.0/60.0,false,false)
    fail_if(ledger_before!=var_to_bytes(runtime.session.rpl2_snapshot()),"frozen_native_snapshot_changed")

func finish_real(reason:String)->void:
    report["schema"]="g2fv-real-paired-v1"
    report["reason"]=reason
    report["status"]="PASS_COLLECTION" if issues.is_empty() and reason=="COMPLETE" else "FAIL_OR_INCOMPLETE"
    report["issues"]=issues
    report["rows"]=rows
    report["frames"]=frames
    report["counts"]={"coverage":coverage,"visible_pairs":visible_pairs,"mixed_planes":mixed_planes,
        "probe_pairs":probe_pairs,"native_rises":native_rises,"native_descents":native_descents,
        "unload":unload_proved,"reload":reload_proved,"edit":edit_proved,"actual_edit":actual_edit}
    report["max_sdf_error"]=max_sdf_error
    report["max_area_error_m2"]=max_area_error
    report["max_vertex_error_m"]=max_vertex_error
    report["max_head_error_m"]=max_head_error
    report["max_overshoot_m"]=max_overshoot
    report["snap_causes"]=causes
    report["metrics"]=measured
    if is_instance_valid(off):
        report["off_report"]=off.get_report()
        report["on_report"]=on.get_report()
    report["gpu"]=RenderingServer.get_video_adapter_name()
    report["human_acceptance"]="NOT_RUN"
    var file:=FileAccess.open(output.path_join("real.json"),FileAccess.WRITE)
    if file!=null:
        file.store_string(JSON.stringify(report,"  "))
        file.close()
    print("G2FV_REAL_RESULT ",JSON.stringify({"reason":reason,"status":report["status"],
        "issues":issues,"counts":report["counts"],"frames":frames.size(),"metrics":measured,
        "max_sdf_error":max_sdf_error,"max_area_error_m2":max_area_error,
        "max_vertex_error_m":max_vertex_error,"max_head_error_m":max_head_error,
        "max_overshoot_m":max_overshoot,"snap_causes":causes}))
    quit(0 if report["status"]=="PASS_COLLECTION" and file!=null else 1)

func _run()->void:
    output=OS.get_environment("G2FV_OUT")
    if output.is_empty() or DisplayServer.get_name()=="headless":
        finish_real("GPU_OR_OUTPUT_MISSING")
        return
    DisplayServer.window_set_size(Vector2i(960,540))
    root.size=Vector2i(960,540)
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        finish_real("RUNTIME_NOT_READY")
        return
    player=runtime.world.get_node("Player")
    controller=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    # Only the first real shoreline cut; no repeated 95-brush campaign.
    var edits:Array[Vector3]=[]
    for n in range(20):
        var x:float=108.0-float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    for n in range(13):
        var x:float=109.0+float(n)
        edits.append(Vector3(x,4.15-0.039*(x-90.0),27))
    edits.append_array([Vector3(90.8,3.55,27),Vector3(89.9,3.85,27),
        Vector3(89.0,4.30,27),Vector3(88.7,4.35,26.5)])
    for i in range(edits.size()):
        if not await _edit(edits[i],i):
            finish_real("EDIT_FAILED_"+str(i))
            return
        fail_if(not bool(_snap().get("ledger_exact",false)),"native_ledger")
    player.global_position=Vector3(107,18,35)
    var deadline:int=Time.get_ticks_msec()+25000
    var item:Dictionary={}
    while Time.get_ticks_msec()<deadline:
        var s:Dictionary=_snap()
        fail_if(not bool(s.get("ledger_exact",false)),"native_ledger")
        item=select_basin(s)
        if not item.is_empty():
            break
        await create_timer(0.15).timeout
    if item.is_empty():
        finish_real("NO_REAL_BASIN_OPPORTUNITY")
        return
    owner=String(item["id"])
    setup_layers()
    await capture_native()
    runtime.set_process(false)
    var frozen:Dictionary=runtime.session.rpl2_snapshot()
    item={}
    for b:Dictionary in frozen.get("basins",[]):
        if String(b["id"])==owner:
            item=b
            break
    var g:Dictionary=runtime.session.rpl3_surface_cells(owner)
    if item.is_empty() or not bool(g.get("known",false)) or bool(g.get("truncated",false)) or g.get("cells",[]).is_empty():
        finish_real("FROZEN_OWNER_UNAVAILABLE")
        return
    measured["native"]={"off":counter(off),"on":counter(on)}
    await controlled(item,g)
    measured["native_and_controlled"]={"off":counter(off),"on":counter(on)}
    # Remove test halo leases while Native is frozen; move actual VoxelViewer.
    # A fresh probe must witness loss; do not force an UNKNOWN return.
    stage="residency"
    var data:Dictionary=input_for(item,g,runtime.last_revision)
    var p:Vector3=point_for(g)
    var saved_player:Vector3=player.global_position
    runtime.g20_halo.set_active(false)
    player.global_position=Vector3(570,30,570)
    deadline=Time.get_ticks_msec()+10000
    while Time.get_ticks_msec()<deadline:
        await create_timer(0.15).timeout
        var val:PackedFloat32Array=runtime.session.rpl3_batch_probe(runtime.world,PackedVector3Array([p]))
        if val.size()==1 and not is_finite(val[0]):
            unload_proved=true
            break
    await measure(data,g,1.0/60.0,true,true)
    if unload_proved:
        var e:Dictionary=on._meshes.get(owner,{})
        fail_if(not e.get("proof",{}).is_empty(),"proof_survived_unload")
    player.global_position=saved_player
    deadline=Time.get_ticks_msec()+10000
    while Time.get_ticks_msec()<deadline:
        await create_timer(0.15).timeout
        var val:PackedFloat32Array=runtime.session.rpl3_batch_probe(runtime.world,PackedVector3Array([p]))
        if val.size()==1 and is_finite(val[0]):
            reload_proved=true
            break
    await measure(data,g,1.0/60.0,true,true)
    stage="edit"
    # Normal accepted brush, disposable world. Explicit visual invalidation
    # mirrors the coordinator hook for the two comparison layers.
    var edit_pos:Vector3=p+Vector3(0.8,0.0,0.0)
    if runtime.world.can_edit_sphere(edit_pos,1.5):
        var rev:int=runtime.last_revision
        var result:String=runtime.submit_brush(edit_pos,true,1.5)
        actual_edit=result=="accepted" and runtime.last_revision==rev+1
        if actual_edit:
            on.invalidate_visual_geometry()
            on.advance_visual(1.0/60.0)
            var e:Dictionary=on._meshes.get(owner,{})
            var n:MeshInstance3D=e.get("node")
            edit_proved=n!=null and n.mesh==null and not on._v_targets.has(owner)
            fail_if(not edit_proved,"stale_geometry_after_edit")
            report["edit_invalidation"]={"before":rev,"after":runtime.last_revision,"result":result,
                "cleared":edit_proved}
            # Record actual dirty/missing state immediately; don't reuse old input.
            var next:Dictionary=runtime.session.rpl2_snapshot()
            var new_g:Dictionary=runtime.session.rpl3_surface_cells(owner)
            for nb:Dictionary in next.get("basins",[]):
                if String(nb["id"])==owner:
                    native_head=float(nb["head_m"])
                    await measure(input_for(nb,new_g,runtime.last_revision),new_g,1.0/60.0,true,true)
                    break
    measured["final"]={"off":counter(off),"on":counter(on)}
    fail_if(coverage<10 or probe_pairs<8 or frames.size()<4,"insufficient_real_coverage")
    finish_real("COMPLETE")
