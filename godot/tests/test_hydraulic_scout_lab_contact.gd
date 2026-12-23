extends SceneTree
const BACKEND = preload("res://scripts/scout_native_backend.gd")
const ORDER = preload("res://scripts/hydraulics/scout_ordered_motion.gd")

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var floor_body := StaticBody3D.new()
    var floor_shape := CollisionShape3D.new()
    var box := BoxShape3D.new()
    box.size=Vector3(4,1,4)
    floor_shape.shape=box
    floor_body.add_child(floor_shape)
    floor_body.position=Vector3(0,-0.5,0)
    root.add_child(floor_body)
    var world := Node3D.new()
    root.add_child(world)
    var physical=BACKEND.new()
    var old=BACKEND.new()
    var lab=BACKEND.new()
    old.skin_proxy=true
    lab.skin_proxy=true
    lab.lab_seed_proxy=true
    var heights: Array[float]=[]
    var radii: Array[float]=[]
    var scouts: Array=[physical,old,lab]
    var expected: Array[float]=[0.025,0.030,0.050]
    var ok:=true
    for i in range(scouts.size()):
        var scout: CharacterBody3D=scouts[i]
        root.add_child(scout)
        scout.ordered_motion=true
        scout.raw_ordered_motion=true
        scout.setup(world,Vector3(-0.3+0.3*i,0.09,0),Vector3.ZERO)
        var radius: float=scout.collision_proxy_radius()
        radii.append(radius)
        ok=ok and scout.collision_proxy_current() and absf(radius-expected[i])<0.000001
    ok=ok and absf(lab.motion_coverage_pad()-0.052)<0.000001 and absf(old.motion_coverage_pad()-0.032)<0.000001
    # A lab flag alone must not enable a different physical collider.
    var disabled=BACKEND.new()
    disabled.lab_seed_proxy=true
    ok=ok and absf(disabled.collision_proxy_radius()-0.025)<0.000001
    disabled.free()
    await physics_frame
    await physics_frame
    var motion:=Vector3(0,-0.085,0)
    for scout in scouts:
        var start: Vector3=scout.global_position
        var frame:=Engine.get_physics_frames()
        var preview: Dictionary=scout.call("geo7_trace_motion_raw",motion,true)
        var actual: Dictionary=scout.call("geo7_trace_motion_raw",motion,false) if ORDER.valid(preview,scout.get_rid(),frame,true,start,motion) else {}
        var records: Array=[[Vector3i.ZERO,1,1,floor_body.get_rid(),box.get_rid(),"SHAPE",frame-1,frame]]
        var valid: bool=ORDER.valid(actual,scout.get_rid(),frame,false,start,motion)
        ok=ok and valid and ORDER.same(preview,actual) and ORDER.owned(actual,records) and actual.get("hit",false) and actual.get("collider_rid")==floor_body.get_rid() and actual.get("normal",Vector3.ZERO).y>0.99 and scout.collision_proxy_current()
        heights.append(scout.global_position.y)
    ok=ok and heights[2]-heights[1]>0.015 and heights[2]>0.045
    print("HYD LAB CONTACT ENGINE radii=",radii," heights=",heights)
    print("HYD LAB CONTACT ENGINE FOCAL PASS" if ok else "HYD LAB CONTACT ENGINE FOCAL FAIL")
    quit(0 if ok else 1)
