extends RefCounted
const Observer = preload("res://scripts/hydraulics/domain_observer.gd")
const Coverage = preload("res://scripts/hydraulics/domain_coverage_certification.gd")

func run(runtime: Node, center: Vector3) -> Dictionary:
    var q: RefCounted = runtime.geometry_query
    var terrain: VoxelLodTerrain = runtime.terrain
    var root := Vector3i(terrain.to_local(center).floor())
    var coverage := Coverage.new()
    var observer := Observer.new()
    var found := false
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            for dz in range(-2, 3):
                var candidate := Vector3i(terrain.to_local(center).floor()) + Vector3i(dx, dy, dz)
                if not found and coverage._kind(coverage._corners(q, candidate)) == 1:
                    root = candidate
                    found = true
    if not found:
        return {"status": "FAIL", "reason": "no free root"}
    var rev: int = q.revision
    var field: Dictionary = q.capture_field(root, Vector3i(3, 3, 3))
    var seed := root * 16 + Vector3i(8, 8, 8)
    var ceiling := (root.y + 1) * 16
    var before := observer.inspect(q, seed, root, root, ceiling)
    if not field.get("available", false) or not coverage._valid(before, rev, 1000000, 1, 1):
        return {"status": "FAIL", "reason": "baseline", "result": before}
    var pos := terrain.to_global(Vector3(root) + Vector3.ONE * 0.5)
    var edit: String = runtime.submit_brush(pos, true, 2.0)
    if edit != "accepted" or q.revision != rev + 1:
        return {"status": "FAIL", "reason": "edit", "result": edit}
    var stale: PackedFloat32Array = q.sample_field_batch(field, PackedVector3Array([Vector3(0.5, 0.5, 0.5)]))
    if not stale.is_empty():
        return {"status": "FAIL", "reason": "stale field accepted"}
    var fresh: Dictionary = q.capture_field(root, Vector3i(3, 3, 3))
    var after := observer.inspect(q, seed, root, root, ceiling)
    print("DOM6C1_EDIT root=", root, " before=", before, " after=", after)
    if not fresh.get("available", false) or fresh.get("revision") != rev + 1 or fresh.get("bytes") == field.get("bytes"):
        return {"status": "FAIL", "reason": "fresh capture"}
    if coverage._kind(coverage._corners(q, root)) != 2 or not coverage._valid(after, rev + 1, 0, 0, 1):
        return {"status": "FAIL", "reason": "solid recertification", "result": after}
    return {"status": "PASS", "old_revision": rev, "revision": q.revision, "old_capacity_ml": 1000000, "capacity_ml": 0, "stale_rejected": true}
