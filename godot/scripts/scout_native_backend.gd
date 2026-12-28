extends CharacterBody3D
const BOUNDED_REST=preload("res://scripts/hydraulics/hydraulic_scout_bounded_rest.gd")
# Experimental massless motion proposal. Call only at physics synchronization.
var ordered_motion := false
var raw_ordered_motion := false
# A larger actual collision proxy is opt-in; the certified physical radius
# is still independently checked by Native, never inferred from this shape.
const PHYSICAL_RADIUS := 0.025
const SKIN_PROXY_RADIUS := 0.030
# Normal-world camera lab only: keep the physical certificate at 0.025
# while the actual collider makes contact earlier on irregular meshes.
# Not a publication/transfer certificate or a change to the R5 spill path.
const LAB_SEED_PROXY_RADIUS := 0.050
# First functional visual runoff model. Zero restitution, dissipative
# impact, viscous contact deceleration; gravity stays in the integrator.
# These are lab parameters, not calibrated hydraulic flow coefficients.
const LAB_IMPACT_RETENTION := 0.25
const LAB_FRICTION_SCALE := 2.0/3.0
const LAB_SUPPORT_DRAG := 0.7*LAB_FRICTION_SCALE
const LAB_FLAT_DRAG := 2.0*LAB_FRICTION_SCALE
const LAB_WALL_DRAG := 3.0*LAB_FRICTION_SCALE
# A small speed-independent resistance models cohesive runoff qualitatively;
# it is not a calibrated surface-tension or water viscosity model.
const LAB_COHESIVE_RESISTANCE := 0.0
const LAB_SUPPORT_SPEED := 3.5
const LAB_CONTACT_GAP := 0.075
var lab_uncapped_support:=false
var lab_lazy_diagnostics:=false
var lab_contact_age := 0.0
var lab_motion_stats := {"verified_contacts":0,"verified_upward":0,"impacts":0,
    "first_impact_in_mps":0.0,"first_impact_out_mps":0.0,"first_impact_time_s":0.0,
    "peak_support_mps":0.0,"peak_horizontal_after_contact_mps":0.0,
    "path_m":0.0,"time_s":0.0,"uphill_steps":0,"uphill_limited_steps":0,
    "uphill_rise_m":0.0,"downhill_drop_m":0.0,"uphill_energy_violations":0,"contact_energy_violations":0,"downhill_recovery_rises":0}
var lab_seed_proxy := false
var skin_proxy := false
var recovery_rest_mode := false
var verified_rest_window: Array[bool] = []
# Provisional lab-only dwell: 240 * 1/120 s, with actual recurrent support.
# Do not confuse a slow downhill trajectory or a brief apex with rest.
const LAB_SPATIAL_REST_STEPS := 240
const LAB_SPATIAL_REST_DT := 1.0/120.0
const LAB_SPATIAL_REST_RADIUS := 0.10
const LAB_SPATIAL_REST_SPEED := 0.45
const LAB_SPATIAL_REST_DRIFT := 0.008
const LAB_SPATIAL_REST_VERTICAL_DRIFT := 0.005
const LAB_SPATIAL_REST_MAX_GAP := 12
var lab_spatial_positions := PackedVector3Array()
var lab_spatial_anchor := Vector3.ZERO
var lab_spatial_support := 0
var lab_spatial_first_support := 0
var lab_spatial_gap := 0
var lab_spatial_radius := 0.0
var lab_spatial_path := 0.0
var lab_spatial_drift := -1.0
var lab_spatial_vertical_drift := -1.0
var lab_spatial_last_reject := "INITIAL"
var lab_rest_reason := "NOT_REST"
var lab_bounded_rest:=BOUNDED_REST.new()
var proxy_shape: CollisionShape3D

func collision_proxy_radius() -> float:
    if skin_proxy and lab_seed_proxy:
        return LAB_SEED_PROXY_RADIUS
    return SKIN_PROXY_RADIUS if skin_proxy else PHYSICAL_RADIUS

func collision_proxy_current() -> bool:
    if not is_instance_valid(proxy_shape) or proxy_shape.disabled:
        return false
    var sphere := proxy_shape.shape as SphereShape3D
    return sphere != null and absf(sphere.radius-collision_proxy_radius()) < 0.000001

func motion_coverage_pad() -> float:
    return collision_proxy_radius()+0.002 if skin_proxy else 0.027
var motion_velocity := Vector3.ZERO
var simulated_time := 0.0
var supported_steps := 0
var rest_steps := 0
var rest_anchor := Vector3.ZERO
var rest_support_count := 0
var distance := 0.0
var terrain: Node3D

func setup(world_terrain: Node3D, start: Vector3, initial_velocity: Vector3) -> void:
    terrain = world_terrain
    collision_layer = 0
    collision_mask = 1
    var shape := CollisionShape3D.new()
    var sphere := SphereShape3D.new()
    sphere.radius = collision_proxy_radius()
    shape.shape = sphere
    add_child(shape)
    proxy_shape = shape
    global_position = terrain.to_global(start)
    motion_velocity = initial_velocity

# Same arithmetic and Vector3 rounding for preview and actual move.
func next_motion_velocity(dt: float, gravity: float) -> Vector3:
    var next := motion_velocity
    next.y -= gravity * dt
    return next

func advance(dt: float, gravity: float, drag: float, selected_motion: Variant = null) -> Dictionary:
    var from := terrain.to_local(global_position)
    var speed_before_gravity := motion_velocity.length()
    motion_velocity = next_motion_velocity(dt,gravity)
    if raw_ordered_motion and selected_motion is Vector3:
        # The precommit controller selected a bounded real displacement.
        # Velocity corresponds to that request, never to rejected motion.
        motion_velocity = selected_motion / dt
    var actual_motion: Vector3 = selected_motion if raw_ordered_motion and selected_motion is Vector3 else motion_velocity * dt
    var intended := terrain.to_local(global_position + actual_motion)
    var hit: KinematicCollision3D
    var solver := {}
    if ordered_motion:
        solver = call("geo7_trace_motion_raw" if raw_ordered_motion else "geo7_trace_motion",actual_motion,false)
    else:
        hit = move_and_collide(motion_velocity * dt, false, 0.001)
    var collided: bool = solver.get("hit",false) if ordered_motion else hit != null
    var supported := false
    var normal := Vector3.ZERO
    var terrain_hit: bool = not ordered_motion or solver.get("status") == "OBSERVED"
    var contact := Vector3.ZERO
    var collider_rid := RID()
    if collided:
        if ordered_motion:
            terrain_hit = terrain_hit and int(solver.get("collider_id",0)) != 0 and is_instance_id_valid(solver.collider_id) and instance_from_id(solver.collider_id) == terrain
            normal = solver.normal
            contact = solver.contact
            collider_rid = solver.collider_rid
        else:
            terrain_hit = hit.get_collider() == terrain
            normal = hit.get_normal()
            contact = hit.get_position()
            collider_rid = hit.get_collider_rid()
        supported = normal.y > 0.5
        # The lab responds only AFTER the job verifies the actual ordered
        # collider receipt, physical sweep and signed contact SDF.
        if not (lab_seed_proxy and recovery_rest_mode):
            motion_velocity = motion_velocity.slide(normal)
            if supported:
                motion_velocity *= exp(-drag * dt)
    var to := terrain.to_local(global_position)
    if not recovery_rest_mode:
        _legacy_rest_update(from,to,terrain_hit,supported)
    distance += from.distance_to(to)
    simulated_time += dt
    var out := {"from":from,"to":to,"velocity":motion_velocity,"normal":normal,
        # A no-contact displacement is only a continuous line proposal; the
        # native SDF envelope must independently prove it. Recovery/contact
        # are never certified from endpoint samples.
        "line_proposal":not collided and from.is_finite() and to.is_finite() and to.distance_to(intended) <= 0.00001,
        "hit":collided,"collider_rid":collider_rid,"contact_world":contact,"terrain_hit":terrain_hit,"supported":supported,
        "rest":not recovery_rest_mode and rest_steps >= 24 and rest_support_count >= 12,"time":simulated_time,"distance":distance}
    if lab_seed_proxy:
        out["lab_speed_before_gravity"] = speed_before_gravity
        out["lab_gravity"] = gravity
    if ordered_motion:
        out["ordered_solver"] = solver
    if skin_proxy:
        out["skin_proxy_current"] = collision_proxy_current()
        out["proxy_radius"] = collision_proxy_radius()
    return out

func _legacy_rest_update(from: Vector3, to: Vector3, terrain_hit: bool, supported: bool) -> void:
    supported_steps = supported_steps + 1 if supported else 0
    # Measure actual travel, not the gravity impulse before contact resolution.
    # A bounded stationary window must contain recurrent upward support.
    if rest_steps == 0 or to.distance_to(rest_anchor) > 0.006 or from.distance_to(to) > 0.001 or not terrain_hit:
        rest_anchor = to
        rest_steps = 0
        rest_support_count = 0
    else:
        rest_steps += 1
        if supported:
            rest_support_count += 1
    if rest_steps == 0:
        rest_steps = 1
        rest_support_count = 1 if supported else 0

# Invoked once, only after actual ordered solver, collider epoch and physical
# postcheck have succeeded, plus the existing signed contact SDF checks.
# A wider proxy's contact is only a motion/rest nomination, not certification.
# No restitution and no correction-derived velocity: remove the normal
# component, dissipate tangential momentum at new contact, then apply
# time-based contact drag. A cap applies only to verified upward support.
# No velocity or position modification during contact-free flight.
static func lab_contact_velocity(incoming: Vector3, normal: Vector3, impact: bool, contact_dt: float, drag: float, cap_support: bool=true) -> Vector3:
    if not incoming.is_finite() or not normal.is_finite() or normal.length_squared()<0.9 or contact_dt<=0.0:
        return incoming
    var n:=normal.normalized()
    var v:=incoming.slide(n)
    if impact:
        v*=LAB_IMPACT_RETENTION
    var contact_drag:=LAB_WALL_DRAG
    if n.y>0.5:
        contact_drag=LAB_FLAT_DRAG if Vector2(n.x,n.z).length()<0.02 else LAB_SUPPORT_DRAG
    v*=exp(-maxf(drag*LAB_FRICTION_SCALE,contact_drag)*contact_dt)
    if n.y>0.5:
        # Both dissipative terms oppose the existing tangent velocity.
        # Gravity was already applied in next_motion_velocity; its tangent
        # component accelerates downhill and opposes uphill travel.
        v=v.move_toward(Vector3.ZERO,LAB_COHESIVE_RESISTANCE*contact_dt)
        if cap_support:
            v=v.limit_length(LAB_SUPPORT_SPEED)
    return v

# Recovery transforms are geometry, not a source of kinetic energy. On
# actual uphill support bound the outgoing speed by the pre-step kinetic
# energy minus the actual elevation gain. This is a ceiling (not another
# gravity impulse); descents never get any additional energy here.
static func lab_uphill_velocity(v: Vector3, speed_before: float, rise: float, gravity: float) -> Vector3:
    if rise<=0.0 or gravity<=0.0:
        return v
    return v.limit_length(sqrt(maxf(0.0,speed_before*speed_before-2.0*gravity*rise)))

func _lab_finalize_contact(segment: Dictionary, recovery_contact: Dictionary, dt: float, drag: float) -> bool:
    lab_contact_age+=dt
    var supported: bool=segment.supported
    var verified:=false
    var n:=Vector3.ZERO
    if segment.hit and segment.terrain_hit:
        # The caller has already validated the cast and signed contact SDF.
        n=segment.normal
        verified=true
    elif not segment.hit and recovery_contact.get("status")=="OBSERVED":
        n=recovery_contact.normal
        if motion_velocity.dot(n)<0.0:
            verified=true
            supported=true
            segment["recovery_support"]=recovery_contact
    if verified:
        var first: bool=int(lab_motion_stats.verified_contacts)==0
        var impact: bool=first or lab_contact_age>LAB_CONTACT_GAP
        var incoming:=motion_velocity
        motion_velocity=lab_contact_velocity(incoming,n,impact,dt if impact else minf(lab_contact_age,LAB_CONTACT_GAP),drag,not lab_uncapped_support)
        lab_motion_stats.contact_energy_violations+=int(motion_velocity.length()>incoming.length()+0.00001)
        if supported and n.y>0.5:
            var rise: float=segment.to.y-segment.from.y
            # Ordered collision recovery may move the centre slightly
            # upwards while travelling down the actual support tangent.
            # Do not repeatedly erase gravity on that downhill correction.
            var delta: Vector3=segment.to-segment.from
            var downhill:=Vector2(delta.x,delta.z).dot(Vector2(n.x,n.z))>0.00000001
            var points: PackedVector3Array=segment.get("ordered_solver",{}).get("recovery_points",PackedVector3Array())
            var correction_rise:=points[-1].y-points[0].y if points.size()>1 else 0.0
            var downhill_recovery:=downhill and correction_rise>0.0 and rise<=correction_rise+0.000001
            if rise>0.0 and not downhill_recovery:
                var prior_speed: float=segment.lab_speed_before_gravity
                var g: float=segment.lab_gravity
                var response_speed:=motion_velocity.length()
                motion_velocity=lab_uphill_velocity(motion_velocity,prior_speed,rise,g)
                lab_motion_stats.uphill_steps+=1
                lab_motion_stats.uphill_rise_m+=rise
                lab_motion_stats.uphill_limited_steps+=int(motion_velocity.length()<response_speed-0.000001)
                var maximum_sq:=maxf(0.0,prior_speed*prior_speed-2.0*g*rise)
                lab_motion_stats.uphill_energy_violations+=int(motion_velocity.length_squared()>maximum_sq+0.00001)
            elif rise<=0.0:
                lab_motion_stats.downhill_drop_m-=rise
            else:
                lab_motion_stats.downhill_recovery_rises+=1
        if first:
            lab_motion_stats.first_impact_in_mps=incoming.length()
            lab_motion_stats.first_impact_out_mps=motion_velocity.length()
            lab_motion_stats.first_impact_time_s=simulated_time
            lab_motion_stats["first_impact_in"]=incoming
            lab_motion_stats["first_impact_out"]=motion_velocity
            lab_motion_stats["first_impact_normal"]=n
        lab_motion_stats.verified_contacts+=1
        lab_motion_stats.impacts+=int(impact)
        if supported:
            lab_motion_stats.verified_upward+=1
            lab_motion_stats.peak_support_mps=maxf(lab_motion_stats.peak_support_mps,motion_velocity.length())
        lab_contact_age=0.0
    # A short interval between contacts changes the next damping duration,
    # not the support flag. No manufactured support on an airborne step.
    if int(lab_motion_stats.verified_contacts)>0:
        lab_motion_stats.peak_horizontal_after_contact_mps=maxf(lab_motion_stats.peak_horizontal_after_contact_mps,Vector2(motion_velocity.x,motion_velocity.z).length())
    lab_motion_stats.path_m=distance
    lab_motion_stats.time_s=simulated_time
    return supported

# Fixed-anchor window: it cannot move along with a slowly sliding scout.
# Reset on lost terrain, discontinuity, high energy, escape or long support gap.
# Mean positions of both halves reduce sensitivity to individual solver jitter.
# The drift/path ratio rejects coherent travel even well inside the radius.
func _reset_lab_spatial(reason: String) -> void:
    lab_spatial_positions.clear()
    lab_spatial_support=0
    lab_spatial_first_support=0
    lab_spatial_gap=0
    lab_spatial_radius=0.0
    lab_spatial_path=0.0
    lab_spatial_drift=-1.0
    lab_spatial_vertical_drift=-1.0
    lab_spatial_last_reject=reason

func _lab_spatial_rest_update(from: Vector3,to: Vector3,terrain_hit: bool,supported: bool,dt: float) -> bool:
    if not terrain_hit or not from.is_finite() or not to.is_finite() or not motion_velocity.is_finite() or absf(dt-LAB_SPATIAL_REST_DT)>0.0000001:
        _reset_lab_spatial("INVALID_SAMPLE")
        return false
    if motion_velocity.length()>LAB_SPATIAL_REST_SPEED:
        _reset_lab_spatial("SPEED")
        return false
    if lab_spatial_positions.size()==LAB_SPATIAL_REST_STEPS:
        _reset_lab_spatial(lab_spatial_last_reject)
    if lab_spatial_positions.is_empty():
        lab_spatial_anchor=from
    elif lab_spatial_positions[-1].distance_to(from)>0.0001:
        _reset_lab_spatial("DISCONTINUITY")
        return false
    var radius:=to.distance_to(lab_spatial_anchor)
    if radius>LAB_SPATIAL_REST_RADIUS:
        _reset_lab_spatial("RADIUS_EXIT")
        return false
    lab_spatial_gap=0 if supported else lab_spatial_gap+1
    if lab_spatial_gap>LAB_SPATIAL_REST_MAX_GAP:
        _reset_lab_spatial("SUPPORT_GAP")
        return false
    lab_spatial_positions.append(to)
    lab_spatial_radius=maxf(lab_spatial_radius,radius)
    lab_spatial_path+=from.distance_to(to)
    lab_spatial_support+=int(supported)
    if lab_spatial_positions.size()<=LAB_SPATIAL_REST_STEPS/2:
        lab_spatial_first_support+=int(supported)
    if lab_spatial_positions.size()!=LAB_SPATIAL_REST_STEPS:
        return false
    # Positions are accumulated relative to the fixed anchor to avoid
    # summing large world coordinates, including at signed coordinates.
    var first:=Vector3.ZERO
    var second:=Vector3.ZERO
    for i in range(LAB_SPATIAL_REST_STEPS):
        if i<LAB_SPATIAL_REST_STEPS/2:
            first+=lab_spatial_positions[i]-lab_spatial_anchor
        else:
            second+=lab_spatial_positions[i]-lab_spatial_anchor
    var delta: Vector3=(second-first)/float(LAB_SPATIAL_REST_STEPS/2)
    lab_spatial_drift=delta.length()
    lab_spatial_vertical_drift=absf(delta.y)
    if lab_spatial_first_support<LAB_SPATIAL_REST_STEPS/4 or lab_spatial_support-lab_spatial_first_support<LAB_SPATIAL_REST_STEPS/4 or lab_spatial_gap>3:
        lab_spatial_last_reject="INSUFFICIENT_SUPPORT"
        return false
    if lab_spatial_drift>LAB_SPATIAL_REST_DRIFT or lab_spatial_vertical_drift>LAB_SPATIAL_REST_VERTICAL_DRIFT or lab_spatial_drift>maxf(0.0005,0.20*lab_spatial_path):
        lab_spatial_last_reject="DIRECTIONAL_DRIFT"
        return false
    lab_spatial_last_reject="NONE"
    return true

# Preserve the fast 24-step qualification for genuinely stopped lab motion,
# but reject coherent sub-millimetre-per-step creep using its actual trace.
func _lab_strict_no_drift() -> bool:
    var n:=lab_spatial_positions.size()
    if n<24:
        return false
    var travel:=0.0
    for i in range(n-23,n):
        travel+=lab_spatial_positions[i-1].distance_to(lab_spatial_positions[i])
    var displacement:=lab_spatial_positions[n-24].distance_to(lab_spatial_positions[n-1])
    return displacement<=maxf(0.0005,0.20*travel)

func lab_rest_diagnostics() -> Dictionary:
    return {"reason":lab_rest_reason,"steps":lab_spatial_positions.size(),"required":LAB_SPATIAL_REST_STEPS,
        "support":lab_spatial_support,"gap":lab_spatial_gap,"radius_m":lab_spatial_radius,"path_m":lab_spatial_path,
        "drift_m":lab_spatial_drift,"vertical_drift_m":lab_spatial_vertical_drift,"last_reject":lab_spatial_last_reject,
        "bounded_oscillation":lab_bounded_rest.diagnostics()}

func finalize_verified_motion(segment: Dictionary, recovery_contact: Dictionary, dt: float, drag: float) -> void:
    var supported: bool = segment.supported
    if lab_seed_proxy:
        supported=_lab_finalize_contact(segment,recovery_contact,dt,drag)
    elif not segment.hit and recovery_contact.get("status")=="OBSERVED":
        var n: Vector3 = recovery_contact.normal
        if motion_velocity.dot(n)<0.0:
            motion_velocity = motion_velocity.slide(n)
            motion_velocity *= exp(-drag*dt)
            supported = true
            segment["recovery_support"] = recovery_contact
    supported_steps = supported_steps+1 if supported else 0
    var from: Vector3 = segment.from
    var to: Vector3 = segment.to
    if verified_rest_window.is_empty() or to.distance_to(rest_anchor)>0.006 or from.distance_to(to)>0.001 or not segment.terrain_hit:
        rest_anchor = to
        verified_rest_window.clear()
    # Use only consecutive actual stationary steps. Keep the same 24-step
    # and 12-support thresholds; older support cannot count in this window.
    if from.distance_to(to)<=0.001 and segment.terrain_hit:
        verified_rest_window.append(supported)
        if verified_rest_window.size()>24:
            verified_rest_window.pop_front()
    rest_steps = verified_rest_window.size()
    rest_support_count = verified_rest_window.count(true)
    segment["supported"] = supported
    segment["rest"] = rest_steps==24 and rest_support_count>=12
    if lab_seed_proxy and recovery_rest_mode:
        var spatial_rest:=_lab_spatial_rest_update(from,to,segment.terrain_hit,supported,dt)
        var strict_rest: bool=segment.rest and _lab_strict_no_drift()
        var bounded_rest:=lab_bounded_rest.observe(from,to,motion_velocity,segment.terrain_hit,supported,dt)
        lab_rest_reason="STATIONARY_STEPS" if strict_rest else "SPATIAL_DWELL" if spatial_rest else "BOUNDED_OSCILLATION" if bounded_rest else "NOT_REST"
        segment["rest"]=strict_rest or spatial_rest or bounded_rest
        segment["rest_reason"]=lab_rest_reason
        if not lab_lazy_diagnostics or segment.rest:
            segment["spatial_rest"]=lab_rest_diagnostics()
    segment["rest_window_steps"] = rest_steps
    segment["rest_window_support"] = rest_support_count
    segment["velocity"] = motion_velocity

# One-shot observational discovery request. Caller supplies a bounded search
# envelope and ceiling policy; rest alone does not establish containment.
var discovery_requested := false

func request_rest_discovery(runtime: Node, segment: Dictionary, lo: Vector3i, hi: Vector3i, ceiling: int, revision: int, generation: int) -> bool:
    if discovery_requested or not segment.get("rest", false) or not segment.get("terrain_hit", false):
        return false
    discovery_requested = true
    if runtime.geometry_query.revision != revision or runtime.geo7_observation_generation() != generation:
        return false
    var p: Vector3 = segment.to
    # Move the seed above the contact shell; GEO/DOM must certify it.
    var seed := Vector3i((p * 16.0).floor()) + Vector3i(0,2,0)
    var seed_root := Vector3i((Vector3(seed) / 16.0).floor())
    for axis in range(3):
        if seed_root[axis] < lo[axis] or seed_root[axis] > hi[axis]:
            return false
    if seed.y >= ceiling:
        return false
    var field: Dictionary = runtime.geometry_query.capture_scout_root(seed_root, revision)
    if not field.get("available", false):
        return false
    return runtime.geo7_request_additional_dom(seed, lo, hi, ceiling, true)

# Sparse observational contact check; not a swept-path or collider freshness proof.
# Tolerance is experimental in terrain-local metres, not a hydraulic clearance.
func inspect_contact_sdf(runtime: Node, segment: Dictionary, revision: int, generation: int) -> Dictionary:
    var result := {"status":"UNKNOWN", "certified":false}
    if not segment.get("hit", false) or not segment.get("terrain_hit", false):
        return result
    return inspect_contact_point_sdf(runtime,segment.contact_world,segment.normal,revision,generation)

func inspect_contact_point_sdf(runtime: Node, p: Vector3, n: Vector3, revision: int, generation: int) -> Dictionary:
    var result := {"status":"UNKNOWN", "certified":false}
    if runtime.geometry_query.revision != revision or runtime.geo7_observation_generation() != generation:
        return result
    if not p.is_finite() or not n.is_finite() or n.length_squared() < 0.9:
        return result
    var center: Dictionary = runtime.geometry_query.sample(p)
    var outside: Dictionary = runtime.geometry_query.sample(p + n * 0.125)
    var inside: Dictionary = runtime.geometry_query.sample(p - n * 0.125)
    if runtime.geometry_query.revision != revision or runtime.geo7_observation_generation() != generation:
        return result
    for sample in [center, outside, inside]:
        if sample.get("sdf") == null or sample.get("revision", -1) != revision:
            return result
    result["center_sdf"] = center.sdf
    result["outside_sdf"] = outside.sdf
    result["inside_sdf"] = inside.sdf
    result["status"] = "CONSISTENT" if absf(float(center.sdf)) <= 0.125 and float(outside.sdf) > 0.001 and float(inside.sdf) < -0.001 else "MISMATCH"
    return result


# Fail closed on changed observation identity or unavailable swept data.
# Data coverage is not collider freshness: never certify from this guard alone.
func inspect_motion_coverage(runtime: Node, dt: float, gravity: float, revision: int, generation: int) -> Dictionary:
    var result := {"status":"UNKNOWN", "certified":false}
    if generation <= 0 or runtime.geometry_query.revision != revision or runtime.geo7_observation_generation() != generation:
        result.status = "STALE"
        return result
    var a := terrain.to_local(global_position)
    var velocity_next := next_motion_velocity(dt,gravity)
    var b := terrain.to_local(global_position + velocity_next*dt)
    if not a.is_finite() or not b.is_finite():
        return result
    var lo := Vector3i((a.min(b)-Vector3.ONE*motion_coverage_pad()).floor())
    var hi := Vector3i((a.max(b)+Vector3.ONE*motion_coverage_pad()).floor())
    if hi.x-lo.x > 4 or hi.y-lo.y > 4 or hi.z-lo.z > 4:
        return result
    if not runtime.geometry_query.scout_region_available(lo, hi, revision, generation):
        return result
    if runtime.geometry_query.revision != revision or runtime.geo7_observation_generation() != generation:
        result.status = "STALE"
        return result
    result.status = "DATA_AVAILABLE"
    return result
