extends RefCounted
# Opt-in diagnostic for one unpublished Scout. The solver's unexposed
# iterative recovery is NOT represented as a certified path.
const ORDERED = preload("res://scripts/hydraulics/scout_ordered_motion.gd")
const PAD := 0.027
const EPS := 0.00001
const MAX_RECORDS := 125
# Two points and three int32 values per piece; never silently truncate.
const MAX_ORDERED_PIECES := 8192
var ordered_pairs := PackedVector3Array()
var ordered_meta := PackedInt32Array()
var host: Node
var terrain: Node3D
var revision := -1
var generation := -1
var transform_at_begin: Transform3D
var owns := false
var proof_owner := 0
var proof_meta := PackedInt32Array()
var physical_meta := PackedInt32Array()
var physical_flags := PackedInt32Array()
var physical_normals := PackedVector3Array()
var requests := {}
var last_request_frame := -1
var raw_retry := 0
var raw_next := Vector3.ZERO
var raw_base := Vector3.ZERO
var raw_tangent := Vector3.ZERO
var raw_wait_frame := -1
var last_actual_support := Vector3.ZERO
var pending_detail: Dictionary={}

# Only actual owned contact or a rejected real preview may steer; neither
# this helper nor an uncommitted preview can manufacture a support event.
static func skin_retry_motion(base: Vector3, motion: Vector3, normal: Vector3, attempt: int) -> Vector3:
    if normal.is_finite() and normal.y>0.5 and absf(normal.length()-1.0)<0.001:
        if attempt==1:
            return base.slide(normal)+normal*0.0005
        if attempt==2:
            return base.slide(normal)*0.5+normal*0.00025
    return motion*0.5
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
    if owns and OS.get_environment("HYD_SCOUT_DOM8C_CERTIFIED_TRACE") == "1":
        if OS.get_environment("HYD_SCOUT_DOM8C_ORDERED_TRACE") != "1" or host._dom_next_owner >= 4611686018427387904:
            return false
        var owner: int = host._dom_next_owner
        if not host.geometry_query.ordered_begin(host,owner,revision,generation):
            return false
        host._dom_next_owner += 1
        proof_owner = owner
    return owns

func _current() -> bool:
    return is_instance_valid(host) and is_instance_valid(terrain) and not host.closing and terrain.global_transform == transform_at_begin and host.geometry_query.revision == revision and host.geo7_observation_generation() == generation

func _status(value: String) -> Dictionary:
    return {"status":value,"authorized":false,"certified":false}

func _pending(stage: String, details: Dictionary={}) -> Dictionary:
    pending_detail={"stage":stage,"details":details}
    return _status("PENDING")

func _fail(stage: String, value: String, details: Dictionary = {}) -> Dictionary:
    var failure := {"stage":stage,"status":value,"step":int(stats.observed_steps)+1,"frame":Engine.get_physics_frames(),"details":details}
    stats["failure"] = failure
    print("P_TRAJECTORY DOM8C_SWEPT_GUARD_FAILURE ",failure)
    return {"status":value,"authorized":false,"certified":false,"failure":failure}

# Voxel Tools receives integer voxel positions, not truncated world floats.
# A closed interval touching a boundary includes the neighbor.
static func voxel_bounds(lower: Vector3, upper: Vector3) -> Array[Vector3i]:
    return [Vector3i(lower.floor()),Vector3i(upper.floor())]

# PhysicsBody3D::move_and_collide (Godot ed1daf0bf) can project the
# raw travel onto the requested motion even when no collision is reported.
# This can extend an axis beyond BOTH the raw and intended endpoints.
# Keep both alternatives in the pre-motion observed enclosure. Never infer
# the hidden intermediate recovery path from this projection.
static func projected_travel(motion: Vector3, travel: Vector3) -> Vector3:
    var length := motion.length()
    if length <= 0.00001:
        return Vector3.ZERO
    var direction := motion / length
    return direction * travel.dot(direction)

func _blocks(lower: Vector3, upper: Vector3) -> Array[Vector3i]:
    var voxels := voxel_bounds(lower,upper)
    var lo: Vector3i = terrain.voxel_to_mesh_block_position(voxels[0],0)
    var hi: Vector3i = terrain.voxel_to_mesh_block_position(voxels[1],0)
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
        return _fail("COLLIDER_EPOCH","STALE")
    if blocks.is_empty():
        return _fail("COLLIDER_BOX","UNKNOWN")
    var records := []
    var frame := Engine.get_physics_frames()
    stats.peak_blocks = maxi(stats.peak_blocks,blocks.size())
    for block in blocks:
        if not requests.has(block):
            if not may_request or requests.size() >= MAX_RECORDS:
                return _fail("COLLIDER_REQUEST_LIMIT","RESOURCE_LIMIT",{"block":block,"request_count":requests.size(),"may_request":may_request})
            if last_request_frame == frame:
                return _pending("REQUEST_FRAME_THROTTLE",{"block":block})
            last_request_frame = frame
            var ask: Dictionary = terrain.geo7_request_collider(block)
            if ask.get("status") != "REQUESTED":
                # No ticket admitted yet (e.g. async update in flight). Retry
                # at most once per physics frame, within the original deadline.
                return _pending("COLLIDER_REQUEST_NOT_ADMITTED",{"block":block,"status":ask.get("status","MISSING")})
            if int(ask.get("request",0)) <= 0:
                return _fail("COLLIDER_REQUEST_ID","UNKNOWN",{"block":block,"response":ask})
            requests[block] = ask.request
            stats.requests += 1
            return _pending("COLLIDER_REQUESTED",{"block":block,"request":requests[block]})
        var r: Dictionary = terrain.geo7_observe_collider(block,requests[block])
        if r.get("status") != "CURRENT":
            if r.get("status") == "PENDING" and may_request:
                return _pending("COLLIDER_RECEIPT_PENDING",{"block":block,"request":requests[block],"receipt_stage":r.get("stage",-1)})
            return _fail("COLLIDER_OBSERVE","STALE" if r.get("status") == "STALE" else "UNKNOWN",{"block":block,"request":requests[block],"response":r,"before_motion":may_request})
        if r.get("request") != requests[block] or r.get("generation") != generation or r.get("physics_frame") != frame or r.get("authorized",true) or r.get("certified",true):
            return _fail("COLLIDER_RECEIPT_IDENTITY","UNKNOWN",{"block":block,"response":r,"expected_generation":generation,"expected_frame":frame})
        if r.get("kind") == "SHAPE":
            if not r.body.is_valid() or not r.shape.is_valid():
                return _fail("COLLIDER_SHAPE_RID","UNKNOWN",{"block":block,"response":r})
        elif r.get("kind") != "EXPLICIT_EMPTY" or r.body.is_valid() or r.shape.is_valid():
            return _fail("COLLIDER_EMPTY_RID","UNKNOWN",{"block":block,"response":r})
        records.append([block,r.request,r.generation,r.body,r.shape,r.kind,r.installed_frame,r.physics_frame])
    return {"status":"CURRENT","records":records}

static func ordered_step_fits(used: int, recovery_points: int) -> bool:
    return used>=0 and recovery_points>=1 and recovery_points<=5 and used+recovery_points+1<=MAX_ORDERED_PIECES

func prepare(body: CharacterBody3D, motion: Vector3) -> Dictionary:
    pending_detail={}
    if not _current() or not motion.is_finite():
        return _fail("PREPARE_EPOCH_OR_MOTION","STALE",{"motion":motion})
    var raw_mode: bool = body.raw_ordered_motion
    var skin: bool = body.skin_proxy
    var pad: float = body.motion_coverage_pad()
    if skin and (not raw_mode or not body.collision_proxy_current()):
        return _fail("SKIN_PROXY_SHAPE","UNKNOWN")
    if raw_mode:
        if proof_owner == 0:
            return _fail("RAW_PROOF_REQUIRED","UNKNOWN")
        if raw_retry == 0:
            raw_base = motion
            raw_next = motion
            raw_tangent = Vector3.ZERO
        elif not motion.is_equal_approx(raw_base):
            return _fail("RAW_RETRY_IDENTITY","UNKNOWN")
        if raw_wait_frame == Engine.get_physics_frames():
            return _pending("RAW_REPLAN_FRAME",{"retry":raw_retry})
        motion = raw_next
    var start := terrain.to_local(body.global_position)
    var intended := start+motion
    var lower := start.min(intended)-Vector3.ONE*pad
    var upper := start.max(intended)+Vector3.ONE*pad
    var observed := _observe(_blocks(lower,upper),true)
    if observed.status != "CURRENT":
        stats.waits += int(observed.status == "PENDING")
        return observed
    var params := PhysicsTestMotionParameters3D.new()
    params.from = body.global_transform
    params.motion = motion
    params.margin = 0.002 if raw_mode else 0.001
    params.max_collisions = 1
    params.recovery_as_collision = false
    var raw := PhysicsTestMotionResult3D.new()
    var raw_hit := PhysicsServer3D.body_test_motion(body.get_rid(),params,raw)
    var preview := body.move_and_collide(motion,true,params.margin)
    if preview != null and (not raw_hit or raw.get_collision_count() == 0 or raw.get_collider_rid(0) != preview.get_collider_rid()):
        return _fail("RAW_PREVIEW_CONTACT","UNKNOWN",{"start":start,"motion":motion,"raw_hit":raw_hit,"raw_count":raw.get_collision_count(),"raw_rid":raw.get_collider_rid(0) if raw.get_collision_count()>0 else RID(),"preview_rid":preview.get_collider_rid()})
    var ordered := {}
    if body.ordered_motion:
        ordered = body.call("geo7_trace_motion_raw" if raw_mode else "geo7_trace_motion",motion,true)
        if not ORDERED.valid(ordered,body.get_rid(),Engine.get_physics_frames(),true,body.global_position,motion):
            return _fail("ORDERED_PREVIEW_INVALID","UNKNOWN",{"trace":ordered})
        if ordered.hit != (preview != null) or ordered.raw_travel.distance_to(raw.get_travel())>EPS or (preview != null and (ordered.collider_rid!=preview.get_collider_rid() or (not raw_mode and ordered.adjusted_travel.distance_to(preview.get_travel())>EPS) or ordered.contact.distance_to(preview.get_position())>EPS or ordered.normal.distance_to(preview.get_normal())>EPS)):
            return _fail("ORDERED_PREVIEW_DISAGREES","UNKNOWN",{"trace":ordered})
        if raw_mode and (not ordered.get("raw_mode",false) or ordered.raw_travel != ordered.adjusted_travel):
            return _fail("ORDERED_PREVIEW_DISAGREES","UNKNOWN",{"trace":ordered})
    var recovery := raw.get_travel()-motion*raw.get_collision_safe_fraction()
    var sphere := SphereShape3D.new()
    sphere.radius = body.collision_proxy_radius()
    var query := PhysicsShapeQueryParameters3D.new()
    query.shape = sphere
    query.transform = body.global_transform
    query.margin = 0.002
    query.collision_mask = 1
    query.exclude = [body.get_rid()]
    var overlap := not body.get_world_3d().direct_space_state.intersect_shape(query,1).is_empty()
    var adjusted: Vector3 = start+(ordered.raw_travel if raw_mode else (preview.get_travel() if preview != null else motion))
    var raw_end := start+raw.get_travel()
    var projected_end := start+projected_travel(motion,raw.get_travel())
    var possible_recovery := overlap or recovery.length() > EPS or raw_hit != (preview != null)
    # Observable endpoints only. Hidden intermediate recovery remains unresolved.
    for p in [start+recovery,start+recovery+motion,raw_end,projected_end,adjusted]:
        if not p.is_finite():
            return _fail("OBSERVED_ENDPOINT_NONFINITE","UNKNOWN",{"start":start,"motion":motion,"endpoint":p})
        lower = lower.min(p-Vector3.ONE*pad)
        upper = upper.max(p+Vector3.ONE*pad)
    if preview != null:
        var contact := terrain.to_local(preview.get_position())
        lower = lower.min(contact-Vector3.ONE*pad)
        upper = upper.max(contact+Vector3.ONE*pad)
    if not ordered.is_empty():
        for world in ORDERED.enclosure_points(ordered):
            var local := terrain.to_local(world)
            if not local.is_finite():
                return _fail("ORDERED_ENCLOSURE_NONFINITE","UNKNOWN")
            lower = lower.min(local-Vector3.ONE*pad)
            upper = upper.max(local+Vector3.ONE*pad)
    var lo := Vector3i(lower.floor())
    var hi := Vector3i(upper.floor())
    if hi.x-lo.x > 4 or hi.y-lo.y > 4 or hi.z-lo.z > 4 or not host.geometry_query.scout_region_available(lo,hi,revision,generation):
        return _fail("OBSERVED_REGION_UNAVAILABLE","UNKNOWN",{"lower":lower,"upper":upper,"lo":lo,"hi":hi})
    var blocks := _blocks(lower,upper)
    observed = _observe(blocks,true)
    if observed.status != "CURRENT":
        stats.waits += int(observed.status == "PENDING")
        return observed
    if not ordered.is_empty() and not ORDERED.owned(ordered,observed.records):
        return _fail("ORDERED_PREVIEW_RID_NOT_OWNED","UNKNOWN",{"trace":ordered,"records":observed.records})
    if not ordered.is_empty() and not ordered_step_fits(ordered_pairs.size()/2,ordered.recovery_points.size()):
        return _fail("ORDERED_LEDGER_LIMIT","RESOURCE_LIMIT",{"pieces":ordered_pairs.size()/2,"required":ordered.recovery_points.size()+1,"before_motion":true})
    if raw_mode:
        var physical: Dictionary = host.geometry_query.ordered_physical(proof_owner,start,adjusted)
        stats.native_ops += int(physical.get("operations",0))
        stats["raw_prechecks"] = int(stats.get("raw_prechecks",0))+1
        if physical.get("status") != "OBSERVED":
            return _fail("RAW_PHYSICAL_INPUT","UNKNOWN",physical)
        if int(physical.get("physical",3)) != 0:
            stats["raw_rejections"] = int(stats.get("raw_rejections",0))+1
            if not stats.has("raw_first_rejection"):
                stats["raw_first_rejection"] = {"step":int(stats.observed_steps)+1,"from":start,"to":adjusted,"physical":physical.get("physical"),"motion":motion}
            # Conservative, bounded replanning. A contact normal from a
            # rejected cast is only a steering input, never actual support.
            if ordered.hit and ordered.normal.y>0.5 and ordered.normal.is_finite():
                raw_tangent = raw_base.slide(ordered.normal)
            raw_retry += 1
            if raw_retry>=8:
                return _fail("RAW_PHYSICAL_REPLAN_EXHAUSTED","INCONCLUSIVE",{"physical":physical,"start":start,"end":adjusted,"attempts":raw_retry})
            if skin:
                var steering_normal: Vector3 = ordered.normal if ordered.hit and ordered.normal.y>0.5 else last_actual_support
                raw_next = skin_retry_motion(raw_base,motion,steering_normal,raw_retry)
            elif raw_retry==3 and raw_tangent.length()>EPS:
                raw_next = raw_tangent
            else:
                raw_next = motion*0.5
            raw_wait_frame = Engine.get_physics_frames()
            return _pending("RAW_REPLAN_FRAME",{"retry":raw_retry})
        stats["raw_preclear"] = int(stats.get("raw_preclear",0))+1
    return {"status":"CURRENT","raw_mode":raw_mode,"skin_proxy":skin,"recovery_rest_mode":body.recovery_rest_mode,"proxy_radius":body.collision_proxy_radius(),"pad":pad,"selected_motion":motion if raw_mode else null,"start":start,"intended":intended,"lower":lower,"upper":upper,"blocks":blocks,"records":observed.records,"hit":preview != null,"rid":preview.get_collider_rid() if preview != null else RID(),"contact":preview.get_position() if preview != null else Vector3.ZERO,"normal":preview.get_normal() if preview != null else Vector3.ZERO,"recovery":possible_recovery,"raw_end":raw_end,"projected_end":projected_end,"preview_end":adjusted,"raw_hit":raw_hit,"ordered":ordered}

# A recovery normal comes from the actual owned solver contact pair,
# never the path direction. Every relevant contribution must agree.
# A zero delta alone is not a normal; conflicting planes remain unknown.
static func recovery_normal(receipt: Dictionary, iteration: int) -> Vector3:
    var normal := Vector3.ZERO
    for c in receipt.corrections:
        if iteration >= 0 and int(c[0]) != iteration:
            continue
        var pair: Vector3 = c[4]-c[3]
        var delta: Vector3 = c[5]
        if pair.length() <= EPS:
            if delta.length() > EPS:
                return Vector3.ZERO
            continue
        var n := pair.normalized()
        if delta.length() > EPS and delta.normalized().dot(n)<0.999999:
            return Vector3.ZERO
        if normal != Vector3.ZERO and normal.dot(n)<0.999999:
            return Vector3.ZERO
        normal = n
    return normal

# A nonzero actual recovery correction is an observed solver contact, even
# when the later cast reports no hit. Select one owned upward contact that
# is still within the actual proxy enclosure at the committed endpoint and
# was opposed to the requested motion. Other contacts remain in the ledger;
# this does not manufacture a common geometry normal or certify support.
static func recovery_contact(actual: Dictionary, records: Array, pad: float) -> Dictionary:
    if actual.get("test_only",true) or not actual.get("raw_mode",false) or actual.get("hit",true):
        return {}
    if not ORDERED.valid(actual,actual.get("body",RID()),Engine.get_physics_frames(),false,actual.get("start",Vector3.ZERO),actual.get("motion",Vector3.ZERO)) or not ORDERED.owned(actual,records):
        return {}
    var best := {}
    var strongest := 0.0
    for c in actual.corrections:
        var pair: Vector3 = c[4]-c[3]
        var delta: Vector3 = c[5]
        if pair.length()<=EPS or delta.length()<=EPS:
            continue
        var n := pair.normalized()
        if n.y<=0.5 or delta.normalized().dot(n)<0.999999 or actual.motion.dot(n)>=-EPS:
            continue
        var offset: Vector3 = actual.actual_end-c[4]
        if offset.length()>pad+EPS or offset.dot(n)<=0.0:
            continue
        if delta.length()>strongest:
            strongest = delta.length()
            best = {"status":"OBSERVED","authorized":false,"certified":false,"normal":n,"point":c[4],"rid":c[1],"shape_index":c[2],"iteration":c[0],"correction":delta,"physics_frame":actual.physics_frame}
    return best

func complete(segment: Dictionary, before: Dictionary, step: int) -> Dictionary:
    if not _current():
        return _fail("COMPLETE_EPOCH","STALE")
    var after := _observe(before.blocks,false)
    if after.status != "CURRENT":
        return after
    if after.records != before.records:
        return _fail("POST_RECEIPTS_CHANGED","UNKNOWN",{"before":before.records,"after":after.records})
    var p: Vector3 = segment.to
    var pad: float = before.get("pad",PAD)
    if before.get("skin_proxy",false) and (not segment.get("skin_proxy_current",false) or absf(float(segment.get("proxy_radius",0))-float(before.proxy_radius))>EPS):
        return _fail("SKIN_PROXY_CHANGED","UNKNOWN")
    if not p.is_finite() or segment.from.distance_to(before.start) > EPS or not segment.terrain_hit or segment.hit != before.hit:
        return _fail("ACTUAL_MOTION_IDENTITY","UNKNOWN",{"start":before.start,"actual_from":segment.from,"actual_to":p,"expected_hit":before.hit,"actual_hit":segment.hit,"terrain_hit":segment.terrain_hit})
    for axis in range(3):
        if p[axis]-pad < before.lower[axis]-EPS or p[axis]+pad > before.upper[axis]+EPS:
            return _fail("ACTUAL_ENDPOINT_OUTSIDE","UNKNOWN",{"axis":axis,"actual":p,"lo":before.lower,"hi":before.upper,"raw":before.raw_end,"projected":before.projected_end,"preview":before.preview_end})
    # No contact result is returned by the high-level move API, but its
    # displacement still must match an observed engine alternative.
    if not segment.hit and p.distance_to(before.raw_end)>EPS and p.distance_to(before.projected_end)>EPS:
        return _fail("NO_HIT_TRAVEL_MISMATCH","UNKNOWN",{"actual":p,"raw":before.raw_end,"projected":before.projected_end,"intended":before.intended})
    if before.get("raw_mode",false):
        var actual_solver: Dictionary = segment.get("ordered_solver",{})
        if not actual_solver.get("raw_mode",false) or actual_solver.get("raw_travel") != actual_solver.get("adjusted_travel") or p.distance_to(before.raw_end)>EPS:
            return _fail("RAW_COMMIT_IDENTITY","UNKNOWN",{"actual":p,"raw":before.raw_end})
        var physical: Dictionary = host.geometry_query.ordered_physical(proof_owner,segment.from,p)
        stats.native_ops += int(physical.get("operations",0))
        if physical.get("status") != "OBSERVED" or int(physical.get("physical",3)) != 0:
            return _fail("RAW_POST_PHYSICAL","UNKNOWN",physical)
        stats["raw_postclear"] = int(stats.get("raw_postclear",0))+1
        stats["raw_replans_committed"] = int(stats.get("raw_replans_committed",0))+int(raw_retry>0)
        raw_retry = 0
        raw_wait_frame = -1
    if segment.hit:
        if p.distance_to(before.preview_end)>EPS:
            return _fail("PREVIEW_TRAVEL_MISMATCH","UNKNOWN",{"actual":p,"preview":before.preview_end})
        if segment.collider_rid != before.rid or segment.contact_world.distance_to(before.contact) > EPS or segment.normal.distance_to(before.normal) > EPS:
            return _fail("ACTUAL_CONTACT_MISMATCH","UNKNOWN",{"actual_rid":segment.collider_rid,"preview_rid":before.rid,"actual_point":segment.contact_world,"preview_point":before.contact,"actual_normal":segment.normal,"preview_normal":before.normal})
        var found := false
        for record in after.records:
            found = found or (record[5] == "SHAPE" and record[3] == segment.collider_rid)
        if not found:
            return _fail("CONTACT_RID_NOT_COVERED","UNKNOWN",{"rid":segment.collider_rid,"records":after.records,"contact":segment.contact_world})
    var ordered: Dictionary = before.get("ordered",{})
    var recovery_witness := {}
    if not ordered.is_empty():
        var actual: Dictionary = segment.get("ordered_solver",{})
        if not ORDERED.valid(actual,ordered.body,Engine.get_physics_frames(),false,ordered.start,ordered.motion) or not ORDERED.same(ordered,actual) or not ORDERED.owned(actual,after.records) or terrain.to_local(actual.actual_end).distance_to(p)>EPS:
            return _fail("ORDERED_ACTUAL_DISAGREES","UNKNOWN",{"preview":ordered,"actual":actual})
        if before.get("recovery_rest_mode",false) and not segment.hit:
            recovery_witness = recovery_contact(actual,after.records,pad)
        for world in ORDERED.enclosure_points(actual):
            var point := terrain.to_local(world)
            for axis in range(3):
                if point[axis]-pad<before.lower[axis]-EPS or point[axis]+pad>before.upper[axis]+EPS:
                    return _fail("ORDERED_ACTUAL_OUTSIDE","UNKNOWN",{"point":point,"axis":axis})
        # Existing owner snapshot/C5 classifier for every chronological
        # recovery segment, returned cast and actual node chord. Unsafe
        # probes are covered but NEVER counted as applied movement.
        var points: PackedVector3Array = actual.recovery_points
        var pieces: Array[Array] = []
        for i in range(1,points.size()):
            pieces.append([points[i-1],points[i],true,0,i-1])
        pieces.append([points[points.size()-1],actual.start+actual.raw_travel,actual.hit or points.size()>1,1])
        pieces.append([actual.start,actual.actual_end,actual.hit or points.size()>1 or before.recovery,2])
        if ordered_pairs.size()/2+pieces.size()>MAX_ORDERED_PIECES:
            return _fail("ORDERED_LEDGER_LIMIT","RESOURCE_LIMIT",{"pieces":ordered_pairs.size()/2})
        var resolved := 0
        var unresolved := 0
        for piece in pieces:
            var a := terrain.to_local(piece[0])
            var b := terrain.to_local(piece[1])
            var witness: Dictionary = host.geometry_query.inspect_scout_swept_field(a.min(b)-Vector3.ONE*PAD,a.max(b)+Vector3.ONE*PAD,b,actual.hit,bool(piece[2]),revision,generation)
            var piece_clear: bool = witness.get("continuous_clear",false)
            ordered_pairs.append(a)
            ordered_pairs.append(b)
            ordered_meta.append(step)
            ordered_meta.append(int(piece[3]))
            ordered_meta.append(int(piece_clear))
            if piece_clear:
                resolved += 1
            else:
                unresolved += 1
            stats.native_ops += int(witness.get("operations",0))
            if proof_owner != 0:
                var kind: int = piece[3]
                var recovery: bool = kind == 0 or points.size()>1 or (kind==2 and before.recovery)
                # A solver contact normal is evidence; an arbitrary motion
                # direction or a projected no-hit endpoint is not.
                var normal: Vector3 = actual.normal if actual.hit else Vector3.ZERO
                if kind==0:
                    normal = recovery_normal(actual,int(piece[4]))
                elif recovery and points.size()>1:
                    var recovery_n := recovery_normal(actual,-1)
                    if not actual.hit:
                        normal = recovery_n
                    elif recovery_n==Vector3.ZERO or normal.dot(recovery_n)<0.999999:
                        normal = Vector3.ZERO
                var proof: Dictionary = host.geometry_query.ordered_piece(proof_owner,step,kind,a,b,actual.hit,recovery,normal)
                stats.native_ops += int(proof.get("operations",0))
                if proof.get("status") != "OBSERVED":
                    return _fail("NATIVE_ORDERED_CERTIFICATE",str(proof.get("status","UNKNOWN")),proof)
                proof_meta.append(int(proof.get("capsule",3)))
                proof_meta.append(int(proof.get("contact_witness",4)))
                proof_meta.append(int(proof.get("eligible",false)))
                physical_meta.append(int(proof.get("physical",2)))
                physical_meta.append(int(proof.get("support_normal",false)))
                physical_flags.append(int(actual.hit))
                physical_flags.append(int(recovery))
                physical_normals.append(normal)
        if not _current():
            return _fail("ORDERED_C5_EPOCH","STALE")
        stats["ordered_steps"] = int(stats.get("ordered_steps",0))+1
        stats["ordered_recovery_transforms"] = int(stats.get("ordered_recovery_transforms",0))+points.size()-1
        stats["ordered_corrections"] = int(stats.get("ordered_corrections",0))+actual.corrections.size()
        stats["ordered_segments"] = int(stats.get("ordered_segments",0))+pieces.size()
        stats["ordered_clear_segments"] = int(stats.get("ordered_clear_segments",0))+resolved
        stats["ordered_unresolved_segments"] = int(stats.get("ordered_unresolved_segments",0))+unresolved
    var recovery: bool = before.recovery or (not ordered.is_empty() and ordered.recovery_points.size()>1) or (not segment.hit and p.distance_to(before.intended) > EPS)
    var field: Dictionary = host.geometry_query.inspect_scout_swept_field(before.lower,before.upper,p,segment.hit,recovery,revision,generation)
    if not _current():
        return _fail("C5_CAPTURE_EPOCH","STALE")
    var clear: bool = not recovery and not segment.hit and segment.line_proposal and field.get("continuous_clear",false)
    if before.get("skin_proxy",false):
        stats["skin_steps"] = int(stats.get("skin_steps",0))+1
        stats["skin_radius"] = before.proxy_radius
        stats["skin_enclosure_pad"] = pad
        # Preserve only the latest actual owned contact for next-step steering.
        if segment.hit and segment.normal.y>0.5:
            last_actual_support = segment.normal
    stats.observed_steps += 1
    stats.clear_steps += int(clear)
    stats.contact_steps += int(segment.hit)
    stats.recovery_unresolved_steps += int(recovery)
    stats.support_candidates += int(field.get("support_candidate",false))
    stats.native_ops += int(field.get("operations",0))
    stats["last_observed"] = {"step":step,"from":segment.from,"to":p,"hit":segment.hit,"recovery":recovery,"clear":clear,"envelope":field.get("envelope","UNKNOWN"),"blocks":before.blocks}
    if not segment.hit and p.distance_to(before.raw_end)>EPS and p.distance_to(before.projected_end)<=EPS:
        stats["projected_no_hit_steps"] = int(stats.get("projected_no_hit_steps",0))+1
    if not clear and stats.first_unresolved_step == 0:
        stats.first_unresolved_step = step
    return {"status":"CURRENT","continuous_clear":clear,"authorized":false,"certified":false,"recovery_contact":recovery_witness}

func release() -> void:
    if proof_owner != 0 and is_instance_valid(host):
        host.geometry_query.ordered_cancel(proof_owner)
        proof_owner = 0
    if owns and is_instance_valid(terrain):
        terrain.geo7_release_colliders()
    owns = false
    requests.clear()
