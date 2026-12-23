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

    var setup_ok := ok
    var material: int = runtime.session.get_fluid_id("fixture:light")
    var driver = runtime.spill_assessment
    var baseline: int = runtime.geo7_observer_diagnostics().get("indexed_roots",-1)
    # Independent source membership on a real open origin must not convert
    # the previously admitted component into ownership.
    var started: bool = setup_ok and driver.set_snapshot([],true) and driver.begin_source_basin(runtime,observer,seed,lo-Vector3i(1,2,1),lo+Vector3i(1,1,1),ceiling,material)
    var evidence: Dictionary = await _assessment(runtime) if started else {}
    print("P_TRAJECTORY DOM8C_SOURCE_BASIN ",evidence)
    ok = _check(started and evidence.get("status") == "INCONCLUSIVE" and evidence.get("natural_basin_processed",0) == 1 and not evidence.get("local_source_intersection",true) and not evidence.get("natural_storage_exclusion",true) and not evidence.has("connectivity_upper_ticks") and not evidence.get("authorized",true) and not evidence.get("certified",true),"OPEN_SOURCE_NOT_OWNER") and ok
    var source_drained: bool = runtime.geo7_observer_diagnostics().get("indexed_roots",-1) == baseline and driver._phase == "IDLE"
    ok = _check(source_drained,"SOURCE_DRAIN") and ok

    # Even a failed source verdict must not prevent this independent case
    # after actual retirement/consumption. Never start it on a busy session.
    var cursor: RefCounted = _cursor_at(runtime,observer,index,material) if setup_ok and source_drained else null
    var proposal: Dictionary = {}
    deadline = Time.get_ticks_msec()+120000
    while is_instance_valid(cursor) and Time.get_ticks_msec()<deadline:
        await process_frame
        proposal = cursor.advance()
        if proposal.get("status") != "PENDING":
            break
    var raw: Dictionary = proposal.get("observation",{})
    var proof: Dictionary = raw.get("continuous_evidence",{})
    var natural: Dictionary = proof.get("natural_storage",{})
    var contacts: Array = raw.get("spill_contacts",[])
    print("P_TRAJECTORY DOM8C_BASIN_ROUTE raw=",raw.get("status")," steps=",raw.get("steps")," contacts=",contacts," evidence=",proof)
    ok = _check(proposal.get("status") == "PROPOSAL" and raw.get("status") == "SPILL_REST_CANDIDATE" and raw.get("segment",{}).get("rest",false) and not contacts.is_empty() and not raw.get("spill_contacts_overflow",true),"ACTUAL_CONTACT_REST") and ok
    var total: int = proof.get("natural_basin_total",0)
    ok = _check(total > 0 and proof.get("natural_basin_processed",0) == total and int(proof.get("natural_basin_count",0)) > 0 and int(proof.get("rest_basin_capacity_ml",0)) > 0 and int(proof.get("natural_basin_count",0))+int(proof.get("natural_basin_inconclusive",0)) == total and int(proof.get("roots",0)) > 0 and not proof.get("authorized",true) and not proof.get("certified",true),"NATIVE_BASIN_ROUTE") and ok
    ok = _check(natural.get("status") == "NATURAL_STORAGE_WITNESS" and natural.get("shell",false) and int(natural.get("capacity_ml",0)) > 0 and proof.get("rest_basin_capacity_ml",0) == natural.get("capacity_ml",-1),"INDEPENDENT_REST_AGREEMENT") and ok
    ok = _check(not proof.get("natural_storage_exclusion",true) and proof.get("status") in ["CLEAR","COMPONENT_OVERLAP","POSSIBLE_STORAGE","INCONCLUSIVE"] and not proof.has("connectivity_upper_ticks") and runtime.session.get_scout_session_state().get("accounts",-1) == 0 and not runtime._scout_publication_live and not runtime._scout_publication_pending,"NO_AUTHORITY") and ok
    if is_instance_valid(cursor):
        if proposal.get("status") == "PENDING" or proposal.is_empty():
            print("P_TRAJECTORY DOM8C_ROUTE_TIMEOUT ",driver.dispatch_diagnostics())
        cursor.cancel()
    deadline = Time.get_ticks_msec()+30000
    while Time.get_ticks_msec()<deadline:
        await process_frame
        if driver.idle():
            driver.take()
        if driver._phase == "IDLE" and not is_instance_valid(runtime._hybrid_job) and runtime.geo7_observer_diagnostics().get("indexed_roots",-1) == baseline:
            break
    ok = _check(driver._phase == "IDLE" and not is_instance_valid(runtime._hybrid_job) and runtime.geo7_observer_diagnostics().get("indexed_roots",-1) == baseline,"BASIN_LEASE_DRAIN") and ok

    # Retire the source and require the world dependency index to drain.
    driver.cancel()
    observer.cancel()
    deadline = Time.get_ticks_msec()+30000
    var cleanup: Dictionary = {}
    var diag: Dictionary = {}
    while Time.get_ticks_msec()<deadline:
        await process_frame
        if driver.idle():
            driver.take()
        cleanup = observer.drain(256,1000)
        diag = runtime.geo7_observer_diagnostics()
        if cleanup.get("status") == "IDLE" and driver.idle() and diag.get("indexed_roots",-1) == 0:
            break
    ok = _check(cleanup.get("status") == "IDLE" and driver.idle() and diag.get("indexed_roots",-1) == 0 and runtime.geo7_c_diagnostics().get("budget_faults",-1) == 0,"FINAL_DRAIN") and ok
    print("P_TRAJECTORY_MATRIX ","PASS" if ok else "FAIL")
    runtime.request_close()

func _assessment(runtime: Node) -> Dictionary:
    var deadline := Time.get_ticks_msec()+60000
    while Time.get_ticks_msec()<deadline:
        await process_frame
        var r: Dictionary = runtime.spill_assessment.take()
        if r.get("status") != "PENDING":
            return r
    var diagnostics: Dictionary = runtime.spill_assessment.dispatch_diagnostics()
    print("P_TRAJECTORY DOM8C_ASSESSMENT_TIMEOUT ",diagnostics," budget=",runtime.geo7_c_diagnostics()," observer=",runtime.geo7_observer_diagnostics())
    runtime.spill_assessment.cancel()
    # Keep the timeout failed. Retire/consume within the existing cleanup
    # allowance so a subsequent independent case can really run.
    deadline = Time.get_ticks_msec()+30000
    while Time.get_ticks_msec()<deadline:
        await process_frame
        if runtime.spill_assessment.idle():
            runtime.spill_assessment.take()
        if runtime.spill_assessment._phase == "IDLE":
            break
    return {"status":"TIMEOUT","authorized":false,"certified":false,"diagnostics":diagnostics}
