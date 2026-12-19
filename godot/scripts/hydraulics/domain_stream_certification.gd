extends RefCounted
const Observer = preload("res://scripts/hydraulics/domain_observer.gd")
const Coverage = preload("res://scripts/hydraulics/domain_coverage_certification.gd")
var observer := Observer.new()
var coverage := Coverage.new()
var root := Vector3i.ZERO
var revision := -1
var field: Dictionary = {}
var points := PackedVector3Array([Vector3(0.5, 0.5, 0.5)])

func _inspect(q: RefCounted) -> Dictionary:
    return observer.inspect(q, root * 16 + Vector3i(8, 8, 8), root, root, (root.y + 1) * 16)

func baseline(runtime: Node, center: Vector3) -> String:
    var q: RefCounted = runtime.geometry_query
    var terrain: VoxelLodTerrain = runtime.terrain
    var base := Vector3i(terrain.to_local(center).floor())
    revision = q.revision
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            for dz in range(-2, 3):
                root = base + Vector3i(dx, dy, dz)
                if coverage._kind(coverage._corners(q, root)) != 1:
                    continue
                field = q.capture_field(root, Vector3i(3, 3, 3))
                var result := _inspect(q)
                var samples: PackedFloat32Array = q.sample_field_batch(field, points)
                if not field.get("available", false) or field.get("revision") != revision or samples.size() != 1 or not is_finite(samples[0]) or not coverage._valid(result, revision, 1000000, 1, 1):
                    return "FAIL baseline " + str(result)
                print("DOM6C2_BASELINE root=", root, " result=", result)
                return "PASS"
    return "FAIL no free root"

func check(runtime: Node, recovering: bool) -> String:
    var q: RefCounted = runtime.geometry_query
    if q.revision != revision:
        return "FAIL revision changed"
    var fresh: Dictionary = q.capture_field(root, Vector3i(3, 3, 3))
    if bool(fresh.get("available", false)) != recovering:
        return "WAIT"
    var result := _inspect(q)
    var old_samples: PackedFloat32Array = q.sample_field_batch(field, points)
    if not recovering:
        if result.get("status") != "UNKNOWN" or result.get("authorized", true) or result.get("capacity_ml", 0) != 0 or not old_samples.is_empty():
            return "FAIL unloaded " + str(result)
        print("DOM6C2_UNLOADED revision=", revision, " result=", result, " old_capture_rejected=true")
        return "PASS"
    if fresh.get("revision") != revision or fresh.get("bytes") != field.get("bytes") or not coverage._valid(result, revision, 1000000, 1, 1):
        return "FAIL recovery " + str(result)
    var samples: PackedFloat32Array = q.sample_field_batch(fresh, points)
    if samples.size() != 1 or not is_finite(samples[0]):
        return "FAIL fresh samples"
    print("DOM6C2_RECOVERED revision=", revision, " result=", result, " bytes_equal=true")
    return "PASS"
