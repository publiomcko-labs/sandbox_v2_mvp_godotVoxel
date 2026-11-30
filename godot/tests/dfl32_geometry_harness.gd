extends SceneTree
const DRIVER := preload("res://tests/dfl32_geometry_driver.gd")
func _initialize() -> void:
    call_deferred("_boot")
func _boot() -> void:
    if DisplayServer.get_name()=="headless":
        push_error("DFL32_INTERACTIVE_GPU_REQUIRED")
        quit(2)
        return
    var scene_name:=OS.get_environment("DFL32_CASE")
    if scene_name not in ["short","curve","drop","north","south","barrier","widen","open_sky","open_sky_off","drain"]:
        push_error("DFL32_CASE_INVALID "+scene_name)
        quit(3)
        return
    DisplayServer.window_set_size(Vector2i(1920,1080))
    root.size=Vector2i(1920,1080)
    var packed: PackedScene=load("res://scenes/v3_dfl_flow_main.tscn")
    var runtime=packed.instantiate()
    runtime.dfl_flow_enabled=scene_name!="open_sky_off"
    runtime.dfl_benchmark_wet_edits=scene_name=="open_sky_off"
    root.add_child(runtime)
    if not runtime.running or runtime.terrain==null:
        push_error("DFL32_BOOT_FAIL "+runtime.session.get_last_error())
        quit(4)
        return
    runtime.world.add_child(DRIVER.new())
