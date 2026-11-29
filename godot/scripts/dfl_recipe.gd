extends RefCounted
# ED-DFL v1. Same schema/config drives the authoritative Voxel Tools SDF
# and independent liquid footprint; no duplicate voxel terrain or global fill.
static func _op(g: VoxelGraphFunction, kind: int, a: int, b: int) -> int:
    var n := g.create_node(kind, Vector2.ZERO)
    g.add_connection(a, 0, n, 0)
    g.add_connection(b, 0, n, 1)
    return n

static func _scalar(g: VoxelGraphFunction, kind: int, a: int, val: float) -> int:
    var n := g.create_node(kind, Vector2.ZERO)
    g.add_connection(a, 0, n, 0)
    g.set_node_default_input(n, 1, val)
    return n

static func _from(g: VoxelGraphFunction, val: float, a: int) -> int:
    var n := g.create_node(VoxelGraphFunction.NODE_SUBTRACT, Vector2.ZERO)
    g.set_node_default_input(n, 0, val)
    g.add_connection(a, 0, n, 1)
    return n

static func _sel(g: VoxelGraphFunction, a: int, b: int, field: int, threshold: float) -> int:
    var n := g.create_node(VoxelGraphFunction.NODE_SELECT, Vector2.ZERO)
    g.add_connection(a, 0, n, 0)
    g.add_connection(b, 0, n, 1)
    g.add_connection(field, 0, n, 2)
    g.set_node_param_by_name(n, "threshold", threshold)
    return n

static func add_to_graph(g: VoxelGraphFunction, x: int, y: int, z: int, original: int, cfg: Dictionary) -> int:
    var period := float(cfg["period_m"])
    # Centered macrocell wrapping; ±(radius+rim) never touches the wrap cut.
    # NODE_WRAP returns [0, period), while the visual recipe uses a centered
    # interval. Shift BEFORE wrapping, not only after: avoids a half-cell
    # SDF/water displacement, validated with actual generator SDF samples.
    var wx := _scalar(g, VoxelGraphFunction.NODE_WRAP,
        _scalar(g, VoxelGraphFunction.NODE_ADD, x, period*0.5), period)
    var wz := _scalar(g, VoxelGraphFunction.NODE_WRAP,
        _scalar(g, VoxelGraphFunction.NODE_ADD, z, period*0.5), period)
    var dx := _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, wx, period*0.5 + float(cfg["lake_center_x_m"]))
    var dz := _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, wz, period*0.5 + float(cfg["lake_center_z_m"]))
    var x2 := _op(g, VoxelGraphFunction.NODE_MULTIPLY, dx, dx)
    var z2 := _op(g, VoxelGraphFunction.NODE_MULTIPLY, dz, dz)
    var radius_sq := _op(g, VoxelGraphFunction.NODE_ADD, x2, z2)
    var radius := g.create_node(VoxelGraphFunction.NODE_SQRT, Vector2.ZERO)
    g.add_connection(radius_sq, 0, radius, 0)
    var head := float(cfg["lake_head_m"])
    var depth := float(cfg["lake_depth_m"])
    var basin_r := float(cfg["lake_radius_m"])
    var island_r := float(cfg["island_radius_m"])
    var floor_height := _scalar(g, VoxelGraphFunction.NODE_ADD,
        _scalar(g, VoxelGraphFunction.NODE_MULTIPLY, radius_sq, depth/(basin_r*basin_r)), head-depth)
    var floor_sdf := _op(g, VoxelGraphFunction.NODE_SUBTRACT, y, floor_height)
    # Continuous constructive SDF: no SELECT jump along a steep shoreline.
    # Protect only the local 3m floor shell, preserving deep external caverns.
    var shell_base := _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, floor_height, 3.0)
    var shell_low := _op(g, VoxelGraphFunction.NODE_SUBTRACT, shell_base, y)
    var shell_band := _op(g, VoxelGraphFunction.NODE_MAX, floor_sdf, shell_low)
    var outer_limit := _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, radius,
        basin_r+float(cfg["rim_width_m"]))
    var bounded_shell := _op(g, VoxelGraphFunction.NODE_MAX, shell_band, outer_limit)
    var terrain_sealed := _op(g, VoxelGraphFunction.NODE_MIN, original, bounded_shell)
    # Air is carved only above the parabolic floor and inside the finite basin.
    # min(floorSDF, basin_r-radius) changes continuously at the rim.
    var inner_distance := _from(g, basin_r, radius)
    var carve := _op(g, VoxelGraphFunction.NODE_MIN, floor_sdf, inner_distance)
    var lake := _op(g, VoxelGraphFunction.NODE_MAX, terrain_sealed, carve)
    # The island is a solid truncated vertical SDF; its dry cap sits above head.
    var island_wall := _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, radius, island_r)
    var island_top := _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, y, head+3.0)
    var island_sdf := _op(g, VoxelGraphFunction.NODE_MAX, island_wall, island_top)
    lake = _op(g, VoxelGraphFunction.NODE_MIN, lake, island_sdf)
    # Continuous finite ring seal: solid only in [r, r+rim] and
    # [head-5,head+2.5]. This does not eliminate caverns beyond the ring.
    var upper := _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, y, head+2.5)
    var lower := _from(g, head-5.0, y)
    var band := _op(g, VoxelGraphFunction.NODE_MAX, upper, lower)
    var ring_inside := _from(g, basin_r, radius)
    var ring_outside := outer_limit
    var ring_radial := _op(g, VoxelGraphFunction.NODE_MAX, ring_inside, ring_outside)
    var rim_sdf := _op(g, VoxelGraphFunction.NODE_MAX, band, ring_radial)
    lake = _op(g, VoxelGraphFunction.NODE_MIN, lake, rim_sdf)
    # No lakes in the explicit ocean domain or adjacent protected coastline.
    lake = _sel(g, original, lake, z, float(cfg["coast_z_m"])+40.0)
    # Open ocean; ramp to the shore at z=coast_z without enumerating the ocean.
    var coast := float(cfg["coast_z_m"])
    var ocean_head := float(cfg["ocean_head_m"])
    var ocean_depth := float(cfg["ocean_depth_m"])
    var shelf_height := _scalar(g, VoxelGraphFunction.NODE_ADD,
        _scalar(g, VoxelGraphFunction.NODE_MULTIPLY,
            _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, z, coast-20.0), ocean_depth/20.0),
            ocean_head-ocean_depth)
    var shelf_floor := _sel(g,
        _scalar(g, VoxelGraphFunction.NODE_ADD, y, ocean_depth-ocean_head),
        _op(g, VoxelGraphFunction.NODE_SUBTRACT, y, shelf_height), z, coast-20.0)
    var shell_under := _from(g, -ocean_depth-4.0+ocean_head, y)
    # Sea shell follows the variable shelf floor (four metres below).
    var sea_floor_height := _op(g, VoxelGraphFunction.NODE_SUBTRACT, y, shelf_floor)
    shell_under = _op(g, VoxelGraphFunction.NODE_SUBTRACT,
        _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, sea_floor_height, 4.0), y)
    var sea_shell := _op(g, VoxelGraphFunction.NODE_MAX, shelf_floor, shell_under)
    var sea := _op(g, VoxelGraphFunction.NODE_MAX,
        _op(g, VoxelGraphFunction.NODE_MIN, lake, sea_shell), shelf_floor)
    var beach_shell := _op(g, VoxelGraphFunction.NODE_MAX,
        _scalar(g, VoxelGraphFunction.NODE_SUBTRACT, y, ocean_head+2.5),
        _from(g, ocean_head-4.0, y))
    var beach := _op(g, VoxelGraphFunction.NODE_MIN, lake, beach_shell)
    var land := _sel(g, beach, lake, z, coast+8.0)
    return _sel(g, sea, land, z, coast)

static func lake_mask(x: float, z: float, cfg: Dictionary) -> float:
    if z < float(cfg["coast_z_m"])+40.0:
        return -1000.0
    var period := float(cfg["period_m"])
    var dx := fposmod(x+period*0.5, period)-period*0.5-float(cfg["lake_center_x_m"])
    var dz := fposmod(z+period*0.5, period)-period*0.5-float(cfg["lake_center_z_m"])
    var radius := sqrt(dx*dx+dz*dz)
    return minf(float(cfg["lake_radius_m"])-radius, radius-float(cfg["island_radius_m"]))

static func ocean_mask(_x: float, z: float, cfg: Dictionary) -> float:
    return float(cfg["coast_z_m"])-z

static func finite_id(x: float, z: float, cfg: Dictionary) -> String:
    var period := float(cfg["period_m"])
    return "%s:%d:%d:%d" % [String(cfg["profile_id"]), int(cfg["seed"]),
        int(floor((x+period*0.5)/period)), int(floor((z+period*0.5)/period))]

static func capacity_litres(level: float, cfg: Dictionary) -> int:
    var depth := float(cfg["lake_depth_m"])
    var head := float(cfg["lake_head_m"])
    var d := clampf(level-(head-depth),0.0,depth)
    var radius_sq := pow(float(cfg["lake_radius_m"]),2)
    var island_sq := pow(float(cfg["island_radius_m"]),2)
    var wet_sq := radius_sq*d/depth
    if wet_sq <= island_sq:
        return 0
    return roundi(PI*((wet_sq-island_sq)*d-
        depth*(wet_sq*wet_sq-island_sq*island_sq)/(2.0*radius_sq))*1000.0)
