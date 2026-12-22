extends CharacterBody3D
# Experimental massless motion proposal. Call only at physics synchronization.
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
    sphere.radius = 0.025
    shape.shape = sphere
    add_child(shape)
    global_position = terrain.to_global(start)
    motion_velocity = initial_velocity

func advance(dt: float, gravity: float, drag: float) -> Dictionary:
    var from := terrain.to_local(global_position)
    motion_velocity.y -= gravity * dt
    var hit := move_and_collide(motion_velocity * dt, false, 0.001)
    var supported := false
    var normal := Vector3.ZERO
    var terrain_hit := true
    if hit != null:
        terrain_hit = hit.get_collider() == terrain
        normal = hit.get_normal()
        supported = normal.y > 0.5
        motion_velocity = motion_velocity.slide(normal)
        if supported:
            motion_velocity *= exp(-drag * dt)
    supported_steps = supported_steps + 1 if supported else 0
    var to := terrain.to_local(global_position)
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
    distance += from.distance_to(to)
    simulated_time += dt
    return {"from":from,"to":to,"velocity":motion_velocity,"normal":normal,
        "hit":hit != null,"terrain_hit":terrain_hit,"supported":supported,
        "rest":rest_steps >= 24 and rest_support_count >= 12,"time":simulated_time,"distance":distance}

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
