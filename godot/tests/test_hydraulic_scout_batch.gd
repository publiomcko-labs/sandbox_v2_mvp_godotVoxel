extends SceneTree
const PACING=preload("res://scripts/hydraulics/hydraulic_scout_pacing.gd")
const BACKEND=preload("res://scripts/scout_native_backend.gd")
const DT:=1.0/120.0

func _initialize() -> void:
    call_deferred("_run")

func _policy() -> bool:
    var budget:=PACING.BATCH_INITIAL_US
    for i in 12:
        budget=PACING.adapt_batch(budget,42000,40000)
    if budget!=PACING.BATCH_MAX_US or PACING.adapt_batch(budget,200000,50000)!=PACING.BATCH_MIN_US:
        return false
    # A representative 6.5 ms step (not a performance measurement).
    # Under the old observed 3 ms allowance, one step can cross budget.
    # The batch allowance can run consecutive complete steps.
    var count:=0
    var charged:=0
    while PACING.batch_allows(count,charged,count*180,4096,charged,PACING.BATCH_INITIAL_US):
        count+=1
        charged+=6500
    if count<5 or count>6:
        return false
    if PACING.batch_allows(PACING.BATCH_MAX_DISPATCHES,0,0,4096,0,budget) or PACING.batch_allows(0,0,0,4096,budget,budget) or PACING.batch_allows(0,0,PACING.BATCH_MAX_DISPATCHES*4096,4096,0,budget):
        return false
    var watch: Dictionary={}
    if PACING.watchdog(watch,0,0,"MOTION")!="":
        return false
    # Advancing beyond the former 120 s HUD timeout is allowed.
    for i in range(1,15):
        if PACING.watchdog(watch,i*10000,i*100,"MOTION")!="":
            return false
    if PACING.watchdog(watch,150000,1400,"VERIFY")!="" or PACING.watchdog(watch,239999,1400,"VERIFY")!="":
        return false
    if PACING.watchdog(watch,240000,1400,"VERIFY")!="AUTO_SCOUT_NO_PROGRESS":
        return false
    watch.clear()
    PACING.watchdog(watch,0,0,"MOTION")
    if PACING.watchdog(watch,PACING.AUTO_WALL_MAX_MS,19999,"MOTION")!="AUTO_SCOUT_WALL_LIMIT":
        return false
    var wait: Dictionary={}
    var pending: Dictionary={"stage":"COLLIDER_RECEIPT_PENDING","details":{"block":Vector3i(1,2,3),"request":12,"receipt_stage":1}}
    if PACING.collider_wait(wait,0,679,pending) or PACING.collider_wait(wait,19999,679,pending) or not PACING.collider_wait(wait,20000,679,pending):
        return false
    pending.details.receipt_stage=2
    if PACING.collider_wait(wait,20001,679,pending) or PACING.collider_wait(wait,40000,679,pending) or not PACING.collider_wait(wait,40001,679,pending):
        return false
    if PACING.collider_wait(wait,40002,680,pending) or PACING.collider_wait(wait,60002,680,{"stage":"RAW_REPLAN_FRAME"}) or not wait.is_empty():
        return false
    print("HYD SCOUT COLLIDER WAIT FOCAL PASS unchanged_20s=true receipt_progress_resets=true motion_progress_resets=true replan_excluded=true")
    print("HYD SCOUT BATCH POLICY FOCAL PASS example_steps=",count," budget_us=",PACING.BATCH_INITIAL_US," overload_backoff=true op_guard=true wall_guard=true progressing_past_120s=true stalled_guard=true absolute_guard=true")
    return true

func _make_body(terrain: StaticBody3D) -> CharacterBody3D:
    var body:=BACKEND.new()
    body.lab_seed_proxy=true
    body.skin_proxy=true
    body.recovery_rest_mode=true
    body.lab_uncapped_support=true
    body.lab_lazy_diagnostics=true
    terrain.add_child(body)
    body.setup(terrain,Vector3(0,1,0),Vector3(1.2,-0.5,0))
    return body

# Stock Godot static contact fixture: run exactly the same backend, once
# per frame vs groups of 12 steps, with the same fixed DT and contact
# finalization. This is a differential integrator test, NOT a custom voxel
# native swept certificate (the real lab still requires all those guards).
func _motion(body: CharacterBody3D,batch: int,total: int) -> Dictionary:
    var positions:=PackedVector3Array()
    var velocities:=PackedVector3Array()
    var contacts:=PackedByteArray()
    var rests:=PackedByteArray()
    var first_rest:=-1
    var step:=0
    while step<total:
        await physics_frame
        for i in mini(batch,total-step):
            var segment: Dictionary=body.advance(DT,9.81,1.0)
            if not segment.terrain_hit:
                return {}
            body.finalize_verified_motion(segment,{},DT,1.0)
            step+=1
            positions.append(segment.to)
            velocities.append(segment.velocity)
            contacts.append(int(segment.hit))
            rests.append(int(segment.rest))
            if segment.rest and first_rest<0:
                first_rest=step
    return {"positions":positions,"velocities":velocities,"contacts":contacts,"rests":rests,"first_rest":first_rest,"sim_time":body.simulated_time,"motion":body.lab_motion_stats.duplicate(true)}

func _run() -> void:
    if not _policy():
        push_error("HYD SCOUT BATCH FAIL pacing/watchdog")
        quit(1)
        return
    var terrain:=StaticBody3D.new()
    var floor_shape:=CollisionShape3D.new()
    var box:=BoxShape3D.new()
    box.size=Vector3(20,1,20)
    floor_shape.shape=box
    floor_shape.position.y=-0.5
    terrain.add_child(floor_shape)
    root.add_child(terrain)
    var serial:=_make_body(terrain)
    var grouped:=_make_body(terrain)
    await physics_frame
    await physics_frame
    var a: Dictionary=await _motion(serial,1,420)
    var b: Dictionary=await _motion(grouped,12,420)
    if a.is_empty() or b.is_empty() or a!=b or a.first_rest<=0 or a.motion.verified_contacts<=0 or not is_equal_approx(a.sim_time,420*DT):
        push_error("HYD SCOUT BATCH FAIL fixed-step equivalence")
        print("serial rest=",a.get("first_rest",-1)," batch rest=",b.get("first_rest",-1)," serial_time=",a.get("sim_time",-1)," batch_time=",b.get("sim_time",-1))
        quit(1)
        return
    print("HYD SCOUT BATCH MOTION FOCAL PASS steps=420 dt=1/120 groups=1,12 exact_positions=true exact_velocities=true exact_contacts=true rest_step=",a.first_rest," identical_stats=true")
    terrain.queue_free()
    quit(0)
