extends SceneTree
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
    var scout := CharacterBody3D.new()
    var scout_shape := CollisionShape3D.new()
    var sphere := SphereShape3D.new()
    sphere.radius = 0.025
    scout_shape.shape = sphere
    scout.add_child(scout_shape)
    scout.collision_layer = 0
    scout.collision_mask = 1
    scout.position = Vector3(0,0.02,0)
    root.add_child(scout)
    await physics_frame
    await physics_frame
    if not scout.has_method("geo7_trace_motion_raw"):
        print("DOM8C RAW ENGINE FOCAL FAIL missing API")
        quit(1)
        return
    var frame := Engine.get_physics_frames()
    var start := scout.global_position
    var motion := Vector3(0.001,0,0)
    var preview: Dictionary = scout.call("geo7_trace_motion_raw",motion,true)
    var preview_ok := ORDER.valid(preview,scout.get_rid(),frame,true,start,motion)
    var actual: Dictionary = scout.call("geo7_trace_motion_raw",motion,false) if preview_ok else {}
    var records := [[Vector3i.ZERO,1,1,floor_body.get_rid(),box.get_rid(),"SHAPE",frame-1,frame]]
    var ok := preview_ok and scout.global_position.distance_to(start)>0.0 and ORDER.valid(actual,scout.get_rid(),frame,false,start,motion)
    ok = ok and actual.get("raw_mode",false) and preview.get("raw_mode",false) and actual.raw_travel==actual.adjusted_travel and actual.actual_end.y>start.y and ORDER.same(preview,actual) and ORDER.owned(actual,records) and actual.recovery_points.size()>1 and actual.corrections.size()>0
    print("DOM8C RAW ENGINE WITNESS preview=",preview," actual=",actual)
    print("DOM8C RAW ENGINE FOCAL ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
