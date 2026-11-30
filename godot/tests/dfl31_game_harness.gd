extends SceneTree
const DRIVER := preload("res://tests/dfl31_game_driver.gd")
func _initialize() -> void:
    call_deferred("_boot")
func _boot() -> void:
    if DisplayServer.get_name()=="headless":
        push_error("DFL31_GPU_INTERACTIVE_REQUIRED")
        quit(2)
        return
    var mode:=OS.get_environment("DFL31_MODE")
    if mode!="gate" and mode!="survey_on" and mode!="survey_off":
        push_error("DFL31_BAD_MODE")
        quit(3)
        return
    DisplayServer.window_set_size(Vector2i(1920,1080))
    root.size=Vector2i(1920,1080)
    var packed: PackedScene=load("res://scenes/v3_dfl_flow_main.tscn")
    var runtime=packed.instantiate()
    runtime.dfl_flow_enabled=mode!="survey_off"
    runtime.dfl_benchmark_wet_edits=mode=="survey_off"
    root.add_child(runtime)
    if not runtime.running or runtime.terrain==null:
        push_error("DFL31_BOOT_FAIL "+runtime.session.get_last_error())
        quit(4)
        return
    runtime.world.add_child(DRIVER.new())
