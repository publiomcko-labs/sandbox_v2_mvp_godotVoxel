extends RefCounted
# Opt-in diagnostic for one unpublished Scout. The solver's unexposed
# iterative recovery is NOT represented as a certified path.
const PAD := 0.027
const EPS := 0.00001
const MAX_RECORDS := 125
var host: Node
var terrain: Node3D
var revision := -1
var generation := -1
var transform_at_begin: Transform3D
var owns := false
var requests := {}
var last_request_frame := -1
var stats := {"observed_steps":0,"clear_steps":0,"contact_steps":0,"recovery_unresolved_steps":0,"support_candidates":0,"first_unresolved_step":0,"peak_blocks":0,"requests":0,"waits":0,"native_ops":0,"authorized":false,"certified":false}

func begin(runtime: Node, rev: int, gen: int) -> bool:
    host = runtime
    terrain = runtime.terrain
    revision = rev
    generation = gen
    if not is_instance_valid(terrain):
        return false
    for method in ["geo7_request_collider","geo7_observe_collider","geo7_release_colliders","geo7_collider_diagnostics"]:
        if not terrain.has_method(method):
            return false
    transform_at_begin = terrain.global_transform
    if transform_at_begin.basis != Basis.IDENTITY:
        return false
    var diag: Dictionary = terrain.geo7_collider_diagnostics()
    if diag.get("records",-1) != 0 or diag.get("retained_bytes",-1) != 0:
        return false
    owns = _current()
    return owns

func _current() -> bool:
    return is_instance_valid(host) and is_instance_valid(terrain) and not host.closing and terrain.global_transform == transform_at_begin and host.geometry_query.revision == revision and host.geo7_observation_generation() == generation

func _status(value: String) -> Dictionary:
    return {"status":value,"authorized":false,"certified":false}

func _blocks(lower: Vector3, upper: Vector3) -> Array[Vector3i]:
    var lo: Vector3i = terrain.voxel_to_mesh_block_position(lower,0)
    var hi: Vector3i = terrain.voxel_to_mesh_block_position(upper,0)
    var blocks: Array[Vector3i] = []
    if hi.x-lo.x > 4 or hi.y-lo.y > 4 or hi.z-lo.z > 4:
        return blocks
    for z in range(lo.z,hi.z+1):
        for x in range(lo.x,hi.x+1):
            for y in range(lo.y,hi.y+1):
                blocks.append(Vector3i(x,y,z))
    return blocks

func _observe(blocks: Array[Vector3i], may_request: bool) -> Dictionary:
    if not owns or not _current():
        return _status("STALE")
    if blocks.is_empty():
        return _status("UNKNOWN")
    var records := []
    var frame := Engine.get_physics_frames()
    stats.peak_blocks = maxi(stats.peak_blocks,blocks.size())
    for block in blocks:
        if not requests.has(block):
            if not may_request or requests.size() >= MAX_RECORDS:
                return _status("RESOURCE_LIMIT")
            if last_request_frame == frame:
                return _status("PENDING")
            last_request_frame = frame
            var ask: Dictionary = terrain.geo7_request_collider(block)
            if ask.get("status") != "REQUESTED":
                # No ticket admitted yet (e.g. async update in flight). Retry
                # at most once per physics frame, within the original deadline.
                return _status("PENDING")
            if int(ask.get("request",0)) <= 0:
                return _status("UNKNOWN")
            requests[block] = ask.request
            stats.requests += 1
            return _status("PENDING")
        var r: Dictionary = terrain.geo7_observe_collider(block,requests[block])
        if r.get("status") != "CURRENT":
            return _status("PENDING" if r.get("status") == "PENDING" and may_request else "UNKNOWN")
        if r.get("request") != requests[block] or r.get("generation") != generation or r.get("physics_frame") != frame or r.get("authorized",true) or r.get("certified",true):
            return _status("UNKNOWN")
        if r.get("kind") == "SHAPE":
            if not r.body.is_valid() or not r.shape.is_valid():
                return _status("UNKNOWN")
        elif r.get("kind") != "EXPLICIT_EMPTY" or r.body.is_valid() or r.shape.is_valid():
            return _status("UNKNOWN")
        records.append([block,r.request,r.generation,r.body,r.shape,r.kind,r.installed_frame,r.physics_frame])
    return {"status":"CURRENT","records":records}

func prepare(body: CharacterBody3D, motion: Vector3) -> Dictionary:
    if not _current() or not motion.is_finite():
        return _status("STALE")
    var start := terrain.to_local(body.global_position)
    var intended := start+motion
    var lower := start.min(intended)-Vector3.ONE*PAD
    var upper := start.max(intended)+Vector3.ONE*PAD
    var observed := _observe(_blocks(lower,upper),true)
    if observed.status != "CURRENT":
        stats.waits += int(observed.status == "PENDING")
        return observed
    var params := PhysicsTestMotionParameters3D.new()
    params.from = body.global_transform
    params.motion = motion
    params.margin = 0.001
    params.max_collisions = 1
    params.recovery_as_collision = false
    var raw := PhysicsTestMotionResult3D.new()
    var raw_hit := PhysicsServer3D.body_test_motion(body.get_rid(),params,raw)
    var preview := body.move_and_collide(motion,true,0.001)
    if preview != null and (not raw_hit or raw.get_collision_count() == 0 or raw.get_collider_rid(0) != preview.get_collider_rid()):
        return _status("UNKNOWN")
    var recovery := raw.get_travel()-motion*raw.get_collision_safe_fraction()
    var sphere := SphereShape3D.new()
    sphere.radius = 0.025
    var query := PhysicsShapeQueryParameters3D.new()
    query.shape = sphere
    query.transform = body.global_transform
    query.margin = 0.002
    query.collision_mask = 1
    query.exclude = [body.get_rid()]
    var overlap := not body.get_world_3d().direct_space_state.intersect_shape(query,1).is_empty()
    var adjusted := start+(preview.get_travel() if preview != null else motion)
    var possible_recovery := overlap or recovery.length() > EPS or raw_hit != (preview != null)
    # Observable endpoints only. Hidden intermediate recovery remains unresolved.
    for p in [start+recovery,start+recovery+motion,start+raw.get_travel(),adjusted]:
        if not p.is_finite():
            return _status("UNKNOWN")
        lower = lower.min(p-Vector3.ONE*PAD)
        upper = upper.max(p+Vector3.ONE*PAD)
    if preview != null:
        var contact := terrain.to_local(preview.get_position())
        lower = lower.min(contact-Vector3.ONE*PAD)
        upper = upper.max(contact+Vector3.ONE*PAD)
    var lo := Vector3i(lower.floor())
    var hi := Vector3i(upper.floor())
    if hi.x-lo.x > 4 or hi.y-lo.y > 4 or hi.z-lo.z > 4 or not host.geometry_query.scout_region_available(lo,hi,revision,generation):
        return _status("UNKNOWN")
    var blocks := _blocks(lower,upper)
    observed = _observe(blocks,true)
    if observed.status != "CURRENT":
        stats.waits += int(observed.status == "PENDING")
        return observed
    return {"status":"CURRENT","start":start,"intended":intended,"lower":lower,"upper":upper,"blocks":blocks,"records":observed.records,"hit":preview != null,"rid":preview.get_collider_rid() if preview != null else RID(),"contact":preview.get_position() if preview != null else Vector3.ZERO,"normal":preview.get_normal() if preview != null else Vector3.ZERO,"recovery":possible_recovery}

func complete(segment: Dictionary, before: Dictionary, step: int) -> Dictionary:
    if not _current():
        return _status("STALE")
    var after := _observe(before.blocks,false)
    if after.status != "CURRENT" or after.records != before.records:
        return _status("UNKNOWN")
    var p: Vector3 = segment.to
    if not p.is_finite() or segment.from.distance_to(before.start) > EPS or not segment.terrain_hit or segment.hit != before.hit:
        return _status("UNKNOWN")
    for axis in range(3):
        if p[axis]-PAD < before.lower[axis]-EPS or p[axis]+PAD > before.upper[axis]+EPS:
            return _status("UNKNOWN")
    if segment.hit:
        if segment.collider_rid != before.rid or segment.contact_world.distance_to(before.contact) > EPS or segment.normal.distance_to(before.normal) > EPS:
            return _status("UNKNOWN")
        var found := false
        for record in after.records:
            found = found or (record[5] == "SHAPE" and record[3] == segment.collider_rid)
        if not found:
            return _status("UNKNOWN")
    var recovery: bool = before.recovery or (not segment.hit and p.distance_to(before.intended) > EPS)
    var field: Dictionary = host.geometry_query.inspect_scout_swept_field(before.lower,before.upper,p,segment.hit,recovery,revision,generation)
    if not _current():
        return _status("STALE")
    var clear: bool = not recovery and not segment.hit and segment.line_proposal and field.get("continuous_clear",false)
    stats.observed_steps += 1
    stats.clear_steps += int(clear)
    stats.contact_steps += int(segment.hit)
    stats.recovery_unresolved_steps += int(recovery)
    stats.support_candidates += int(field.get("support_candidate",false))
    stats.native_ops += int(field.get("operations",0))
    if not clear and stats.first_unresolved_step == 0:
        stats.first_unresolved_step = step
    return {"status":"CURRENT","continuous_clear":clear,"authorized":false,"certified":false}

func release() -> void:
    if owns and is_instance_valid(terrain):
        terrain.geo7_release_colliders()
    owns = false
    requests.clear()
