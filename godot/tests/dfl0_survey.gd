extends SceneTree
const Runner = preload("res://tests/dfl0_survey_runtime.gd")
func _initialize() -> void:
    call_deferred("_boot")
func _boot() -> void:
    if DisplayServer.get_name() == "headless":
        quit(2)
        return
    DisplayServer.window_set_size(Vector2i(1920, 1080))
    root.size = Vector2i(1920, 1080)
    var runtime = load("res://scenes/v3_caves_main.tscn").instantiate()
    runtime.dfl_reference_off = true
    root.add_child(runtime)
    if not runtime.running or runtime.world.has_node("Water"):
        quit(2)
        return
    runtime.world.add_child(Runner.new())
