extends RefCounted
const Observer = preload("res://scripts/hydraulics/domain_observer.gd")

func run(runtime: Node, center: Vector3) -> Dictionary:
    var q = runtime.geometry_query
    var terrain: VoxelLodTerrain = runtime.terrain
    var base := Vector3i(terrain.to_local(center).floor())
    var observer := Observer.new()
    var checked := 0
    var solid_checked := 0
    for z in range(-2, 3):
        for x in range(-2, 3):
            for y in range(-2, 3):
                var root := base + Vector3i(x, y, z)
                var field: Dictionary = q.capture_field(root, Vector3i(2, 2, 2))
                if not field.get("available", false):
                    return {"status": "FAIL", "reason": "capture unavailable"}
                var points := PackedVector3Array()
                for iz in range(2):
                    for ix in range(2):
                        for iy in range(2):
                            points.append(Vector3(ix, iy, iz))
                points.append(Vector3(0.5, 0.5, 0.5))
                # GEO interpolation requires a positive-side halo even at integer vertices.
                var expanded: Dictionary = q.capture_field(root, Vector3i(3, 3, 3))
                if not expanded.get("available", false) or expanded.get("revision") != field.get("revision"):
                    return {"status": "FAIL", "reason": "reference capture unavailable or stale", "root": root}
                var raw: PackedByteArray = field["bytes"]
                var expanded_raw: PackedByteArray = expanded["bytes"]
                for iz in range(2):
                    for ix in range(2):
                        for iy in range(2):
                            var a := 2 * (iz * 4 + ix * 2 + iy)
                            var b := 2 * (iz * 9 + ix * 3 + iy)
                            if raw[a] != expanded_raw[b] or raw[a + 1] != expanded_raw[b + 1]:
                                return {"status": "FAIL", "reason": "capture corner mismatch", "root": root}
                var values: PackedFloat32Array = q.sample_field_batch(expanded, points)
                if values.size() != 9:
                    return {"status": "FAIL", "reason": "GEO batch size"}
                var free := true
                var solid := true
                for i in range(9):
                    var direct: Dictionary = q.sample(terrain.to_global(Vector3(root) + points[i]))
                    if direct.get("sdf") == null or not is_finite(values[i]) or absf(float(direct["sdf"]) - values[i]) > 0.002:
                        var direct_values: Array = []
                        for j in range(9):
                            direct_values.append(q.sample(terrain.to_global(Vector3(root) + points[j])).get("sdf"))
                        print("DOM6B3_DIAG root=", root, " points=", points, " raw=", raw.hex_encode(), " batch=", values, " direct=", direct_values, " expanded_raw=", expanded_raw.hex_encode(), " transform=", terrain.global_transform)
                        return {"status": "FAIL", "reason": "GEO disagreement", "root": root, "point": points[i], "batch": values[i], "direct": direct.get("sdf")}
                    if i < 8:
                        free = free and values[i] > 0.001
                        solid = solid and values[i] < -0.001
                if not free and not solid:
                    continue
                var result := observer.inspect(q, root * 16 + Vector3i(8, 8, 8), root, root, (root.y + 1) * 16)
                var expected := 1000000 if free else 0
                if result.get("status") != "LEVEL_REACHED" or result.get("authorized", true) or result.get("capacity_ml", -1) != expected or result.get("leaves", -1) != (1 if free else 0) or result.get("reads", -1) != 1:
                    return {"status": "FAIL", "reason": "DOM disagreement", "root": root, "result": result}
                if free:
                    checked += 1
                else:
                    solid_checked += 1
    if checked == 0:
        return {"status": "FAIL", "reason": "no fully free cell", "solid": solid_checked}
    return {"status": "PASS", "free": checked, "solid": solid_checked, "revision": q.revision}
