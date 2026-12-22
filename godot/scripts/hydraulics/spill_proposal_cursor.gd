extends RefCounted
# Diagnostic enumeration only; exhaustion is not containment.
var observer: RefCounted
var runtime: Node
var cursor := 0
var limit := 0
var deadline := 0
var active := false
var terminal := false
var gravity := 0.0
var drag := 0.0
var speed := 0.0

func begin(host: Node, source: RefCounted, max_tiles: int, g: float, d: float, v: float) -> bool:
    if runtime != null or not is_instance_valid(host) or not is_instance_valid(source) or max_tiles < 1 or max_tiles > 262144:
        return false
    if not is_finite(g) or not is_finite(d) or not is_finite(v) or g <= 0.0 or g > 100.0 or d < 0.0 or v < 0.0 or v > 100.0:
        return false
    runtime = host
    observer = source
    limit = max_tiles
    gravity = g
    drag = d
    speed = v
    deadline = Time.get_ticks_msec() + 300000
    return true

# Godot ObjectID is a signed GDScript int; a valid RefCounted ID can
# have its high bit set. Zero is the absent sentinel, not the sign.
static func resolve_id(id: int) -> RefCounted:
    if id == 0 or not is_instance_id_valid(id):
        return null
    return instance_from_id(id) as RefCounted

func _owns_job() -> bool:
    return is_instance_valid(runtime) and is_instance_valid(runtime._hybrid_job) and runtime._hybrid_job.request.get("spill_observer") == observer and runtime._hybrid_job.request.get("spill_cursor_id") == get_instance_id()

func cancel() -> void:
    if active and _owns_job():
        runtime.hybrid_cancel_observation()
    active = false
    terminal = true
    observer = null
    runtime = null

func advance() -> Dictionary:
    var out := {"status":"PENDING","authorized":false,"certified":false}
    if terminal or not is_instance_valid(runtime) or not is_instance_valid(observer):
        cancel()
        out.status = "INCONCLUSIVE"
        return out
    if Time.get_ticks_msec() > deadline or runtime.closing:
        cancel()
        out.status = "INCONCLUSIVE"
        return out
    if active:
        if not _owns_job():
            cancel()
            out.status = "INCONCLUSIVE"
            return out
        var result: Dictionary = runtime.hybrid_observation_result()
        if result.status == "PENDING":
            return out
        if result.status == "STALE":
            cancel()
            out.status = "STALE"
            return out
        result = runtime.hybrid_take_observation()
        active = false
        out.status = "PROPOSAL"
        out["tile_index"] = cursor
        out["observation"] = result
        cursor += 1
        return out
    if cursor >= limit:
        cancel()
        out.status = "INCONCLUSIVE"
        return out
    var tile: Dictionary = observer.spill_candidate(cursor)
    match tile.get("status"):
        "SKIP":
            cursor += 1
        "CANDIDATE":
            if runtime.hybrid_submit_spill_proposal(observer, cursor, gravity, drag, speed, get_instance_id()):
                active = true
        "STALE":
            cancel()
            out.status = "STALE"
        _:
            cancel()
            out.status = "INCONCLUSIVE"
    return out
