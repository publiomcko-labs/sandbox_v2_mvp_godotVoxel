extends SceneTree
# Native observer contract only: synthetic captures, no terrain mutation.
var generation := 7
var mode := "FREE"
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
    reads += 1
    if not roots.has(root) or mode == "UNKNOWN":
        return {}
    var bytes := PackedByteArray()
    bytes.resize(16)
    for i in range(8):
        bytes.encode_s16(i * 2, 32767)
    return {"origin": root, "revision": revision, "generation": generation, "available": true, "bytes": bytes}

func run_case(expected: String, capture_mode: String, max_ops: int) -> bool:
    mode = capture_mode
    generation = 7
    reads = 0
    roots.clear()
    var observer = ClassDB.instantiate("ScoutObserver")
    if observer == null or not observer.begin(1, 1, 1, 3, 7, Vector3i(8, 320, 8), Vector3.RIGHT, 1.0):
        return false
    var result: Dictionary = {}
    var operations := 0
    for i in range(max_ops):
        operations = i + 1
        result = observer.step(3, 7, capture, current, retain, 1)
        if result.get("authorized", true):
            observer.cancel()
            return false
        if result.get("status") != "PENDING":
            break
    var ok: bool = result.get("status") == expected and reads > 0 and not roots.is_empty()
    if expected == "UNKNOWN":
        ok = ok and result.get("steps", -1) == 0
    else:
        ok = ok and result.get("steps", 0) > 0
    var before := reads
    var repeated: Dictionary = observer.step(3, 7, capture, current, retain, 1)
    ok = ok and repeated.get("status") == expected and reads == before and not repeated.get("authorized", true)
    print("SCOUT5B36 case=", expected, " result=", result, " operations=", operations, " reads=", reads, " ok=", ok)
    observer.cancel()
    return ok

func _initialize() -> void:
    if not ClassDB.class_exists("ScoutObserver"):
        print("SCOUT5B36_R2 FAIL missing native class")
        quit(1)
        return
    var unknown := run_case("UNKNOWN", "UNKNOWN", 256)
    var limited := run_case("RESOURCE_LIMIT", "FREE", 250000)
    var ok := unknown and limited
    print("SCOUT5B36_R2 ", "PASS" if ok else "FAIL")
    quit(0 if ok else 1)
