extends SceneTree
const BACKEND = preload("res://scripts/scout_native_backend.gd")
const GUARD = preload("res://scripts/hydraulics/scout_collider_swept_guard.gd")
const ORDER = preload("res://scripts/hydraulics/scout_ordered_motion.gd")

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var floor_body := StaticBody3D.new()
    var floor_shape := CollisionShape3D.new()
    var box := BoxShape3D.new()
    box.size = Vector3(4,1,4)
    floor_shape.shape = box
    floor_body.add_child(floor_shape)
    floor_body.position = Vector3(0,-0.5,0)
    root.add_child(floor_body)
    var world := Node3D.new()
    root.add_child(world)
    var old = BACKEND.new()
    var skin = BACKEND.new()
    skin.skin_proxy = true
    for scout in [old,skin]:
        root.add_child(scout)
        scout.ordered_motion = true
        scout.raw_ordered_motion = true
        scout.setup(world,Vector3(-0.2 if scout==old else 0.2,0.08,0),Vector3.ZERO)
    await physics_frame
    await physics_frame
    var motion := Vector3(0,-0.07,0)
    var ok: bool = old.collision_proxy_current() and skin.collision_proxy_current() and absf(old.collision_proxy_radius()-0.025)<0.000001 and absf(skin.collision_proxy_radius()-0.030)<0.000001
    var heights: Array[float] = []
    for scout in [old,skin]:
        var start: Vector3 = scout.global_position
        var frame := Engine.get_physics_frames()
        var preview: Dictionary = scout.call("geo7_trace_motion_raw",motion,true)
        var actual: Dictionary = scout.call("geo7_trace_motion_raw",motion,false) if ORDER.valid(preview,scout.get_rid(),frame,true,start,motion) else {}
        var valid: bool = ORDER.valid(actual,scout.get_rid(),frame,false,start,motion)
        var records := [[Vector3i.ZERO,1,1,floor_body.get_rid(),box.get_rid(),"SHAPE",frame-1,frame]]
        ok = ok and valid and ORDER.same(preview,actual) and ORDER.owned(actual,records) and actual.get("hit",false) and actual.get("collider_rid")==floor_body.get_rid() and actual.get("normal",Vector3.ZERO).y>0.99 and scout.collision_proxy_current()
        heights.append(scout.global_position.y)
    ok = ok and heights[1]-heights[0]>0.004 and heights[1]>0.026 and absf(skin.motion_coverage_pad()-0.032)<0.000001
    # Negative controls: no normal cannot invent side motion. A genuine
    # upward contact normal permits a conservative outward tangent only.
    var n := Vector3(0.25,1,0).normalized()
    var base := Vector3(0,-0.04,0)
    var candidate := GUARD.skin_retry_motion(base,base,n,1)
    ok = ok and candidate.x>0 and candidate.dot(n)>0 and GUARD.skin_retry_motion(base,base,Vector3.ZERO,1)==base*0.5 and GUARD.skin_retry_motion(base,base,-n,1)==base*0.5 and GUARD.skin_retry_motion(base,base,n,3)==base*0.5
    print("DOM8C SKIN PROXY ENGINE heights=",heights," tangent=",candidate)
    print("DOM8C SKIN PROXY ENGINE FOCAL ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
