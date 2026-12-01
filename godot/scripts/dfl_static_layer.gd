extends Node3D
# DFL1: sparse, surface-only visual projection of an immutable procedural recipe.
# VoxelLodTerrain owns all solid SDF and block residency; tiles NEVER own litres.
const Recipe = preload("res://scripts/dfl_recipe.gd")
const TILE_M := 64
const STEP_M := 4
const RADIUS_TILES := 4
const MAX_TIMING_SAMPLES := 512
var profile: Dictionary = {}
var player: Node3D
var terrain: VoxelLodTerrain
var _tiles: Dictionary = {} # Vector2i -> MeshInstance3D
var _queued: Dictionary = {} # Vector2i -> true
var _pending: Array[Vector2i] = []
var _center := Vector2i(999999,999999)
var _materials: Dictionary = {}
var _first_terrain_usec := -1
var _first_liquid_usec := -1
var _boot_usec := 0
var _pub_us: Array[int] = []
var _build_us: Array[int] = []
var _worst_pub_us := 0
var _publications := 0
var _hydraulic_ticks := 0
var _dynamic_heads: Dictionary = {}

func apply_dynamic_heads(heads: Dictionary) -> void:
    _dynamic_heads = heads
    for key in _tiles.keys():
        var node: MeshInstance3D = _tiles[key]
        if _kind(key) != "lake":
            continue
        var center_x := float(key.x*TILE_M)+TILE_M*0.5
        var center_z := float(key.y*TILE_M)+TILE_M*0.5
        var id := Recipe.finite_id(center_x,center_z,profile)
        node.position.y = float(_dynamic_heads.get(id,float(profile["lake_head_m"]))) -             float(profile["lake_head_m"])


func configure(cfg: Dictionary, observed: Node3D, owner: VoxelLodTerrain) -> void:
    assert(not cfg.is_empty() and observed != null and owner != null)
    profile = cfg.duplicate(true)
    player = observed
    terrain = owner

func _ready() -> void:
    if profile.is_empty() or player == null or terrain == null:
        push_error("DFL1_LAYER_NOT_CONFIGURED")
        return
    _boot_usec = Time.get_ticks_usec()
    for kind in ["lake","ocean"]:
        var mat := StandardMaterial3D.new()
        mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
        mat.albedo_color = Color(0.06, 0.47, 0.75, 0.86) if kind == "lake" else Color(0.07, 0.36, 0.67, 0.86)
        # Static water must remain legible even where the terrain is fully shadowed.
        mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
        mat.roughness = 0.18
        mat.metallic = 0.05
        mat.cull_mode = BaseMaterial3D.CULL_DISABLED
        _materials[kind] = mat
    set_process(true)
    print("DFL1_LAYER_READY recipe=", profile["recipe_version"], " seed=", profile["seed"])

# One material instance shared by the static lake and all finite-water
# projections. Prevent color/alpha discontinuity at the former annex seam.
func lake_material() -> StandardMaterial3D:
    return _materials.get("lake",null) as StandardMaterial3D

func _terrain_has_resident_surface() -> bool:
    var p := player.global_position
    var bounds := AABB(Vector3(p.x-6.0,-18.0,p.z-6.0),Vector3(12.0,44.0,12.0))
    for lod in range(4):
        if terrain.is_area_meshed(bounds, lod):
            return true
    return false

func _process(_delta: float) -> void:
    if _first_terrain_usec < 0:
        if not _terrain_has_resident_surface():
            return
        _first_terrain_usec = Time.get_ticks_usec()
        print("DFL1_FIRST_TERRAIN_MESH uptime_ms=", _first_terrain_usec/1000)
    var p := player.global_position
    var c := Vector2i(floori(p.x/float(TILE_M)), floori(p.z/float(TILE_M)))
    if c != _center:
        _center = c
        _refresh_interest()
    # One tile per frame: all equilibrium domains are dormant, never ticked.
    if not _pending.is_empty():
        var key: Vector2i = _pending.pop_front()
        _queued.erase(key)
        if maxi(abs(key.x-_center.x),abs(key.y-_center.y)) <= RADIUS_TILES and not _tiles.has(key):
            _create_tile(key)

func _refresh_interest() -> void:
    for key in _tiles.keys():
        if maxi(abs(key.x-_center.x),abs(key.y-_center.y)) > RADIUS_TILES:
            var node: MeshInstance3D = _tiles[key]
            _tiles.erase(key)
            node.queue_free()
    # Ring order ensures nearest wet patches enter first.
    for radius in range(RADIUS_TILES+1):
        for tz in range(_center.y-radius,_center.y+radius+1):
            for tx in range(_center.x-radius,_center.x+radius+1):
                if maxi(abs(tx-_center.x),abs(tz-_center.y)) != radius:
                    continue
                var key := Vector2i(tx,tz)
                if not _tiles.has(key) and not _queued.has(key) and _may_contain_water(key):
                    _queued[key] = true
                    _pending.append(key)

func _may_contain_water(key: Vector2i) -> bool:
    var left := float(key.x*TILE_M)
    var top := float(key.y*TILE_M)
    var coast := float(profile["coast_z_m"])
    if top < coast:
        return true
    if top < coast+40.0:
        return false
    var period := float(profile["period_m"])
    for cy in range(floori((top+period*0.5)/period)-1, floori((top+TILE_M+period*0.5)/period)+2):
        for cx in range(floori((left+period*0.5)/period)-1, floori((left+TILE_M+period*0.5)/period)+2):
            var center_x := cx*period+float(profile["lake_center_x_m"])
            var center_z := cy*period+float(profile["lake_center_z_m"])
            var dx := maxf(maxf(left-center_x,0.0),center_x-left-TILE_M)
            var dz := maxf(maxf(top-center_z,0.0),center_z-top-TILE_M)
            if dx*dx+dz*dz <= pow(float(profile["lake_radius_m"]),2):
                return true
    return false

func _kind(key: Vector2i) -> String:
    return "ocean" if key.y*TILE_M < float(profile["coast_z_m"]) else "lake"

func _field(x: float,z: float,kind: String) -> float:
    if kind == "ocean":
        return Recipe.ocean_mask(x,z,profile)
    return Recipe.lake_mask(x,z,profile)

func _clip_quad(raw: Array) -> Array:
    var polygon: Array = []
    var last: Array = raw[raw.size()-1]
    for item in raw:
        var prev_inside := float(last[1])>=0.0
        var cur_inside := float(item[1])>=0.0
        if prev_inside != cur_inside:
            var va := float(last[1])
            var vb := float(item[1])
            var t := va/(va-vb)
            polygon.append((last[0] as Vector2).lerp(item[0] as Vector2,t))
        if cur_inside:
            polygon.append(item[0])
        last = item
    return polygon

func _build_mesh_arrays(key: Vector2i,kind: String) -> Array:
    var vertices := PackedVector3Array()
    var normals := PackedVector3Array()
    var uv := PackedVector2Array()
    var indices := PackedInt32Array()
    var unique: Dictionary = {}
    var level := float(profile["ocean_head_m"]) if kind == "ocean" else float(profile["lake_head_m"])
    var x0 := float(key.x*TILE_M)
    var z0 := float(key.y*TILE_M)
    for iz in range(TILE_M/STEP_M):
        for ix in range(TILE_M/STEP_M):
            var x := x0+ix*STEP_M
            var z := z0+iz*STEP_M
            var local := Vector2(ix*STEP_M,iz*STEP_M)
            var raw := [
                [local, _field(x,z,kind)],
                [local+Vector2(STEP_M,0), _field(x+STEP_M,z,kind)],
                [local+Vector2(STEP_M,STEP_M), _field(x+STEP_M,z+STEP_M,kind)],
                [local+Vector2(0,STEP_M), _field(x,z+STEP_M,kind)]
            ]
            var poly := _clip_quad(raw)
            if poly.size()<3:
                continue
            for j in range(1,poly.size()-1):
                # Up-facing winding; index vertices at shared tile edges.
                for p in [poly[0],poly[j+1],poly[j]]:
                    var xy: Vector2 = p
                    var vkey := Vector2i(roundi(xy.x*10000.0),roundi(xy.y*10000.0))
                    var index: int
                    if unique.has(vkey):
                        index = int(unique[vkey])
                    else:
                        index = vertices.size()
                        unique[vkey] = index
                        vertices.append(Vector3(xy.x,level+0.035,xy.y))
                        normals.append(Vector3.UP)
                        uv.append(Vector2((x0+xy.x)/16.0,(z0+xy.y)/16.0))
                    indices.append(index)
    var arrays: Array = []
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX] = vertices
    arrays[Mesh.ARRAY_NORMAL] = normals
    arrays[Mesh.ARRAY_TEX_UV] = uv
    arrays[Mesh.ARRAY_INDEX] = indices
    return arrays

func _create_tile(key: Vector2i) -> void:
    var kind := _kind(key)
    var t0 := Time.get_ticks_usec()
    var arrays := _build_mesh_arrays(key,kind)
    var t1 := Time.get_ticks_usec()
    if (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).is_empty():
        return
    var mesh := ArrayMesh.new()
    mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
    mesh.surface_set_material(0,_materials[kind])
    var instance := MeshInstance3D.new()
    instance.name = "DFL_%d_%d" % [key.x,key.y]
    instance.mesh = mesh
    instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
    instance.position = Vector3(float(key.x*TILE_M),0.0,float(key.y*TILE_M))
    add_child(instance)
    if kind=="lake" and not _dynamic_heads.is_empty():
        var lake_id := Recipe.finite_id(float(key.x*TILE_M)+TILE_M*0.5,
            float(key.y*TILE_M)+TILE_M*0.5,profile)
        instance.position.y = float(_dynamic_heads.get(lake_id,float(profile["lake_head_m"]))) - \
            float(profile["lake_head_m"])
    var t2 := Time.get_ticks_usec()
    _tiles[key] = instance
    _publications += 1
    var build_us := int(t1-t0)
    var publish_us := int(t2-t1)
    if _pub_us.size()<MAX_TIMING_SAMPLES:
        _pub_us.append(publish_us)
        _build_us.append(build_us)
    _worst_pub_us = maxi(_worst_pub_us,publish_us)
    if _first_liquid_usec<0:
        _first_liquid_usec = t2
        print("DFL1_FIRST_LIQUID_MESH uptime_ms=", t2/1000,
            " after_terrain_ms=", (t2-_first_terrain_usec)/1000.0,
            " mesh_vertices=", (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size(),
            " kind=",kind)
    if _publications==1 or _publications%32==0:
        print("DFL1_TILE_PUBLISHED count=", _publications, " active_tiles=", _tiles.size(),
            " packing_us=",build_us," publication_us=",publish_us)

func _p95(v: Array[int]) -> float:
    if v.is_empty():
        return -1.0
    var samples := v.duplicate()
    samples.sort()
    var idx := mini(samples.size()-1,ceili(0.95*samples.size())-1)
    return float(samples[idx])/1000.0

func intersects_edit(center: Vector3,radius: float) -> bool:
    # DFL3 must introduce conservative remap before accepting wet edits.
    var wet_lake := Recipe.lake_mask(center.x,center.z,profile)>-radius-2.0
    var wet_ocean := Recipe.ocean_mask(center.x,center.z,profile)>-radius-2.0
    return (wet_lake and absf(center.y-float(profile["lake_head_m"]))<radius+8.0) or \
        (wet_ocean and absf(center.y-float(profile["ocean_head_m"]))<radius+20.0)

func sample_coverage(radius_m: float = 130.0) -> Dictionary:
    # Event-driven diagnostic only; never used by the per-frame renderer.
    var expected := 0
    var covered := 0
    var outside_lod0 := 0
    var covered_outside_lod0 := 0
    var origin := player.global_position
    for i in range(8):
        var a := float(i)*TAU/8.0
        var x := origin.x+cos(a)*radius_m
        var z := origin.z+sin(a)*radius_m
        var kind := "ocean" if Recipe.ocean_mask(x,z,profile)>0.0 else "lake"
        if _field(x,z,kind) <= 0.0:
            continue
        expected += 1
        var key := Vector2i(floori(x/float(TILE_M)),floori(z/float(TILE_M)))
        var present := _tiles.has(key)
        if present:
            covered += 1
        var bounds := AABB(Vector3(x-2.0,-12.0,z-2.0),Vector3(4.0,26.0,4.0))
        if not terrain.is_area_meshed(bounds,0):
            outside_lod0 += 1
            if present:
                covered_outside_lod0 += 1
    return {"sample_radius_m":radius_m,"expected_wet_points":expected,
        "covered_wet_points":covered,"outside_lod0_wet_points":outside_lod0,
        "covered_outside_lod0":covered_outside_lod0}

func get_report() -> Dictionary:
    return {
        "schema":"dfl1_static_1",
        "recipe_version":profile.get("recipe_version",""),
        "active_tiles":_tiles.size(),
        "queued_tiles":_pending.size(),
        "published_tiles":_publications,
        "first_terrain_uptime_ms":_first_terrain_usec/1000.0 if _first_terrain_usec>=0 else null,
        "first_water_uptime_ms":_first_liquid_usec/1000.0 if _first_liquid_usec>=0 else null,
        "water_after_terrain_ms":(_first_liquid_usec-_first_terrain_usec)/1000.0 if _first_liquid_usec>=0 and _first_terrain_usec>=0 else null,
        "publication_p95_ms":_p95(_pub_us),
        "publication_max_ms":float(_worst_pub_us)/1000.0,
        "packing_p95_ms":_p95(_build_us),
        "individual_hydraulic_ticks":_hydraulic_ticks,
        "initial_volume_litres_per_lake":int(profile["initial_volume_litres"]),
        "ocean_fixed_head":float(profile["ocean_head_m"]),
        "first_presented_pixel_ms":null
    }
