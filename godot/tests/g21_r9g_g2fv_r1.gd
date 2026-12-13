extends SceneTree
const Layer=preload("res://scripts/rpl2_diagnostic_layer.gd")

class FakeTool extends RefCounted:
    var resident:=true
    func is_area_editable(_roi:AABB)->bool:
        return resident

class FakeTerrain extends Node:
    var tool:=FakeTool.new()
    func get_voxel_tool()->Object:
        return tool

class FakeWorld extends Node:
    func is_voxel_ready()->bool:
        return true

class Fixture extends RefCounted:
    var g:Dictionary={}
    var mode:="flat"
    var unknown:=false
    func rpl3_surface_cells(_id:String)->Dictionary:
        return g.duplicate(true)
    func rpl3_batch_probe(_world:Node,points:PackedVector3Array)->PackedFloat32Array:
        var values:=PackedFloat32Array()
        for p:Vector3 in points:
            var value:float=1.0
            if mode=="slope":
                value=1.4-0.55*p.x+0.4*p.y
            elif mode=="cavity":
                value=absf(p.x-2.0)-0.8+0.2*p.y
            if unknown and p.x>=2.0:
                value=NAN
            values.append(value)
        return values

var failures:Array=[]
var checks:=0
var max_area_error:=0.0
var max_head_error:=0.0
var max_overshoot:=0.0
var world:=FakeWorld.new()
var terrain:=FakeTerrain.new()
var fixture:=Fixture.new()
var off:Node3D
var on:Node3D
var ref_layer:Node3D
var reference:=MeshInstance3D.new()
var cells:Array=[]
var generation:=1
var revision:=1
var knots:=4
var owner:="basin:1"
var coverage_samples:=0
var flat_results:Dictionary={}
var phases:Array=[]

func _initialize()->void:
    call_deferred("_run")

func check(ok:bool,message:String)->void:
    checks+=1
    if not ok:
        failures.append(message)

func snapshot(head:float,dirty:bool=false,removed:bool=false)->Dictionary:
    fixture.g={"known":not dirty,"truncated":false,"owner":owner,"head_m":head,
        "revision":revision,"surface_generation":generation,"capacity_knots":knots,
        "spacing_m":1.0,"g20_adaptive":true,"cells":cells.duplicate()}
    var basins:Array=[] if removed else [{"id":owner,"head_m":head,"revision":revision,
        "surface_generation":generation,"g20_capacity_knots":knots,"g20_adaptive":true,
        "geometry_dirty":dirty,"litres":1234}]
    return {"revision":revision,"basins":basins,"parcels":[],"ledger_exact":true}

func observe(head:float,dirty:bool=false,removed:bool=false)->void:
    var report:Dictionary=on.get_report()
    var active:Dictionary=report["visual_g2fv"]["active"]
    if removed:
        check(active.is_empty(),"removed owner retained")
        return
    var result:Dictionary=active.get(owner,{})
    if dirty:
        check(not bool(result.get("visible",false)),"dirty owner visible")
        return
    var visual:float=float(result.get("visual_head_m",head))
    if not bool(result.get("visible",false)):
        visual=head
    var exact:Dictionary=ref_layer._build(owner,reference,fixture,world,visual)
    var area_error:float=absf(float(exact.get("area",0.0))-float(result.get("area_m2",0.0)))
    max_area_error=maxf(max_area_error,area_error)
    check(area_error<=0.0001,"coverage area mismatch")
    check(int(exact.get("triangles",0))==int(result.get("triangles",0)),"triangle count mismatch")
    check((reference.mesh!=null)==bool(result.get("visible",false)),"visibility mismatch")
    if reference.mesh!=null and bool(result.get("visible",false)):
        var rendered:MeshInstance3D=on._meshes[owner]["node"]
        var va:PackedVector3Array=rendered.mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX]
        var vb:PackedVector3Array=reference.mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX]
        check(va.size()==vb.size(),"vertex count mismatch")
        if va.size()==vb.size():
            for i in range(va.size()):
                check(Vector2(va[i].x,va[i].z).distance_to(Vector2(vb[i].x,vb[i].z))<=0.0001,"contour vertex mismatch")
        max_head_error=maxf(max_head_error,absf(visual-head))
        max_overshoot=maxf(max_overshoot,visual-head)
        check(absf(visual-head)<=0.020001 and visual<=head+0.000001,"head bound or overshoot")
    coverage_samples+=1

func feed(head:float,dirty:bool=false,removed:bool=false)->void:
    var data:Dictionary=snapshot(head,dirty,removed)
    var before:PackedByteArray=var_to_bytes(data)
    off.update_snapshot(data,fixture,world,1.0/60.0)
    on.update_snapshot(data,fixture,world,1.0/60.0)
    check(before==var_to_bytes(data),"snapshot mutated")
    observe(head,dirty,removed)
    for i in range(2):
        on.advance_visual(1.0/60.0)
        observe(head,dirty,removed)

func metrics(n:Node3D)->Dictionary:
    var p:Dictionary=n.get_report()
    var v:Dictionary=p["visual_g2fv"]
    return {"rebuilds":p["surface_rebuilds"],"sdf":p["surface_sdf_queries"],
        "cpu_us":v["cpu_update_us"],"probe_us":v["probe_us"],"mesh_us":v["mesh_submit_us"],
        "frames":v["frames"],"max_frame_us":v["max_frame_us"]}

func _run()->void:
    terrain.name="Terrain"
    world.add_child(terrain)
    root.add_child(world)
    off=Layer.new()
    on=Layer.new()
    ref_layer=Layer.new()
    root.add_child(off)
    root.add_child(on)
    root.add_child(ref_layer)
    ref_layer.add_child(reference)
    off.configure(null,false)
    on.configure(null,true)
    ref_layer.configure()
    for z in range(4):
        for x in range(4):
            cells.append(Vector2(x+0.5,z+0.5))
    # Deterministic 20 Hz snapshots, candidate 60 Hz presentation.
    for i in range(60):
        feed(0.15+0.006*i)
    for i in range(12):
        feed(0.504)
    flat_results={"off":metrics(off),"on":metrics(on)}
    check(int(flat_results["on"]["rebuilds"])<int(flat_results["off"]["rebuilds"]),"flat rebuild gain absent")
    check(int(flat_results["on"]["sdf"])<int(flat_results["off"]["sdf"]),"flat SDF gain absent")
    var flat_owner:Dictionary=on.get_report()["visual_g2fv"]["owners"][owner]
    check(float(flat_owner["max_continuous_delta_m"])<=0.004001,"continuous frame limit")
    check(int(flat_owner["snaps"])==0,"ordinary flat rise snapped")
    check(float(flat_owner["max_error_m"])>0.0001,"no temporal interpolation exercised")
    check(absf(float(on.get_report()["visual_g2fv"]["active"][owner]["visual_head_m"])-0.504)<=0.000001,"pause did not converge")
    phases.append("flat rise/pause")
    feed(0.95)
    feed(0.10)
    feed(1.05)
    phases.append("rapid rise/descent/slab crossing")
    fixture.mode="slope"
    revision+=1
    generation+=1
    on.invalidate_visual_geometry()
    check(on._meshes[owner]["node"].mesh==null,"edit did not clear synchronously")
    on.advance_visual(1.0/60.0)
    check(on._meshes[owner]["node"].mesh==null,"stale snapshot resurrected edited mesh")
    for i in range(18):
        feed(0.10+0.02*i)
    phases.append("inclined wall")
    fixture.mode="cavity"
    revision+=1
    generation+=1
    on.invalidate_visual_geometry()
    for i in range(12):
        feed(0.15+0.025*i)
    phases.append("cavity")
    cells.append(Vector2(4.5,1.5))
    generation+=1
    knots+=1
    feed(0.45)
    cells.pop_back()
    generation+=1
    feed(0.42)
    phases.append("footprint expansion/retraction")
    terrain.tool.resident=false
    fixture.unknown=true
    on.advance_visual(1.0/60.0)
    observe(0.42)
    feed(0.43)
    terrain.tool.resident=true
    fixture.unknown=false
    feed(0.44)
    phases.append("residency loss/UNKNOWN/recovery")
    feed(0.44,true)
    generation+=1
    feed(0.44)
    feed(0.44,false,true)
    owner="basin:2"
    feed(0.44)
    phases.append("dirty/removal/recreation")
    var r1:Dictionary=on.get_report()["visual_g2fv"]
    check(int(r1["r1_idle_hits"])>0,"stationary fast path not exercised")
    check(int(r1["r1_stable_cells"])>0,"local stable cells not exercised")
    check(int(r1["r1_dynamic_cells"])>0,"local dynamic cells not exercised")
    var final_off:Dictionary=metrics(off)
    var final_on:Dictionary=metrics(on)
    check(int(final_on["rebuilds"])<int(final_off["rebuilds"]),"overall rebuild gain absent")
    check(int(final_on["sdf"])<int(final_off["sdf"]),"overall SDF gain absent")
    var result:Dictionary={"schema":"g2fv-identical-snapshot-v1","checks":checks,
        "failures":failures,"phases":phases,"flat":flat_results,"off":final_off,"on":final_on,
        "max_area_error_m2":max_area_error,"max_head_error_m":max_head_error,
        "max_overshoot_m":max_overshoot,"coverage_samples":coverage_samples,
        "visual_report":on.get_report(),"physical_simulation":"NOT_RUN",
        "pixel_qualification":"NOT_RUN","cpu_gain_observed":int(final_on["cpu_us"])<int(final_off["cpu_us"])}
    var file:=FileAccess.open(OS.get_environment("G2FV_JSON"),FileAccess.WRITE)
    if file==null:
        push_error("G2FV report path unavailable")
        quit(2)
        return
    file.store_string(JSON.stringify(result,"  "))
    file.close()
    print("G2FV_RESULT ",JSON.stringify(result))
    print("G2FV_SNAPSHOT_PASS" if failures.is_empty() else "G2FV_SNAPSHOT_FAIL")
    quit(0 if failures.is_empty() else 1)
