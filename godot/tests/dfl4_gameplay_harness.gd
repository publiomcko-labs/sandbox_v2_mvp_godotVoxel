extends SceneTree
# One actual gameplay world for DFL4: no scene reload between topology events.
const DRIVER:=preload("res://tests/dfl4_gameplay_driver.gd")
func _initialize() -> void:
    call_deferred("_start")
func _start() -> void:
    if DisplayServer.get_name()=="headless":
        push_error("DFL4_INTERACTIVE_GPU_REQUIRED")
        quit(2)
        return
    if OS.get_environment("DFL4_DOMAIN_MODE")!="1":
        push_error("DFL4_DOMAIN_MODE_REQUIRED")
        quit(3)
        return
    DisplayServer.window_set_size(Vector2i(1920,1080))
    root.size=Vector2i(1920,1080)
    var scene:PackedScene=load("res://scenes/v3_dfl_flow_main.tscn")
    var runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or runtime.session==null or runtime.world==null:
        push_error("DFL4_BOOT_FAILED")
        quit(4)
        return
    var driver_script:Script=DRIVER
    if driver_script==null or not driver_script.can_instantiate():
        push_error("DFL4_DRIVER_SCRIPT_PARSE_FAILED")
        quit(5)
        return
    var driver=driver_script.new()
    if driver==null:
        push_error("DFL4_DRIVER_INSTANTIATION_FAILED")
        quit(5)
        return
    runtime.world.add_child(driver)
