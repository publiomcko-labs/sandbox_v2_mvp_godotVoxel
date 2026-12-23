extends SceneTree
const GUARD = preload("res://scripts/hydraulics/scout_collider_swept_guard.gd")

func _initialize() -> void:
    # Counterexample: no-hit travel with small lateral recovery. Projection
    # along the motion produces an x endpoint outside the previous hull.
    var motion := Vector3(0.01,-0.005,0.0)
    var raw := Vector3(0.0099,-0.0058,0.0)
    var projected := GUARD.projected_travel(motion,raw)
    var raw_recovery := raw-motion
    var old_upper := Vector3.ZERO.max(motion).max(raw).max(raw_recovery)
    var ok := projected.x > old_upper.x + GUARD.EPS
    ok = ok and absf(projected.cross(motion).length()) < GUARD.EPS
    ok = ok and GUARD.projected_travel(Vector3.ZERO,raw) == Vector3.ZERO
    ok = ok and GUARD.projected_travel(Vector3(0.000001,0,0),raw) == Vector3.ZERO
    var voxel_bounds := GUARD.voxel_bounds(Vector3(-0.027,15.99,-16.01),Vector3(0.027,16.0,-15.99))
    ok = ok and voxel_bounds == [Vector3i(-1,15,-17),Vector3i(0,16,-16)]
    print("DOM8C SWEPT ENCLOSURE FOCAL ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
