extends SceneTree
const Observer = preload("res://scripts/hydraulics/domain_incremental_observer.gd")
class Fixture extends RefCounted:
    var revision: int = 7
    var available := true
    var changed := false
    func capture_field(origin: Vector3i, size: Vector3i) -> Dictionary:
        var bytes := PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        bytes.fill(127 if not changed else 126)
        return {"origin":origin,"size":size,"revision":revision,"available":available,"bytes":bytes}
func _initialize() -> void:
    call_deferred("_run")
func _run() -> void:
    var o := Observer.new()
    var f := Fixture.new()
    var ok := true
    for budget in [256, 2048, 4096]:
        var r := o.begin(f, Vector3i.ZERO, Vector3i.ZERO, Vector3i(1,0,0), 16)
        var calls := 0
        while r.get("status") == "PENDING" and calls < 1000:
            await process_frame
            r = o.advance(budget, 1000)
            calls += 1
            if r.get("authorized", true) or r.get("operations", 0) > budget or (r.get("status") == "PENDING" and r.get("capacity_ml", -1) != 0):
                ok = false
        if r.get("status") != "LEVEL_REACHED" or r.get("capacity_ml") != 2000000 or r.get("leaves") != 2 or calls < 1:
            ok = false
        var cleanup := o.drain(1, 800)
        if cleanup.get("status") != "DRAINING" or cleanup.get("authorized", true):
            ok = false
        var cleanup_calls := 1
        while cleanup.get("status") == "DRAINING" and cleanup_calls < 10000:
            await process_frame
            cleanup = o.drain(256, 800)
            cleanup_calls += 1
        if cleanup.get("status") != "IDLE":
            ok = false
        print("DOM6D3D2 cleanup calls=", cleanup_calls, " result=", cleanup)
        print("DOM6D3B budget=", budget, " calls=", calls, " result=", r)
    for mode in ["unknown", "revision", "bytes"]:
        f.available = true
        f.changed = false
        o.begin(f, Vector3i.ZERO, Vector3i.ZERO, Vector3i(1,0,0), 16)
        o.advance(1,1000)
        if mode == "unknown":
            f.available = false
        elif mode == "revision":
            f.revision += 1
        else:
            f.changed = true
        var r := o.advance()
        if r.get("status") != ("UNKNOWN" if mode == "unknown" else "STALE") or r.get("authorized", true) or o.advance().get("status") != "INVALID":
            ok = false
        var cleanup := o.drain()
        while cleanup.get("status") == "DRAINING":
            await process_frame
            cleanup = o.drain()
        if cleanup.get("status") != "IDLE":
            ok = false
    print("DOM6D3D2 PASS" if ok else "DOM6D3D2 FAIL")
    quit(0 if ok else 1)
