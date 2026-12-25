extends SceneTree
const BACKEND=preload("res://scripts/scout_native_backend.gd")
const DT:=1.0/120.0
# These deterministic traces exercise the actual lab finalizer AFTER the
# hypothetical signed receipt. They do not certify collider observations.
func _initialize() -> void:
    call_deferred("_run")

func _sample(body: CharacterBody3D,from: Vector3,to: Vector3,supported: bool,terrain_hit: bool=true,velocity_override: Variant=null) -> Dictionary:
    var tangent: Vector3=(to-from)/DT if velocity_override==null else velocity_override
    body.motion_velocity=tangent+Vector3.DOWN*9.81*DT
    body.simulated_time+=DT
    var segment: Dictionary={"from":from,"to":to,"terrain_hit":terrain_hit,"hit":supported and terrain_hit,"supported":supported and terrain_hit,
        "normal":Vector3.UP,"lab_speed_before_gravity":tangent.length(),"lab_gravity":9.81}
    body.finalize_verified_motion(segment,{},DT,0.2)
    return segment

func _body(lab: bool=true) -> CharacterBody3D:
    var body: CharacterBody3D=BACKEND.new()
    body.lab_seed_proxy=lab
    body.recovery_rest_mode=true
    return body

func _trace(kind: String) -> bool:
    var body:=_body(kind!="legacy")
    var p:=Vector3(-12,8.08,-8)
    var initial:=p
    var found:=false
    var terminal: Dictionary={}
    var max_strict:=0
    var observed_peak:=0.0
    for i in range(720):
        var next:=p
        var supported:=true
        var terrain_hit:=true
        var speed: Variant=null
        match kind:
            "chatter","intermittent","sparse","gap","invalid","legacy","interrupted","fast":
                # 1.2 mm alternating steps => 0.144 m/s actual travel,
                # enough to defeat the historical 1 mm/step predicate.
                next=initial+Vector3(0.0012 if i%2==0 else 0.0,0,0)
                if kind=="intermittent":
                    supported=i%3!=2
                elif kind=="sparse":
                    supported=i%3==0
                elif kind=="gap":
                    supported=i%50<25
                elif kind=="invalid":
                    terrain_hit=i%100!=99
                elif kind=="interrupted" and i==150:
                    # A discontinuous segment start must reset the dwell,
                    # even if inside the 10 cm geometric neighbourhood.
                    p+=Vector3(0.02,0,0)
                    next=p
                elif kind=="fast":
                    speed=Vector3(1.0,0,0)
            "shallow":
                next=p+Vector3(0.14,-0.002,0)*DT
            "creep":
                next=p+Vector3(0.008,-0.0001,0)*DT
            "drifting_jitter":
                next=initial+Vector3((i+1)*0.02*DT+(0.0012 if i%2==0 else 0.0),-(i+1)*0.002*DT,0)
            "apex":
                supported=false
            "stationary":
                next=p
        observed_peak=maxf(observed_peak,p.distance_to(next)/DT)
        terminal=_sample(body,p,next,supported,terrain_hit,speed)
        if kind=="interrupted" and i==150 and terminal.spatial_rest.last_reject!="DISCONTINUITY":
            body.free()
            return false
        max_strict=maxi(max_strict,terminal.rest_window_steps)
        p=next
        if terminal.rest:
            found=true
            if kind=="interrupted" and i<150+BACKEND.LAB_SPATIAL_REST_STEPS:
                body.free()
                return false
            break
    var positive:=kind in ["chatter","intermittent","stationary","interrupted"]
    var method: String=terminal.get("rest_reason","LEGACY")
    var expected_method: String="STATIONARY_STEPS" if kind=="stationary" else "SPATIAL_DWELL"
    var ok: bool=found==positive
    if positive:
        ok=ok and method==expected_method
        if expected_method=="SPATIAL_DWELL":
            ok=ok and terminal.spatial_rest.steps==BACKEND.LAB_SPATIAL_REST_STEPS and terminal.spatial_rest.support>=BACKEND.LAB_SPATIAL_REST_STEPS/2 and terminal.spatial_rest.radius_m<=BACKEND.LAB_SPATIAL_REST_RADIUS and max_strict<24
    if kind=="creep":
        # Old rule would have considered this one rest; now explicitly
        # reject coherent drift even when it remains inside the 10 cm sphere.
        ok=ok and max_strict==24
    if kind=="legacy":
        ok=ok and not terminal.has("spatial_rest")
    print("HYD SCOUT REST CASE ",kind," ","PASS" if ok else "FAIL"," accepted=",found," method=",method," strict_peak=",max_strict," observed_peak_mps=",observed_peak," dwell=",terminal.get("spatial_rest",{}))
    body.free()
    return ok

func _run() -> void:
    var ok:=true
    for kind in ["stationary","chatter","intermittent","interrupted","shallow","creep","drifting_jitter","sparse","gap","invalid","apex","fast","legacy"]:
        ok=_trace(kind) and ok
    print("HYD SCOUT SPATIAL REST FOCAL PASS" if ok else "HYD SCOUT SPATIAL REST FOCAL FAIL")
    quit(0 if ok else 1)
