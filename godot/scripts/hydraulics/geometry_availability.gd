extends RefCounted

signal availability_changed(root: Vector3i, available: bool)

const MAX_ROOTS := 32768
const MAX_CHECKS := 256
var _roots: Array[Vector3i] = []
var _states: Dictionary = {}
var _cursor: int = 0
var _remaining: int = 0
var _again: bool = false

func register_root(root: Vector3i, available: bool) -> bool:
    if _states.has(root):
        return true
    if _roots.size() >= MAX_ROOTS:
        return false
    _roots.append(root)
    _states[root] = available
    return true

func clear() -> void:
    _roots.clear()
    _states.clear()
    _cursor = 0
    _remaining = 0
    _again = false

func streaming_changed() -> void:
    if _remaining > 0:
        _again = true
    else:
        _cursor = 0
        _remaining = _roots.size()

func pending() -> bool:
    return _remaining > 0

# Main-thread consumer. Probe must be a synchronous, read-only availability query.
# The event consumer must not mutate this registry during signal delivery.
func advance(probe: Callable, budget: int) -> int:
    var count := 0
    while _remaining > 0 and count < clampi(budget, 0, MAX_CHECKS):
        var root: Vector3i = _roots[_cursor]
        var available: bool = bool(probe.call(root))
        var changed: bool = _states[root] != available
        _states[root] = available
        _cursor += 1
        _remaining -= 1
        count += 1
        if changed:
            availability_changed.emit(root, available)
        if _remaining == 0 and _again:
            _again = false
            _cursor = 0
            _remaining = _roots.size()
    return count
