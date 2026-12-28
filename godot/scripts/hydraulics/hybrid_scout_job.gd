extends Node
const SWEPT_GUARD = preload("res://scripts/hydraulics/scout_collider_swept_guard.gd")
var swept_guard: RefCounted
const BACKEND = preload("res://scripts/scout_native_backend.gd")
const PACING = preload("res://scripts/hydraulics/hydraulic_scout_pacing.gd")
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
# Only for the camera lab: retire a bounded ordered witness before its
# ledger fills; continue the same physical body, position and velocity.
var lab_chunk_start := 0
var lab_chunks: Array[Dictionary]=[]
var lab_rollover := ""
var lab_rollover_position := Vector3.ZERO
var lab_rollover_velocity := Vector3.ZERO
var lab_rollover_support := Vector3.ZERO
var lab_profile:=false
var lab_auto_watch:=false
var lab_watch: Dictionary={}
var lab_collider_watch: Dictionary={}
var lab_pending: Dictionary={}
var lab_next_report_ms:=0
var lab_report_steps:=0
var lab_report_ms:=0
var lab_cost:=PackedInt64Array([0,0,0,0,0,0])

func _lab_stage(index: int,from_us: int) -> int:
    var now:=Time.get_ticks_usec()
    lab_cost[index]+=now-from_us
    return now

static func lab_chunk_valid(proof: Dictionary,step_count: int,pieces: int) -> bool:
    return step_count>0 and pieces>0 and proof.get("status")=="VALIDATED" and not proof.get("authorized",true) and not proof.get("certified",true) and int(proof.get("steps",-1))==step_count and int(proof.get("pieces",-1))==pieces and Vector3i(proof.get("physical_blocked_by_kind",Vector3i(-1,-1,-1))).z==0 and Vector3i(proof.get("physical_free_by_kind",Vector3i(-1,-1,-1))).z==step_count and Vector3i(proof.get("pieces_by_kind",Vector3i(-1,-1,-1))).z==step_count

static func lab_join_chunks(chunks: Array[Dictionary],total_steps: int) -> Dictionary:
    var steps_seen:=0
    var pieces:=0
    var blocked:=Vector3i.ZERO
    var free:=Vector3i.ZERO
    var kinds:=Vector3i.ZERO
    var roots:=0
    var end:=Vector3.ZERO
    for chunk in chunks:
        var proof: Dictionary=chunk.proof
        var count:=int(chunk.end_step)-int(chunk.start_step)
        var part_count:=int(chunk.pieces)
        if int(chunk.start_step)!=steps_seen or not lab_chunk_valid(proof,count,part_count) or (steps_seen>0 and end!=Vector3(chunk.start)):
            return {}
        steps_seen+=count
        pieces+=part_count
        blocked+=Vector3i(proof.get("physical_blocked_by_kind",Vector3i.ZERO))
        free+=Vector3i(proof.get("physical_free_by_kind",Vector3i.ZERO))
        kinds+=Vector3i(proof.get("pieces_by_kind",Vector3i.ZERO))
        roots+=int(proof.get("roots",0))
        end=chunk.end
    if steps_seen!=total_steps or total_steps<=0:
        return {}
    # Individual chunk receipts are verified and retired. This is merely
    # their ordered provisional join, never a new full geometry certificate.
    return {"status":"VALIDATED","authorized":false,"certified":false,"full_geometry":false,"chunked_observation":true,"chunks":chunks.size(),"steps":total_steps,"pieces":pieces,"roots":roots,"physical_blocked_by_kind":blocked,"physical_free_by_kind":free,"pieces_by_kind":kinds}

func _lab_record_chunk(proof: Dictionary) -> bool:
    var count:=steps-lab_chunk_start
    var pieces:=int(swept_guard.ordered_pairs.size()/2)
    if not lab_chunk_valid(proof,count,pieces) or trace.size()!=steps+1 or int(swept_guard.stats.get("raw_preclear",-1))!=count or int(swept_guard.stats.get("raw_postclear",-1))!=count:
        return false
    lab_chunks.append({"start_step":lab_chunk_start,"end_step":steps,"pieces":pieces,"start":trace[lab_chunk_start],"end":trace[steps],"proof":proof.duplicate(true),"motion_stats":swept_guard.stats.duplicate(true)})
    return true

func _lab_rollover_work() -> bool:
    if lab_rollover=="VERIFY":
        var proof: Dictionary=runtime.geometry_query.ordered_take(swept_guard.proof_owner)
        if proof.get("status")=="PENDING":
            return true
        if not _lab_record_chunk(proof):
            finish("INCONCLUSIVE",{"failure":{"stage":"LAB_CHUNK_REJECTED","proof":proof}})
            return true
        print("HYD_LAB SCOUT_CHUNK PASS chunk=",lab_chunks.size()," steps=",steps," pieces=",swept_guard.ordered_pairs.size()/2," endpoint=",trace[-1])
        swept_guard.release()
        swept_guard=null
        lab_rollover="DRAIN"
        return true
    if lab_rollover=="DRAIN":
        if not runtime.geometry_query.ordered_idle():
            return true
        var diag: Dictionary=runtime.terrain.geo7_collider_diagnostics()
        if diag.get("records",-1)!=0 or diag.get("retained_bytes",-1)!=0:
            return true
        if body.global_position!=lab_rollover_position or body.motion_velocity!=lab_rollover_velocity:
            finish("INCONCLUSIVE",{"failure":{"stage":"LAB_CHUNK_DISCONTINUITY"}})
            return true
        swept_guard=SWEPT_GUARD.new()
        if not swept_guard.begin(runtime,request.revision,request.generation):
            finish("UNKNOWN",{"failure":{"stage":"LAB_CHUNK_REACQUIRE"}})
            return true
        swept_guard.last_actual_support=lab_rollover_support
        lab_chunk_start=steps
        lab_rollover=""
        return true
    return false

func _unpublished_motion() -> bool:
    return request.get("unpublished_spill",false) or request.get("unpublished_seed",false)

func begin(host: Node, spec: Dictionary) -> void:
    runtime = host
    request = spec.duplicate(true)
    body = BACKEND.new()
    body.skin_proxy = _unpublished_motion() and OS.get_environment("HYD_SCOUT_DOM8C_SKIN_PROXY") == "1" and OS.get_environment("HYD_SCOUT_DOM8C_RAW_MOTION") == "1" and OS.get_environment("HYD_SCOUT_DOM8C_COLLIDER_TRACE") == "1" and OS.get_environment("HYD_SCOUT_DOM8C_ORDERED_TRACE") == "1" and OS.get_environment("HYD_SCOUT_DOM8C_CERTIFIED_TRACE") == "1"
    body.lab_seed_proxy = request.get("unpublished_seed",false) and OS.get_environment("HYD_SCOUT_VISUAL_LAB")=="1"
    lab_profile=body.lab_seed_proxy and OS.get_environment("HYD_SCOUT_PACING") in ["turbo","batch"]
    lab_auto_watch=body.lab_seed_proxy and OS.get_environment("HYD_LAB_AUTO_NETWORK")=="1"
    if lab_auto_watch:
        lab_report_ms=Time.get_ticks_msec()
        lab_next_report_ms=lab_report_ms+5000
        PACING.watchdog(lab_watch,lab_report_ms,0,"START")
    body.lab_lazy_diagnostics=lab_profile
    body.lab_uncapped_support=body.lab_seed_proxy and OS.get_environment("HYD_SCOUT_PACING") in ["normal","turbo","batch"]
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
        if runtime.geometry_query.ordered_seal(swept_guard.proof_owner,steps-lab_chunk_start,swept_guard.ordered_pairs.size()/2):
            awaiting_proof = true
            proof_terminal_status = status
            proof_extra = extra.duplicate(true)
            return
        status = "UNKNOWN"
    result = extra.duplicate(true)
    if not lab_chunks.is_empty():
        result["lab_chunks"]=lab_chunks.duplicate(true)
    if lab_profile:
        result["lab_stage_us"]={"coverage":lab_cost[0],"prepare":lab_cost[1],"advance":lab_cost[2],"complete":lab_cost[3],"contact_sdf":lab_cost[4],"rest_storage_other":lab_cost[5]}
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
        if not lab_chunks.is_empty():
            result["collider_swept"]["chunk_start_step"]=lab_chunk_start
            result["collider_swept"]["verified_chunks"]=lab_chunks.size()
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
    if lab_auto_watch:
        var now:=Time.get_ticks_msec()
        var phase: String=lab_rollover if not lab_rollover.is_empty() else "FINAL_PROOF" if awaiting_proof else "MOTION"
        if runtime.geometry_query.ordered_work_pending():
            phase+=":"+str(runtime.geometry_query._ordered_phase)
        var reason:=PACING.watchdog(lab_watch,now,steps,phase)
        if now>=lab_next_report_ms or not reason.is_empty():
            var rate:=float(steps-lab_report_steps)*1000.0/maxi(1,now-lab_report_ms)
            print("HYD_LAB SCOUT_BATCH_PROGRESS steps=",steps," sim_s=",float(steps)/120.0," steps_per_real_s=",rate," phase=",phase," budget_us=",runtime._hybrid_turbo_us," peak_completed_per_frame=",runtime._hybrid_lab_peak_steps," elapsed_ms=",now-int(lab_watch.started_ms)," stalled_ms=",now-int(lab_watch.last_progress_ms)," pending=",lab_pending," pos=",body.global_position if is_instance_valid(body) else Vector3.INF)
            lab_report_steps=steps
            lab_report_ms=now
            lab_next_report_ms=now+5000
        if not reason.is_empty():
            print("HYD_LAB SCOUT_WATCHDOG_TIMEOUT reason=",reason," steps=",steps," phase=",phase," elapsed_ms=",now-int(lab_watch.started_ms))
            finish("TIMEOUT",{"failure":{"stage":reason,"phase":phase,"steps":steps,"pending":lab_pending}})
            return
    elif request.get("spill_observation",false) and Time.get_ticks_msec() > int(request.deadline):
        finish("TIMEOUT")
        return
    if _lab_rollover_work():
        return
    if awaiting_proof:
        var proof: Dictionary = runtime.geometry_query.ordered_take(swept_guard.proof_owner)
        if proof.get("status") != "PENDING":
            if proof_terminal_status != "SPILL_REST_CANDIDATE":
                proof["prefix_geometry"] = proof.get("full_geometry",false)
                proof["prefix_only"] = true
                proof["full_geometry"] = false
            if not lab_chunks.is_empty() and proof_terminal_status=="SPILL_REST_CANDIDATE":
                if _lab_record_chunk(proof):
                    proof=lab_join_chunks(lab_chunks,steps)
                else:
                    proof={}
                if proof.is_empty():
                    proof={"status":"INCONCLUSIVE","authorized":false,"certified":false,"full_geometry":false}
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
    for i in range((runtime._hybrid_lab_dispatch_limit() if runtime._hybrid_fast_lab() else 3) if request.get("unpublished_seed",false) else 4):
        # Worst-case one ordered motion needs six pieces. Seal before that
        # boundary, including if a preceding step ended just below the cap.
        if request.get("unpublished_seed",false) and swept_guard!=null and steps>lab_chunk_start and swept_guard.ordered_pairs.size()/2>=SWEPT_GUARD.MAX_ORDERED_PIECES-6:
            lab_rollover_position=body.global_position
            lab_rollover_velocity=body.motion_velocity
            lab_rollover_support=swept_guard.last_actual_support
            if not runtime.geometry_query.ordered_seal(swept_guard.proof_owner,steps-lab_chunk_start,swept_guard.ordered_pairs.size()/2):
                finish("UNKNOWN",{"failure":{"stage":"LAB_CHUNK_SEAL"}})
                return
            lab_rollover="VERIFY"
            return
        var proof_active: bool = swept_guard != null and swept_guard.proof_owner != 0
        if not runtime.hybrid_physics_can_step(4096 if proof_active else 1):
            if lab_auto_watch and lab_pending.is_empty():
                lab_pending={"stage":"DISPATCH_BUDGET"}
            return
        var started := Time.get_ticks_usec()
        var prior_native: int = int(swept_guard.stats.native_ops) if proof_active else 0
        const DT := 1.0/120.0
        var stage_us:=started
        var coverage: Dictionary = body.inspect_motion_coverage(runtime, DT, request.gravity, request.revision, request.generation)
        if lab_profile:
            stage_us=_lab_stage(0,stage_us)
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
                elif lab_auto_watch:
                    lab_pending=swept_guard.pending_detail.duplicate(true)
                    if PACING.collider_wait(lab_collider_watch,Time.get_ticks_msec(),steps,lab_pending):
                        print("HYD_LAB SCOUT_COLLIDER_WAIT_TIMEOUT steps=",steps," pending=",lab_pending," pos=",body.global_position)
                        finish("TIMEOUT",{"failure":{"stage":"AUTO_SCOUT_COLLIDER_WAIT","steps":steps,"pending":lab_pending}})
                return
        if lab_profile:
            stage_us=_lab_stage(1,stage_us)
        var segment: Dictionary = body.advance(DT, request.gravity, request.drag, prepared.get("selected_motion",null))
        if lab_profile:
            stage_us=_lab_stage(2,stage_us)
        var swept_clear := true
        var recovery_contact := {}
        if swept_guard != null:
            var observed: Dictionary = swept_guard.complete(segment,prepared,steps-lab_chunk_start+1)
            if observed.status != "CURRENT":
                runtime.hybrid_charge_physics(Time.get_ticks_usec()-started,1+int(swept_guard.stats.native_ops)-prior_native if proof_active else 1)
                finish(observed.status,{"failure":observed.get("failure",{"stage":"COMPLETE","step":steps+1})})
                return
            swept_clear = observed.get("continuous_clear",false)
            recovery_contact = observed.get("recovery_contact",{})
        if lab_profile:
            stage_us=_lab_stage(3,stage_us)
        steps += 1
        if lab_auto_watch:
            lab_pending={}
            lab_collider_watch.clear()
        if body.lab_seed_proxy:
            runtime.hybrid_note_completed_step()
        trace.append(segment.to)
        var status := ""
        var extra := {}
        var contact_check: Dictionary = body.inspect_contact_sdf(runtime, segment, request.revision, request.generation) if segment.hit else {}
        if lab_profile:
            stage_us=_lab_stage(4,stage_us)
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
                if body.lab_seed_proxy:
                    if not lab_profile or steps%120==0 or segment.rest:
                        var dwell: Dictionary=segment.get("spatial_rest",{})
                        if dwell.is_empty():
                            dwell=body.lab_rest_diagnostics()
                        swept_guard.stats["spatial_rest"]=dwell
                        if steps%1200==0 or segment.rest:
                            print("HYD_LAB SCOUT_REST_PROGRESS steps=",steps," pos=",segment.to," mps=",body.motion_velocity.length()," strict=",segment.rest_window_steps," dwell=",dwell)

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
        if lab_profile:
            _lab_stage(5,stage_us)
        runtime.hybrid_charge_physics(Time.get_ticks_usec()-started,1+int(swept_guard.stats.native_ops)-prior_native if proof_active else 1)
        if not status.is_empty():
            finish(status, extra)
            return
        if waiting_dom:
            return
