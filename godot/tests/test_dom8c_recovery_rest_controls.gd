extends SceneTree
# Portable synthetic receipt controls. No custom solver or terrain evidence.
const BACKEND = preload("res://scripts/scout_native_backend.gd")
const GUARD = preload("res://scripts/hydraulics/scout_collider_swept_guard.gd")
const ORDER = preload("res://scripts/hydraulics/scout_ordered_motion.gd")

func _initialize() -> void:
    call_deferred("_run")

func _receipt(body: RID, floor_rid: RID, frame: int, motion: Vector3) -> Dictionary:
    var start := Vector3(0,0.028,0)
    var delta := Vector3(0,0.0035,0)
    var recovered := start+delta
    var end := recovered+motion
    return {"status":"OBSERVED","authorized":false,"certified":false,"body":body,"physics_frame":frame,"test_only":false,"raw_mode":true,"start":start,"motion":motion,"recovery_points":PackedVector3Array([start,recovered]),"corrections":[[0,floor_rid,0,Vector3(0,-0.004,0),Vector3.ZERO,delta,delta]],"solver_safe_end":end,"solver_unsafe_end":end,"solver_safe":1.0,"solver_unsafe":1.0,"raw_travel":end-start,"returned_safe":1.0,"returned_unsafe":1.0,"adjusted_travel":end-start,"actual_end":end,"hit":false,"collider_rid":RID(),"collider_shape":-1,"collider_id":0,"contact":Vector3.ZERO,"normal":Vector3.ZERO}

func _run() -> void:
    var floor_body := StaticBody3D.new()
    var floor_shape := CollisionShape3D.new()
    var box := BoxShape3D.new()
    floor_shape.shape = box
    floor_body.add_child(floor_shape)
    root.add_child(floor_body)
    var scout = BACKEND.new()
    root.add_child(scout)
    await physics_frame
    var frame := Engine.get_physics_frames()
    var r := _receipt(scout.get_rid(),floor_body.get_rid(),frame,Vector3(0.0001,-0.0001,0))
    var records := [[Vector3i.ZERO,1,1,floor_body.get_rid(),box.get_rid(),"SHAPE",frame-1,frame]]
    var support := GUARD.recovery_contact(r,records,0.032)
    var ok: bool = ORDER.valid(r,scout.get_rid(),frame,false,r.start,r.motion) and support.get("status")=="OBSERVED"
    ok = ok and not support.get("authorized",true) and not support.get("certified",true) and support.normal==Vector3.UP
    ok = ok and GUARD.recovery_contact(r,[],0.032).is_empty() and GUARD.recovery_contact(r,records,0.001).is_empty()
    var preview := r.duplicate(true)
    preview.test_only = true
    ok = ok and GUARD.recovery_contact(preview,records,0.032).is_empty()
    ok = ok and GUARD.recovery_contact(_receipt(scout.get_rid(),floor_body.get_rid(),frame-1,r.motion),records,0.032).is_empty()
    ok = ok and GUARD.recovery_contact(_receipt(scout.get_rid(),floor_body.get_rid(),frame,Vector3(0,0.0001,0)),records,0.032).is_empty()
    ok = ok and GUARD.ordered_step_fits(8190,1) and not GUARD.ordered_step_fits(8191,1) and GUARD.ordered_step_fits(8186,5) and not GUARD.ordered_step_fits(8187,5) and not GUARD.ordered_step_fits(0,6)
    for i in range(24):
        scout.motion_velocity = Vector3(0.01,-0.05,0)
        var segment := {"from":Vector3(0,0.03,0),"to":Vector3(0.0001,0.03,0),"supported":false,"hit":false,"terrain_hit":true}
        scout.finalize_verified_motion(segment,support if i%2==0 else {},1.0/120.0,0.2)
        ok = ok and segment.rest==(i==23)
        if i%2==0:
            ok = ok and segment.has("recovery_support") and absf(scout.motion_velocity.y)<0.000001
    for i in range(24):
        var segment := {"from":Vector3(0,0.03,0),"to":Vector3(0,0.03,0),"supported":false,"hit":false,"terrain_hit":true}
        scout.finalize_verified_motion(segment,{},1.0/120.0,0.2)
        if i==23:
            ok = ok and not segment.rest and segment.rest_window_support==0
    var moved := {"from":Vector3.ZERO,"to":Vector3(0.002,0,0),"supported":true,"hit":true,"terrain_hit":true}
    scout.finalize_verified_motion(moved,{},1.0/120.0,0.2)
    ok = ok and not moved.rest and moved.rest_window_steps==0
    print("DOM8C RECOVERY REST CONTROLS ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
