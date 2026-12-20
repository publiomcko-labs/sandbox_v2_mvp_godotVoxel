extends SceneTree
var generation := 7
var reads := 0
var roots: Dictionary = {}
func current() -> int:
    return generation
func retain(owner: int, root: Vector3i, expected: int) -> bool:
    if owner != 1 or expected != generation:
        return false
    roots[root] = true
    return true
func capture(root: Vector3i, revision: int) -> Dictionary:
    if not roots.has(root):
        return {}
    reads += 1
    var bytes := PackedByteArray()
    bytes.resize(16)
    for i in range(8):
        bytes.encode_s16(i * 2, 32767)
    return {"origin": root, "revision": revision, "generation": generation, "available": true, "bytes": bytes}
func _initialize() -> void:
    var observer = ClassDB.instantiate("ScoutObserver")
    var ok: bool = observer != null
    print("SCOUT class=", ok)
    if ok:
        ok = observer.begin(1, 1, 1, 3, 7, Vector3i(8, 8, 8), Vector3.RIGHT, 1.0)
    print("SCOUT begin=", ok)
    if ok:
        var result: Dictionary = {}
        for operation in range(256):
            result = observer.step(3, 7, capture, current, retain, 1)
            if result.get("authorized", true) or result.get("status") != "PENDING":
                ok = false
                break
            if reads > 0:
                print("SCOUT first_read_operation=", operation + 1)
                break
        print("SCOUT first=", result, " reads=", reads, " roots=", roots.size())
        ok = ok and reads > 0 and roots.size() > 0 and not result.get("authorized", true) and result.get("status") == "PENDING"
        generation = 8
        var before := reads
        result = observer.step(3, 7, capture, current, retain, 1)
        print("SCOUT stale=", result, " reads_before=", before, " reads_after=", reads)
        ok = ok and reads == before and result.get("status") == "STALE" and not result.get("authorized", true)
        generation = 7
        result = observer.step(3, 7, capture, current, retain, 1)
        print("SCOUT restored_gate=", result)
        ok = ok and reads == before and result.get("status") == "STALE" and not result.get("authorized", true)
        observer.cancel()
    print("GEO7_E9_SCOUT ", "PASS" if ok else "FAIL")
    quit(0 if ok else 1)
