extends RefCounted
# Request adapter only. Point selection is a live SDF nomination; the
# existing DOM still decides FREE membership and all observation criteria.
const MAX_RAY_M := 36.0

static func request_for_seed(seed: Vector3i, ceiling: int, radius: int, material: int, source_only: bool) -> Dictionary:
    var root:=Vector3i((Vector3(seed)/16.0).floor())
    if radius<1 or radius>3 or material<=0 or ceiling<=seed.y or ceiling-seed.y>64:
        return {}
    # Ceiling is an absolute signed tick height; no fixed world coordinates.
    var top:=floori(float(ceiling-1)/16.0)
    var lo:=root
    var hi:=Vector3i(root.x,maxi(root.y,top),root.z)
    var allowed_lo:=root-Vector3i(radius,2,radius)
    var allowed_hi:=hi+Vector3i(radius,1,radius)
    return {"seed":seed,"lo":lo,"hi":hi,"allowed_lo":allowed_lo,"allowed_hi":allowed_hi,
        "source_lo":allowed_lo,"source_hi":allowed_hi,"ceiling":ceiling,"material":material,
        "procedural_source_only":source_only,"procedural_mouth":not source_only}

static func from_view(host: Node, camera: Camera3D, rise_ticks: int, radius: int, material: int, source_only: bool) -> Dictionary:
    var generation: int=host.geo7_observation_generation()
    var revision: int=host.geometry_query.revision
    if generation<=0 or rise_ticks<4 or rise_ticks>32 or not host.terrain.global_transform.basis.is_equal_approx(Basis.IDENTITY):
        return {"status":"UNKNOWN"}
    var direction: Vector3=-camera.global_transform.basis.z.normalized()
    var origin: Vector3=camera.global_position
    var tool=host.terrain.get_voxel_tool()
    var hit=tool.raycast(origin,direction,MAX_RAY_M) if tool!=null else null
    if hit==null:
        return {"status":"NO_HIT"}
    var distance: float=hit.distance
    if not is_finite(distance) or distance<=0 or distance>MAX_RAY_M:
        return {"status":"NO_HIT"}
    var surface: Vector3=host.terrain.to_local(origin+direction*distance)
    var local_ray: Vector3=host.terrain.global_transform.basis.inverse()*direction
    var ceiling:=floori(surface.y*16.0)+rise_ticks
    var tried: Dictionary={}
    # Prefer the closest upward/free tick near the actual selected surface.
    # The conservative native observer will independently classify its cell.
    for offset in [0.125,0.25,0.375,0.5,0.75,1.0]:
        for vector in [Vector3.UP,-local_ray]:
            var seed:=Vector3i(((surface+Vector3(vector)*float(offset))*16.0).floor())
            if seed.y>=ceiling or tried.has(seed):
                continue
            tried[seed]=true
            var free:=true
            for corner in [Vector3.ZERO,Vector3.RIGHT,Vector3.UP,Vector3.BACK,Vector3(1,1,0),Vector3(1,0,1),Vector3(0,1,1),Vector3.ONE]:
                var p: Vector3=(Vector3(seed)+Vector3(corner))/16.0
                var sample: Dictionary=host.geometry_query.sample(host.terrain.to_global(p))
                if int(sample.get("state",0))!=2:
                    free=false
                    break
            if host.geo7_observation_generation()!=generation or host.geometry_query.revision!=revision:
                return {"status":"STALE"}
            if free:
                var request:=request_for_seed(seed,ceiling,radius,material,source_only)
                if not request.is_empty():
                    return {"status":"NOMINATED","request":request,"surface":surface,"revision":revision,"generation":generation}
    return {"status":"NO_FREE_SEED","surface":surface,"ceiling":ceiling}


# Nominate a free tick above the actual supported rest; no camera ray or
# replacement rest is accepted. Independent bounded DOM still owns admission.
static func from_rest(host: Node, rest: Vector3, rise_ticks: int, radius: int, material: int) -> Dictionary:
    var generation: int=host.geo7_observation_generation()
    var revision: int=host.geometry_query.revision
    if generation<=0 or not rest.is_finite() or rise_ticks<4 or rise_ticks>32:
        return {"status":"UNKNOWN"}
    var ceiling:=floori(rest.y*16.0)+rise_ticks
    for offset in [0.0625,0.125,0.1875,0.25,0.375,0.5]:
        var seed:=Vector3i(((rest+Vector3.UP*float(offset))*16.0).floor())
        if seed.y>=ceiling:
            continue
        var free:=true
        for corner in [Vector3.ZERO,Vector3.RIGHT,Vector3.UP,Vector3.BACK,Vector3(1,1,0),Vector3(1,0,1),Vector3(0,1,1),Vector3.ONE]:
            var sample: Dictionary=host.geometry_query.sample(host.terrain.to_global((Vector3(seed)+Vector3(corner))/16.0))
            if int(sample.get("state",0))!=2:
                free=false
                break
        if host.geo7_observation_generation()!=generation or host.geometry_query.revision!=revision:
            return {"status":"STALE"}
        if free:
            var spec:=request_for_seed(seed,ceiling,radius,material,true)
            if not spec.is_empty():
                spec["lab_visual_cells"]=true
                spec["lab_rim_rest"]=rest
                return {"status":"NOMINATED","request":spec,"revision":revision,"generation":generation}
    return {"status":"NO_FREE_SEED"}
