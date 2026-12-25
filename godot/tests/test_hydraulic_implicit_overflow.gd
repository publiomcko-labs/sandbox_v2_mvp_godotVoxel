extends SceneTree
const LAUNCH := preload("res://scripts/hydraulics/hydraulic_overflow_launch.gd")

class SourceFootprint extends RefCounted:
    func water_covers(_revision: int,_generation: int,p: Vector3) -> bool:
        return p.x<=-19.65 and p.z<=14.0

func _initialize() -> void:
    var crest:=Vector3(-19.5,-2.438462,13.0)
    var down:=Vector3(-18.0,-2.692308,14.5)
    var mouth:={"position":crest,"approach":Vector3(-22,-2.609375,13),"downstream":down,"launch_direction":Vector3(0,-0.02872,0.5),"launch_path":PackedVector3Array([crest,Vector3(-19.5,-2.46718,13.5),Vector3(-19,-2.48,14),down])}
    var plans:=LAUNCH.plans(mouth)
    if plans.size()!=3:
        quit(1)
        return
    var plan: Dictionary=plans[0]
    var start: Vector3=plan.start
    var dir: Vector3=plan.direction
    var model:=SourceFootprint.new()
    var rest:=Vector3(-20.00671,-2.394671,13.23736)
    var failed:=LAUNCH.departure(plan,PackedVector3Array([start,Vector3(-19.45,-2.40,13.15),rest]),rest,model,0,5393)
    var arrived:=Vector3(-17.9,-2.8,14.8)
    var good_trace:=PackedVector3Array([start,Vector3(-19.1,-2.4,13.4),down,arrived])
    var passed:=LAUNCH.departure(plan,good_trace,arrived,model,0,5393)
    var recross:=LAUNCH.departure(plan,PackedVector3Array([start,down,rest]),rest,model,0,5393)
    var near:=Vector3(-19.4,-2.4,13.1)
    var stalled:=LAUNCH.departure(plan,PackedVector3Array([start,near]),near,model,0,5393)
    var invalid:=LAUNCH.departure(plan,good_trace,rest,model,0,5393)
    var upstream:=mouth.duplicate(true)
    upstream.upstream_contact=true
    var before:={"status":"EXPERIMENTAL","full":true,"conserved":true,"authorized":false,"certified":false,"transfer_authorized":false,"pending_ml":0,"transit_ml":0,"tick":1603,"total_ml":129259842,"input_ml":129259842,"link_count":1,"source_identity":1,"source_group":1,"merge_count":0,"basins":[{"stock_ml":44610210},{"stock_ml":84649632}]}
    var unchanged:=LAUNCH.same_full_stock(before,before.duplicate(true))
    var changed:=before.duplicate(true)
    changed.basins[0].stock_ml+=1
    changed.basins[1].stock_ml-=1
    var stock_rejected:=not LAUNCH.same_full_stock(before,changed)
    changed=before.duplicate(true)
    changed.source_group=3
    var identity_rejected:=not LAUNCH.same_full_stock(before,changed)
    var ok: bool=unchanged and stock_rejected and identity_rejected and dir.x>0.6 and dir.z>0.6 and is_equal_approx(dir.y,0.0) and is_equal_approx(float(plan.speed),2.4) and is_equal_approx(float(plans[-1].speed),3.5) and start.is_equal_approx(crest+Vector3.UP*0.12) and not failed.ok and passed.ok and not recross.ok and recross.crossed and not stalled.ok and not invalid.ok and LAUNCH.plans(upstream).is_empty()
    print("HYD OVERFLOW FOCAL ", "PASS" if ok else "FAIL", " direction=",dir," speed=",plan.speed," original_return=",failed.reason," crossed=",passed.ok," recross_rejected=",not recross.ok," stalled_rejected=",not stalled.ok," stock_guard=",unchanged and stock_rejected and identity_rejected)
    quit(0 if ok else 1)
