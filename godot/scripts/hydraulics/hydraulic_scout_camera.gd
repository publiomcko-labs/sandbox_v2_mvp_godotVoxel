extends RefCounted
# Launch pose is an immutable physics request; viewing pose is a roll-free
# camera with explicit yaw/pitch. A near-vertical launch may use any valid
# up-vector, but that basis must not be copied into the mouse controller.
const LIMIT:=1.55
const SENSITIVITY:=0.0025

static func view_transform(launch: Transform3D) -> Transform3D:
    var d: Vector3=-launch.basis.z.normalized()
    var pitch:=clampf(asin(clampf(d.y,-1.0,1.0)),-LIMIT,LIMIT)
    var yaw:=atan2(-d.x,-d.z)
    return Transform3D(Basis.from_euler(Vector3(pitch,yaw,0.0),EULER_ORDER_YXZ),launch.origin)

static func mouse_rotation(rotation: Vector3,relative: Vector2) -> Vector3:
    return Vector3(clampf(rotation.x-relative.y*SENSITIVITY,-LIMIT,LIMIT),wrapf(rotation.y-relative.x*SENSITIVITY,-PI,PI),0.0)
