extends SceneTree
const BACKEND=preload("res://scripts/scout_native_backend.gd")
const DT:=1.0/120.0
const G:=Vector3(0,-9.81,0)

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var n:=Vector3(0.4,1.0,0.3).normalized()
    var incoming:=Vector3(5,-14,-3)
    var old:=incoming.slide(n)*exp(-0.2*DT)
    var after:=BACKEND.lab_contact_velocity(incoming,n,true,DT,0.2)
    var ok:=after.length()<old.length()*0.1 and after.length()<=0.75 and absf(after.dot(n))<0.00001
    # Gravity accelerates down the actual tangent; friction dissipates,
    # without injecting energy or forcing a supported Scout to stand still.
    var slope:=Vector3(0.25,1.0,0).normalized()
    var v:=Vector3.ZERO
    var distance:=0.0
    var peak:=0.0
    for i in range(600):
        var accelerated:=v+G*DT
        v=BACKEND.lab_contact_velocity(accelerated,slope,false,DT,0.2)
        ok=ok and v.length()<=accelerated.length()+0.00001 and absf(v.dot(slope))<0.00001
        distance+=v.length()*DT
        peak=maxf(peak,v.length())
    ok=ok and v.x>0.05 and v.y<0.0 and peak<0.3 and distance>0.5
    # Intermittent contacts: elapsed contact-to-contact simulated time
    # determines damping, no artificial drag in each free-flight sample.
    var intermittent:=Vector3.ZERO
    for i in range(600):
        intermittent+=G*DT
        if (i+1)%4==0:
            intermittent=BACKEND.lab_contact_velocity(intermittent,slope,false,4*DT,0.2)
    ok=ok and intermittent.x>0.05 and intermittent.length()<0.3
    print("HYD LAB DYNAMICS response old_mps=",old.length()," new_mps=",after.length()," slope_mps=",v.length()," intermittent_mps=",intermittent.length())
    # Actual simple Godot floor motion (not a terrain or native certificate).
    # No custom solver API needed for this isolated response control.
    var floor_body:=StaticBody3D.new()
    var shape:=CollisionShape3D.new()
    var box:=BoxShape3D.new()
    box.size=Vector3(30,1,30)
    shape.shape=box
    floor_body.add_child(shape)
    floor_body.position=Vector3(0,-0.5,0)
    root.add_child(floor_body)
    var scout=BACKEND.new()
    scout.skin_proxy=true
    scout.lab_seed_proxy=true
    scout.recovery_rest_mode=true
    root.add_child(scout)
    scout.setup(floor_body,Vector3(0,2.5,0),Vector3(3,-5,0))
    await physics_frame
    await physics_frame
    var previous: Vector3=scout.motion_velocity
    var hit_seen:=false
    var rest_seen:=false
    var steps:=0
    for i in range(480):
        var segment: Dictionary=scout.advance(DT,9.81,0.2)
        scout.finalize_verified_motion(segment,{},DT,0.2)
        steps=i+1
        if not hit_seen and not segment.hit:
            ok=ok and scout.motion_velocity.is_equal_approx(previous+G*DT) and not segment.rest and not segment.supported
        if segment.hit:
            ok=ok and segment.terrain_hit and scout.motion_velocity.length()<=0.7501
            hit_seen=true
        previous=scout.motion_velocity
        if segment.rest:
            ok=ok and hit_seen and segment.rest_window_steps==24 and segment.rest_window_support>=12
            rest_seen=true
            break
    ok=ok and hit_seen and rest_seen and scout.lab_motion_stats.verified_contacts>0
    print("HYD LAB DYNAMICS actual_floor steps=",steps," rest=",rest_seen," stats=",scout.lab_motion_stats)
    print("HYD LAB DYNAMICS FOCAL PASS" if ok else "HYD LAB DYNAMICS FOCAL FAIL")
    quit(0 if ok else 1)
