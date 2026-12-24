extends Node
const SWEPT_GUARD = preload("res://scripts/hydraulics/scout_collider_swept_guard.gd")
var swept_guard: RefCounted
const BACKEND = preload("res://scripts/scout_native_backend.gd")
var runtime: Node
var body: CharacterBody3D
var request: Dictionary
var result := {"status":"PENDING","authorized":false,"certified":false}
var steps := 0
var waiting_dom := false
var awaiting_proof := false
var proof_extra: Dictionary = {}
var proof_terminal_status := "SPILL_REST_CANDIDATE"
var trace := PackedVector3Array()
var accepted_trace := PackedVector3Array()
var linear_proposal := PackedVector3Array()
var linear_closed := false
# Bounded chronological contact nominations, not certified storage.
var spill_contacts: Array[Dictionary] = []
var spill_contacts_overflow := false

func _unpublished_motion() -> bool:
    return request.get("unpublished_spill",false) or request.get("unpublished_seed",false)

func begin(host: Node, spec: Dictionary) -> void:
    runtime = host
    request = spec.duplicate(true)
    body = BACKEND.new()
    body.skin_proxy = _unpublished_motion() and OS.get_environment("HYD_SCOUT_DOM8C_SKIN_PROXY") == "1" and OS.get_environment("HYD_SCOUT_DOM8C_RAW_MOTION") == "1" and OS.get_environment("HYD_SCOUT_DOM8C_COLLIDER_TRACE") == "1" and OS.get_environment("HYD_SCOUT_DOM8C_ORDERED_TRACE") == "1" and OS.get_environment("HYD_SCOUT_DOM8C_CERTIFIED_TRACE") == "1"
    body.lab_seed_proxy = request.get("unpublished_seed",false) and OS.get_environment("HYD_SCOUT_VISUAL_LAB")=="1"
    body.recovery_rest_mode = body.skin_proxy and OS.get_environment("HYD_SCOUT_DOM8C_RECOVERY_SUPPORT") == "1"
    add_child(body)
    body.setup(runtime.terrain, request.start, request.velocity)
    trace.append(request.start)
    accepted_trace.append(request.start)
    if _unpublished_motion():
        linear_proposal.append(request.start)
        if OS.get_environment("HYD_SCOUT_DOM8C_COLLIDER_TRACE") == "1":
            swept_guard = SWEPT_GUARD.new()
            body.ordered_motion = OS.get_environment("HYD_SCOUT_DOM8C_ORDERED_TRACE") == "1"
            body.raw_ordered_motion = OS.get_environment("HYD_SCOUT_DOM8C_RAW_MOTION") == "1"
            if body.raw_ordered_motion and (not body.ordered_motion or not body.has_method("geo7_trace_motion_raw") or OS.get_environment("HYD_SCOUT_DOM8C_CERTIFIED_TRACE") != "1"):
                finish("UNKNOWN")
                return
            if (body.ordered_motion and not body.has_method("geo7_trace_motion")) or not swept_guard.begin(runtime,request.revision,request.generation):
                finish("UNKNOWN")

func _exit_tree() -> void:
    if swept_guard != null:
        swept_guard.release()

func finish(status: String, extra: Dictionary = {}) -> void:
    var failure: Dictionary = extra.get("failure",{})
    var guarded_prefix: bool = steps>0 and ((status == "INCONCLUSIVE" and failure.get("stage")=="RAW_PHYSICAL_REPLAN_EXHAUSTED") or (status == "RESOURCE_LIMIT" and failure.get("stage")=="ORDERED_LEDGER_LIMIT" and failure.get("details",{}).get("before_motion",false)))
    if (status == "SPILL_REST_CANDIDATE" or guarded_prefix) and swept_guard != null and swept_guard.proof_owner != 0 and not extra.has("route_certificate"):
        if runtime.geometry_query.ordered_seal(swept_guard.proof_owner,steps,swept_guard.ordered_pairs.size()/2):
            awaiting_proof = true
            proof_terminal_status = status
            proof_extra = extra.duplicate(true)
            return
        status = "UNKNOWN"
    result = extra.duplicate(true)
    result["trace"] = trace
    result["accepted_trace"] = accepted_trace
    if is_instance_valid(body) and body.lab_seed_proxy:
        result["lab_motion"] = body.lab_motion_stats.duplicate(true)
    if _unpublished_motion():
        result["linear_proposal"] = linear_proposal
        result["linear_closed"] = linear_closed
        result["spill_contacts"] = spill_contacts.duplicate(true)
        result["spill_contacts_overflow"] = spill_contacts_overflow
    if swept_guard != null:
        result["collider_swept"] = swept_guard.stats.duplicate(true)
        if body != null and body.ordered_motion:
            result["ordered_pairs"] = swept_guard.ordered_pairs
            result["ordered_meta"] = swept_guard.ordered_meta
            result["ordered_certificate_meta"] = swept_guard.proof_meta
            result["ordered_physical_meta"] = swept_guard.physical_meta
            result["ordered_physical_flags"] = swept_guard.physical_flags
            result["ordered_physical_normals"] = swept_guard.physical_normals
        swept_guard.release()
    result.merge({"status":status,"authorized":false,"certified":false,"steps":steps}, true)
    if is_instance_valid(body):
        body.queue_free()
        body = null
    set_physics_process(false)

func _physics_process(_delta: float) -> void:
    if runtime.closing or runtime.geometry_query.revision != request.revision or runtime.geo7_observation_generation() != request.generation:
        finish("STALE")
        return
    if request.get("unpublished_seed",false) and not runtime.hybrid_seed_observation_live(self):
        finish("CANCELLED")
        return
    if request.get("unpublished_spill",false):
        if not runtime.hybrid_spill_cursor_live():
            finish("CANCELLED")
            return
        var observer = request.get("spill_observer")
        if not is_instance_valid(observer) or not observer.spill_observation_valid(request.revision, request.generation, request.spill_observation_id):
            finish("STALE")
            return
    if request.get("spill_observation",false) and Time.get_ticks_msec() > int(request.deadline):
        finish("TIMEOUT")
        return
    if awaiting_proof:
        var proof: Dictionary = runtime.geometry_query.ordered_take(swept_guard.proof_owner)
        if proof.get("status") != "PENDING":
            if proof_terminal_status != "SPILL_REST_CANDIDATE":
                proof["prefix_geometry"] = proof.get("full_geometry",false)
                proof["prefix_only"] = true
                proof["full_geometry"] = false
            proof_extra["route_certificate"] = proof
            awaiting_proof = false
            finish(proof_terminal_status if proof.get("status") == "VALIDATED" else str(proof.get("status","UNKNOWN")),proof_extra)
        return
    if runtime._session_scan_owner != 0:
        if Time.get_ticks_msec() > int(request.deadline):
            finish("TIMEOUT")
        return
    if waiting_dom:
        var failure: Dictionary = runtime.hybrid_additional_failure()
        if not failure.is_empty():
            finish("RESOURCE_LIMIT", {"domain_failure":failure})
            return
        if runtime._geo7_dom_draining and not runtime._additional_failed.is_empty():
            return
        var dom: Dictionary = runtime.geo7_dom_result()
        if dom.get("publication_status",0) == 1 and int(dom.get("domain",0)) != int(request.source):
            finish("REST_CANDIDATE", {"domain":dom})
        elif dom.get("status") in ["STALE","CANCELLED","RESOURCE_LIMIT","UNKNOWN"]:
            finish("UNKNOWN")
        elif Time.get_ticks_msec() > int(request.deadline):
            runtime.geo7_cancel_dom_request()
            finish("TIMEOUT")
        return
    for i in range(1 if request.get("unpublished_seed",false) else 4):
        var proof_active: bool = swept_guard != null and swept_guard.proof_owner != 0
        if not runtime.hybrid_physics_can_step(4096 if proof_active else 1):
            return
        var started := Time.get_ticks_usec()
        var prior_native: int = int(swept_guard.stats.native_ops) if proof_active else 0
        const DT := 1.0/120.0
        var coverage: Dictionary = body.inspect_motion_coverage(runtime, DT, request.gravity, request.revision, request.generation)
        if coverage.status != "DATA_AVAILABLE":
            runtime.hybrid_charge_physics(Time.get_ticks_usec()-started,1+int(swept_guard.stats.native_ops)-prior_native if proof_active else 1)
            finish(coverage.status,{"failure":{"stage":"MOTION_DATA_COVERAGE","step":steps+1,"detail":coverage}} if swept_guard != null else {})
            return
        var prepared := {}
        if swept_guard != null:
            var next_velocity: Vector3 = body.next_motion_velocity(DT,request.gravity)
            prepared = swept_guard.prepare(body,next_velocity*DT)
            if prepared.status != "CURRENT":
                runtime.hybrid_charge_physics(Time.get_ticks_usec()-started,1+int(swept_guard.stats.native_ops)-prior_native if proof_active else 1)
                if prepared.status != "PENDING":
                    finish(prepared.status,{"failure":prepared.get("failure",{"stage":"PREPARE","step":steps+1})})
                return
        var segment: Dictionary = body.advance(DT, request.gravity, request.drag, prepared.get("selected_motion",null))
        var swept_clear := true
        var recovery_contact := {}
        if swept_guard != null:
            var observed: Dictionary = swept_guard.complete(segment,prepared,steps+1)
            if observed.status != "CURRENT":
                runtime.hybrid_charge_physics(Time.get_ticks_usec()-started,1+int(swept_guard.stats.native_ops)-prior_native if proof_active else 1)
                finish(observed.status,{"failure":observed.get("failure",{"stage":"COMPLETE","step":steps+1})})
                return
            swept_clear = observed.get("continuous_clear",false)
            recovery_contact = observed.get("recovery_contact",{})
        steps += 1
        trace.append(segment.to)
        var status := ""
        var extra := {}
        var contact_check: Dictionary = body.inspect_contact_sdf(runtime, segment, request.revision, request.generation) if segment.hit else {}
        if not segment.terrain_hit or runtime.geometry_query.revision != request.revision or runtime.geo7_observation_generation() != request.generation:
            status = "UNKNOWN"
            if swept_guard != null:
                extra = {"failure":{"stage":"ACTUAL_TERRAIN_EPOCH","step":steps,"segment":segment}}
        elif segment.hit and contact_check.status != "CONSISTENT":
            status = "UNKNOWN"
            if swept_guard != null:
                extra = {"failure":{"stage":"CONTACT_SDF","step":steps,"segment":segment,"detail":contact_check}}
        elif _unpublished_motion():
            if body.recovery_rest_mode:
                # The correction contact has already passed actual receipt,
                # shape ownership, coverage, epoch and physical postcheck.
                # Match the same signed contact-SDF diagnostic as cast hits.
                var verified := {}
                if not recovery_contact.is_empty():
                    var check: Dictionary = body.inspect_contact_point_sdf(runtime,recovery_contact.point,recovery_contact.normal,request.revision,request.generation)
                    swept_guard.stats["recovery_contact_candidates"] = int(swept_guard.stats.get("recovery_contact_candidates",0))+1
                    if check.status=="CONSISTENT":
                        verified = recovery_contact
                        swept_guard.last_actual_support = recovery_contact.normal
                    else:
                        swept_guard.stats["recovery_contact_unresolved"] = int(swept_guard.stats.get("recovery_contact_unresolved",0))+1
                    # Charge the three geometry queries to this dispatch.
                    swept_guard.stats.native_ops += 3
                body.finalize_verified_motion(segment,verified,DT,request.drag)
                swept_guard.stats["recovery_support_steps"] = int(swept_guard.stats.get("recovery_support_steps",0))+int(segment.has("recovery_support"))
                swept_guard.stats["rest_window_steps"] = segment.rest_window_steps
                swept_guard.stats["rest_window_support"] = segment.rest_window_support
                swept_guard.stats["rest_window_peak"] = maxi(int(swept_guard.stats.get("rest_window_peak",0)),segment.rest_window_steps)
                if runtime.geometry_query.revision != request.revision or runtime.geo7_observation_generation() != request.generation:
                    runtime.hybrid_charge_physics(Time.get_ticks_usec()-started,1+int(swept_guard.stats.native_ops)-prior_native)
                    finish("STALE")
                    return
            if segment.hit or segment.has("recovery_support"):
                var seed := Vector3i((Vector3(segment.to)*16.0).floor()) + Vector3i(0,2,0)
                var root := Vector3i((Vector3(seed)/16.0).floor())
                if spill_contacts.is_empty() or spill_contacts.back()["root"] != root:
                    if spill_contacts.size() < 16:
                        var nomination := {"root":root,"seed":seed,"step":steps,"linear_prefix":linear_proposal.size(),"rest":segment.rest}
                        if body.recovery_rest_mode:
                            nomination["support_origin"] = "CAST" if segment.hit else "RECOVERY"
                        spill_contacts.append(nomination)
                    else:
                        spill_contacts_overflow = true
            # Unpublished source excludes no published owner. Possible
            # storage terminates the raw proposal, never authorizes a drain.
            var gate: Dictionary = runtime.session.inspect_unpublished_spill_segment(segment.from, segment.to, request.revision, request.generation)
            if gate.get("status") != "CLEAR":
                status = "POSSIBLE_STORAGE" if gate.get("status") == "POSSIBLE_STORAGE" else "UNKNOWN"
                extra = {"segment":segment}
                if swept_guard != null:
                    extra["failure"] = {"stage":"STORAGE_GATE","step":steps,"detail":gate}
            elif segment.rest:
                status = "SPILL_REST_CANDIDATE"
                extra = {"segment":segment}
            elif steps >= 20000 or segment.distance >= 400.0:
                status = "LIMIT"
        else:
            var candidate: Dictionary = runtime.session.inspect_scout_segment(segment.from, segment.to, request.source, request.material, request.revision)
            if candidate.get("status") == "CANDIDATE" and not candidate.get("authorized",true):
                status = "RECEIVER_CANDIDATE"
                extra = {"receiver":candidate,"segment":segment}
            elif candidate.get("status") != "CLEAR":
                status = "UNKNOWN"
            elif segment.rest and request.get("spill_observation",false):
                status = "SPILL_REST_CANDIDATE"
                extra = {"segment":segment}
            elif segment.rest:
                # Start with a bounded local witness around the actual rest seed.
                # This is not a spill-height or full reservoir extent certificate.
                var seed_root := Vector3i((Vector3(segment.to) + Vector3(0,0.125,0)).floor())
                var lo := seed_root - Vector3i(3,2,3)
                var hi := seed_root + Vector3i(2,1,3)
                var ceiling := (seed_root.y+1)*16
                print("H3_DOM_LOCAL_PROBE seed_root=",seed_root," lo=",lo," hi=",hi," ceiling=",ceiling)
                if body.request_rest_discovery(runtime, segment, lo, hi, ceiling, request.revision, request.generation):
                    waiting_dom = true
                    request.deadline = Time.get_ticks_msec()+60000
                else:
                    status = "UNKNOWN"
            elif steps >= 20000 or segment.distance >= 400.0 or Time.get_ticks_msec() > int(request.deadline):
                status = "LIMIT"
        if _unpublished_motion() and not linear_closed:
            if swept_clear and status != "UNKNOWN" and segment.get("line_proposal",false) and linear_proposal.size() < 4096 and linear_proposal[linear_proposal.size()-1] == segment.from:
                linear_proposal.append(segment.to)
            else:
                linear_closed = true
        if status in ["","LIMIT","SPILL_REST_CANDIDATE"] and (swept_guard == null or (swept_clear and not linear_closed)):
            accepted_trace.append(segment.to)
        runtime.hybrid_charge_physics(Time.get_ticks_usec()-started,1+int(swept_guard.stats.native_ops)-prior_native if proof_active else 1)
        if not status.is_empty():
            finish(status, extra)
            return
        if waiting_dom:
            return
