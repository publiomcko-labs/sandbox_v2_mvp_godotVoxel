extends RefCounted
# Main-thread index of 2x2x2 SDF sample roots, in terrain-local voxel coordinates.
const MAX_ROOTS := 32768
var _block_size := 0
var _roots: Dictionary = {}
var _blocks: Dictionary = {}

func configure(block_size: int) -> bool:
	if block_size < 2 or not _roots.is_empty():
		return false
	_block_size = block_size
	return true

func _block(p: Vector3i) -> Vector3i:
	return Vector3i(floori(float(p.x) / _block_size), floori(float(p.y) / _block_size), floori(float(p.z) / _block_size))

func register_root(root: Vector3i) -> bool:
	if _block_size < 2:
		return false
	if _roots.has(root):
		_roots[root].refs += 1
		return true
	if _roots.size() >= MAX_ROOTS:
		return false
	if root.x == 2147483647 or root.y == 2147483647 or root.z == 2147483647:
		return false
	var lo := _block(root)
	var hi := _block(root + Vector3i.ONE)
	var keys: Array[Vector3i] = []
	for z in range(lo.z, hi.z + 1):
		for x in range(lo.x, hi.x + 1):
			for y in range(lo.y, hi.y + 1):
				var key := Vector3i(x,y,z)
				if not _blocks.has(key):
					_blocks[key] = {}
				_blocks[key][root] = true
				keys.append(key)
	_roots[root] = {"refs": 1, "blocks": keys}
	return true

func unregister_root(root: Vector3i) -> bool:
	if not _roots.has(root):
		return false
	_roots[root].refs -= 1
	if _roots[root].refs > 0:
		return true
	for key in _roots[root].blocks:
		_blocks[key].erase(root)
		if _blocks[key].is_empty():
			_blocks.erase(key)
	_roots.erase(root)
	return true

func roots_for_block(block: Vector3i) -> Array:
	return _blocks.get(block, {}).keys()

func all_roots() -> Array:
	return _roots.keys()

func clear() -> void:
	_roots.clear()
	_blocks.clear()
