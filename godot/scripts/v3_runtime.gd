extends Node
# Explicit source-tree entrypoint. Do not change the A5 default main scene.
# WorldCore owns command IDs and revisions; Voxel Tools owns voxel streaming.
signal terrain_edited(bounds: AABB, revision: int, command: int)
const WORLD_SCENE := preload("res://scenes/main.tscn")
const EDITOR := preload("res://scripts/v3_edit_controller.gd")
const DFL_LAYER := preload("res://scripts/dfl_static_layer.gd")
const DFL_RECIPE := preload("res://scripts/dfl_recipe.gd")
const DFL_DYNAMIC := preload("res://scripts/dfl_dynamic_layer.gd")
const RPL_DIAGNOSTIC := preload("res://scripts/rpl2_diagnostic_layer.gd")
const SCOUT_RIBBON := preload("res://scripts/scout_ribbon.gd")
const G20_HALO := preload("res://scripts/g20_sdf_halo.gd")
const TICK_BUDGET := 4
@export var geology_enabled := false
@export var caves_enabled := false
@export var dfl_reference_off := false
@export var dfl_enabled := false
@export var dfl_flow_enabled := false
@export var rpl_enabled := false
@export var dfl_benchmark_wet_edits := false
@export var dfl_water_visible := true
var cave_config: Dictionary = {}
var fluid_config: Dictionary = {}
var fluid_layer: Node3D
var dynamic_layer: Node3D
var rpl_diagnostic_layer: Node3D
var g20_halo: Node3D
var last_rpl2_step: Dictionary = {}
var scout_ribbon: Node3D
var _live_log_path:String=OS.get_environment("SCOUT_LIVE_LOG")
var _live_log_next:int=0
var _edit_log_path:String=OS.get_environment("SCOUT_EDIT_LOG")
var _live_sim_s:float=0.0
var _live_sim_at_ms:int=0
var _rf_c123_enabled:bool=not OS.get_environment("RF_C123_TRACE_PATH").is_empty()
var last_dfl3_step: Dictionary = {}
var geology_config: Dictionary = {}
var selected_material := 0
var session: V3WorldSession
var world: WorldBootstrap
var terrain: VoxelLodTerrain
var player: Node3D
var rocks: Node3D
var status: Label
var running := false
var saving := false
var closing := false
var last_revision := 0
var _last_usec := 0
var _next_command := 1
var _dfl3_gate_open := true
# DFL4: in-memory diagnostic ring, not a DFL5 persistent hydraulic journal.
var _dfl4_edits: Array[Dictionary] = []
var _dfl4_diagnostics_enabled := false
var _dfl4_opening_metrics: Dictionary = {}

func _ready() -> void:
    get_tree().auto_accept_quit = false
    # F9 usable in ordinary DFL4 gameplay, no special debug env required.
    _dfl4_diagnostics_enabled=dfl_flow_enabled or rpl_enabled or OS.get_environment("DFL4_DIAGNOSTICS")=="1"
    var first := ProjectSettings.globalize_path("res://mods/first-party")
    var mods := OS.get_environment("V3_MOD_ROOT")
    var worlds := OS.get_environment("V3_WORLD_ROOT")
    var world_id := OS.get_environment("V3_WORLD_ID")
    var seed_text := OS.get_environment("V3_WORLD_SEED")
    if mods.is_empty():
        mods = ProjectSettings.globalize_path("user://mods_v3")
    if worlds.is_empty():
        worlds = ProjectSettings.globalize_path("user://worlds_v34_dfl" if dfl_enabled else ("user://worlds_v33c" if caves_enabled else ("user://worlds_v32" if geology_enabled else "user://worlds_v3")))
    if world_id.is_empty():
        world_id = "world"
    if seed_text.is_empty():
        seed_text = "20261119"
    if not seed_text.is_valid_int() or seed_text.to_int() < 0 or seed_text.to_int() > 2147483000:
        _fatal("invalid seed")
        return
    if not mods.is_absolute_path() or not worlds.is_absolute_path():
        _fatal("mod and world roots must be absolute")
        return
    if DirAccess.make_dir_recursive_absolute(mods) != OK or DirAccess.make_dir_recursive_absolute(worlds) != OK:
        _fatal("cannot create V3 directories")
        return
    session = V3WorldSession.new()
    var opened := false
    if geology_enabled:
        var profile := OS.get_environment("V3_GEOLOGY_PROFILE")
        if profile.is_empty():
            profile = "earth:temperate"
        if caves_enabled:
            var cave_profile := OS.get_environment("V3_CAVE_PROFILE")
            if cave_profile.is_empty():
                cave_profile = "karst:natural"
            if dfl_enabled:
                opened = session.open_dfl(first, mods, worlds, world_id, seed_text.to_int(),
                    ProjectSettings.globalize_path("res://mods/geology"),profile,
                    ProjectSettings.globalize_path("res://mods/caves"),cave_profile,
                    ProjectSettings.globalize_path("res://mods/dfl"),"hydro:static_water")
            else:
                opened = session.open_caves(first, mods, worlds, world_id, seed_text.to_int(),
                    ProjectSettings.globalize_path("res://mods/geology"),profile,
                    ProjectSettings.globalize_path("res://mods/caves"),cave_profile)
            if opened:
                var cave_parsed: Variant = JSON.parse_string(session.get_cave_json())
                if not cave_parsed is Dictionary:
                    _fatal("invalid compiled cave config")
                    return
                cave_config = cave_parsed
                if dfl_enabled:
                    var fluid_parsed: Variant = JSON.parse_string(session.get_fluid_json())
                    if not fluid_parsed is Dictionary:
                        _fatal("invalid pinned DFL static recipe")
                        return
                    fluid_config = fluid_parsed
        else:
            opened = session.open_geology(first, mods, worlds, world_id, seed_text.to_int(),
                ProjectSettings.globalize_path("res://mods/geology"), profile)
        if opened:
            var parsed: Variant = JSON.parse_string(session.get_geology_json())
            if not parsed is Dictionary:
                _fatal("invalid compiled geology config")
                return
            geology_config = parsed
    else:
        opened = session.open(first, mods, worlds, world_id, seed_text.to_int())
    if not opened:
        _fatal("session open: " + session.get_last_error())
        return
    var path := session.get_world_path()
    OS.set_environment("A3_SAVE_PATH", path.path_join("terrain.sqlite"))
    OS.set_environment("A4_ROCK_STATE_PATH", path.path_join("rocks.json"))
    world = WORLD_SCENE.instantiate() as WorldBootstrap
    terrain = world.get_node("Terrain") as VoxelLodTerrain
    # Clipbox is the pinned native multi-viewer streamer, RPL only.
    if rpl_enabled:
        terrain.streaming_system=VoxelLodTerrain.STREAMING_SYSTEM_CLIPBOX
    terrain.set("world_seed", seed_text.to_int())
    terrain.set("geology_config", geology_config)
    terrain.set("cave_config", cave_config)
    terrain.set("fluid_config", fluid_config)
    player = world.get_node("Player") as Node3D
    if dfl_enabled:
        player.set("a5_water_physics_enabled",false)
    # Optional explicit exploratory spawn from validated fixture coordinates.
    if caves_enabled:
        var spawn := OS.get_environment("V3_CAVE_SPAWN").split(",")
        if spawn.size()==3 and spawn[0].is_valid_float() and spawn[1].is_valid_float() and spawn[2].is_valid_float():
            var pos := Vector3(float(spawn[0]),float(spawn[1]),float(spawn[2]))
            if pos.is_finite() and pos.length()<1000000.0:
                player.position=pos
    rocks = world.get_node("RockManager") as Node3D
    status = world.get_node("HUD/Status") as Label
    var editor := world.get_node("EditController")
    editor.set_script(EDITOR)
    editor.set("coordinator", self)
    if dfl_reference_off or dfl_enabled:
        var legacy_water := world.get_node("Water")
        world.remove_child(legacy_water)
        legacy_water.free()
    add_child(world)
    if dfl_enabled and dfl_water_visible:
        fluid_layer = DFL_LAYER.new()
        fluid_layer.configure(fluid_config,player,terrain)
        world.add_child(fluid_layer)
    if not bool(terrain.get("graph_ready")) or not session.bind_world(world):
        _fatal("world bind: " + session.get_last_error())
        return
    if rpl_enabled:
        if not dfl_enabled or dfl_flow_enabled or not session.enable_rpl2(world):
            _fatal("RPL2 enable: " + session.get_last_error())
            return
        rpl_diagnostic_layer=RPL_DIAGNOSTIC.new()
        rpl_diagnostic_layer.configure(
            fluid_layer.lake_material() if fluid_layer!=null else null,
            OS.get_environment("R9G_G2FV_VISUAL")=="1")
        world.add_child(rpl_diagnostic_layer)
        g20_halo=G20_HALO.new()
        g20_halo.configure(terrain,OS.get_environment("G20_HALO_DISABLED")!="1")
        world.add_child(g20_halo)
        if session.scout_substitute_enabled() and OS.get_environment("SCOUT_RIBBON")!="0":
            scout_ribbon=SCOUT_RIBBON.new()
            scout_ribbon.configure(session,world,fluid_layer.lake_material() if fluid_layer!=null else null)
            world.add_child(scout_ribbon)
            print("SCOUT_SUBSTITUTE_RIBBON_READY")
        print("RPL2_GAME_RUNTIME_READY")
    if dfl_flow_enabled:
        if not dfl_enabled or not session.enable_dfl3(world):
            _fatal("DFL3 enable: " + session.get_last_error())
            return
        if OS.get_environment("DFL4_DOMAIN_MODE") == "1":
            if not session.dfl4_enable_domains(true):
                _fatal("DFL4 domain enable: " + session.get_last_error())
                return
            print("DFL4_REAL_SDF_DOMAIN_MODE_ENABLED")
        dynamic_layer = DFL_DYNAMIC.new()
        # The procedural lake and its SDF annex/flows share material
        # identity. No second blending pass over old lake pixels.
        dynamic_layer.configure(
            fluid_layer.lake_material() if fluid_layer != null else null)
        world.add_child(dynamic_layer)
        print("DFL3_GAME_FLOW_READY")
    var state := session.get_state()
    last_revision = int(state.get("terrain_revision"))
    _next_command = int(state.get("last_command")) + 1
    _last_usec = Time.get_ticks_usec()
    running = true
    if geology_enabled:
        select_material(0)
    print("V3_RUNTIME_READY path=", path, " ids=", session.get_content_ids(), " state=", state)

func _fatal(reason: String) -> void:
    running = false
    push_error("V3_RUNTIME_FAIL: " + reason)
    get_tree().quit(1)

func _set_status(message: String) -> void:
    if is_instance_valid(status):
        status.text = message
    print(message)

var _rb_seen:int=0

func _new_rebuilds(sn:Dictionary) -> Array:
    # Rebuild entries (why, litres before/after) not yet written to the live log.
    var out:Array=[]
    var rl:Array=sn.get("rebuild_log",[])
    for line in rl:
        var n:=int(String(line).get_slice("|",0))
        if n>_rb_seen or (n==_rb_seen and String(line).get_slice("|",1)=="AFTER" and not _rb_after_done.has(n)):
            out.append(line)
    var seen:=0
    for line in rl:
        seen=maxi(seen,int(String(line).get_slice("|",0)))
        if String(line).get_slice("|",1)=="AFTER":
            _rb_after_done[int(String(line).get_slice("|",0))]=true
    _rb_seen=seen
    return out

var _rb_after_done:Dictionary={}

func _scout_live_log() -> void:
    # Read-only telemetry for the visual session: one compact JSON line every 5 s (SCOUT_LIVE_LOG=<file>).
    if _live_log_path=="" or Time.get_ticks_msec()<_live_log_next:
        return
    _live_log_next=Time.get_ticks_msec()+1000
    var sn:Dictionary=session.scout_snapshot(world)
    _live_sim_s=float(sn.get("sim_s",0))
    _live_sim_at_ms=Time.get_ticks_msec()
    var ls:Array=[]
    for l:Dictionary in sn.get("links",[]):
        ls.append([l.get("mouth",""),l.get("receiver",""),int(l.get("state",-1)),snappedf(float(l.get("rate_lps",0)),0.1),
            int(l.get("in_transit",0)),snappedf(float(l.get("h_m",0)),0.001),snappedf(float(l.get("sill_y",0)),0.001),
            snappedf(float(l.get("src_y",0)),0.001),snappedf(float(l.get("recv_y",0)),0.001)])
    var bs:Array=[]
    for b:Dictionary in sn.get("basins",[]):
        bs.append([b.get("id",""),int(b.get("litres",0)),int(b.get("excess",0)),snappedf(float(b.get("surface_y",0)),0.001)])
    var f:=FileAccess.open(_live_log_path,FileAccess.READ_WRITE if FileAccess.file_exists(_live_log_path) else FileAccess.WRITE)
    if f==null:
        return
    f.seek_end()
    f.store_line(JSON.stringify({"sim_s":snappedf(float(sn.get("sim_s",0)),0.01),"ok":sn.get("ok",false),"err":sn.get("error",""),
        "exact":sn.get("ledger_exact",true),"sub":sn.get("sub",{}),"pit_runs":sn.get("pit_runs",0),"merges":sn.get("merges",0),
        "player":[snappedf(player.global_position.x,0.1),snappedf(player.global_position.y,0.1),snappedf(player.global_position.z,0.1)],
        "basins":bs,"links":ls,"pits":(sn.get("pits",[]) as Array).slice(-6),
        "vis":sn.get("vis",[]),"ops":sn.get("ops",[]),"rebuilds":_new_rebuilds(sn),"blocked":sn.get("blocked_rims",0),"delayed":sn.get("delayed_n",0)}))
    f.close()

func _process(_delta: float) -> void:
    if not running or closing:
        return
    var now := Time.get_ticks_usec()
    var elapsed := maxi(0, now - _last_usec)
    _last_usec = now
    if not session.update_interest(player.global_position) or session.advance_ticks(elapsed * 1000, TICK_BUDGET) < 0:
        _fatal("scheduler/interest: " + session.get_last_error())
        return
    if rpl_enabled:
        last_rpl2_step=session.rpl2_step(world,elapsed*1000)
        if not bool(last_rpl2_step.get("ok",false)):
            _fatal("RPL2 step: "+session.get_last_error())
            return
        # A no-tick frame cannot change RPL mass or its C(h); never rebuild
        # dictionaries, MultiMesh transforms or cold-reservoir meshes.
        var rf_snapshot_us:int=0
        var rf_visual_us:int=0
        if scout_ribbon!=null:
            scout_ribbon.tick(float(elapsed)/1000000.0)
            _scout_live_log()
        if int(last_rpl2_step.get("ticks",0))>0:
            g20_halo.update_demands(last_rpl2_step)
            var rf_start:int=Time.get_ticks_usec() if _rf_c123_enabled else 0
            var hydraulic:Dictionary=session.rpl2_snapshot(rpl_diagnostic_layer.g20_cuts_enabled())
            if _rf_c123_enabled:
                rf_snapshot_us=Time.get_ticks_usec()-rf_start
            if not bool(hydraulic.get("ledger_exact",false)):
                _fatal("RPL2 ownership ledger not exact: "+str(hydraulic.get("error","unknown")))
                return
            if _rf_c123_enabled:
                rf_start=Time.get_ticks_usec()
            rpl_diagnostic_layer.update_snapshot(hydraulic,session,world,_delta)
            if fluid_layer!=null:
                fluid_layer.apply_dynamic_heads(hydraulic.get("lake_heads",{}))
            if _rf_c123_enabled:
                rf_visual_us=Time.get_ticks_usec()-rf_start
        else:
            var rf_start:int=Time.get_ticks_usec() if _rf_c123_enabled else 0
            rpl_diagnostic_layer.advance_visual(_delta)
            if _rf_c123_enabled:
                rf_visual_us=Time.get_ticks_usec()-rf_start
        if _rf_c123_enabled:
            session.rfc123_frame(rf_snapshot_us,rf_visual_us,elapsed,int(last_rpl2_step.get("ticks",0)))
    if dfl_flow_enabled:
        var flow: Dictionary = session.dfl3_step(world, elapsed * 1000)
        last_dfl3_step=flow
        if not bool(flow.get("ok",false)):
            _fatal("DFL3 step: " + session.get_last_error())
            return
        var snapshot: Dictionary = session.dfl3_snapshot()
        if not bool(snapshot.get("ledger_exact",false)):
            _fatal("DFL3 ledger: " + str(snapshot.get("error","unknown")))
            return
        dynamic_layer.update_snapshot(snapshot)
        if _dfl4_diagnostics_enabled:
            _sample_dfl4_effective_openings(snapshot)
        if fluid_layer != null:
            fluid_layer.apply_dynamic_heads(snapshot.get("lake_heads", {}))

# One JSON line per player edit (SCOUT_EDIT_LOG=<file>): enough to replay the scenario.
func _record_edit(center:Vector3,add:bool,radius:float,result:String) -> void:
    var f:=FileAccess.open(_edit_log_path,FileAccess.READ_WRITE if FileAccess.file_exists(_edit_log_path) else FileAccess.WRITE)
    if f==null:
        return
    f.seek_end()
    var now_ms:=Time.get_ticks_msec()
    f.store_line(JSON.stringify({"n":_next_command,"wall_ms":now_ms,"sim_s_est":snappedf(_live_sim_s+float(now_ms-_live_sim_at_ms)/1000.0,0.01),
        "center":[center.x,center.y,center.z],"radius":radius,"add":add,"material":(selected_material_id() if geology_enabled else ""),
        "result":result,"revision":last_revision,
        "player":[player.global_position.x,player.global_position.y,player.global_position.z]}))
    f.close()

func submit_brush(center: Vector3, add: bool, radius: float) -> String:
    var started:=Time.get_ticks_usec()
    var command:=_next_command
    if not running or saving or closing:
        return "deferred"
    if dfl_enabled and not dfl_flow_enabled and not rpl_enabled and not dfl_benchmark_wet_edits and not fluid_config.is_empty():
        # Until DFL3, wet edits must not corrupt the implicit initial fluid state.
        var wet := false
        if fluid_layer != null:
            wet = fluid_layer.intersects_edit(center,radius)
        else:
            var lake := DFL_RECIPE.lake_mask(center.x,center.z,fluid_config)>-radius-2.0
            var sea := DFL_RECIPE.ocean_mask(center.x,center.z,fluid_config)>-radius-2.0
            wet = (lake and absf(center.y-float(fluid_config["lake_head_m"]))<radius+8.0) or (sea and absf(center.y-float(fluid_config["ocean_head_m"]))<radius+20.0)
        if wet:
            return "deferred"
    var result: String
    if geology_enabled:
        result = session.submit_material(world, _next_command, center, add, radius, selected_material_id())
    else:
        result = session.submit(world, _next_command, center, add, radius)
    if result == "accepted" or result == "no_effect":
        _next_command += 1
    if result == "accepted":
        var e := session.peek_terrain_event()
        if e.is_empty() or int(e.get("revision", -1)) != last_revision + 1:
            _fatal("unexpected terrain event revision")
            return "rejected"
        last_revision = int(e["revision"])
        # Synchronous notification contract for later engine-owned systems.
        # No fluid/tree simulation is claimed or invoked in V3.1.
        if rpl_enabled and rpl_diagnostic_layer!=null:
            rpl_diagnostic_layer.invalidate_visual_geometry()
        terrain_edited.emit(e["bounds"], last_revision, int(e["command"]))
        if not session.ack_terrain_event(last_revision):
            _fatal("terrain event acknowledgement failed")
            return "rejected"
    if _edit_log_path!="":
        _record_edit(center,add,radius,result)
    if _dfl4_diagnostics_enabled:
        _dfl4_edits.append({
            "command":command,
            "event_monotonic_usec":Time.get_ticks_usec(),
            "utc":Time.get_datetime_string_from_system(true,true),
            "revision":last_revision,
            "center":center,
            "radius_m":radius,
            "add":add,
            "result":result,
            "last_error":String(session.get_last_error()),
            "latency_ms":float(Time.get_ticks_usec()-started)/1000.0
        })
        if _dfl4_edits.size()>128:
            _dfl4_edits.pop_front()
    return result

# A route is a causal opening, not each attempted terrain brush. Bind
# admission and mesh publication to its real route ID and to the latest
# accepted physical rim edit, when such a match can be demonstrated.
# Autonomous spill routes have no matching edit and are marked separately.
func _sample_dfl4_effective_openings(snapshot:Dictionary) -> void:
    var now:int=Time.get_ticks_usec()
    for item in snapshot.get("routes",[]):
        var id:String=String(item.get("id",""))
        if id.is_empty():
            continue
        if not _dfl4_opening_metrics.has(id):
            var matches:Array=_dfl4_edits
            var start_point:Vector3=Vector3.ZERO
            var points:PackedVector3Array=item.get(
                "points",PackedVector3Array())
            if not points.is_empty():
                start_point=points[0]
            var accepted:int=-1
            var command:int=-1
            for k in range(matches.size()-1,-1,-1):
                var event:Dictionary=matches[k]
                if String(event.get("result",""))!="accepted" or bool(
                        event.get("add",false)):
                    continue
                var center:Vector3=event.get("center",Vector3.ZERO)
                var radius:float=float(event.get("radius_m",0.0))
                if center.distance_to(start_point)>radius+2.0:
                    continue
                accepted=int(event.get("event_monotonic_usec",-1))
                command=int(event.get("command",-1))
                break
            if _dfl4_opening_metrics.size()>=128:
                _dfl4_opening_metrics.erase(
                    _dfl4_opening_metrics.keys()[0])
            _dfl4_opening_metrics[id]={
                "route_id":id,"source_owner":String(item.get("owner","")),
                "is_autonomous":bool(item.get("is_spill",false)),
                "first_observed_monotonic_usec":now,
                "matched_accepted_command":command,
                "accepted_monotonic_usec":accepted,
                "origin_proof":"rim_brush_spatial_match" if command>=0 else
                    ("autonomous_no_player_edit" if bool(item.get("is_spill",false))
                        else "no_accepted_rim_match"),
                "first_admitted_monotonic_usec":-1,
                "edit_to_first_admission_ms":null,
                "first_delivered_monotonic_usec":-1,
                "edit_to_first_delivery_ms":null,
                "first_published_monotonic_usec":-1,
                "edit_to_first_surface_ms":null
            }
        var metric:Dictionary=_dfl4_opening_metrics[id]
        var accepted:int=int(metric["accepted_monotonic_usec"])
        if (int(metric["first_admitted_monotonic_usec"])<0 and
                int(item.get("admitted_litres",0))>0):
            metric["first_admitted_monotonic_usec"]=now
            if accepted>=0:
                metric["edit_to_first_admission_ms"]=float(
                    now-accepted)/1000.0
        if (int(metric["first_delivered_monotonic_usec"])<0 and
                int(item.get("delivered_litres",0))>0):
            metric["first_delivered_monotonic_usec"]=now
            if accepted>=0:
                metric["edit_to_first_delivery_ms"]=float(
                    now-accepted)/1000.0
        if (int(metric["first_published_monotonic_usec"])<0 and
                dynamic_layer != null and dynamic_layer.route_has_visible_water(id)):
            metric["first_published_monotonic_usec"]=now
            if accepted>=0:
                metric["edit_to_first_surface_ms"]=float(
                    now-accepted)/1000.0
        _dfl4_opening_metrics[id]=metric

# Diagnostic export is intentionally volatile, independent of DFL5.
# It must never write a serialized water state or claim a clean reopen.
func export_dfl4_diagnostics() -> String:
    if not dfl_flow_enabled or session == null or not running:
        return ""
    var dest:=OS.get_environment("DFL4_DIAGNOSTIC_ROOT")
    if dest.is_empty():
        dest=OS.get_environment("V3_WORLD_ROOT")
    if dest.is_empty():
        return ""
    if DirAccess.make_dir_recursive_absolute(dest)!=OK:
        _set_status("DFL4 diagnostics directory unavailable")
        return ""
    var name:="dfl4-hydraulic-"+Time.get_datetime_string_from_system(
        true,true).replace(":","-")+".json"
    var path:=dest.path_join(name)
    var data:Dictionary={
        "schema":"ed_dfl4_diagnostics_2",
        "captured_at_utc":Time.get_datetime_string_from_system(true,true),
        "captured_at_monotonic_usec":Time.get_ticks_usec(),
        "runtime_sha":OS.get_environment("DFL4_RUNTIME_SHA"),
        "native_sha256":OS.get_environment("DFL4_NATIVE_SHA256"),
        "godot_sha256":OS.get_environment("DFL4_GODOT_SHA256"),
        "world_id":OS.get_environment("V3_WORLD_ID"),
        "seed":OS.get_environment("V3_WORLD_SEED"),
        "revision":last_revision,
        "next_command":_next_command,
        "edits_last_128":_dfl4_edits,
        "opening_metrics_last_128":_dfl4_opening_metrics,
        "flow":session.dfl3_snapshot(),
        "last_step":last_dfl3_step,
        "effective_opening_metrics_scope":
            "per-route first admitted/delivered/actual published surface, UTC-independent monotonic timestamps; only spatially matched accepted rim edits receive numerical latencies",
        "renderer":dynamic_layer.get_report() if dynamic_layer != null else {},
        "persistence":"DIAGNOSTICS_ONLY_NOT_DFL5"
    }
    var file:=FileAccess.open(path,FileAccess.WRITE)
    if file==null:
        _set_status("DFL4 diagnostics write error: "+str(FileAccess.get_open_error()))
        return ""
    file.store_string(JSON.stringify(data,"  "))
    file.close()
    _set_status("DFL4 diagnostic JSON: "+path)
    return path

func export_rpl2_diagnostics() -> String:
    if not rpl_enabled or session==null or not running:
        return ""
    var dest:=OS.get_environment("RPL2_DIAGNOSTIC_ROOT")
    if dest.is_empty():
        dest=ProjectSettings.globalize_path("user://rpl2-diagnostics")
    if DirAccess.make_dir_recursive_absolute(dest)!=OK:
        _set_status("RPL2 F9: destination unavailable")
        return ""
    var name:="rpl2-"+Time.get_datetime_string_from_system(
        true,true).replace(":","-")+".json"
    var path:=dest.path_join(name)
    var data:Dictionary={
        "schema":"sandbox_rpl2_f9_v1",
        "utc":Time.get_datetime_string_from_system(true,true),
        "runtime_source_sha":OS.get_environment("RPL2_RUNTIME_SHA"),
        "native_sha256":OS.get_environment("RPL2_NATIVE_SHA256"),
        "engine_sha256":OS.get_environment("RPL2_GODOT_SHA256"),
        "revision":last_revision,
        "last_step":last_rpl2_step,
        "g20_halo":g20_halo.get_report() if g20_halo!=null else {},
        "owners":session.rpl2_snapshot(true),
        "renderer":rpl_diagnostic_layer.get_report()
            if rpl_diagnostic_layer!=null else {},
        "edits":_dfl4_edits,
        "transport":"RPL_only_no_ED_DFL",
        "persistence":"VOLATILE_DO_NOT_SAVE"
    }
    var file:=FileAccess.open(path,FileAccess.WRITE)
    if file==null:
        _set_status("RPL2 F9: cannot write "+str(FileAccess.get_open_error()))
        return ""
    file.store_string(JSON.stringify(data,"  "))
    file.close()
    _set_status("RPL2 F9: "+path)
    return path

func selected_material_id() -> String:
    if not geology_enabled:
        return ""
    var palette: Array = geology_config["palette"]
    return String(palette[selected_material])

func select_material(slot: int) -> bool:
    if not geology_enabled or slot < 0 or slot >= 6 or closing:
        return false
    selected_material = slot
    _set_status("V3.2 material: " + selected_material_id() + " | keys 1-6 | LMB/RMB | Ctrl+S")
    return true

func _input(event: InputEvent) -> void:
    if not running:
        return
    if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_S and event.ctrl_pressed:
        get_viewport().set_input_as_handled()
        request_flush()
    elif rpl_enabled and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F9:
        export_rpl2_diagnostics()
        get_viewport().set_input_as_handled()
    elif rpl_enabled and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F10:
        if rpl_diagnostic_layer!=null:
            var enabled:bool=rpl_diagnostic_layer.toggle_g20_cuts()
            if g20_halo!=null:
                g20_halo.toggle_overlay()
            _set_status("G20 F10: cut + mouth paths + birth poses + halo " + ("ON" if enabled else "OFF"))
        get_viewport().set_input_as_handled()
    elif dfl_flow_enabled and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F9:
        export_dfl4_diagnostics()
        get_viewport().set_input_as_handled()
    elif dfl_flow_enabled and event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_G:
        if session.dfl3_has_flow():
            var r: Dictionary = session.dfl3_snapshot()
            var routes: Array = r.get("routes",[])
            if not routes.is_empty():
                var owner := String(routes[0]["owner"])
                _dfl3_gate_open = not _dfl3_gate_open
                session.dfl3_set_gate(owner,_dfl3_gate_open)
                _set_status("DFL3 gate toggled | owner=" + owner)
                get_viewport().set_input_as_handled()
    elif closing:
        get_viewport().set_input_as_handled()
    elif geology_enabled and event is InputEventKey and event.pressed and not event.echo and event.keycode >= KEY_1 and event.keycode <= KEY_6:
        select_material(int(event.keycode) - KEY_1)
        get_viewport().set_input_as_handled()

func _notification(what: int) -> void:
    if what == NOTIFICATION_WM_CLOSE_REQUEST and running:
        request_close()

func request_flush() -> void:
    if running and not saving and not closing:
        _save_async()

func request_close() -> void:
    if not running or closing:
        return
    closing = true
    Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_unhandled_input(false)
    rocks.set_process(false)
    rocks.set_process_unhandled_input(false)
    world.get_node("EditController").set_process(false)
    world.get_node("EditController").set_process_unhandled_input(false)
    for child in rocks.get_children():
        if child is RigidBody3D:
            child.freeze = true
    if not saving:
        _save_async()

func _save_failure(reason: String) -> void:
    saving = false
    _set_status("V3_SAVE_FAIL: " + reason)
    # A dirty session marker remains; never claim a clean checkpoint.
    if closing:
        _fatal(reason)

func _save_async() -> void:
    if rpl_enabled:
        _set_status("RPL2 experiment is volatile: no hydraulic checkpoint until persistence is authorized")
        if closing:
            running=false
            get_tree().quit(0)
        return
    if dfl_flow_enabled and session.dfl3_has_flow():
        _save_failure("DFL3 volatile hydraulic flow cannot be saved before DFL5; use a disposable evaluation world")
        return
    saving = true
    _set_status("V3: flushing terrain and rock stores...")
    var tracker: VoxelSaveCompletionTracker = terrain.save_modified_blocks()
    if tracker == null:
        _save_failure("tracker unavailable")
        return
    var deadline := Time.get_ticks_msec() + 60000
    while not tracker.is_complete() and not tracker.is_aborted():
        if Time.get_ticks_msec() > deadline:
            _save_failure("terrain save timeout")
            return
        await get_tree().process_frame
    if tracker.is_aborted():
        _save_failure("terrain save aborted")
        return
    terrain.stream.flush()
    if not rocks.call("save_states"):
        _save_failure("rock save failed")
        return
    saving = false
    if not closing:
        _set_status("V3_FLUSH_PASS: stores flushed; close window for clean checkpoint")
        return
    running = false
    world.queue_free()
    await get_tree().process_frame
    if not session.finish(true, true):
        _fatal("checkpoint finish: " + session.get_last_error())
        return
    print("V3_RUNTIME_CLEAN_CLOSE_PASS state=", session.get_state())
    get_tree().quit(0)
