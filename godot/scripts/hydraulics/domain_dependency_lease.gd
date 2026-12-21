extends RefCounted
# Main-thread, one lease per owner. Retain until cleanup completes.
var _runtime: Node
var _owner := 0
var _generation := 0
var _lo := Vector3i.ZERO
var _size := Vector3i.ZERO
var _count := 0
var _acquired := 0
var _releasing := false

func begin(runtime: Node, owner: int, generation: int, lo: Vector3i, size: Vector3i) -> bool:
	if _runtime != null or not is_instance_valid(runtime) or owner <= 0 or generation <= 0:
		return false
	for axis in range(3):
		if size[axis] < 1 or size[axis] > 32 or int(lo[axis]) + size[axis] > 2147483647:
			return false
	if runtime.geo7_observation_generation() != generation:
		return false
	_runtime = runtime
	_owner = owner
	_generation = generation
	_lo = lo
	_size = size
	_count = size.x * size.y * size.z
	_acquired = 0
	_releasing = false
	return true

func _root(i: int) -> Vector3i:
	@warning_ignore("integer_division")
	var y := (i / _size.x) % _size.y
	@warning_ignore("integer_division")
	var z := i / (_size.x * _size.y)
	return _lo + Vector3i(i % _size.x, y, z)

func cancel() -> void:
	_releasing = true

func ready() -> bool:
	return is_instance_valid(_runtime) and not _releasing and _acquired == _count and _runtime.geo7_observation_generation() == _generation

func idle() -> bool:
	return _runtime == null

func advance(ops: int, us: int) -> int:
	if not is_instance_valid(_runtime):
		return 0
	var deadline := Time.get_ticks_usec() + maxi(0, us)
	var used := 0
	if _runtime.geo7_observation_generation() != _generation:
		_releasing = true
	while used < ops and Time.get_ticks_usec() < deadline:
		if _releasing:
			if _acquired == 0:
				_runtime = null
				break
			used += 1
			if not _runtime.geo7_unregister_owned_dependency(_owner, _root(_acquired - 1)):
				break
			_acquired -= 1
		else:
			if _acquired == _count:
				break
			used += 1
			if not _runtime.geo7_register_owned_dependency(_owner, _root(_acquired), _generation):
				_releasing = true
				break
			_acquired += 1
	return used

# Retain the existing index ownership across a certified local event.
# This changes the lease epoch only; it does not certify any SDF samples.
func rebind_generation(generation: int) -> bool:
	if not is_instance_valid(_runtime) or _releasing or _acquired != _count:
		return false
	if generation <= _generation or _runtime.geo7_observation_generation() != generation:
		return false
	_generation = generation
	return true
