extends SceneTree
# Synthetic focal only; the actual demo never uses these cells/points.
const VISUAL := preload("res://scripts/hydraulics/hydraulic_preview_visual.gd")

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, name: String) -> bool:
    print("HYD VISUAL FOCAL ",name," ","PASS" if ok else "FAIL")
    return ok

func _run() -> void:
    var v:=VISUAL.new()
    root.add_child(v)
    var a:={"status":"OBSERVED_PROFILE","authorized":false,"certified":false,"revision":0,"generation":1,"capacity_ml":2000000,"floor_ticks":0,"ceiling_ticks":32,"cells":PackedInt32Array([0,0,0,16,0,16,0,16])}
    var b:={"status":"OBSERVED_PROFILE","authorized":false,"certified":false,"revision":0,"generation":1,"capacity_ml":1000000,"floor_ticks":-16,"ceiling_ticks":0,"cells":PackedInt32Array([32,-16,0,16])}
    var trace:=PackedVector3Array()
    for i in range(25):
        trace.append(Vector3(float(i)/12.0,2.0-float(i)/12.0,0.5))
    var receipt:={"status":"PROVISIONAL","authorized":false,"certified":false,"transfer_authorized":false,"revision":0,"generation":1,
        "source":{"profile":a,"capacity_ml":2000000,"seed":Vector3i(8,8,8)},
        "destination":{"profile":b,"capacity_ml":1000000,"kind":"NATURAL_REST","position":trace[-1]},
        "mouth":{"tile":{"status":"CANDIDATE","authorized":false,"face":Vector3i(8,32,8),"axis":1,"direction":1}},
        "route":{"physical_clear":true,"trace":trace,"strict_prefix":trace.slice(0,5),"steps":24}}
    var ok:=_check(v.configure(receipt),"BIND")
    var s:={"status":"EXPERIMENTAL","authorized":false,"certified":false,"transfer_authorized":false,"conserved":true,"source_capacity_ml":2000000,"destination_capacity_ml":1000000,"source_ml":0,"destination_ml":0,"source_height_m":0.0,"destination_height_m":-1.0,"travel_ticks":2,"tick":0,"transit_ml":0}
    ok=_check(v.sync(s,[]) and v.diagnostics().source_quads==0 and v.diagnostics().destination_quads==0,"DRY") and ok
    s.source_ml=1000000
    s.source_height_m=1.0
    ok=_check(v.sync(s,[]) and v.diagnostics().source_quads==1,"EXACT_FACE_NO_DUPLICATE") and ok
    if v._source_water.mesh!=null:
        var arrays: Array=v._source_water.mesh.surface_get_arrays(0)
        var vertices: PackedVector3Array=arrays[Mesh.ARRAY_VERTEX]
        for p in vertices:
            ok=_check(p.y==1.0 and p.x>=0.0 and p.x<=1.0 and p.z>=0.0 and p.z<=1.0,"FREE_CELL_VERTEX") and ok
    s.tick=1
    s.source_ml=2000000
    s.source_height_m=2.0
    s.transit_ml=1000
    var packets: Array=[{"departure_tick":1,"due_tick":3,"volume_ml":1000}]
    ok=_check(v.sync(s,packets) and v.diagnostics().packets==1 and v.diagnostics().packet_ml==1000 and v.packet_position(2,1)==trace[12],"ACTUAL_TRACE_INDEX") and ok
    s.tick=2
    ok=_check(not v.sync(s,[]) and not v.visible,"REJECT_MISSING_PACKET") and ok
    s.tick=3
    s.transit_ml=0
    s.destination_ml=1000
    s.destination_height_m=-0.999
    ok=_check(v.sync(s,[]) and v.visible and v.diagnostics().destination_quads==1 and v.diagnostics().packets==0,"RECEIVER_SURFACE") and ok
    s.status="FROZEN"
    ok=_check(not v.sync(s,[]) and not v.visible and v.diagnostics().packets==0,"FROZEN_HIDDEN") and ok
    print("HYD VISUAL CONTROLS ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
