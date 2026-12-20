extends RefCounted
# Single main-thread consumer. A drained batch remains pending until acknowledged.
const MAX_BATCH := 256
var _terrain: Object
var _batch: Dictionary = {}
var _fault := false
var _generation := 0
var _identity := 0

func configure(terrain: Object) -> void:
	if _identity != 0:
		_fault = true
		return
	_terrain = terrain
	_batch = {}
	_generation = 0
	_fault = not is_instance_valid(terrain) or not terrain.has_method("geo7_data_state") or not terrain.has_method("geo7_drain_data_changes")

func _valid_state(s: Dictionary) -> bool:
	return typeof(s.get("identity")) == TYPE_INT and int(s.get("identity", 0)) > 0 and (_identity == 0 or int(s.identity) == _identity) and typeof(s.get("generation")) == TYPE_INT and int(s.get("generation", 0)) > 0 and typeof(s.get("writing")) == TYPE_BOOL and typeof(s.get("pending")) == TYPE_BOOL and typeof(s.get("exhausted")) == TYPE_BOOL and not s.get("exhausted", true)

func poll() -> Dictionary:
	if _fault or not is_instance_valid(_terrain):
		return {}
	if not _batch.is_empty():
		return _batch.duplicate(true)
	var state: Dictionary = _terrain.call("geo7_data_state")
	if not _valid_state(state) or int(state.generation) < _generation:
		_fault = true
		return {}
	if _identity == 0:
		_identity = int(state.identity)
	if state.writing:
		return {}
	if not state.pending:
		if _generation == 0:
			_generation = int(state.generation)
		elif int(state.generation) != _generation:
			_fault = true
		return {}
	var batch: Dictionary = _terrain.call("geo7_drain_data_changes", MAX_BATCH)
	if not _valid_state(batch) or int(batch.generation) < int(state.generation) or typeof(batch.get("global")) != TYPE_BOOL or typeof(batch.get("blocks")) != TYPE_ARRAY:
		_fault = true
		return {}
	if batch.blocks.size() > MAX_BATCH:
		_fault = true
		return {}
	for block in batch.blocks:
		if typeof(block) != TYPE_VECTOR3I:
			_fault = true
			return {}
	if batch.global or not batch.blocks.is_empty():
		_batch = batch
		return _batch.duplicate(true)
	return {}

func acknowledge(generation: int) -> bool:
	if _fault or _batch.is_empty() or generation != int(_batch.generation):
		return false
	_generation = generation
	_batch = {}
	return true

func capture_generation() -> int:
	if _fault or not is_instance_valid(_terrain) or not _batch.is_empty():
		return 0
	var s: Dictionary = _terrain.call("geo7_data_state")
	if not _valid_state(s) or int(s.generation) < _generation:
		_fault = true
		return 0
	if s.writing or s.pending or int(s.generation) != _generation:
		return 0
	return _generation
