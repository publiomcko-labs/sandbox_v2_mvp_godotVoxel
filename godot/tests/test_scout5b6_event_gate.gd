extends SceneTree

class Feed:
    extends RefCounted
    var batches: Array = []
    var generation := 1
    var pending := false
    func poll() -> Dictionary:
        if batches.is_empty():
            return {}
        return batches.pop_front()
    func acknowledge(g: int) -> bool:
        generation = g
        pending = not batches.is_empty()
        return true
    func capture_generation() -> int:
        return 0 if pending else generation

func _initialize() -> void:
    var feed := Feed.new()
    var index = load("res://scripts/hydraulics/geometry_dependency_index.gd").new()
    index.configure(16)
    var gate = load("res://scripts/hydraulics/geometry_invalidation.gd").new()
    gate.configure(feed, index)
    var local := func(_root): return true
    var global_change := func(): return true
    var ok: bool = gate.take_acknowledged_event().is_empty()
    feed.batches = [{"generation":2,"global":false,"blocks":[Vector3i.ZERO]}, {"generation":3,"global":true,"blocks":[]}]
    feed.pending = true
    gate.advance(local, global_change, 1, 2000)
    ok = ok and gate.take_acknowledged_event().is_empty()
    for i in range(10):
        gate.advance(local, global_change, 1, 2000)
    var event: Dictionary = gate.take_acknowledged_event()
    ok = ok and event.get("generation") == 3 and event.get("global") == true
    ok = ok and gate.take_acknowledged_event().is_empty()
    feed.batches = [{"generation":4,"global":false,"blocks":[Vector3i.ZERO]}]
    feed.pending = true
    for i in range(10):
        gate.advance(local, global_change, 1, 2000)
    event = gate.take_acknowledged_event()
    ok = ok and event.get("generation") == 4 and event.get("global") == false
    print("SCOUT5B6_EVENT_GATE ", "PASS" if ok else "FAIL")
    quit(0 if ok else 1)
