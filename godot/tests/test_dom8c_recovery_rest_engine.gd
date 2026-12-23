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
    var scout = BACKEND.new()
    scout.skin_proxy = true
    scout.recovery_rest_mode = true
    scout.ordered_motion = true
    scout.raw_ordered_motion = true
    root.add_child(scout)
    scout.setup(world,Vector3(0,0.028,0),Vector3.ZERO)
    await physics_frame
    await physics_frame
    # Actual mild overlap recovered by Godot. Subsequent short downward
    # request does not need to collide if the recovery has already lifted
    # the proxy. The producer's owned receipt is the source of contact.
    var frame := Engine.get_physics_frames()
    var motion := Vector3(0.0001,-0.0001,0)
    var start: Vector3 = scout.global_position
    var preview: Dictionary = scout.call("geo7_trace_motion_raw",motion,true)
    var actual: Dictionary = scout.call("geo7_trace_motion_raw",motion,false) if ORDER.valid(preview,scout.get_rid(),frame,true,start,motion) else {}
    var records := [[Vector3i.ZERO,1,1,floor_body.get_rid(),box.get_rid(),"SHAPE",frame-1,frame]]
    var valid: bool = ORDER.valid(actual,scout.get_rid(),frame,false,start,motion)
    var support: Dictionary = GUARD.recovery_contact(actual,records,0.032) if valid else {}
    var ok: bool = valid and ORDER.same(preview,actual) and ORDER.owned(actual,records) and not actual.get("hit",true)
    ok = ok and support.get("status")=="OBSERVED" and support.get("rid")==floor_body.get_rid() and not support.get("authorized",true) and not support.get("certified",true)
    ok = ok and GUARD.recovery_contact(preview,records,0.032).is_empty() and GUARD.recovery_contact(actual,[],0.032).is_empty() and GUARD.recovery_contact(actual,records,0.001).is_empty()
    print("DOM8C RECOVERY REST ENGINE actual=",actual," support=",support)
    # Deterministic unit-style controls for the unchanged rest criteria,
    # using this actual verified contact as a test input; no terrain or
    # hydraulic certificate is claimed by this stationary window focal.
    if not support.is_empty():
        for i in range(24):
            scout.motion_velocity = Vector3(0.01,-0.05,0)
            var segment := {"from":Vector3(0,0.03,0),"to":Vector3(0.0001,0.03,0),"supported":false,"hit":false,"terrain_hit":true}
            scout.finalize_verified_motion(segment,support if i%2==0 else {},1.0/120.0,0.2)
            ok = ok and segment.rest==(i==23)
            if i%2==0:
                ok = ok and segment.has("recovery_support") and absf(scout.motion_velocity.y)<0.000001
        # Old contacts cannot keep a new unsupported stationary window valid.
        var no_support := {}
        for i in range(24):
            no_support = {"from":Vector3(0,0.03,0),"to":Vector3(0,0.03,0),"supported":false,"hit":false,"terrain_hit":true}
            scout.motion_velocity = Vector3.ZERO
            scout.finalize_verified_motion(no_support,{},1.0/120.0,0.2)
        ok = ok and not no_support.rest and no_support.rest_window_support==0
        var moved := {"from":Vector3.ZERO,"to":Vector3(0.002,0,0),"supported":true,"hit":true,"terrain_hit":true}
        scout.finalize_verified_motion(moved,{},1.0/120.0,0.2)
        ok = ok and not moved.rest and moved.rest_window_steps==0
    print("DOM8C RECOVERY REST ENGINE FOCAL ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
