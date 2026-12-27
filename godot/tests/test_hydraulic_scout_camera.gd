extends SceneTree
const CAMERA_CONTROL=preload("res://scripts/hydraulics/hydraulic_scout_camera.gd")

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var forward:=Vector3(-0.307897,-5.975285,0.448517).normalized()
    var origin:=Vector3(-23.99223,22.0,-30.35883)
    var launch:=Transform3D(Basis.looking_at(forward,Vector3.FORWARD),origin)
    var original:=launch
    var view:=CAMERA_CONTROL.view_transform(launch)
    var camera:=Camera3D.new()
    root.add_child(camera)
    camera.rotation_order=EULER_ORDER_YXZ
    camera.global_transform=view
    var initial:=camera.rotation
    var ok:=absf(initial.z)<0.00001 and absf(view.basis.x.y)<0.00001 and (-view.basis.z).dot(forward)>0.999999 and view.origin==origin
    camera.rotation=CAMERA_CONTROL.mouse_rotation(camera.rotation,Vector2(100,0))
    ok=ok and absf(camera.rotation.x-initial.x)<0.00001 and absf(wrapf(camera.rotation.y-initial.y+0.25,-PI,PI))<0.00001 and absf(camera.rotation.z)<0.00001
    var after_yaw:=camera.rotation
    camera.rotation=CAMERA_CONTROL.mouse_rotation(camera.rotation,Vector2(0,-100))
    ok=ok and absf(camera.rotation.x-after_yaw.x-0.25)<0.00001 and absf(camera.rotation.y-after_yaw.y)<0.00001 and absf(camera.rotation.z)<0.00001
    for i in 20:
        camera.rotation=CAMERA_CONTROL.mouse_rotation(camera.rotation,Vector2(500,-900))
    ok=ok and absf(camera.rotation.x-CAMERA_CONTROL.LIMIT)<0.0001 and absf(camera.rotation.z)<0.00001 and launch==original and (-launch.basis.z).dot(forward)>0.999999
    # A true vertical input is bounded for the observer, not changed for physics.
    var vertical:=Transform3D(Basis.looking_at(Vector3.DOWN,Vector3.FORWARD),origin)
    var vertical_view:=CAMERA_CONTROL.view_transform(vertical)
    ok=ok and vertical_view.basis.is_finite() and absf(vertical_view.basis.x.y)<0.00001 and (-vertical.basis.z).dot(Vector3.DOWN)>0.999999
    print("HYD SCOUT REPLAY CAMERA ","PASS" if ok else "FAIL"," initial_roll=",initial.z," mouse_yaw_pitch=true launch_unchanged=",launch==original," vertical_guard=true")
    camera.free()
    quit(0 if ok else 1)
