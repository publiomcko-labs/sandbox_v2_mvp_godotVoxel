extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

func _gate(ok: bool, name: String) -> bool:
    print("DOM8C_COLLIDER ", name, " ", "PASS" if ok else "FAIL")
    return ok

func _current(terrain: Node, p: Vector3i, timeout_ms: int = 60000) -> Dictionary:
    var deadline := Time.get_ticks_msec() + timeout_ms
    var req: int = 0
    var r: Dictionary = {}
    while Time.get_ticks_msec() < deadline:
        await physics_frame
        if req == 0:
            var start: Dictionary = terrain.geo7_request_collider(p)
            if start.get("status") == "REQUESTED":
                req = int(start.get("request", 0))
                print("DOM8C_COLLIDER_REQUEST ", p, " ", req)
            continue
        r = terrain.geo7_observe_collider(p, req)
        if r.get("status") == "CURRENT":
            print("DOM8C_COLLIDER_OBSERVED ", p, " ", r)
            return r
        if r.get("status") in ["STALE", "UNKNOWN"]:
            # Fail the admitted request; never replace a failed proof silently.
            break
    print("DOM8C_COLLIDER_NOT_CURRENT ", p, " request=", req, " result=", r)
    return r

func _observed(r: Dictionary, kind: String) -> bool:
    return r.get("status") == "CURRENT" and r.get("kind") == kind and not r.get("authorized", true) and not r.get("certified", true) and int(r.get("physics_frame", 0)) > int(r.get("installed_frame", 0))

func _ray(terrain: Node3D) -> Dictionary:
    var a := terrain.to_global(Vector3(-0.46875, 22.0, 18.53125))
    var b := terrain.to_global(Vector3(-0.46875, 17.0, 18.53125))
    var q := PhysicsRayQueryParameters3D.create(a, b, 1)
    return terrain.get_world_3d().direct_space_state.intersect_ray(q)

func _run() -> void:
    var base := ProjectSettings.globalize_path("user://dom8c_collider_" + str(Time.get_ticks_usec()))
    var mod := base.path_join("mods/fixture")
    DirAccess.make_dir_recursive_absolute(mod.path_join("content"))
    var manifest := FileAccess.open(mod.path_join("manifest.json"), FileAccess.WRITE)
    manifest.store_string(JSON.stringify({"mod_id":"fixture","version":"1.0.0","schema_version":1,"script_policy":"data_only","dependencies":[],"content_roots":["content"]}))
    manifest.close()
    var f := FileAccess.open(mod.path_join("content/light.json"), FileAccess.WRITE)
    f.store_string(JSON.stringify({"id":"fixture:light","type":"liquid","data":{"density":850.0,"viscosity":0.2}}))
    f.close()
    OS.set_environment("V3_MOD_ROOT", base.path_join("mods"))
    OS.set_environment("V3_WORLD_ROOT", base.path_join("worlds"))
    OS.set_environment("V3_WORLD_ID", "collider")
    OS.set_environment("HYD_SCOUT_V7_FIXTURE", "1")
    OS.set_environment("HYD_SCOUT_HYBRID_BASIN", "1")
    OS.set_environment("HYD_GEO7", "1")
    OS.set_environment("HYD_GEO7_E9", "1")
    OS.set_environment("HYD_SCOUT_SESSION", "1")
    var scene: PackedScene = load("res://scenes/v3_main.tscn")
    var runtime = scene.instantiate()
    root.add_child(runtime)
    if not runtime.running:
        quit(1)
        return
    runtime.player.set_process(false)
    runtime.player.set_physics_process(false)
    var terrain: Node3D = runtime.terrain
    var origin: Vector3 = runtime.player.global_position
    var api := terrain.has_method("geo7_request_collider") and terrain.has_method("geo7_observe_collider_box") and terrain.has_method("geo7_release_colliders")
    var ok := _gate(api, "ENGINE_API")
    if not api:
        print("DOM8C_COLLIDER_MATRIX FAIL")
        runtime.request_close()
        return
    var deadline := Time.get_ticks_msec()+60000
    var hit: Dictionary = {}
    var generation: int = 0
    var stable_since := Time.get_ticks_msec()
    while Time.get_ticks_msec() < deadline:
        await physics_frame
        var g: int = runtime.geo7_observation_generation()
        if g <= 0 or g != generation:
            generation = g
            stable_since = Time.get_ticks_msec()
            continue
        if Time.get_ticks_msec()-stable_since < 250:
            continue
        hit = _ray(terrain)
        if hit.get("collider") == terrain:
            break
    var terrain_hit: bool = hit.get("collider") == terrain and generation > 0
    ok = _gate(terrain_hit, "REAL_TERRAIN") and ok
    if not terrain_hit:
        print("DOM8C_COLLIDER_MATRIX FAIL")
        runtime.request_close()
        return
    var contact: Vector3 = hit.position
    var p: Vector3i = terrain.voxel_to_mesh_block_position(terrain.to_local(contact), 0)
    var first: Dictionary = await _current(terrain,p)
    ok = _gate(_observed(first,"SHAPE"), "SHAPE_CURRENT") and ok
    if _observed(first,"SHAPE"):
        # _current returns in the physics callback itself. Requery the actual
        # collision RID and require agreement with this exact installed body.
        hit = _ray(terrain)
    ok = _gate(_observed(first,"SHAPE") and hit.get("collider") == terrain and hit.get("rid") == first.get("body"), "REAL_BODY_ID") and ok
    # Actual massless sphere test motion. This qualifies the installed body
    # identity, not a continuous SDF/recovery certificate for route segments.
    var probe := CharacterBody3D.new()
    probe.collision_layer=0
    probe.collision_mask=1
    var holder := CollisionShape3D.new()
    var sphere := SphereShape3D.new()
    sphere.radius=0.025
    holder.shape=sphere
    probe.add_child(holder)
    terrain.get_parent().add_child(probe)
    probe.global_position=contact+Vector3.UP*0.10
    await physics_frame
    var before: Dictionary = terrain.geo7_observe_collider(p,int(first.get("request",0)))
    var motion := probe.move_and_collide(Vector3.DOWN*0.20,true,0.001)
    var after: Dictionary = terrain.geo7_observe_collider(p,int(first.get("request",0)))
    ok = _gate(_observed(before,"SHAPE") and _observed(after,"SHAPE") and motion!=null and motion.get_collider()==terrain and motion.get_collider_rid()==first.get("body"),"SPHERE_BODY_ID") and ok
    probe.queue_free()
    var wrong: Dictionary = terrain.geo7_observe_collider(p,int(first.get("request",0))+1)
    ok = _gate(wrong.get("status") != "CURRENT", "WRONG_REQUEST") and ok
    var box: Dictionary = terrain.geo7_observe_collider_box(p,p)
    var missing: Dictionary = terrain.geo7_observe_collider_box(p,p+Vector3i.UP)
    ok = _gate(box.get("status") == "CURRENT" and box.get("blocks") == 1 and missing.get("status") != "CURRENT", "BOX_MISSING_REJECTED") and ok
    var upper := p+Vector3i.UP
    var empty: Dictionary = await _current(terrain,upper)
    ok = _gate(_observed(empty,"EXPLICIT_EMPTY") and empty.get("body") == RID() and empty.get("shape") == RID(), "EMPTY_CURRENT") and ok
    box = terrain.geo7_observe_collider_box(p,upper)
    ok = _gate(box.get("status") == "CURRENT" and box.get("blocks") == 2 and not box.get("authorized",true), "BOX_TWO_CURRENT") and ok
    # Exercise configuration changes and the actual deferred replacement path.
    var delay: int = terrain.get_collision_update_delay()
    terrain.set_collision_update_delay(4000)
    var old: Dictionary = terrain.geo7_observe_collider(p,int(first.get("request",0)))
    ok = _gate(old.get("status") != "CURRENT", "CONFIG_STALE") and ok
    first = await _current(terrain,p)
    var second: Dictionary = await _current(terrain,p)
    ok = _gate(_observed(first,"SHAPE") and _observed(second,"SHAPE") and second.get("deferred",false), "DEFERRED_CURRENT") and ok
    terrain.set_collision_update_delay(delay)
    first = await _current(terrain,p)
    var revision: int = runtime.geometry_query.revision
    var edit: String = runtime.submit_brush(contact,true,0.75) if _observed(first,"SHAPE") else "skipped"
    await physics_frame
    var stale: Dictionary = terrain.geo7_observe_collider(p,int(first.get("request",0)))
    ok = _gate(edit=="accepted" and runtime.geometry_query.revision!=revision and stale.get("status") in ["UNKNOWN","STALE"], "EDIT_STALE") and ok
    # Reproof after the real edit, then actual viewer relocation without editing.
    first = await _current(terrain,p)
    revision = runtime.geometry_query.revision
    var old_generation: int = int(terrain.geo7_data_state().get("generation",0))
    if _observed(first,"SHAPE"):
        runtime.player.global_position=origin+Vector3(512,0,0)
    deadline=Time.get_ticks_msec()+45000
    var changed := false
    while _observed(first,"SHAPE") and Time.get_ticks_msec()<deadline:
        await physics_frame
        if int(terrain.geo7_data_state().get("generation",0))!=old_generation:
            changed=true
            break
    stale=terrain.geo7_observe_collider(p,int(first.get("request",0)))
    ok = _gate(_observed(first,"SHAPE") and changed and runtime.geometry_query.revision==revision and stale.get("status") in ["STALE","UNKNOWN"],"STREAM_STALE") and ok
    terrain.geo7_release_colliders()
    # Cleanup is a measured requirement and retains no installed receipt.
    deadline = Time.get_ticks_msec()+30000
    var diag: Dictionary = {}
    while Time.get_ticks_msec()<deadline:
        await process_frame
        diag = terrain.geo7_collider_diagnostics()
        if diag.get("records",-1) == 0 and diag.get("retained_bytes",-1) == 0:
            break
    ok = _gate(diag.get("records",-1) == 0 and diag.get("retained_bytes",-1) == 0,"RELEASE_DRAIN") and ok
    ok = _gate(runtime.session.get_scout_session_state().get("accounts",-1)==0 and not runtime._scout_publication_live and not runtime._scout_publication_pending,"NO_AUTHORITY") and ok
    print("DOM8C_COLLIDER_MATRIX ", "PASS" if ok else "FAIL")
    runtime.player.global_position=origin
    runtime.request_close()
