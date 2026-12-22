extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _check(ok: bool, label: String) -> bool:
    print("P_TRAJECTORY ", label, " ", "PASS" if ok else "FAIL")
    return ok

# Local differential witness, not a global collider revision certificate.
func _edit_ray(runtime: Node, center: Vector3) -> Dictionary:
    var query := PhysicsRayQueryParameters3D.create(center + Vector3.UP * 2.0, center - Vector3.UP * 2.0, 1)
    query.collide_with_areas = false
    return runtime.terrain.get_world_3d().direct_space_state.intersect_ray(query)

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
    var rest_case := OS.get_environment("HYD_SCOUT_HYBRID_BASIN") == "1"
    var contained_case := rest_case and OS.get_environment("HYD_SCOUT_CONTAINED") == "1"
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
    var hi := lo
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
    runtime.hybrid_budget_enable()
    var hydraulic_start := Time.get_ticks_msec()
    var ok := _check(field.get("available", false) and generation > 0, "A1")
    if ok:
        ok = runtime.geo7_request_dom(lo * 16 + Vector3i(8,8,8), lo, hi, (lo.y + 1) * 16)
    var pending_seen := false
    var hidden := true
    var result: Dictionary = {}
    deadline = Time.get_ticks_msec() + 60000
    while ok and Time.get_ticks_msec() < deadline:
        await process_frame
        result = runtime.geo7_dom_result()
        if result.get("publication_status", -1) != 1:
            hidden = hidden and not runtime.session.inspect_scout_domain(1, (lo.y + 1) * 16).get("valid", false)
            pending_seen = pending_seen or result.get("publication_staged", false)
        if result.has("publication_status"):
            break
        if result.get("status") not in ["PENDING","LEVEL_REACHED"]:
            break
    var owner := int(result.get("domain", 0))
    var capacity := int(result.get("capacity_ml", 0))
    print("P_TRAJECTORY publication=", result)
    ok = _check(ok and owner > 0 and capacity > 0 and result.get("publication_status") == 1, "A2")
    var light: int = runtime.session.get_fluid_id("fixture:light")
    var stock := capacity
    var accepted: int = runtime.geo7_session_admit_stock_result(1, light, stock) if ok else -1
    var before: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    ok = _check(ok and accepted == 0 and before.get("balance_ml") == stock, "B1")
    # Publication can precede completion of the legacy observer drain.
    var drain_start := Time.get_ticks_msec()
    deadline = drain_start + 30000
    while ok and runtime._geo7_dom_draining and Time.get_ticks_msec() < deadline:
        await process_frame
    ok = _check(ok and not runtime._geo7_dom_draining and runtime._geo7_owner_ready(owner), "FIRST_READY")
    print("P_TRAJECTORY first_drain_ms=", Time.get_ticks_msec() - drain_start)
    var owner2 := 0
    var before1: Dictionary = runtime.session.inspect_scout_stock(owner, light)
    var before2: Dictionary = {}
    if not rest_case:
        var lo2 := Vector3i(2, 18, 18)
        var hi2 := lo2
        var roots_before: int = runtime.geo7_observer_diagnostics().get("indexed_roots", 0)
        var requested: bool = runtime.geo7_request_additional_dom(lo2 * 16 + Vector3i(8,12,8), lo2, hi2, (lo2.y + 1) * 16) if ok else false
        var second: Dictionary = {}
        var hidden_second := true
        deadline = Time.get_ticks_msec() + 60000
        while requested and Time.get_ticks_msec() < deadline:
            await process_frame
            second = runtime.geo7_dom_result()
            if second.get("publication_status", -1) == 1:
                break
            hidden_second = hidden_second and not runtime.session.inspect_scout_domain(owner + 1, (lo2.y + 1) * 16).get("valid", false)
            if second.get("status") not in ["PENDING","LEVEL_REACHED"]:
                break
        owner2 = int(second.get("domain", 0))
        print("P_TRAJECTORY second=", second, " requested=", requested)
        ok = _check(requested and hidden_second and owner2 > owner and second.get("publication_status") == 1 and runtime.session.inspect_scout_domain(owner, (lo.y + 1) * 16).get("valid", false), "P1") and ok
        deadline = Time.get_ticks_msec() + 30000
        while ok and runtime._geo7_dom_draining and Time.get_ticks_msec() < deadline:
            await process_frame
        ok = _check(ok and not runtime._geo7_dom_draining and runtime._geo7_owner_ready(owner2), "SECOND_READY")
        var accepted2: int = runtime.geo7_session_admit_stock_result(2, light, int(second.get("capacity_ml", 0))) if ok else -1
        before1 = runtime.session.inspect_scout_stock(owner, light)
        before2 = runtime.session.inspect_scout_stock(owner2, light)
        ok = _check(accepted2 == 0 and before2.get("balance_ml", 0) > 0, "P1_STOCK") and ok
    # Native collision proposal only; no transport or certified path publication.
    var body = preload("res://scripts/scout_native_backend.gd").new()
    runtime.add_child(body)
    body.setup(runtime.terrain, Vector3(0,20,18.5) if rest_case else Vector3(0,20,18), Vector3(1,0,0))
    var marker := MeshInstance3D.new()
    var mesh := SphereMesh.new()
    mesh.radius = 0.10
    mesh.height = 0.20
    marker.mesh = mesh
    body.add_child(marker)
    var material := StandardMaterial3D.new()
    material.albedo_color = Color.YELLOW
    material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
    marker.material_override = material
    var trace := PackedVector3Array()
    var v := Vector3(1,0,0)
    var triggered := 0
    var unknown := false
    var revision: int = runtime.geometry_query.revision
    var supported := false
    var departed := false
    var receiver := false
    var hits := 0
    var peak_us := 0
    var total_us := 0
    var count := 0
    var contact_counts := {"CONSISTENT":0,"MISMATCH":0,"UNKNOWN":0}
    var physics_batches: Array[int] = []
    var batch_us := 0
    var contact_us := 0
    var contact_peak_us := 0
    var dt := 1.0 / 120.0
    # Allow collision mesh streaming to settle; bounded wait.
    for i in range(120):
        await physics_frame
    generation = runtime.geo7_observation_generation()
    var rest_segment: Dictionary = {}
    var coverage_count := 0
    var stale_coverage: Dictionary = body.inspect_motion_coverage(runtime, dt, 9.81, revision + 1, generation)
    ok = _check(stale_coverage.status == "STALE" and not stale_coverage.certified, "STALE_COVERAGE") and ok
    for i in range(2400 if rest_case else 600):
        if i % 4 == 0:
            if i > 0:
                physics_batches.append(batch_us)
                batch_us = 0
            await physics_frame
        while not runtime.hybrid_physics_can_step():
            await physics_frame
        var start := Time.get_ticks_usec()
        var coverage: Dictionary = body.inspect_motion_coverage(runtime, dt, 9.81, revision, generation)
        if coverage.status != "DATA_AVAILABLE" or coverage.certified:
            runtime.hybrid_charge_physics(Time.get_ticks_usec() - start)
            unknown = true
            break
        coverage_count += 1
        var segment: Dictionary = body.advance(dt, 9.81, 4.0 if rest_case else 0.0)
        var p: Vector3 = segment.to
        if trace.is_empty():
            trace.append(segment.from)
        trace.append(p)
        v = segment.velocity
        if segment.hit:
            hits += 1
            if hits == 1 or hits % 16 == 0:
                var check_start := Time.get_ticks_usec()
                var check: Dictionary = body.inspect_contact_sdf(runtime, segment, revision, generation)
                var check_us := Time.get_ticks_usec() - check_start
                contact_us += check_us
                contact_peak_us = maxi(contact_peak_us, check_us)
                contact_counts[check.status] += 1
                print("P_TRAJECTORY CONTACT_SDF ", check)
            if segment.supported and p.x < 1.0 and p.x > 0.1:
                supported = true
        elif supported and p.x > 1.0 and v.y < -0.25 * v.x - 0.01:
            departed = true
        if runtime.geometry_query.revision != revision or runtime.geo7_observation_generation() != generation or not segment.terrain_hit:
            runtime.hybrid_charge_physics(Time.get_ticks_usec() - start)
            unknown = true
            break
        var candidate: Dictionary = runtime.session.inspect_scout_segment(segment.from, p, owner, light, revision)
        if candidate.get("triggered", false):
            triggered += 1
        if candidate.get("status") == "UNKNOWN":
            runtime.hybrid_charge_physics(Time.get_ticks_usec() - start)
            unknown = true
            break
        receiver = candidate.get("status") == "CANDIDATE" and candidate.get("owner") == owner2 and not candidate.get("authorized", true)
        var elapsed := Time.get_ticks_usec() - start
        runtime.hybrid_charge_physics(elapsed)
        batch_us += elapsed
        total_us += elapsed
        peak_us = maxi(peak_us, elapsed)
        count += 1
        if i % 20 == 0:
            print("P_TRAJECTORY NATIVE sample=", i, " p=", p, " v=", v, " hits=", hits)
        if rest_case and segment.rest:
            rest_segment = segment
            break
        if receiver:
            break
        if p.y < 16.0 or p.x > (7.0 if rest_case else 4.0):
            break
    ok = _check(coverage_count == count and count > 0 and not unknown, "MOTION_COVERAGE") and ok
    physics_batches.append(batch_us)
    physics_batches.sort()
    var batch_p99: int = physics_batches[mini(physics_batches.size() - 1, ceili(physics_batches.size() * 0.99) - 1)]
    print("P_TRAJECTORY PHYSICS_BUDGET batches=", physics_batches.size(), " p99_us=", batch_p99, " peak_us=", physics_batches.back())
    print("P_TRAJECTORY NATIVE supported=", supported, " departed=", departed, " receiver_dom=", receiver, " triggered=", triggered, " unknown=", unknown, " hits=", hits, " steps=", count, " total_us=", total_us, " peak_us=", peak_us)
    print("P_TRAJECTORY CONTACT_SUMMARY counts=", contact_counts, " total_us=", contact_us, " peak_us=", contact_peak_us)
    ok = _check(contact_counts.CONSISTENT > 0 and contact_counts.MISMATCH == 0 and contact_counts.UNKNOWN == 0, "CONTACT_SDF") and ok
    if rest_case:
        var negative = preload("res://scripts/scout_native_backend.gd").new()
        var rejected: bool = not negative.request_rest_discovery(runtime, rest_segment, Vector3i(1,17,17), Vector3i(5,19,20), 19 * 16, revision + 1, generation)
        negative.free()
        ok = _check(rejected and not rest_segment.is_empty(), "STALE_REST") and ok
        var bounds_lo := Vector3i(0,15,15) if contained_case else Vector3i(1,17,17)
        var bounds_hi := Vector3i(5,18,22) if contained_case else Vector3i(5,19,20)
        var ceiling := (18 if contained_case else 19) * 16
        var requested_rest: bool = body.request_rest_discovery(runtime, rest_segment, bounds_lo, bounds_hi, ceiling, revision, generation)
        var discovery: Dictionary = {}
        deadline = Time.get_ticks_msec() + 60000
        while requested_rest and Time.get_ticks_msec() < deadline:
            await process_frame
            discovery = runtime.geo7_dom_result()
            if discovery.has("publication_status") or discovery.get("status") not in ["PENDING","LEVEL_REACHED"]:
                break
        print("P_TRAJECTORY REST_DISCOVERY ", discovery)
        ok = _check(discovery.has("boundary_at_level") and discovery.has("solid_shell_proven") and discovery.get("solid_shell_proven", not contained_case) == contained_case and discovery.get("boundary_at_level", contained_case) != contained_case and discovery.get("containment_certified", true) == false, "REST_PROOF_TELEMETRY") and ok
        ok = _check(requested_rest and discovery.get("publication_status") == 1 and discovery.get("capacity_ml", 0) > 0 and not discovery.get("authorized", true), "REST_CANDIDATE") and ok
        ok = _check(runtime.session.inspect_scout_stock(owner, light) == before1, "P4") and ok
    else:
        ok = _check(supported and departed and receiver and not unknown, "NATIVE_COMPOSITE") and ok
        ok = _check(runtime.session.inspect_scout_stock(owner, light) == before1 and runtime.session.inspect_scout_stock(owner2, light) == before2, "P4") and ok
    await process_frame
    await process_frame
    runtime.hybrid_budget_pause(true)
    # Replay only recorded native motion; no second simulation or streaming viewer.
    var trail := MeshInstance3D.new()
    var lines := ImmediateMesh.new()
    trail.mesh = lines
    runtime.terrain.add_child(trail)
    var camera := Camera3D.new()
    runtime.add_child(camera)
    if trace.size() > 1:
        lines.surface_begin(Mesh.PRIMITIVE_LINE_STRIP, material)
        for point in trace:
            lines.surface_add_vertex(point)
        lines.surface_end()
        var focus: Vector3 = runtime.terrain.to_global((trace[0] + trace[trace.size() - 1]) * 0.5)
        camera.global_position = focus + Vector3(5,4,8)
        camera.look_at(focus)
        camera.make_current()
        body.collision_mask = 0
        var replay_start := Time.get_ticks_msec()
        while Time.get_ticks_msec() - replay_start < 8000:
            await process_frame
            var fraction := clampf(float(Time.get_ticks_msec() - replay_start) / 8000.0, 0.0, 1.0)
            body.global_position = runtime.terrain.to_global(trace[mini(trace.size()-1, int(fraction * (trace.size()-1)))])
        body.global_position = runtime.terrain.to_global(trace[trace.size()-1])
        await create_timer(3.0).timeout
    ok = _check(trace.size() > 1, "VISUAL_TRACE") and ok
    trail.queue_free()
    await process_frame
    runtime.hybrid_budget_pause(false)
    # Real edit after the positive observational result. Never resume the
    # old motion token even if the engine still exposes its old collider.
    if contained_case:
        var edit_center: Vector3 = runtime.terrain.to_global(Vector3(3,18,18.5))
        await physics_frame
        var ray_before := _edit_ray(runtime, edit_center)
        var edit_start := Time.get_ticks_usec()
        var sdf_before: Dictionary = runtime.geometry_query.sample(edit_center)
        var edit_result: String = runtime.submit_brush(edit_center, true, 0.75)
        var after_edit: Dictionary = body.inspect_motion_coverage(runtime, dt, 9.81, revision, generation)
        var invalidated: Dictionary = runtime.geo7_dom_result()
        runtime.hybrid_charge_physics(Time.get_ticks_usec() - edit_start)
        print("P_TRAJECTORY EDIT_INVALIDATION edit=", edit_result, " coverage=", after_edit, " dom=", invalidated)
        ok = _check(edit_result == "accepted" and runtime.geometry_query.revision != revision and after_edit.status == "STALE" and not after_edit.certified and invalidated.get("status") == "STALE" and not invalidated.get("authorized", true), "EDIT_INVALIDATION") and ok
        var sdf_after: Dictionary = runtime.geometry_query.sample(edit_center)
        print("P_TRAJECTORY EDIT_SDF before=", sdf_before, " after=", sdf_after)
        ok = _check(sdf_before.get("sdf") != null and sdf_after.get("sdf") != null and float(sdf_before.sdf) > 0.0 and float(sdf_after.sdf) < 0.0, "EDIT_SDF") and ok
        # Wait for an actual changed terrain collision, never a fixed delay
        # interpreted as proof. Old token remains stale throughout.
        var ray_after: Dictionary = {}
        var collision_changed := false
        var collider_deadline := Time.get_ticks_msec() + 5000
        while Time.get_ticks_msec() < collider_deadline:
            await physics_frame
            var ray_start := Time.get_ticks_usec()
            ray_after = _edit_ray(runtime, edit_center)
            if not ray_before.is_empty() and not ray_after.is_empty() and ray_before.get("collider") == runtime.terrain and ray_after.get("collider") == runtime.terrain:
                var old_hit: Vector3 = ray_before.position
                var new_hit: Vector3 = ray_after.position
                var surface: Dictionary = runtime.geometry_query.sample(new_hit)
                collision_changed = new_hit.y > old_hit.y + 0.1 and surface.get("sdf") != null and absf(float(surface.sdf)) <= 0.125
            runtime.hybrid_charge_physics(Time.get_ticks_usec() - ray_start)
            if collision_changed:
                break
        print("P_TRAJECTORY EDIT_COLLIDER before=", ray_before, " after=", ray_after, " changed=", collision_changed)
        ok = _check(collision_changed, "EDIT_COLLIDER") and ok
    # Retire both domain leases before the final budget verdict.
    var cancel_start := Time.get_ticks_usec()
    runtime.geo7_cancel_dom_request()
    runtime.hybrid_charge_physics(Time.get_ticks_usec() - cancel_start)
    deadline = Time.get_ticks_msec() + 30000
    var drained := false
    while Time.get_ticks_msec() < deadline:
        await process_frame
        var drain_diag: Dictionary = runtime.geo7_observer_diagnostics()
        if drain_diag.dom_idle and drain_diag.indexed_roots == 0:
            drained = true
            break
    ok = _check(drained, "DEPENDENCY_DRAIN") and ok
    await process_frame
    await process_frame
    var diag: Dictionary = runtime.geo7_observer_diagnostics()
    var cdiag: Dictionary = runtime.geo7_c_diagnostics()
    print("P_TRAJECTORY SHARED_DOM_BUDGET ", diag, " accounting=", cdiag)
    runtime.geo7_overrun_report()
    # Separate callbacks: sum of maxima is a conservative upper bound,
    # not a measured combined frame percentile or a shared scheduling guarantee.
    var combined_upper := int(diag.get("peak_us", 0)) + int(physics_batches.back())
    print("P_TRAJECTORY COMBINED_UPPER_US ", combined_upper)
    var shared: Dictionary = runtime.hybrid_budget_report()
    print("P_TRAJECTORY SHARED_FRAME_BUDGET ", shared)
    _check(shared.frames > 0 and shared.pending_us == 0 and shared.peak_us <= 4000 and shared.p99_us <= 3000 and shared.overrun_ratio <= 0.02, "BUDGET_UPPER")
    ok = _check(shared.pending_us == 0 and int(cdiag.get("budget_faults", -1)) == 0, "ACCOUNTING_INTEGRITY") and ok
    runtime.hybrid_budget_pause(true)
    body.queue_free()
    if contained_case:
        await create_timer(3.0).timeout
    camera.queue_free()
    print("P_TRAJECTORY_MATRIX ", "PASS" if ok else "FAIL")
    runtime.request_close()
