extends RefCounted
const Observer = preload("res://scripts/hydraulics/domain_observer.gd")

func _corners(q: RefCounted, root: Vector3i) -> PackedFloat32Array:
    var field: Dictionary = q.capture_field(root, Vector3i(3, 3, 3))
    var points := PackedVector3Array()
    for z in range(2):
        for x in range(2):
            for y in range(2):
                points.append(Vector3(x, y, z))
    return q.sample_field_batch(field, points)

func _kind(values: PackedFloat32Array) -> int:
    if values.size() != 8:
        return -1
    var lo := INF
    var hi := -INF
    for v in values:
        if not is_finite(v):
            return -1
        lo = minf(lo, v)
        hi = maxf(hi, v)
    if lo > 0.001:
        return 1
    if hi < -0.001:
        return 2
    if lo < -0.001 and hi > 0.001:
        return 3
    return 0

func _valid(result: Dictionary, revision: int, capacity: int, leaves: int, reads: int) -> bool:
    return result.get("status") == "LEVEL_REACHED" and not result.get("authorized", true) and result.get("revision") == revision and result.get("capacity_ml") == capacity and result.get("leaves") == leaves and result.get("reads") == reads

func run(runtime: Node, center: Vector3) -> Dictionary:
    var q: RefCounted = runtime.geometry_query
    var terrain: VoxelLodTerrain = runtime.terrain
    var base := Vector3i(terrain.to_local(center).floor())
    var revision: int = q.revision
    var observer := Observer.new()
    var solid := false
    var mixed := false
    var connected := false
    var scanned := 0
    for dy in range(-16, 17):
        for dx in range(-3, 4):
            for dz in range(-3, 4):
                var root := base + Vector3i(dx, dy, dz)
                var values := _corners(q, root)
                var kind := _kind(values)
                scanned += 1
                if kind == 2 and not solid:
                    var result := observer.inspect(q, root * 16 + Vector3i(8, 8, 8), root, root, (root.y + 1) * 16)
                    if not _valid(result, revision, 0, 0, 1):
                        return {"status": "FAIL", "reason": "solid", "root": root, "result": result}
                    solid = true
                    print("DOM6B4_SOLID root=", root, " result=", result)
                if kind == 3 and not mixed:
                    # Find a negative dyadic corner subcell by independent GEO sampling.
                    var field: Dictionary = q.capture_field(root, Vector3i(3, 3, 3))
                    for z in [0, 15]:
                        for x in [0, 15]:
                            for y in [0, 15]:
                                if mixed:
                                    continue
                                var offset := Vector3i(x, y, z)
                                var points := PackedVector3Array()
                                for iz in range(2):
                                    for ix in range(2):
                                        for iy in range(2):
                                            points.append(Vector3(offset + Vector3i(ix, iy, iz)) / 16.0)
                                if _kind(q.sample_field_batch(field, points)) != 2:
                                    continue
                                var result := observer.inspect(q, root * 16 + offset, root, root, (root.y + 1) * 16)
                                if not _valid(result, revision, 0, 0, 1):
                                    return {"status": "FAIL", "reason": "mixed solid seed", "root": root, "result": result}
                                mixed = true
                                print("DOM6B4_MIXED root=", root, " seed_offset=", offset, " result=", result)
                if kind == 1 and not connected:
                    var other := root + Vector3i(1, 0, 0)
                    if _kind(_corners(q, other)) == 1:
                        var result := observer.inspect(q, root * 16 + Vector3i(8, 8, 8), root, other, (root.y + 1) * 16)
                        if not _valid(result, revision, 2000000, 2, 2):
                            return {"status": "FAIL", "reason": "connected", "root": root, "result": result}
                        connected = true
                        print("DOM6B4_CONNECTED root=", root, " result=", result)
                if q.revision != revision:
                    return {"status": "FAIL", "reason": "revision changed"}
                if solid and mixed and connected:
                    return {"status": "PASS", "solid": solid, "mixed": mixed, "connected": connected, "scanned": scanned, "revision": revision}
    return {"status": "FAIL", "reason": "coverage incomplete", "solid": solid, "mixed": mixed, "connected": connected, "scanned": scanned}
