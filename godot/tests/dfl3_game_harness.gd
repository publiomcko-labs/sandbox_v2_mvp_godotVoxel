extends SceneTree
const Driver = preload("res://tests/dfl3_game_driver.gd")

func _initialize() -> void:
    call_deferred("_boot")

func _boot() -> void:
    var mode := OS.get_environment("DFL3_MODE")
    if mode != "smoke" and DisplayServer.get_name() == "headless":
        push_error("DFL3_INTERACTIVE_GPU_REQUIRED")
        quit(2)
        return
    if mode != "smoke":
        DisplayServer.window_set_size(Vector2i(1920,1080))
        root.size = Vector2i(1920,1080)
    var active := mode != "survey_off"
    var scene: PackedScene = load("res://scenes/v3_dfl_flow_main.tscn")
    if scene==null:
        push_error("DFL3_SCENE_LOAD_FAIL")
        quit(3)
        return
    var runtime = scene.instantiate()
    runtime.dfl_flow_enabled = active
    runtime.dfl_benchmark_wet_edits = not active
    # True no-liquid comparator, while retaining identical DFL procedural
    # terrain/seed/mod recipe in every arm; disabled both solver and mesh.
    if OS.get_environment("DFL4_BENCH_BASELINE") == "dfl_off":
        if active:
            push_error("DFL4R baseline must not run DFL3/DFL4 hydraulic solver")
            quit(6)
            return
        runtime.dfl_water_visible = false
    root.add_child(runtime)
    if (not runtime.running or runtime.world.has_node("Water")
            or runtime.fluid_config.is_empty() or runtime.terrain==null):
        push_error("DFL3_SCENE_BOOT_FAIL")
        quit(4)
        return
    runtime.world.add_child(Driver.new())
