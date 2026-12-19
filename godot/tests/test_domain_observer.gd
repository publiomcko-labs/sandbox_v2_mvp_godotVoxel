extends SceneTree
const Observer = preload("res://scripts/hydraulics/domain_observer.gd")

class Fixture extends RefCounted:
    var revision: int = 7
    var mode: String = "ok"
    func capture_field(origin: Vector3i, size: Vector3i) -> Dictionary:
        var bytes := PackedByteArray()
        bytes.resize(size.x * size.y * size.z * 2)
        for i in range(0, bytes.size(), 2):
            bytes[i] = 0
            bytes[i + 1] = 64
        var old := revision
        if mode == "stale":
            revision += 1
        if mode == "short":
            bytes.resize(1)
        return {"origin": origin, "size": size, "revision": old, "available": mode != "unknown", "bytes": bytes}

func _initialize() -> void:
    var observer := Observer.new()
    var fixture := Fixture.new()
    var ok := true
    for mode in ["ok", "unknown", "short", "stale"]:
        fixture.mode = mode
        var result := observer.inspect(fixture, Vector3i.ZERO, Vector3i.ZERO, Vector3i.ZERO, 16)
        var expected: String = {"ok": "LEVEL_REACHED", "unknown": "UNKNOWN", "short": "INVALID", "stale": "STALE"}[mode]
        if result.get("status") != expected or result.get("authorized", true) or (mode == "ok" and result.get("capacity_ml") != 1000000):
            push_error("DOM6B2 " + mode + " " + str(result))
            ok = false
    print("DOM6B2 PASS" if ok else "DOM6B2 FAIL")
    quit(0 if ok else 1)
