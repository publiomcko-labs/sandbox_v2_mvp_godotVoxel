extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("P_TRAJECTORY ", label, " ", "PASS" if ok else "FAIL")
    return ok

# Integer face adjacency with positive overlap, independent of Scout motion.
func _contains(cell: Dictionary, tick: Vector3i) -> bool:
    var p: Vector3i = cell.get("lo", Vector3i.ZERO)
    var edge: int = int(cell.get("edge", 0))
    return edge > 0 and tick.x >= p.x and tick.x < p.x + edge and tick.y >= p.y and tick.y < p.y + edge and tick.z >= p.z and tick.z < p.z + edge

func _face_connected(a: Dictionary, b: Dictionary) -> bool:
    var p: Vector3i = a["lo"]
    var q: Vector3i = b["lo"]
    var ae: int = int(a["edge"])
    var be: int = int(b["edge"])
    var touches := 0
    for axis in range(3):
        if p[axis] + ae == q[axis] or q[axis] + be == p[axis]:
            touches += 1
        elif mini(p[axis] + ae, q[axis] + be) <= maxi(p[axis], q[axis]):
            return false
    return touches == 1

func _chain_ok(result: Dictionary, seed: Vector3i, target: Vector3i, ceiling: int) -> bool:
    if result.get("status") != "CONNECTED" or result.get("authorized", true) or result.get("ceiling") != ceiling:
        return false
    var cells: Array = result.get("cells", [])
    if cells.size() < 2 or not _contains(cells[0], seed) or not _contains(cells.back(), target):
        return false
    for i in range(cells.size()):
        var p: Vector3i = cells[i]["lo"]
        var edge: int = int(cells[i]["edge"])
        if edge not in [1,2,4,8,16] or p.y + edge > ceiling:
            return false
        if i > 0 and not _face_connected(cells[i-1], cells[i]):
            return false
    return true

# Select one already proved exterior tile from the real retained level.
# No synthetic tile or direct motion injection; upward adjacency is diagnostic.
func _cursor_at(runtime: Node, observer: RefCounted, index: int, material: int = 0) -> RefCounted:
    var cursor: RefCounted = load("res://scripts/hydraulics/spill_proposal_cursor.gd").new()
    if not cursor.begin(runtime, observer, index + 1, 9.81, 0.2, 0.0):
        return null
    if material > 0 and not cursor.enable_evidence(material):
        return null
    cursor.cursor = index
    var id: int = cursor.get_instance_id()
    var resolved: bool = cursor.resolve_id(id) == cursor and cursor.resolve_id(0) == null
    var admission: Dictionary = cursor.advance() if resolved else {"status":"INVALID_CURSOR_ID"}
    print("P_TRAJECTORY DOM8C_CURSOR_ID id=",id," valid=",is_instance_id_valid(id)," resolved=",resolved," active=",cursor.active," guard=",runtime._hybrid_spill_admission_reason," admission=",admission)
    if not resolved or not cursor.active:
        cursor.cancel()
        return null
    return cursor

func _run() -> void:
    var base := ProjectSettings.globalize_path("user://r5_producers_" + str(Time.get_ticks_usec()))
    var mod := base.path_join("mods/fixture")
    DirAccess.make_dir_recursive_absolute(mod.path_join("content"))
    var manifest := FileAccess.open(mod.path_join("manifest.json"), FileAccess.WRITE)
    manifest.store_string(JSON.stringify({"mod_id":"fixture","version":"1.0.0","schema_version":1,"script_policy":"data_only","dependencies":[],"content_roots":["content"]}))
    manifest.close()
    for name in ["light","dense"]:
        var f := FileAccess.open(mod.path_join("content/" + name + ".json"), FileAccess.WRITE)
        f.store_string(JSON.stringify({"id":"fixture:" + name,"type":"liquid","data":{"density":850.0 if name == "light" else 1300.0,"viscosity":0.2}}))
        f.close()
    OS.set_environment("V3_MOD_ROOT", base.path_join("mods"))
    OS.set_environment("V3_WORLD_ROOT", base.path_join("worlds"))
    OS.set_environment("V3_WORLD_ID", "producers")
    OS.set_environment("HYD_SCOUT_DOM8C_COLLIDER_TRACE", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_ORDERED_TRACE", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_CERTIFIED_TRACE", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_RAW_MOTION", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_SKIN_PROXY", "1")
    OS.set_environment("HYD_SCOUT_DOM8C_RECOVERY_SUPPORT", "1")
    OS.set_environment("HYD_SCOUT_V7_FIXTURE", "1")
    OS.set_environment("HYD_SCOUT_HYBRID_BASIN", "1")
    OS.set_environment("HYD_SCOUT_HYBRID_RUNTIME", "1")
    OS.set_environment("HYD_GEO7", "1")
    OS.set_environment("HYD_SCOUT_SESSION", "1")
    OS.set_environment("HYD_GEO7_E9", "1")
    var scene: PackedScene = load("res://scenes/v3_main.tscn")
    var runtime = scene.instantiate()
    root.add_child(runtime)
    if not runtime.running:
        quit(1)
        return
    runtime.player.set_process(false)
    runtime.player.set_physics_process(false)
    # Reuse the certified real GEO7 stationary viewer, rather than teleporting
    # to an unqualified region. Poll availability at the certification cadence.
    var origin: Vector3 = runtime.player.global_position
    var lo := Vector3i(-1, 20, 18)
    var hi := lo + Vector3i.UP
    var deadline := Time.get_ticks_msec() + 60000
    var field: Dictionary = {}
    var generation := 0
    var stable := 0
    var stable_since := Time.get_ticks_msec()
    var setup_start := Time.get_ticks_msec()
    while Time.get_ticks_msec() < deadline:
        await process_frame
        var current: int = runtime.geo7_observation_generation()
        if current <= 0 or current != generation:
            generation = current
            stable = 0
            stable_since = Time.get_ticks_msec()
            continue
        stable += 1
        if Time.get_ticks_msec() - stable_since < 250:
            continue
        field = runtime.geometry_query.capture_scout_root(lo, runtime.geometry_query.revision)
        if field.get("available", false):
            break
        continue
    print("P_TRAJECTORY capture origin=", origin, " root=", lo, " generation=", generation, " stable_frames=", stable, " available=", field.get("available", false), " diag=", runtime.geo7_observer_diagnostics())
    print("P_TRAJECTORY setup_ms=", Time.get_ticks_msec() - setup_start)
    var ok := _check(field.get("available",false) and generation > 0,"A1")
    var observer: RefCounted = load("res://scripts/hydraulics/domain_incremental_observer.gd").new()
    var seed := lo * 16 + Vector3i(8,8,8)
    var target := seed + Vector3i(16,0,0)
    var ceiling := (lo.y + 1) * 16
    var allowed_lo := lo - Vector3i(1,0,0)
    var allowed_hi := hi + Vector3i(1,0,0)
    var revision: int = runtime.geometry_query.revision
    var result: Dictionary = observer.begin(runtime.geometry_query, seed, lo, hi, ceiling, false, true, allowed_lo, allowed_hi, true) if ok else {}
    ok = _check(ok and result.get("status") == "PENDING", "BEGIN")
    var requests := 0
    deadline = Time.get_ticks_msec() + 60000
    while ok and Time.get_ticks_msec() < deadline:
        await process_frame
        result = observer.advance(256,2000)
        if result.get("capture_requested",false):
            requests += 1
        if result.get("status") != "PENDING":
            break
    print("P_TRAJECTORY DOM8C_GROWTH requests=", requests, " result=", result)
    ok = _check(ok and requests > 0 and result.get("status") == "SPILL_LEVEL_READY" and result.get("discovery_status") == "SEARCH_LIMIT" and int(result.get("capacity_ml",0)) > 1000000 and not result.get("authorized",true) and not result.get("containment_certified",true), "GROWTH_RETAINED")
    deadline = Time.get_ticks_msec() + 60000
    while ok and Time.get_ticks_msec() < deadline:
        await process_frame
        result = observer.advance_spill_level(256)
        if result.get("status") != "PENDING":
            break
    var observation_id: int = observer.spill_observation_id()
    ok = _check(ok and result.get("status") == "READY" and result.get("ceiling") == ceiling and result.get("revision") == revision and result.get("generation") == generation and not result.get("authorized",true) and observation_id > 0 and observer.spill_observation_valid(revision,generation,observation_id) and not observer.spill_observation_valid(revision,generation,observation_id-1), "LEVEL_READY")
    var chain: Dictionary = observer.spill_chain(target) if ok else {}
    print("P_TRAJECTORY DOM8C_CHAIN ", chain)
    ok = _check(ok and _chain_ok(chain,seed,target,ceiling) and chain.get("revision") == revision and chain.get("generation") == generation, "CHAIN_EXPANDED")
    var missing: Dictionary = observer.spill_chain(seed + Vector3i(64,0,0)) if ok else {}
    ok = _check(ok and missing.get("status") == "INCONCLUSIVE" and not missing.get("authorized",true), "UNPROVED_TARGET")
    var empty_before: Dictionary = runtime.session.get_scout_session_state()
    ok = _check(ok and empty_before.get("accounts", -1) == 0 and not runtime.session.inspect_scout_domain(1,ceiling).get("valid",false) and not runtime._scout_publication_pending and not runtime._scout_publication_live, "NO_PUBLICATION")

    # Select a geometric candidate in the upper in-envelope halo. The
    # unchanged terrain and ceiling are the qualified DOM8B fixture; only
    # this vertical capture halo is added to observe an actual FREE neighbor.
    var tile: Dictionary = {}
    var index := -1
    deadline = Time.get_ticks_msec() + 30000
    var n := 0
    while ok and n < 262144 and Time.get_ticks_msec() < deadline:
        await process_frame
        var scan_start := Time.get_ticks_usec()
        while n < 262144 and Time.get_ticks_usec() - scan_start < 1000:
            var candidate: Dictionary = observer.spill_candidate(n)
            if candidate.get("status") not in ["SKIP","CANDIDATE"]:
                n = 262144
                break
            if candidate.get("status") == "CANDIDATE" and candidate.get("axis") == 1 and candidate.get("direction") == 1:
                # Choose the known free column in the original source root,
                # away from edge/corner of its upper root.
                var outside: Vector3i = candidate["outside_cell"]
                if outside.x == seed.x and outside.z == seed.z and outside.y == ceiling:
                    tile = candidate
                    index = n
                    break
            n += 1
        if index >= 0:
            break
    print("P_TRAJECTORY DOM8C_TILE index=", index, " tile=", tile)
    ok = _check(ok and index >= 0 and not tile.get("authorized",true), "REAL_TILE")

    var initial_ready: bool = ok
    var cursor: RefCounted = _cursor_at(runtime,observer,index) if initial_ready else null
    var proposal: Dictionary = {}
    deadline = Time.get_ticks_msec()+120000
    while is_instance_valid(cursor) and Time.get_ticks_msec()<deadline:
        await process_frame
        proposal = cursor.advance()
        if proposal.get("status") != "PENDING":
            break
    var raw: Dictionary = proposal.get("observation",{})
    var swept: Dictionary = raw.get("collider_swept",{})
    var trace: PackedVector3Array = raw.get("trace",PackedVector3Array())
    var prefix: PackedVector3Array = raw.get("linear_proposal",PackedVector3Array())
    var accepted: PackedVector3Array = raw.get("accepted_trace",PackedVector3Array())
    print("P_TRAJECTORY DOM8C_SWEPT_ROUTE status=",raw.get("status")," steps=",raw.get("steps")," observed=",swept," prefix=",prefix.size())
    if raw.get("status") != "SPILL_REST_CANDIDATE":
        print("P_TRAJECTORY DOM8C_SWEPT_FAILURE ",raw.get("failure",swept.get("failure",{})))
    ok = _check(proposal.get("status") == "PROPOSAL" and raw.get("status") == "SPILL_REST_CANDIDATE" and raw.get("segment",{}).get("rest",false),"ACTUAL_REST") and ok
    ok = _check(int(swept.get("observed_steps",-1)) == int(raw.get("steps",0)) and trace.size() == int(raw.get("steps",-2))+1 and int(swept.get("requests",0)) > 0 and int(swept.get("peak_blocks",0)) > 0,"COLLIDER_ALL_STEPS") and ok
    var prefix_ok := prefix.size() > 1 and prefix.size() < trace.size() and prefix == accepted
    for i in range(prefix.size()):
        prefix_ok = prefix_ok and i < trace.size() and prefix[i] == trace[i]
    ok = _check(prefix_ok and int(swept.get("clear_steps",0)) >= prefix.size()-1 and int(swept.get("first_unresolved_step",0)) == prefix.size(),"STRICT_FREE_PREFIX") and ok
    ok = _check(int(swept.get("contact_steps",0)) > 0 and not raw.get("spill_contacts",[]).is_empty() and int(swept.get("clear_steps",0)) < int(swept.get("observed_steps",0)),"CONTACT_NOT_CLEAR") and ok
    ok = _check(int(swept.get("ordered_steps",-1)) == int(raw.get("steps",0)) and int(raw.get("steps",0))>0,"ORDERED_ALL_STEPS") and ok
    ok = _check(int(swept.get("ordered_recovery_transforms",0))>0 and int(swept.get("ordered_corrections",0))>=int(swept.get("ordered_recovery_transforms",0)),"RECOVERY_LEDGER_OWNED") and ok
    var ordered_count: int = swept.get("ordered_segments",0)
    var ordered_clear: int = swept.get("ordered_clear_segments",0)
    var ordered_unknown: int = swept.get("ordered_unresolved_segments",0)
    var pairs: PackedVector3Array = raw.get("ordered_pairs",PackedVector3Array())
    var meta: PackedInt32Array = raw.get("ordered_meta",PackedInt32Array())
    var chronological := pairs.size()==2*ordered_count and meta.size()==3*ordered_count
    var expected_step := 1
    var saw_cast := false
    var last := trace[0] if not trace.is_empty() else Vector3.ZERO
    var count_clear := 0
    if chronological:
        for i in range(ordered_count):
            var step: int = meta[3*i]
            var kind: int = meta[3*i+1]
            var clear: int = meta[3*i+2]
            var a: Vector3 = pairs[2*i]
            var b: Vector3 = pairs[2*i+1]
            if step!=expected_step or step>=trace.size() or clear not in [0,1] or not a.is_finite() or not b.is_finite():
                chronological = false
                break
            count_clear += clear
            if kind==0 and not saw_cast and clear==0 and a.distance_to(last)<=0.00001:
                last = b
            elif kind==1 and not saw_cast and a.distance_to(last)<=0.00001:
                saw_cast = true
            elif kind==2 and saw_cast and a.distance_to(trace[step-1])<=0.00001 and b.distance_to(trace[step])<=0.00001:
                expected_step += 1
                last = b
                saw_cast = false
            else:
                chronological = false
                break
    chronological = chronological and not saw_cast and expected_step==int(raw.get("steps",0))+1 and count_clear==ordered_clear
    ok = _check(chronological and ordered_count == 2*int(raw.get("steps",0))+int(swept.get("ordered_recovery_transforms",0)) and ordered_clear>0 and ordered_unknown>0 and ordered_clear+ordered_unknown==ordered_count,"ORDERED_C5_CLASSIFICATION") and ok
    var proof: Dictionary = raw.get("route_certificate",{})
    var proof_meta: PackedInt32Array = raw.get("ordered_certificate_meta",PackedInt32Array())
    var eligible := 0
    var proof_partition := proof_meta.size() == 3*ordered_count
    if proof_partition:
        for i in range(ordered_count):
            var capsule: int = proof_meta[3*i]
            var contact: int = proof_meta[3*i+1]
            var admitted: int = proof_meta[3*i+2]
            proof_partition = proof_partition and capsule in [0,1,2,4] and contact in [0,1,2,3,4] and admitted in [0,1]
            proof_partition = proof_partition and (admitted==0 or (capsule==0 and contact==0) or contact in [1,2])
            eligible += admitted
    var full: bool = proof.get("full_geometry",false)
    var summary := proof.duplicate(true)
    summary.erase("replay_sdf16")
    print("P_TRAJECTORY DOM8C_ROUTE_CERTIFICATE ",summary)
    ok = _check(proof.get("status")=="VALIDATED" and int(proof.get("roots",0))>0 and int(proof.get("steps",-1))==int(raw.get("steps",0)) and int(proof.get("pieces",-1))==ordered_count and proof_partition and eligible>0 and eligible==int(proof.get("eligible",-1)),"NATIVE_ROUTE_DEPENDENCIES") and ok
    ok = _check(not proof.get("authorized",true) and not proof.get("certified",true) and full==(raw.get("status")=="SPILL_REST_CANDIDATE" and eligible==ordered_count and ordered_count>0) and (not full or int(proof.get("penetration_recovery",-1))==0 and int(proof.get("limits",-1))==0),"FAIL_CLOSED_ROUTE_GEOMETRY") and ok
    var physical: PackedInt32Array = raw.get("ordered_physical_meta",PackedInt32Array())
    var physical_partition := physical.size()==2*ordered_count and proof_meta.size()==3*ordered_count and meta.size()==3*ordered_count and pairs.size()==2*ordered_count
    var by_kind := Vector3i.ZERO
    var blocked_by_kind := Vector3i.ZERO
    var free_by_kind := Vector3i.ZERO
    var first_by_kind := Vector3i.ZERO
    var normal_matches := 0
    var first_examples: Array[Dictionary] = []
    var no_penetration_eligible := true
    if physical_partition:
        for i in range(ordered_count):
            var kind: int = meta[3*i+1]
            var state: int = physical[2*i]
            var normal_match: int = physical[2*i+1]
            if kind not in [0,1,2] or state not in [0,1,2,4] or normal_match not in [0,1]:
                physical_partition = false
                break
            by_kind[kind] += 1
            normal_matches += normal_match
            var admitted: int = proof_meta[3*i+2]
            no_penetration_eligible = no_penetration_eligible and (admitted==0 or state==0)
            if state==1:
                blocked_by_kind[kind] += 1
                if first_by_kind[kind]==0:
                    first_by_kind[kind] = meta[3*i]
                    first_examples.append({"step":meta[3*i],"kind":kind,"from":pairs[2*i],"to":pairs[2*i+1],"outer":proof_meta[3*i],"contact":proof_meta[3*i+1]})
            elif state==0:
                free_by_kind[kind] += 1
    print("P_TRAJECTORY DOM8C_PHYSICAL_ROUTE kind_order=recovery,cast,applied count=",by_kind," blocked=",blocked_by_kind," free=",free_by_kind," first=",first_by_kind," examples=",first_examples)
    ok = _check(physical_partition and proof.get("pieces_by_kind") == by_kind and proof.get("physical_blocked_by_kind") == blocked_by_kind and proof.get("physical_free_by_kind") == free_by_kind and proof.get("first_penetration_by_kind") == first_by_kind and int(proof.get("support_normal_matches",-1))==normal_matches,"PHYSICAL_PIECE_PARTITION") and ok
    ok = _check(no_penetration_eligible and (blocked_by_kind==Vector3i.ZERO or not full),"PHYSICAL_PENETRATION_FAIL_CLOSED") and ok
    # Full bounded replay from the actual observed route and exact owned
    # SDF bytes. No new field sample is substituted after lease retirement.
    var sdf16: PackedInt32Array = proof.get("replay_sdf16",PackedInt32Array())
    var normals: PackedVector3Array = raw.get("ordered_physical_normals",PackedVector3Array())
    var flags: PackedInt32Array = raw.get("ordered_physical_flags",PackedInt32Array())
    var replay_path := OS.get_environment("HYD_DOM8C_CURVED_REPLAY")
    var replay_ok: bool = proof.get("replay_complete",false) and sdf16.size()==19*int(proof.get("roots",0)) and physical_partition and normals.size()==ordered_count and flags.size()==2*ordered_count and not replay_path.is_empty()
    if replay_ok:
        var pair_rows: Array = []
        for p in pairs:
            pair_rows.append([p.x,p.y,p.z])
        var normal_rows: Array = []
        for normal_value in normals:
            normal_rows.append([normal_value.x,normal_value.y,normal_value.z])
        var f := FileAccess.open(replay_path,FileAccess.WRITE)
        if f == null:
            replay_ok = false
        else:
            f.store_string(JSON.stringify({"revision":raw.get("revision",runtime.geometry_query.revision),"generation":runtime.geo7_observation_generation(),"root_stride":19,"sdf16":Array(sdf16),"points":pair_rows,"ordered_meta":Array(meta),"proof_meta":Array(proof_meta),"physical_meta":Array(physical),"flags":Array(flags),"normals":normal_rows,"summary":str(summary)},"",true,true))
            replay_ok = f.get_error()==OK
            f.close()
    print("P_TRAJECTORY DOM8C_SDF16_REPLAY stride=19 roots=",sdf16.size()/19," bytes=",sdf16)
    ok = _check(replay_ok,"GEOMETRY_REPLAY_CAPTURE") and ok
    print("P_TRAJECTORY RAW_CONTROLLER stop=",raw.get("status")," pre=",swept.get("raw_preclear",0)," post=",swept.get("raw_postclear",0)," rejected=",swept.get("raw_rejections",0)," replans=",swept.get("raw_replans_committed",0)," first=",swept.get("raw_first_rejection",{}))
    ok = _check(int(swept.get("raw_preclear",-1))==int(raw.get("steps",0)) and int(swept.get("raw_postclear",-1))==int(raw.get("steps",0)) and int(raw.get("steps",0))>0,"RAW_APPLIED_PREFLIGHT_POSTCHECK") and ok
    ok = _check(blocked_by_kind.z==0 and free_by_kind.z==int(raw.get("steps",0)) and int(raw.get("steps",0))>0,"RAW_NO_APPLIED_PENETRATION") and ok
    ok = _check(int(swept.get("skin_steps",0))==int(raw.get("steps",-1)) and int(swept.get("skin_steps",0))>0 and absf(float(swept.get("skin_radius",0))-0.030)<0.000001 and absf(float(swept.get("skin_enclosure_pad",0))-0.032)<0.000001,"SKIN_PROXY_ALL_STEPS") and ok
    var rest_segment: Dictionary = raw.get("segment",{})
    print("P_TRAJECTORY DOM8C_RECOVERY_REST candidates=",swept.get("recovery_contact_candidates",0)," unresolved=",swept.get("recovery_contact_unresolved",0)," supports=",swept.get("recovery_support_steps",0)," window=",swept.get("rest_window_steps",0)," supported_window=",swept.get("rest_window_support",0)," peak=",swept.get("rest_window_peak",0))
    ok = _check(int(swept.get("recovery_support_steps",0))>0 and int(rest_segment.get("rest_window_steps",0))==24 and int(rest_segment.get("rest_window_support",0))>=12 and rest_segment.get("rest",false),"OWNED_RECOVERY_REST") and ok
    print("P_TRAJECTORY FULL_ROUTE_GEOMETRY ", "PASS" if full else "INCONCLUSIVE")
    ok = _check(not raw.get("authorized",true) and not raw.get("certified",true) and not swept.get("authorized",true) and not swept.get("certified",true) and runtime.session.get_scout_session_state().get("accounts",-1) == 0 and not runtime._scout_publication_live and not runtime._scout_publication_pending,"NO_AUTHORITY") and ok
    if is_instance_valid(cursor):
        cursor.cancel()
    # The earlier failed route could have started asynchronous retirement.
    # Wait for real idle before attempting the independent cancel scenario.
    deadline = Time.get_ticks_msec()+30000
    while (not runtime.geometry_query.ordered_idle() or is_instance_valid(runtime._hybrid_job) or runtime.spill_assessment._phase!="IDLE") and Time.get_ticks_msec()<deadline:
        await process_frame
    var first_drained: bool = runtime.geometry_query.ordered_idle() and not is_instance_valid(runtime._hybrid_job) and runtime.spill_assessment._phase=="IDLE"
    ok = _check(first_drained,"PRE_CANCEL_DRAIN") and ok
    # Cancellation of a second actual route with live owned dependencies.
    var second: RefCounted = _cursor_at(runtime,observer,index) if initial_ready and first_drained else null
    deadline = Time.get_ticks_msec()+30000
    var live_proof := false
    while is_instance_valid(second) and Time.get_ticks_msec()<deadline:
        await process_frame
        var pending: Dictionary = second.advance()
        if pending.get("status") != "PENDING":
            break
        if is_instance_valid(runtime._hybrid_job) and runtime._hybrid_job.swept_guard != null and runtime._hybrid_job.swept_guard.proof_meta.size()>0:
            live_proof = not runtime.geometry_query.ordered_idle()
            break
    if is_instance_valid(second):
        second.cancel()
    deadline = Time.get_ticks_msec()+30000
    while not runtime.geometry_query.ordered_idle() and Time.get_ticks_msec()<deadline:
        await process_frame
    ok = _check(live_proof and runtime.geometry_query.ordered_idle() and not is_instance_valid(runtime._hybrid_job),"CERTIFICATE_CANCEL_DRAIN") and ok
    observer.cancel()
    deadline = Time.get_ticks_msec()+30000
    var diag: Dictionary = {}
    var cleanup: Dictionary = {}
    while Time.get_ticks_msec()<deadline:
        await process_frame
        cleanup = observer.drain(256,1000)
        diag = runtime.terrain.geo7_collider_diagnostics()
        if not is_instance_valid(runtime._hybrid_job) and cleanup.get("status") == "IDLE" and diag.get("records",-1) == 0 and diag.get("retained_bytes",-1) == 0 and runtime.geo7_observer_diagnostics().get("indexed_roots",-1) == 0:
            break
    ok = _check(runtime.geometry_query.ordered_idle() and not is_instance_valid(runtime._hybrid_job) and cleanup.get("status") == "IDLE" and diag.get("records",-1) == 0 and diag.get("retained_bytes",-1) == 0 and runtime.geo7_observer_diagnostics().get("indexed_roots",-1) == 0 and runtime.geo7_c_diagnostics().get("budget_faults",-1) == 0,"FINAL_DRAIN") and ok
    print("P_TRAJECTORY_MATRIX ","PASS" if ok else "FAIL")
    runtime.request_close()
