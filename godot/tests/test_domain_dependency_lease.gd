extends SceneTree

class FakeRuntime extends Node:
	var generation := 7
	var index := preload("res://scripts/hydraulics/geometry_dependency_index.gd").new()
	func geo7_observation_generation() -> int:
		return generation
	func geo7_register_owned_dependency(owner: int, root: Vector3i, expected: int) -> bool:
		return generation > 0 and generation == expected and index.register_owned_root(owner, root)
	func geo7_unregister_owned_dependency(owner: int, root: Vector3i) -> bool:
		return generation > 0 and index.unregister_owned_root(owner, root)

var failed := false
func check(ok: bool, label: String) -> void:
	if not ok:
		failed = true
		push_error("GEO7_E9_DOM FAIL " + label)

func _initialize() -> void:
	var r := FakeRuntime.new()
	check(r.index.configure(16), "configure")
	var b := preload("res://scripts/hydraulics/domain_dependency_lease.gd").new()
	var p := Vector3i(-1,-1,-1)
	check(r.index.register_owned_root(99,p), "other owner")
	check(r.index.register_owned_root(99,p), "idempotent")
	check(not r.index.unregister_owned_root(98,p), "wrong owner")
	check(b.begin(r,1,7,p,Vector3i(2,2,2)), "begin")
	check(b.advance(3,100000) == 3 and not b.ready(), "partial")
	check(b.advance(5,100000) == 5 and b.ready(), "ready")
	check(r.index.all_roots().size() == 8, "eight roots")
	check(r.index.roots_for_block(Vector3i.ZERO).has(p), "boundary")
	r.generation = 0
	check(not b.ready(), "unavailable")
	b.advance(8,100000)
	check(not b.idle() and r.index.all_roots().size() == 8, "deferred cleanup")
	r.generation = 8
	check(b.advance(3,100000) == 3, "partial cleanup")
	b.advance(8,100000)
	check(b.idle() and r.index.all_roots().size() == 1, "other owner retained")
	check(r.index.unregister_owned_root(99,p) and r.index.all_roots().is_empty(), "no leak")
	check(b.begin(r,2,8,p,Vector3i.ONE), "restart")
	b.cancel()
	b.advance(1,100000)
	check(b.idle(), "cancel before acquisition")
	r.free()
	print("GEO7_E9_DOM ", "FAIL" if failed else "PASS")
	quit(1 if failed else 0)
