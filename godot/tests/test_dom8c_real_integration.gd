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
func _cursor_at(runtime: Node, observer: RefCounted, index: int) -> RefCounted:
    var cursor: RefCounted = load("res://scripts/hydraulics/spill_proposal_cursor.gd").new()
    if not cursor.begin(runtime, observer, index + 1, 9.81, 0.2, 0.0):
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

    # Actual unpublished cursor submission must initialize the empty
    # topology epoch without publication, fabricated owner or forced reset.
    var start := (Vector3(tile.get("outside_cell",Vector3i.ZERO)) + Vector3.ONE * 0.5) / 16.0
    var cursor: RefCounted = _cursor_at(runtime,observer,index) if ok else null
    var clear: Dictionary = runtime.session.inspect_unpublished_spill_segment(start,start,revision,generation) if is_instance_valid(cursor) else {}
    var wrong_epoch: Dictionary = runtime.session.inspect_unpublished_spill_segment(start,start,revision,generation+1) if is_instance_valid(cursor) else {}
    print("P_TRAJECTORY DOM8C_EMPTY_EPOCH cursor=",is_instance_valid(cursor)," clear=",clear," wrong_epoch=",wrong_epoch)
    ok = _check(ok and is_instance_valid(cursor) and clear.get("status") == "CLEAR" and not clear.get("authorized",true) and wrong_epoch.get("status") == "UNKNOWN" and not runtime.session.prepare_unpublished_spill_epoch(revision,generation+1), "EMPTY_EPOCH_GATE")

    # Consume actual motion work before explicitly cancelling. No claim of
    # a physical drain, path certificate, or valid newly discovered basin.
    deadline = Time.get_ticks_msec() + 10000
    while is_instance_valid(cursor) and is_instance_valid(runtime._hybrid_job) and runtime._hybrid_job.steps == 0 and runtime._hybrid_job.result.status == "PENDING" and Time.get_ticks_msec() < deadline:
        await process_frame
    var motion_ok: bool = is_instance_valid(cursor) and is_instance_valid(runtime._hybrid_job) and runtime._hybrid_job.steps > 0 and runtime._hybrid_job.accepted_trace.size() > 1
    if is_instance_valid(cursor):
        cursor.cancel()
    await process_frame
    ok = _check(ok and motion_ok and not is_instance_valid(runtime._hybrid_job) and runtime.hybrid_observation_result().get("status") == "CANCELLED", "CURSOR_CANCEL")

    # A dropped cursor must be reaped without an explicit caller cancel,
    # including the native body and request's retained observer reference.
    cursor = _cursor_at(runtime,observer,index) if ok else null
    var abandoned: WeakRef = weakref(cursor) if is_instance_valid(cursor) else null
    var abandoned_job: WeakRef = weakref(runtime._hybrid_job) if is_instance_valid(runtime._hybrid_job) else null
    cursor = null
    deadline = Time.get_ticks_msec() + 10000
    while is_instance_valid(runtime._hybrid_job) and Time.get_ticks_msec() < deadline:
        await process_frame
    await process_frame
    ok = _check(ok and abandoned != null and abandoned.get_ref() == null and abandoned_job != null and abandoned_job.get_ref() == null and not is_instance_valid(runtime._hybrid_job), "CURSOR_ORPHAN")

    cursor = _cursor_at(runtime,observer,index) if ok else null
    var timeout: Dictionary = {}
    if is_instance_valid(cursor):
        cursor.deadline = Time.get_ticks_msec() - 1
        # Leave the expired cursor unpolled; runtime must reap its slot.
        deadline = Time.get_ticks_msec() + 10000
        while is_instance_valid(runtime._hybrid_job) and Time.get_ticks_msec() < deadline:
            await process_frame
        timeout = cursor.advance()
    ok = _check(ok and timeout.get("status") == "INCONCLUSIVE" and not timeout.get("authorized",true) and not is_instance_valid(runtime._hybrid_job), "CURSOR_TIMEOUT")
    ok = _check(ok and runtime.session.get_scout_session_state().get("accounts",-1) == 0 and not runtime._scout_publication_live, "EMPTY_STOCK")

    # Independently publish a genuine receiver CONTROL through the already
    # qualified legacy fixture path, not through the DOM8C observer. The
    # proposal launch overlaps that owner. Gate must stop (not skip/debit).
    var receiver_root := Vector3i(start.floor())
    var receiver_seed := receiver_root * 16 + Vector3i(8,8,8)
    var receiver_ceiling := (receiver_root.y + 1)*16
    var requested: bool = runtime.geo7_request_dom(receiver_seed,receiver_root,receiver_root,receiver_ceiling) if ok else false
    var published: Dictionary = {}
    deadline = Time.get_ticks_msec() + 60000
    while requested and Time.get_ticks_msec() < deadline:
        await process_frame
        published = runtime.geo7_dom_result()
        if published.get("publication_status",0) == 1:
            if not runtime._geo7_dom_draining:
                break
        elif published.get("status") not in ["PENDING","LEVEL_REACHED"]:
            break
    var owner := int(published.get("domain",0))
    var material: int = runtime.session.get_fluid_id("fixture:light")
    var capacity := int(published.get("capacity_ml",0))
    var stocked: int = runtime.geo7_session_admit_stock_result(1,material,123456) if owner > 0 and capacity >= 123456 and not runtime._geo7_dom_draining else -1
    var before: Dictionary = runtime.session.inspect_scout_stock(owner,material) if owner > 0 else {}
    var storage: Dictionary = runtime.session.inspect_unpublished_spill_segment(start,start,revision,generation) if stocked == 0 else {}
    ok = _check(ok and requested and published.get("publication_status") == 1 and stocked == 0 and before.get("balance_ml") == 123456 and storage.get("status") == "POSSIBLE_STORAGE" and not storage.get("authorized",true), "STORAGE_CONTROL")
    cursor = _cursor_at(runtime,observer,index) if ok else null
    var proposal: Dictionary = {}
    deadline = Time.get_ticks_msec() + 10000
    while is_instance_valid(cursor) and Time.get_ticks_msec() < deadline:
        await process_frame
        proposal = cursor.advance()
        if proposal.get("status") != "PENDING":
            break
    var observation: Dictionary = proposal.get("observation",{})
    print("P_TRAJECTORY DOM8C_STORAGE ", observation)
    ok = _check(ok and proposal.get("status") == "PROPOSAL" and observation.get("status") == "POSSIBLE_STORAGE" and int(observation.get("steps",0)) == 1 and not observation.get("authorized",true) and not observation.get("certified",true) and observation.get("accepted_trace",PackedVector3Array()).size() == 1 and not is_instance_valid(runtime._hybrid_job), "STORAGE_STOP_CONSUME")
    ok = _check(ok and runtime.session.inspect_scout_stock(owner,material) == before and not runtime.session.inspect_scout_domain(owner+1,ceiling).get("valid",false), "STOCK_AND_NO_SOURCE")
    if is_instance_valid(cursor):
        cursor.cancel()

    # Actual terrain edit after admission, before the physical proposal is
    # allowed to continue. Both job and retained chain must fail closed.
    cursor = _cursor_at(runtime,observer,index) if ok else null
    var center: Vector3 = runtime.terrain.to_global(Vector3(lo) + Vector3.ONE * 0.5)
    var edit: String = runtime.submit_brush(center,true,0.75) if is_instance_valid(cursor) else "skipped"
    ok = _check(ok and edit == "accepted" and runtime.geometry_query.revision != revision, "REAL_EDIT")
    var stale: Dictionary = cursor.advance() if is_instance_valid(cursor) else {}
    var stale_chain: Dictionary = observer.spill_chain(target) if ok else {}
    var after: Dictionary = runtime.session.inspect_scout_stock(owner,material) if owner > 0 else {}
    ok = _check(ok and stale.get("status") == "STALE" and stale_chain.get("status") == "STALE" and not stale_chain.get("authorized",true) and not is_instance_valid(runtime._hybrid_job), "STALE_REJECTED")
    ok = _check(ok and not after.get("domain_valid",true) and after.get("balance_ml") == before.get("balance_ml") and after.get("incoming_ml") == before.get("incoming_ml") and after.get("outgoing_ml") == before.get("outgoing_ml") and after.get("total_ml") == before.get("total_ml") and after.get("ledger_version") == before.get("ledger_version"), "STALE_STOCK")
    if is_instance_valid(cursor):
        cursor.cancel()
    if is_instance_valid(runtime._hybrid_job):
        runtime.hybrid_cancel_observation()
    observer.cancel()
    runtime.geo7_cancel_dom_request()
    deadline = Time.get_ticks_msec() + 30000
    var cleanup: Dictionary = {}
    var diag: Dictionary = {}
    while Time.get_ticks_msec() < deadline:
        await process_frame
        cleanup = observer.drain(256,1000)
        diag = runtime.geo7_observer_diagnostics()
        if cleanup.get("status") == "IDLE" and diag.get("dom_idle",false) and diag.get("indexed_roots",-1) == 0:
            break
    ok = _check(ok and cleanup.get("status") == "IDLE" and not cleanup.get("session_live",true) and diag.get("dom_idle",false) and diag.get("indexed_roots",-1) == 0 and not is_instance_valid(runtime._hybrid_job) and runtime.geo7_session_diagnostics().get("owner",-1) == 0 and runtime.geo7_c_diagnostics().get("budget_faults",-1) == 0, "DRAIN")
    print("P_TRAJECTORY DOM8C_BUDGET_DIAGNOSTIC ",runtime.hybrid_budget_report())
    print("P_TRAJECTORY_MATRIX ", "PASS" if ok else "FAIL")
    runtime.request_close()
