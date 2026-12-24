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
    var ok:=after.length()>old.length()*0.15 and after.length()<=old.length()*0.25 and after.length()<=BACKEND.LAB_SUPPORT_SPEED and absf(after.dot(n))<0.00001
    # For each contact type the damping exponent must be exactly two
    # thirds of the preceding lab model, including material-dominated drag.
    for pair in [[Vector3.UP,2.0],[Vector3(0.25,1.0,0).normalized(),0.7],[Vector3.RIGHT,3.0]]:
        var normal: Vector3=pair[0]
        var old_drag: float=pair[1]
        var tangent_probe:=Vector3(0,0,1)
        for material_drag in [0.2,4.0]:
            var sample:=BACKEND.lab_contact_velocity(tangent_probe,normal,false,0.25,material_drag)
            var expected:=exp(-maxf(material_drag,old_drag)*0.25*2.0/3.0)
            ok=ok and absf(sample.length()-expected)<0.00001
    print("HYD LAB FRICTION SCALE target=0.6666667 verified=",ok)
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
    ok=ok and v.x>2.4 and v.y<0.0 and peak<=BACKEND.LAB_SUPPORT_SPEED+0.00001 and distance>8.0
    # Intermittent contacts: elapsed contact-to-contact simulated time
    # determines damping, no artificial drag in each free-flight sample.
    var intermittent:=Vector3.ZERO
    for i in range(600):
        intermittent+=G*DT
        if (i+1)%4==0:
            intermittent=BACKEND.lab_contact_velocity(intermittent,slope,false,4*DT,0.2)
    ok=ok and intermittent.x>2.4 and intermittent.length()<=BACKEND.LAB_SUPPORT_SPEED+0.00001
    # Small but real downhill gravity must not be cancelled by a static
    # resistance threshold. Keep the same no-energy-injection bound.
    var shallow:=Vector3(0.015,1.0,0.0).normalized()
    var slow:=Vector3.ZERO
    for i in range(600):
        var accelerated:=slow+G*DT
        slow=BACKEND.lab_contact_velocity(accelerated,shallow,false,DT,0.2)
        ok=ok and slow.length()<=accelerated.length()+0.00001
    ok=ok and slow.x>0.05 and slow.y<0.0
    print("HYD LAB SHALLOW DESCENT mps=",slow.length())
    print("HYD LAB DYNAMICS response old_mps=",old.length()," new_mps=",after.length()," slope_mps=",v.length()," intermittent_mps=",intermittent.length())
    # Same slope, opposite initial direction: gravity and cohesive drag
    # both brake the ascent, then gravity reverses the candidate downhill.
    var tangent:=Vector3(1.0,-0.25,0.0).normalized()
    var uphill:Vector3=-tangent*2.0
    var climb:=0.0
    var peak_climb:=0.0
    var reversed:=false
    for i in range(600):
        var prior_speed:=uphill.length()
        var travel:=uphill*DT
        climb+=travel.y
        peak_climb=maxf(peak_climb,climb)
        var response:=BACKEND.lab_contact_velocity(uphill+G*DT,slope,false,DT,0.2)
        uphill=BACKEND.lab_uphill_velocity(response,prior_speed,travel.y,9.81)
        if not reversed and uphill.dot(tangent)<=0.0:
            ok=ok and uphill.length()<=prior_speed+0.00001
        reversed=reversed or uphill.dot(tangent)>0.0
    var ballistic_height:=4.0/(2.0*9.81)
    ok=ok and reversed and peak_climb>0.03 and peak_climb<ballistic_height and uphill.dot(tangent)>2.4
    # No launch from recovery and no downhill double-gravity.
    var probe:=Vector3(2,0,0)
    ok=ok and BACKEND.lab_uphill_velocity(probe,1.0,0.05,9.81).length()<0.14
    ok=ok and BACKEND.lab_uphill_velocity(probe,0.0,0.001,9.81)==Vector3.ZERO
    ok=ok and BACKEND.lab_uphill_velocity(probe,1.0,-0.05,9.81)==probe
    ok=ok and BACKEND.lab_uphill_velocity(Vector3(0.1,0,0),1.0,0.01,9.81)==Vector3(0.1,0,0)
    print("HYD LAB SLOPE signed uphill_peak_m=",peak_climb," gravity_only_limit_m=",ballistic_height," reversed=",reversed," downhill_mps=",uphill.length())
    # Keep the earlier 3 m/s floor case as a negative/positive support
    # control and exercise a stronger 3.5 m/s actual impact as well.
    var original: bool=await _floor_control(3.0,false)
    var stronger: bool=await _floor_control(3.5,true)
    ok=ok and original and stronger
    print("HYD LAB DYNAMICS FOCAL PASS" if ok else "HYD LAB DYNAMICS FOCAL FAIL")
    quit(0 if ok else 1)

func _floor_control(horizontal_mps: float, require_rest: bool) -> bool:
    # Ordinary Godot floor, not a Native or actual terrain certificate.
    # Only returned cast hits count here (no ordered recovery receipt).
    var ok:=true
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
    scout.setup(floor_body,Vector3(0,2.5,0),Vector3(horizontal_mps,-5,0))
    await physics_frame
    await physics_frame
    var previous: Vector3=scout.motion_velocity
    var hit_seen:=false
    var rest_seen:=false
    var steps:=0
    var segment: Dictionary={}
    for i in range(480):
        segment=scout.advance(DT,9.81,0.2)
        scout.finalize_verified_motion(segment,{},DT,0.2)
        steps=i+1
        if not hit_seen and not segment.hit:
            ok=ok and scout.motion_velocity.is_equal_approx(previous+G*DT) and not segment.rest and not segment.supported
        if segment.hit:
            ok=ok and segment.terrain_hit and scout.motion_velocity.length()<=BACKEND.LAB_SUPPORT_SPEED+0.0001
            hit_seen=true
        previous=scout.motion_velocity
        if segment.rest:
            ok=ok and hit_seen and segment.rest_window_steps==24 and segment.rest_window_support>=12
            rest_seen=true
            break
    ok=ok and hit_seen and scout.lab_motion_stats.verified_contacts>0 and scout.lab_motion_stats.uphill_energy_violations==0
    if not rest_seen:
        # The standard solver can alternate one hit with two no-hit
        # recovery motions on a stationary floor. Without owned recovery
        # support it MUST NOT be called rest; verify the actual window.
        ok=ok and not require_rest and segment.rest_window_steps==24 and segment.rest_window_support>0 and segment.rest_window_support<12 and Vector2(scout.motion_velocity.x,scout.motion_velocity.z).length()<0.001
    print("HYD LAB DYNAMICS actual_floor initial_horizontal=",horizontal_mps," steps=",steps," rest=",rest_seen," support=",segment.rest_window_support," stats=",scout.lab_motion_stats)
    scout.free()
    floor_body.free()
    return ok
