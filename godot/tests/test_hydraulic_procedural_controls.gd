extends SceneTree
const REQUEST := preload("res://scripts/hydraulics/hydraulic_procedural_request.gd")
const VISUAL := preload("res://scripts/hydraulics/hydraulic_preview_visual.gd")

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, name: String) -> bool:
    print("HYD PROC FOCAL ",name," ","PASS" if ok else "FAIL")
    return ok

func _run() -> void:
    var a:=REQUEST.request_for_seed(Vector3i(-17,31,49),43,2,3,true)
    var b:=REQUEST.request_for_seed(Vector3i(15,63,17),75,2,3,false)
    var ok:=_check(a.lo==Vector3i(-2,1,3) and a.hi==Vector3i(-2,2,3) and a.source_lo==Vector3i(-4,-1,1) and a.ceiling==43,"SIGNED_BOUNDS")
    ok=_check(b.lo-a.lo==Vector3i(2,2,-2) and b.allowed_hi-a.allowed_hi==Vector3i(2,2,-2) and b.procedural_mouth and not a.procedural_mouth and a.procedural_source_only and not b.has("exit_cell"),"NO_FIXED_MOUTH") and ok
    ok=_check(REQUEST.request_for_seed(Vector3i.ZERO,0,1,3,true).is_empty() and REQUEST.request_for_seed(Vector3i.ZERO,16,4,3,true).is_empty(),"BOUNDS_REJECT") and ok
    var v:=VISUAL.new()
    root.add_child(v)
    var p:={"status":"OBSERVED_PROFILE","authorized":false,"certified":false,"revision":7,"generation":2,"capacity_ml":2000000,"floor_ticks":0,"ceiling_ticks":32,"cells":PackedInt32Array([0,0,0,16,0,16,0,16])}
    var r:={"status":"INCONCLUSIVE","authorized":false,"certified":false,"transfer_authorized":false,"proof_retired":true,"revision":7,"generation":2,"source":{"profile":p,"capacity_ml":2000000,"seed":Vector3i(8,8,8)}}
    ok=_check(v.configure(r,true),"SOURCE_PROFILE") and ok
    var s:={"status":"EXPERIMENTAL","source_only":true,"authorized":false,"certified":false,"transfer_authorized":false,"conserved":true,"source_capacity_ml":2000000,"source_height_m":0.05,"source_ml":50000,"destination_capacity_ml":0,"destination_ml":0,"transit_ml":0,"q_effective_ul_s":0}
    ok=_check(v.sync(s,[]) and v.diagnostics().source_quads==1 and v.diagnostics().destination_quads==0 and v.diagnostics().route_points==0,"SOURCE_ONLY_SURFACE") and ok
    ok=_check(not v.sync(s,[{"volume_ml":1}]) and not v.visible,"NO_FABRICATED_PACKET") and ok
    s.status="FROZEN"
    ok=_check(not v.sync(s,[]) and not v.visible,"FROZEN_HIDDEN") and ok
    print("HYD PROC CONTROLS ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
