extends SceneTree

const Observer = preload("res://scripts/hydraulics/geometry_availability.gd")
var events: Array = []
var checks: int = 0
var available: bool = true

func probe(_root: Vector3i) -> bool:
    checks += 1
    return available

func _initialize() -> void:
    var observer = Observer.new()
    observer.availability_changed.connect(func(root: Vector3i, state: bool): events.append([root, state]))
    var ok: bool = observer.register_root(Vector3i.ZERO, true)
    ok = observer.register_root(Vector3i.ONE, true) and ok
    available = false
    ok = observer.advance(probe, 256) == 0 and checks == 0 and ok
    observer.streaming_changed()
    ok = observer.advance(probe, 1) == 1 and observer.pending() and ok
    ok = observer.advance(probe, 1) == 1 and not observer.pending() and events.size() == 2 and ok
    observer.streaming_changed()
    ok = observer.advance(probe, 256) == 2 and events.size() == 2 and ok
    available = true
    observer.streaming_changed()
    ok = observer.advance(probe, 256) == 2 and events.size() == 4 and ok
    observer.clear()
    ok = not observer.pending() and observer.advance(probe, 256) == 0 and ok
    print("GEO_AVAILABILITY ", "PASS" if ok else "FAIL")
    quit(0 if ok else 1)
