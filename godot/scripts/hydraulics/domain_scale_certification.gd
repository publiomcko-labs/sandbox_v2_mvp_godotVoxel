extends RefCounted
var native := DomainSnapshotProbe.new()
var index := 0
var baseline_revision := -1
var results := {}
var over_target := 0

func step(runtime: Node, center: Vector3) -> String:
    var q: RefCounted = runtime.geometry_query
    var terrain: VoxelLodTerrain = runtime.terrain
    var root := Vector3i(terrain.to_local(center).floor()) + Vector3i(-2, -2, -2)
    if index == 0:
        baseline_revision = q.revision
    if q.revision != baseline_revision:
        return "FAIL revision"
    var widths := [2, 4, 8, 16]
    var budgets := [256, 2048, 4096]
    var width: int = widths[floori(float(index) / 6.0)]
    var budget: int = budgets[floori(float(index) / 2.0) % 3]
    var size := Vector3i(width + 1, 2, width + 1)
    var hi := root + Vector3i(width - 1, 0, width - 1)
    var start := Time.get_ticks_usec()
    var field: Dictionary = q.capture_field(root, size)
    var captured := Time.get_ticks_usec()
    if not field.get("available", false) or field.get("revision") != baseline_revision:
        return "FAIL capture"
    var bytes: PackedByteArray = field["bytes"]
    if bytes.size() != size.x * size.y * size.z * 2:
        return "FAIL bytes"
    var result: Dictionary = native.inspect(bytes, root, size, true, baseline_revision, q.revision, root * 16 + Vector3i(8, 8, 8), root, hi, (root.y + 1) * 16, budget)
    var end := Time.get_ticks_usec()
    if result.get("authorized", true) or q.revision != baseline_revision:
        return "FAIL authorization or revision"
    var status: String = result.get("status", "")
    if status not in ["PENDING", "LEVEL_REACHED", "RESOURCE_LIMIT"]:
        return "FAIL status " + str(result)
    var capacity: int = result.get("capacity_ml", -1)
    var reads: int = result.get("reads", -1)
    if reads < 1 or reads > width * width or capacity < 0 or capacity > width * width * 1000000:
        return "FAIL bounds " + str(result)
    if status != "LEVEL_REACHED" and capacity != 0:
        return "FAIL incomplete capacity"
    var key := str(width) + ":" + str(budget)
    if results.has(key) and results[key] != result:
        return "FAIL determinism " + key
    results[key] = result.duplicate(true)
    if end - start > 2000:
        over_target += 1
    print("DOM6D2_SAMPLE width=", width, " budget=", budget, " capture_us=", captured-start, " probe_us=", end-captured, " total_us=", end-start, " bytes=", bytes.size(), " result=", result)
    index += 1
    if index < 24:
        return "WAIT"
    print("DOM6D2_METRICS samples=", index, " over_target=", over_target, " target_us=2000")
    if over_target > 0:
        return "FAIL frame target exceeded"
    return "PASS"
