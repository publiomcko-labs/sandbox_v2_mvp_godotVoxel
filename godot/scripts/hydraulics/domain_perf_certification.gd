extends RefCounted
const Coverage = preload("res://scripts/hydraulics/domain_coverage_certification.gd")
var native := DomainSnapshotProbe.new()
var coverage := Coverage.new()
var root := Vector3i.ZERO
var revision := -1
var index := 0
var capture_us: Array[int] = []
var probe_us: Array[int] = []
var total_us: Array[int] = []
var expected: Dictionary = {}

func step(runtime: Node, center: Vector3) -> String:
    var q: RefCounted = runtime.geometry_query
    if index == 0:
        var terrain: VoxelLodTerrain = runtime.terrain
        root = Vector3i(terrain.to_local(center).floor()) + Vector3i(-2, -2, -2)
        revision = q.revision
        if coverage._kind(coverage._corners(q, root)) != 1:
            return "FAIL baseline root not free"
    if q.revision != revision:
        return "FAIL revision"
    var budget: int = [1, 2048, 4096][index % 3]
    var start := Time.get_ticks_usec()
    var field: Dictionary = q.capture_field(root, Vector3i(2, 2, 2))
    var captured := Time.get_ticks_usec()
    if not field.get("available", false) or field.get("revision") != revision:
        return "FAIL capture"
    var bytes: PackedByteArray = field["bytes"]
    if bytes.size() != 16:
        return "FAIL capture size"
    var result: Dictionary = native.inspect(bytes, root, Vector3i(2, 2, 2), true, revision, q.revision, root * 16 + Vector3i(8, 8, 8), root, root, (root.y + 1) * 16, budget)
    var end := Time.get_ticks_usec()
    if result.get("authorized", true) or q.revision != revision:
        return "FAIL authorization or revision"
    if budget == 1:
        if result.get("status") != "PENDING" or result.get("capacity_ml") != 0:
            return "FAIL pending contract " + str(result)
    else:
        if result.get("status") != "LEVEL_REACHED" or result.get("capacity_ml") != 1000000 or result.get("leaves") != 1 or result.get("reads") != 1:
            return "FAIL completed contract " + str(result)
        if expected.is_empty():
            expected = result.duplicate(true)
        elif expected != result:
            return "FAIL determinism"
    capture_us.append(captured - start)
    probe_us.append(end - captured)
    total_us.append(end - start)
    print("DOM6D_SAMPLE index=", index, " budget=", budget, " capture_us=", capture_us[-1], " probe_us=", probe_us[-1], " total_us=", total_us[-1], " reads=", result.get("reads"), " bytes=", bytes.size())
    index += 1
    if index < 90:
        return "WAIT"
    total_us.sort()
    capture_us.sort()
    probe_us.sort()
    print("DOM6D_METRICS samples=", index, " capture_p95_us=", capture_us[85], " probe_p95_us=", probe_us[85], " total_p95_us=", total_us[85], " total_max_us=", total_us[-1], " target_us=2000")
    if total_us[-1] > 2000:
        return "FAIL frame target exceeded"
    return "PASS"
