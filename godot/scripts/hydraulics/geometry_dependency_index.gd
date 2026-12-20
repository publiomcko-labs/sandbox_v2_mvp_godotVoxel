extends RefCounted
# Main-thread index of 2x2x2 SDF sample roots, in terrain-local voxel coordinates.
const MAX_ROOTS := 32768
var _block_size := 0
var _roots: Dictionary = {}
var _blocks: Dictionary = {}
const MAX_OWNED_REFS := 65536
var _owners: Dictionary = {}
var _owned_refs := 0
var _legacy_refs: Dictionary = {}

func configure(block_size: int) -> bool:
	if block_size < 2 or not _roots.is_empty():
		return false
	_block_size = block_size
	return true

func _block(p: Vector3i) -> Vector3i:
	return Vector3i(floori(float(p.x) / _block_size), floori(float(p.y) / _block_size), floori(float(p.z) / _block_size))

func register_root(root: Vector3i) -> bool:
	if not _retain_root(root):
		return false
	_legacy_refs[root] = int(_legacy_refs.get(root, 0)) + 1
	return true

func _retain_root(root: Vector3i) -> bool:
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
	if not _legacy_refs.has(root) or not _release_root(root):
		return false
	_legacy_refs[root] -= 1
	if _legacy_refs[root] == 0:
		_legacy_refs.erase(root)
	return true

func _release_root(root: Vector3i) -> bool:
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

func register_owned_root(owner: int, root: Vector3i) -> bool:
	if owner <= 0:
		return false
	if _owners.has(owner) and _owners[owner].has(root):
		return true
	if _owned_refs >= MAX_OWNED_REFS or not _retain_root(root):
		return false
	if not _owners.has(owner):
		_owners[owner] = {}
	_owners[owner][root] = true
	_owned_refs += 1
	return true

func unregister_owned_root(owner: int, root: Vector3i) -> bool:
	if not _owners.has(owner) or not _owners[owner].has(root):
		return false
	if not _release_root(root):
		return false
	_owners[owner].erase(root)
	if _owners[owner].is_empty():
		_owners.erase(owner)
	_owned_refs -= 1
	return true

func clear() -> void:
	_legacy_refs.clear()
	_owners.clear()
	_owned_refs = 0
	_roots.clear()
	_blocks.clear()
