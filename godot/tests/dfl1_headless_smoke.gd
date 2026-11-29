extends SceneTree
const RECIPE = preload("res://scripts/dfl_recipe.gd")
func _initialize() -> void:
    call_deferred("_boot")
func _boot() -> void:
    var runtime = load("res://scenes/v3_dfl_main.tscn").instantiate()
    runtime.dfl_water_visible=false
    root.add_child(runtime)
    if not runtime.running:
        push_error("DFL1_HEADLESS_SESSION_NOT_OPEN")
        quit(2)
        return
    if not runtime.terrain.graph_ready or runtime.world.has_node("Water"):
        push_error("DFL1_HEADLESS_BAD_TERRAIN_OR_LEGACY_WATER")
        quit(3)
        return
    var cfg: Dictionary = runtime.fluid_config
    var v := RECIPE.capacity_litres(float(cfg["lake_head_m"]),cfg)
    if v!=int(cfg["initial_volume_litres"]) or v<=0:
        push_error("DFL1_HEADLESS_CAPACITY_MISMATCH")
        quit(4)
        return
    if RECIPE.lake_mask(float(cfg["lake_center_x_m"]),float(cfg["lake_center_z_m"]),cfg)>=0:
        push_error("DFL1_HEADLESS_ISLAND_NOT_DRY")
        quit(5)
        return
    if RECIPE.lake_mask(float(cfg["lake_center_x_m"])+20.0,float(cfg["lake_center_z_m"]),cfg)<=0:
        push_error("DFL1_HEADLESS_LAKE_NOT_WET")
        quit(6)
        return
    if RECIPE.ocean_mask(0.0,float(cfg["coast_z_m"])-30.0,cfg)<=0:
        push_error("DFL1_HEADLESS_OCEAN_NOT_WET")
        quit(7)
        return
    if RECIPE.finite_id(10.0,10.0,cfg)!=RECIPE.finite_id(10.0,10.0,cfg):
        push_error("DFL1_HEADLESS_NONDETERMINISTIC")
        quit(8)
        return
    print("DFL1_HEADLESS_STATIC_RECIPE_PASS litres=",v," id=",RECIPE.finite_id(10,10,cfg))
    runtime.request_close()
