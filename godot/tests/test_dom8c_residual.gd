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
    # Actual data-only records loaded and pinned by V3WorldSession. The
    # foreign world/seed controls overlap the origin and would block the
    # proof if the native catalogue failed to filter them.
    for name in ["sink_first","sink_second","sink_foreign","sink_other_seed"]:
        var data := {"world":"producers","seed":20261119,"material":"fixture:light","root":[0,20,18],"offset":[0,8,8],"level":1}
        if name == "sink_second":
            data["offset"] = [8,8,8]
        elif name == "sink_foreign" or name == "sink_other_seed":
            data["root"] = [-1,20,18]
            data["offset"] = [0,0,0]
            data["level"] = 0
            if name == "sink_foreign":
                data["world"] = "other"
            else:
                data["seed"] = 20261120
        var f := FileAccess.open(mod.path_join("content/" + name + ".json"),FileAccess.WRITE)
        f.store_string(JSON.stringify({"id":"fixture:"+name,"type":"spill_observation_sink","data":data}))
        f.close()
    OS.set_environment("V3_WORLD_SEED","20261119")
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

    var setup_ok := ok
    var material: int = runtime.session.get_fluid_id("fixture:light")
    var ids: Array = runtime.session.get_content_ids()
    var expected_sink: int = ids.find("fixture:sink_first")+1
    var driver = runtime.spill_assessment
    var baseline: int = runtime.geo7_observer_diagnostics().get("indexed_roots",-1)

    # Pinned catalogue is compiled inside Native from the immutable world
    # snapshot; no list or authorized flags are provided by this caller.
    var started: bool = setup_ok and expected_sink > 0 and driver.set_pinned_catalogue() and driver.begin_component(runtime,observer,target,material)
    var evidence: Dictionary = await _assessment(runtime) if started else {}
    print("P_TRAJECTORY DOM8C_PINNED ",evidence)
    ok = _check(started and evidence.get("declaration_provenance") == "PINNED_MOD_SNAPSHOT" and evidence.get("status") == "SINK_CANDIDATE" and evidence.get("sink") == expected_sink and evidence.get("connectivity_upper_ticks") == ceiling and not evidence.get("authorized",true) and not evidence.get("certified",true), "PINNED_CATALOGUE") and ok

    var search: RefCounted = load("res://scripts/hydraulics/spill_level_search.gd").new()
    started = setup_ok and search.begin(runtime,observer,material,ceiling,ceiling,16,1)
    var bound: Dictionary = {}
    deadline = Time.get_ticks_msec()+60000
    while started and Time.get_ticks_msec()<deadline:
        await process_frame
        bound = search.advance()
        if bound.get("status") != "PENDING":
            break
    print("P_TRAJECTORY DOM8C_PINNED_SEARCH ",bound)
    ok = _check(started and bound.get("status") == "BOUNDED_CONNECTIVITY" and bound.get("destination") == expected_sink and bound.get("connectivity_upper_ticks") == ceiling and not bound.get("authorized",true),"PINNED_SEARCH") and ok

    var injected: Array = [{"id":999,"material":material,"revision":revision,"generation":generation,"root":lo,"offset":Vector3i.ZERO,"level":0,"authorized":true,"available":true}]
    var rejected: bool = setup_ok and not runtime.session.begin_spill_assessment(observer._native,{"kind":"COMPONENT","target":target,"pinned_catalogue":true,"complete_snapshot":true},injected,revision,generation,driver.declaration_serial,material,runtime._dom_next_owner)
    if setup_ok and not rejected:
        runtime.session.retire_spill_assessment()
        runtime.session.drain_spill_assessment(runtime.geo7_unregister_owned_dependency,256)
    ok = _check(rejected and runtime.geo7_observer_diagnostics().get("indexed_roots",-1) == baseline,"CATALOGUE_INJECTION_REJECTED") and ok

    # Irregular lower proof must NOT infer exclusion in this genuinely open
    # real region; its positive irregular cut is a deterministic core focal.
    started = setup_ok and driver.set_snapshot([],true) and driver.begin_lower_cut(runtime,observer,lo-Vector3i(1,2,1),lo+Vector3i(1,1,1),ceiling,material)
    evidence = await _assessment(runtime) if started else {}
    print("P_TRAJECTORY DOM8C_REAL_CUT ",evidence)
    ok = _check(started and evidence.get("status") == "INCONCLUSIVE" and not evidence.has("connectivity_lower_ticks") and not evidence.get("authorized",true) and runtime.geo7_observer_diagnostics().get("indexed_roots",-1) == baseline,"OPEN_CUT_NOT_EXCLUDED") and ok

    # Negative at the real Godot Native binding: use an authentic second
    # capture, then alter a COPY of one byte. This is deliberate fault
    # injection, not a claim that the actual voxel engine supplied bad bytes.
    var second: RefCounted = load("res://scripts/hydraulics/domain_incremental_observer.gd").new()
    var second_result: Dictionary = second.begin(runtime.geometry_query,seed,lo,hi,ceiling,false,true,allowed_lo,allowed_hi,true) if setup_ok else {}
    deadline = Time.get_ticks_msec()+60000
    while second_result.get("status") == "PENDING" and Time.get_ticks_msec()<deadline:
        await process_frame
        second_result = second.advance(256,2000)
    if second_result.get("status") == "SPILL_LEVEL_READY":
        deadline = Time.get_ticks_msec()+60000
        while Time.get_ticks_msec()<deadline:
            await process_frame
            second_result = second.advance_spill_level(256)
            if second_result.get("status") != "PENDING":
                break
    var altered: PackedByteArray = second._bytes.duplicate() if second_result.get("status") == "READY" else PackedByteArray()
    var byte_result: Dictionary = {}
    if not altered.is_empty():
        altered[0] = altered[0] ^ 1
        byte_result = second._native.step_spill_level(altered,second._origin,second._size,revision,generation,true,1)
    print("P_TRAJECTORY DOM8C_INJECTED_BYTE ",byte_result)
    ok = _check(not altered.is_empty() and byte_result.get("status") == "STALE" and not byte_result.get("authorized",true) and second._native.spill_chain(target,revision,generation,true).get("status") != "CONNECTED","CONTRADICTORY_BYTE_REJECTED") and ok
    second.cancel()
    var second_cleanup: Dictionary = {}
    deadline = Time.get_ticks_msec()+15000
    while Time.get_ticks_msec()<deadline:
        await process_frame
        second_cleanup = second.drain(256,1000)
        if second_cleanup.get("status") == "IDLE":
            break
    ok = _check(second_cleanup.get("status") == "IDLE","BYTE_DRAIN") and ok

    # Real, generation-only stream eviction with an outstanding owned read.
    # No edit, no injected generation, no manual feed acknowledgement. Move
    # the fixture's actual viewer away ONLY for this negative control.
    started = setup_ok and driver.set_pinned_catalogue() and driver.begin_component(runtime,observer,target,material)
    deadline = Time.get_ticks_msec()+15000
    while started and runtime.geo7_observer_diagnostics().get("indexed_roots",0) <= baseline and not driver.idle() and Time.get_ticks_msec()<deadline:
        await process_frame
    var retained: bool = started and runtime.geo7_observer_diagnostics().get("indexed_roots",0) > baseline and not driver.idle()
    var old_generation: int = int(runtime.terrain.geo7_data_state().get("generation",0))
    if retained:
        runtime.player.global_position = origin + Vector3(512,0,0)
    var stream_changed := false
    var active_at_change := false
    var data_unavailable := false
    deadline = Time.get_ticks_msec()+45000
    while retained and Time.get_ticks_msec()<deadline:
        await process_frame
        if not stream_changed and int(runtime.terrain.geo7_data_state().get("generation",0)) != old_generation:
            active_at_change = not driver.idle()
            stream_changed = true
        # is_area_editable is the same actual Voxel Tools data authority
        # used by GeometryQuery; distinguish eviction from a closed feed.
        data_unavailable = not runtime.geometry_query._is_region_available(AABB(Vector3(lo),Vector3(2,2,2)))
        if stream_changed and data_unavailable and driver.idle():
            break
    evidence = await _assessment(runtime) if started else {}
    var unavailable_capture: Dictionary = runtime.geometry_query.capture_scout_root(lo,revision)
    print("P_TRAJECTORY DOM8C_STREAM old_generation=",old_generation," new_generation=",runtime.terrain.geo7_data_state()," revision=",runtime.geometry_query.revision," active_at_change=",active_at_change," available=",unavailable_capture.get("available")," evidence=",evidence)
    ok = _check(retained and stream_changed and runtime.geometry_query.revision == revision and evidence.get("status") == "STALE" and not evidence.has("connectivity_upper_ticks") and not evidence.get("authorized",true),"GENERATION_ONLY_STALE") and ok
    ok = _check(data_unavailable and not unavailable_capture.get("available",true) and not observer.spill_observation_valid(revision,generation),"REAL_UNAVAILABLE") and ok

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
    ok = _check(runtime.session.get_scout_session_state().get("accounts",-1) == 0 and not runtime._scout_publication_live and not runtime._scout_publication_pending and runtime.geometry_query.revision == revision,"NO_STOCK_OR_EDIT") and ok
    ok = _check(cleanup.get("status") == "IDLE" and driver.idle() and diag.get("indexed_roots",-1) == 0 and runtime.geo7_c_diagnostics().get("budget_faults",-1) == 0,"RESIDUAL_DRAIN") and ok
    print("P_TRAJECTORY_MATRIX ","PASS" if ok else "FAIL")
    runtime.player.global_position = origin
    runtime.request_close()

func _assessment(runtime: Node) -> Dictionary:
    var deadline := Time.get_ticks_msec()+60000
    while Time.get_ticks_msec()<deadline:
        await process_frame
        var r: Dictionary = runtime.spill_assessment.take()
        if r.get("status") != "PENDING":
            return r
    runtime.spill_assessment.cancel()
    return {"status":"TIMEOUT","authorized":false,"certified":false}
