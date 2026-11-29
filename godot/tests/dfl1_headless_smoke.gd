extends SceneTree
const RECIPE = preload("res://scripts/dfl_recipe.gd")
func _sdf(generator: VoxelGeneratorGraph, p: Vector3i) -> float:
    var buffer := VoxelBuffer.new()
    buffer.set_channel_depth(VoxelBuffer.CHANNEL_INDICES,VoxelBuffer.DEPTH_8_BIT)
    buffer.create(1,1,1)
    generator.generate_block(buffer,Vector3(p),0)
    return buffer.get_voxel_f(0,0,0,VoxelBuffer.CHANNEL_SDF)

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
    # Sample the *pinned VoxelGeneratorGraph*, not a copy of the analytic recipe.
    # This catches half-macrocell wrap mistakes and mismatched island/rim SDF.
    var generator: VoxelGeneratorGraph = runtime.terrain.generator
    if generator == null:
        push_error("DFL1_GENERATOR_UNAVAILABLE")
        quit(11)
        return
    var center_x := int(cfg["lake_center_x_m"])
    var center_z := int(cfg["lake_center_z_m"])
    var head := int(cfg["lake_head_m"])
    var wet_air := _sdf(generator,Vector3i(center_x+20,head,center_z))
    var wet_floor := _sdf(generator,Vector3i(center_x+20,head-9,center_z))
    var island := _sdf(generator,Vector3i(center_x,head,center_z))
    var rim := _sdf(generator,Vector3i(center_x+49,head,center_z))
    var remote_air := _sdf(generator,Vector3i(center_x+256+20,head,center_z))
    if wet_air<=0.25 or wet_floor>=-0.25 or island>=-0.25 or rim>=-0.25 or remote_air<=0.25:
        push_error("DFL1_SHARED_SDF_GEOMETRY_FAIL air=%s floor=%s island=%s rim=%s remote=%s" %
            [wet_air,wet_floor,island,rim,remote_air])
        quit(12)
        return
    print("DFL1_SHARED_SDF_GEOMETRY_PASS air=",wet_air," floor=",wet_floor,
        " island=",island," rim=",rim," remote=",remote_air)

    print("DFL1_HEADLESS_STATIC_RECIPE_PASS litres=",v," id=",RECIPE.finite_id(10,10,cfg))
    runtime.request_close()
