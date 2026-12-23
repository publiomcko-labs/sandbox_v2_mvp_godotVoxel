extends SceneTree
const ORDER = preload("res://scripts/hydraulics/scout_ordered_motion.gd")

func _initialize() -> void:
    var body := PhysicsServer3D.body_create()
    var static_body := PhysicsServer3D.body_create()
    var shape := PhysicsServer3D.sphere_shape_create()
    PhysicsServer3D.shape_set_data(shape,0.025)
    PhysicsServer3D.body_add_shape(static_body,shape)
    var start := Vector3(0,1,0)
    var next := start+Vector3(0,0.01,0)
    var motion := Vector3(0.01,0,0)
    var end := next+motion
    var r := {"status":"OBSERVED","authorized":false,"certified":false,"body":body,"physics_frame":17,"test_only":true,"start":start,"motion":motion,"recovery_points":PackedVector3Array([start,next]),"corrections":[[0,static_body,0,start,next,Vector3(0,0.01,0),Vector3(0,0.01,0)]],"solver_safe_end":end,"solver_unsafe_end":end,"solver_safe":1.0,"solver_unsafe":1.0,"raw_travel":end-start,"returned_safe":1.0,"returned_unsafe":1.0,"adjusted_travel":end-start,"actual_end":start,"hit":false,"collider_rid":RID(),"collider_shape":-1,"collider_id":0,"contact":Vector3.ZERO,"normal":Vector3.ZERO}
    var records := [[Vector3i.ZERO,1,12,static_body,shape,"SHAPE",16,17]]
    var actual: Dictionary = r.duplicate(true)
    actual.test_only = false
    actual.actual_end = end
    var ok := ORDER.valid(r,body,17,true,start,motion) and ORDER.valid(actual,body,17,false,start,motion) and ORDER.same(r,actual) and ORDER.owned(r,records)
    ok = ok and not ORDER.valid(r,body,18,true,start,motion) and not ORDER.owned(r,[])
    var missing: Dictionary = r.duplicate(true)
    missing.corrections.clear()
    ok = ok and not ORDER.valid(missing,body,17,true,start,motion)
    var changed: Dictionary = actual.duplicate(true)
    changed.corrections[0][5] = Vector3.ZERO
    ok = ok and not ORDER.valid(changed,body,17,false,start,motion) and not ORDER.same(r,changed)
    var bad_shape: Dictionary = r.duplicate(true)
    bad_shape.corrections[0][2] = 1
    ok = ok and not ORDER.owned(bad_shape,records)
    var bad_end: Dictionary = actual.duplicate(true)
    bad_end.actual_end += Vector3(0,1,0)
    ok = ok and not ORDER.valid(bad_end,body,17,false,start,motion)
    PhysicsServer3D.free_rid(body)
    PhysicsServer3D.free_rid(static_body)
    PhysicsServer3D.free_rid(shape)
    print("DOM8C ORDERED RECEIPT FOCAL ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
