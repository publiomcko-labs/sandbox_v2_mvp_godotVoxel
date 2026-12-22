extends RefCounted
# Bounded progressive search over the SAME retained source. Explicit sink
# cell centres are positive probes only. A missed centre is NOT exclusion.
# All bounds are geometric connectivity evidence, not hydraulic authority.
var _host: Node
var _source: RefCounted
var _material := 0
var _generation := 0
var _revision := 0
var _serial := 0
var _snapshot: Array = []
var _complete := false
var _pinned := false
var _source_id := 0
var _topology := 0
var _level := 0
var _maximum := 0
var _stride := 0
var _levels_left := 0
var _target_index := 0
var _targets: Array[Vector3i] = []
var _phase := "IDLE"
var _deadline := 0
var _bound := {"status":"PENDING","authorized":false,"certified":false}
var _lower_spec: Dictionary = {}

func begin(host: Node, source: RefCounted, material: int, level: int, maximum: int, stride: int, levels: int, lower_spec: Dictionary = {}) -> bool:
    if _phase != "IDLE" or not is_instance_valid(host) or not is_instance_valid(source) or levels < 1 or levels > 4096 or stride < 1 or stride > 34359738368 or maximum < level or level < -2147483648 or maximum > 2147483647:
        return false
    if source.spill_capture_status() != "CURRENT" or not host.spill_assessment.complete_snapshot or not host.spill_assessment.idle() or host.session.get_fluid_properties(material).is_empty():
        return false
    _host = host
    _source = source
    _material = material
    _generation = host.geo7_observation_generation()
    _revision = host.geometry_query.revision
    _serial = host.spill_assessment.declaration_serial
    _snapshot = host.spill_assessment.declarations.duplicate(true)
    _complete = host.spill_assessment.complete_snapshot
    _pinned = host.spill_assessment.pinned_catalogue
    _source_id = source.spill_observation_id()
    _level = level
    _maximum = maximum
    _stride = stride
    _levels_left = levels
    _deadline = Time.get_ticks_msec() + 300000
    if not lower_spec.is_empty() and (not lower_spec.get("lo") is Vector3i or not lower_spec.get("hi") is Vector3i or not lower_spec.get("ceiling") is int):
        return false
    _lower_spec = lower_spec.duplicate(true)
    var candidates: Array = _snapshot
    if _pinned:
        if not _snapshot.is_empty():
            return false
        var loaded: Dictionary = host.session.get_spill_catalogue(_revision,_generation)
        if not loaded.get("valid",false):
            return false
        candidates = loaded.get("declarations",[])
    for item in candidates:
        if not item is Dictionary:
            return false
        if not item.get("authorized",false) or item.get("material",0) != material:
            continue
        var cell_level: int = int(item.get("level",-1))
        if cell_level < 0 or cell_level > 4 or not item.get("root") is Vector3i or not item.get("offset") is Vector3i:
            return false
        var root: Vector3i = item["root"]
        var off: Vector3i = item["offset"]
        var edge: int = 16 >> cell_level
        # Retained capture supports the existing bounded tick range.
        for axis in range(3):
            if root[axis] < -134217728 or root[axis] > 134217726 or off[axis] < 0 or off[axis]+edge>16 or off[axis]%edge!=0:
                return false
        var p := root*16+off+Vector3i.ONE*(edge >> 1)
        if not _targets.has(p):
            _targets.append(p)
    if not host.session.prepare_unpublished_spill_epoch(_revision,_generation):
        return false
    var gate: Dictionary = host.session.inspect_unpublished_spill_segment(Vector3.ZERO,Vector3.ZERO,_revision,_generation)
    _topology = int(gate.get("topology_version",0))
    if _topology <= 0:
        return false
    var current: Dictionary = source.advance_spill_level(1)
    if current.get("status") != "READY" or current.get("ceiling") != level:
        return false
    _phase = "LOWER" if not _lower_spec.is_empty() else "TARGET"
    return true

func _live() -> bool:
    if not is_instance_valid(_host) or _host.closing or not is_instance_valid(_source) or _host.geometry_query.revision != _revision or _host.geo7_observation_generation() != _generation or _host.spill_assessment.declaration_serial != _serial or _snapshot != _host.spill_assessment.declarations or _complete != _host.spill_assessment.complete_snapshot or _pinned != _host.spill_assessment.pinned_catalogue or Time.get_ticks_msec() > _deadline:
        return false
    var gate: Dictionary = _host.session.inspect_unpublished_spill_segment(Vector3.ZERO,Vector3.ZERO,_revision,_generation)
    return int(gate.get("topology_version",0)) == _topology and (_phase in ["GROW","SCAN"] or _source.spill_observation_valid(_revision,_generation,_source_id))

func cancel() -> void:
    if is_instance_valid(_host) and _phase in ["LOWER_WAIT","TARGET_WAIT"]:
        _host.spill_assessment.cancel()
    _bound = {"status":"STALE","authorized":false,"certified":false}
    _phase = "DONE"

func advance() -> Dictionary:
    if _phase == "DONE":
        if not _live():
            cancel()
        return _bound.duplicate(true)
    if not _live():
        cancel()
        return _bound.duplicate(true)
    match _phase:
        "LOWER":
            var started: bool
            if _lower_spec.get("cut",false):
                started = _host.spill_assessment.begin_lower_cut(_host,_source,_lower_spec["lo"],_lower_spec["hi"],_lower_spec["ceiling"],_material)
            else:
                started = _host.spill_assessment.begin_lower(_host,_source,_lower_spec["lo"],_lower_spec["hi"],_lower_spec["ceiling"],_material)
            if started:
                _phase = "LOWER_WAIT"
            else:
                _phase = "TARGET"
        "LOWER_WAIT","TARGET_WAIT":
            var r: Dictionary = _host.spill_assessment.take()
            if r.get("status") == "PENDING":
                return {"status":"PENDING","authorized":false,"certified":false}
            if r.get("status") == "STALE":
                cancel()
                return _bound.duplicate(true)
            if _phase == "LOWER_WAIT":
                if r.get("status") == "LOWER_EXCLUSION" and r.has("connectivity_lower_ticks"):
                    _bound["connectivity_lower_ticks"] = r["connectivity_lower_ticks"]
                _phase = "TARGET"
            else:
                if r.get("status") == "SINK_CANDIDATE" and r.get("connectivity_upper_ticks") == _level and int(r.get("sink",0)) > 0:
                    if _bound.has("connectivity_lower_ticks") and int(_bound["connectivity_lower_ticks"]) > _level:
                        cancel()
                        _bound["status"] = "INCONCLUSIVE"
                        return _bound.duplicate(true)
                    _bound["connectivity_upper_ticks"] = _level
                    _bound["destination"] = r["sink"]
                    _bound["status"] = "BOUNDED_CONNECTIVITY"
                    _phase = "DONE"
                    return _bound.duplicate(true)
                _target_index += 1
                _phase = "TARGET"
        "TARGET":
            if _target_index < _targets.size():
                var target := _targets[_target_index]
                if _host.spill_assessment.begin_component(_host,_source,target,_material):
                    _phase = "TARGET_WAIT"
                else:
                    _target_index += 1
            else:
                _levels_left -= 1
                var next := mini(_maximum,_level+_stride)
                if _levels_left < 1 or next <= _level or not _source.raise_spill_level(next):
                    _bound["status"] = "INCONCLUSIVE"
                    _phase = "DONE"
                    return _bound.duplicate(true)
                _level = next
                _target_index = 0
                _phase = "GROW"
        "GROW":
            var r: Dictionary = _source.advance(256,1000)
            if r.get("status") == "SPILL_LEVEL_READY":
                _phase = "SCAN"
            elif r.get("status") != "PENDING":
                cancel()
                return _bound.duplicate(true)
        "SCAN":
            var r: Dictionary = _source.advance_spill_level(256)
            if r.get("status") == "READY" and r.get("ceiling") == _level:
                _source_id = _source.spill_observation_id()
                _phase = "TARGET"
            elif r.get("status") != "PENDING":
                cancel()
                return _bound.duplicate(true)
    return {"status":"PENDING","authorized":false,"certified":false}
