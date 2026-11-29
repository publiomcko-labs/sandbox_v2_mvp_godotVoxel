extends Node
const Recipe = preload("res://scripts/dfl_recipe.gd")
const SURVEY_S := 46.0
const WARMUP_S := 12.0
var runtime: Node
var player: Node3D
var camera: Camera3D
var terrain: VoxelLodTerrain
var layer: Node3D
var _mode := ""
var _origin := Vector3.ZERO
var _started_us := 0
var _previous_us := 0
var _frames: Array[Vector2] = []
var _finished := false
var _first_cold_us := -1
var _visual_phase := 0
var _visual_stage_us := 0
var _origin_published := 0

func _ready() -> void:
    runtime = get_parent().get_parent()
    player = get_parent().get_node("Player")
    camera = player.get_node("Camera3D")
    terrain = get_parent().get_node("Terrain")
    layer = runtime.fluid_layer
    _mode = OS.get_environment("DFL1_MODE")
    if _mode=="visual":
        # Evaluate the constructed lake and exposed island from a useful overhead angle.
        var cfg: Dictionary = runtime.fluid_config
        player.global_position=Vector3(float(cfg["lake_center_x_m"]),float(cfg["lake_head_m"])+38.0,
            float(cfg["lake_center_z_m"])+43.0)
        camera.look_at(Vector3(float(cfg["lake_center_x_m"]),float(cfg["lake_head_m"]),
            float(cfg["lake_center_z_m"])),Vector3.UP)
    _origin = player.global_position
    _started_us = Time.get_ticks_usec()
    _previous_us = _started_us
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    print("DFL1_RUN_START mode=", _mode," visible=",layer!=null,
        " seed=",runtime.fluid_config["seed"]," renderer=",RenderingServer.get_current_rendering_method(),
        " adapter=",RenderingServer.get_video_adapter_name()," vsync=",DisplayServer.window_get_vsync_mode(),
        " fps_cap=",Engine.max_fps)
    if Recipe.capacity_litres(float(runtime.fluid_config["lake_head_m"]),runtime.fluid_config) != int(runtime.fluid_config["initial_volume_litres"]):
        push_error("DFL1_VOLUME_RECIPE_MISMATCH")
        get_tree().quit(8)

func _position_at(t: float) -> Vector3:
    if t<WARMUP_S:
        return _origin
    if t<30.0:
        return _origin+Vector3((t-12.0)*18.0,0,0)
    return _origin+Vector3(324.0,0.0,-(minf(t,46.0)-30.0)*18.0)

func _process(_delta: float) -> void:
    if _finished:
        return
    var now := Time.get_ticks_usec()
    var t := (now-_started_us)/1000000.0
    if _mode=="survey":
        player.global_position = _position_at(t)
        if t>=12:
            var forward := Vector3.RIGHT if t<30 else Vector3.FORWARD
            camera.look_at(camera.global_position+forward*20.0+Vector3(0,-9,0),Vector3.UP)
        if t>=WARMUP_S and t<=SURVEY_S:
            _frames.append(Vector2(t,(now-_previous_us)/1000.0))
        _previous_us = now
        if t>=SURVEY_S:
            _end()
    elif _mode=="cold" or _mode=="smoke":
        if layer!=null:
            var report: Dictionary = layer.get_report()
            if report["first_water_uptime_ms"]!=null and report["first_terrain_uptime_ms"]!=null:
                if _first_cold_us<0:
                    _first_cold_us=now
                # Publish enough tiles for a meaningful p95 including first-frame upload.
                # Never discard cold first-publication samples or relax the 1ms limit.
                if now-_first_cold_us>=500000 and int(report["published_tiles"])>=32:
                    _end()
                    return
        elif t>4.0:
            _end()
            return
        if t>24.0:
            push_error("DFL1_COLD_TIMEOUT")
            _end()
    elif _mode=="visual":
        if _visual_phase==0:
            camera.look_at(Vector3(float(runtime.fluid_config["lake_center_x_m"]),float(runtime.fluid_config["lake_head_m"]),float(runtime.fluid_config["lake_center_z_m"])),Vector3.UP)
            if layer!=null and int(layer.get_report()["published_tiles"])>=2 and t>5.0:
                _snapshot("lake")
                _origin_published=int(layer.get_report()["published_tiles"])
                player.global_position=Vector3(0,30,-230)
                _visual_stage_us=now
                _visual_phase=1
        elif _visual_phase==1:
            camera.look_at(Vector3(0,0,-260),Vector3.UP)
            if int(layer.get_report()["published_tiles"])>_origin_published+1 and now-_visual_stage_us>=3000000:
                var coverage: Dictionary = layer.sample_coverage(130.0)
                print("DFL1_COVERAGE_130 ",JSON.stringify(coverage))
                if int(coverage["expected_wet_points"])<4 or int(coverage["covered_wet_points"])!=int(coverage["expected_wet_points"]):
                    push_error("DFL1_130M_LIQUID_COVERAGE_FAIL")
                    get_tree().quit(13)
                    return
                _snapshot("ocean")
                _end()
        if t>27:
            push_error("DFL1_VISUAL_TIMEOUT")
            _end()
    else:
        push_error("DFL1_MODE_INVALID")
        get_tree().quit(9)

func _snapshot(label: String) -> void:
    var target := OS.get_environment("DFL1_SCREENSHOT_ROOT").path_join("dfl1_"+label+".png")
    if target.is_empty() or get_viewport().get_texture().get_image().save_png(target)!=OK:
        push_error("DFL1_SCREENSHOT_ERROR "+label)
        get_tree().quit(10)
        return
    print("DFL1_SCREENSHOT_PASS ",target)

func _end() -> void:
    _finished=true
    var path := OS.get_environment("DFL1_JSON")
    var report := {
        "mode":_mode,
        "visible":layer!=null,
        "seed":runtime.fluid_config["seed"],
        "profile":runtime.fluid_config["profile_id"],
        "volume_litres":runtime.fluid_config["initial_volume_litres"],
        "generator_version":"v3_4_dfl_static_v1",
        "frames":_frames.size(),
        "surface":layer.get_report() if layer!=null else {},
        "first_presented_pixel_ms":null,
        "terrain_compatibility":"VoxelLodTerrain",
        "renderer":RenderingServer.get_current_rendering_method(),
        "gpu":RenderingServer.get_video_adapter_name()
    }
    if path.is_empty():
        push_error("DFL1_OUTPUT_MISSING")
        get_tree().quit(3)
        return
    var f:=FileAccess.open(path,FileAccess.WRITE)
    if f==null:
        get_tree().quit(3)
        return
    f.store_string(JSON.stringify(report,"  "))
    f.close()
    if _mode=="survey":
        var output:=FileAccess.open(OS.get_environment("DFL1_CSV"),FileAccess.WRITE)
        if output==null:
            get_tree().quit(3)
            return
        output.store_line("t_s,interval_ms")
        for item in _frames:
            output.store_line("%.6f,%.6f" % [item.x,item.y])
        output.close()
        if _frames.size()<1000:
            push_error("DFL1_TOO_FEW_FRAMES")
            get_tree().quit(4)
            return
    if layer!=null:
        var surface: Dictionary = report["surface"]
        if surface["first_water_uptime_ms"]==null or surface["first_terrain_uptime_ms"]==null:
            push_error("DFL1_NO_WATER")
            get_tree().quit(5)
            return
        if float(surface["water_after_terrain_ms"])>1000.0:
            push_error("DFL1_STARTUP_LATE")
            get_tree().quit(5)
            return
        if int(surface["individual_hydraulic_ticks"])!=0:
            push_error("DFL1_STABLE_TICK_VIOLATION")
            get_tree().quit(5)
            return
        if float(surface["publication_p95_ms"])>1.0:
            push_error("DFL1_PUBLICATION_SLOW")
            get_tree().quit(5)
            return
    print("DFL1_FIXTURE_PASS mode=",_mode," visible=",layer!=null," report=",JSON.stringify(report))
    runtime.request_close()
