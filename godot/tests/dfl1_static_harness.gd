extends SceneTree
const Driver = preload("res://tests/dfl1_static_driver.gd")
func _initialize() -> void:
    call_deferred("_boot")
func _boot() -> void:
    var visible := OS.get_environment("DFL1_VISIBLE") != "0"
    var mode := OS.get_environment("DFL1_MODE")
    var spawn := OS.get_environment("DFL1_SPAWN_CASE")
    if spawn == "ocean":
        OS.set_environment("V3_CAVE_SPAWN","0,22,-230")
    else:
        OS.set_environment("V3_CAVE_SPAWN","0,22,18")
    if mode != "smoke" and DisplayServer.get_name()=="headless":
        push_error("DFL1_REQUIRES_INTERACTIVE_GPU")
        quit(2)
        return
    if mode != "smoke":
        DisplayServer.window_set_size(Vector2i(1920,1080))
        root.size = Vector2i(1920,1080)
    var packed: PackedScene = load("res://scenes/v3_dfl_main.tscn")
    if packed == null:
        quit(2)
        return
    var session = packed.instantiate()
    session.dfl_water_visible = visible
    root.add_child(session)
    if not session.running or session.fluid_config.is_empty() or session.world.has_node("Water"):
        push_error("DFL1_RUNTIME_BOOT_FAIL "+session.get("last_error") if session.has_method("get_last_error") else "DFL1_RUNTIME_BOOT_FAIL")
        quit(2)
        return
    session.world.add_child(Driver.new())
