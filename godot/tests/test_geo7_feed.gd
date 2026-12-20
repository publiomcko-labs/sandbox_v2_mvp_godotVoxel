extends SceneTree

class FakeTerrain extends RefCounted:
	var generation := 1
	var identity := 1
	var writing := false
	var global_dirty := false
	var blocks: Array = []
	func geo7_data_state() -> Dictionary:
		return {"identity": identity, "generation": generation, "writing": writing, "pending": global_dirty or not blocks.is_empty(), "exhausted": false}
	func geo7_drain_data_changes(limit: int) -> Dictionary:
		var out: Array = []
		var global := false
		if not writing:
			global = global_dirty
			global_dirty = false
			if global:
				blocks.clear()
			else:
				for i in range(mini(limit, blocks.size())):
					out.append(blocks.pop_front())
		var s := geo7_data_state()
		s["global"] = global
		s["blocks"] = out
		return s

var hits: Array = []
var globals := 0
var failed := false
func check(ok: bool, name: String) -> void:
	if not ok:
		failed = true
		push_error("GEO7_FOCAL FAIL " + name)
func invalidate(root: Vector3i) -> bool:
	hits.append(root)
	return true
func invalidate_global() -> bool:
	globals += 1
	return true

func _initialize() -> void:
	var terrain := FakeTerrain.new()
	var feed := preload("res://scripts/hydraulics/geometry_change_feed.gd").new()
	var index := preload("res://scripts/hydraulics/geometry_dependency_index.gd").new()
	var coordinator := preload("res://scripts/hydraulics/geometry_invalidation.gd").new()
	feed.configure(terrain)
	check(index.configure(16), "configure")
	coordinator.configure(feed, index)
	coordinator.advance(invalidate, invalidate_global)
	check(coordinator.capture_generation() == 1, "initial")
	var root := Vector3i(-1,-1,-1)
	check(index.register_root(root), "register")
	check(index.register_root(root), "retain")
	check(index.unregister_root(root), "release")
	for z in [-1,0]:
		for x in [-1,0]:
			for y in [-1,0]:
				check(index.roots_for_block(Vector3i(x,y,z)).has(root), "boundary")
	terrain.generation = 3
	terrain.blocks.append(Vector3i.ZERO)
	check(coordinator.capture_generation() == 0, "pending")
	coordinator.advance(invalidate, invalidate_global, 1)
	check(coordinator.capture_generation() == 0, "unacknowledged")
	for i in range(8):
		coordinator.advance(invalidate, invalidate_global, 1)
	check(hits == [root] and coordinator.capture_generation() == 3, "regional")
	terrain.writing = true
	terrain.generation = 4
	check(coordinator.capture_generation() == 0, "writer")
	terrain.writing = false
	terrain.generation = 5
	terrain.global_dirty = true
	coordinator.advance(invalidate, invalidate_global)
	check(globals == 1 and coordinator.capture_generation() == 5, "global")
	check(index.unregister_root(root) and index.all_roots().is_empty(), "unregister")
	# E3: bounded backlog, global reset and idle behavior.
	for i in range(120):
		check(coordinator.advance(invalidate, invalidate_global, 1) == 0, "idle work")
	check(index.register_root(root), "E3 register")
	hits.clear()
	terrain.generation = 7
	for i in range(513):
		terrain.blocks.append(Vector3i.ZERO)
	var cycles := 0
	while coordinator.capture_generation() == 0 and cycles < 1600:
		check(coordinator.advance(invalidate, invalidate_global, 1) <= 1, "budget")
		cycles += 1
	check(hits.size() == 513 and coordinator.capture_generation() == 7, "multi batch")
	terrain.generation = 9
	terrain.global_dirty = true
	terrain.blocks.append(Vector3i.ZERO)
	check(coordinator.capture_generation() == 0, "reset pending")
	coordinator.advance(invalidate, invalidate_global, 1)
	check(globals == 2 and coordinator.capture_generation() == 9 and hits.size() == 513, "global supersedes regional")
	check(index.unregister_root(root), "E3 release")
	# E6: full index, selective invalidation and cooperative deadline.
	hits.clear()
	var memory_before := Performance.get_monitor(Performance.MEMORY_STATIC)
	for z in range(32):
		for x in range(32):
			for y in range(32):
				check(index.register_root(Vector3i(x,y,z)), "E6 register")
	check(not index.register_root(Vector3i(100,100,100)), "E6 cap")
	var memory_delta := Performance.get_monitor(Performance.MEMORY_STATIC) - memory_before
	var expected: Array = index.roots_for_block(Vector3i.ZERO)
	check(expected.size() == 4096, "E6 expected block")
	terrain.generation = 11
	terrain.blocks.append(Vector3i.ZERO)
	check(coordinator.advance(invalidate, invalidate_global, 256, 0) == 0, "E6 zero time")
	check(coordinator.capture_generation() == 0, "E6 pending")
	var max_us := 0
	var calls := 0
	while coordinator.capture_generation() == 0 and calls < 10000:
		var started := Time.get_ticks_usec()
		var ops: int = coordinator.advance(invalidate, invalidate_global)
		max_us = maxi(max_us, Time.get_ticks_usec() - started)
		check(ops <= 256, "E6 ops")
		calls += 1
	check(coordinator.capture_generation() == 11, "E6 recovery")
	check(hits.size() == expected.size(), "E6 count")
	var unique := {}
	for hit in hits:
		unique[hit] = true
	for item in expected:
		check(unique.has(item), "E6 selective")
	check(unique.size() == expected.size(), "E6 unique")
	print("GEO7_E6 roots=32768 hits=", hits.size(), " calls=", calls, " max_us=", max_us, " index_bytes_delta=", memory_delta)
	index.clear()
	check(index.all_roots().is_empty(), "E6 clear")
	terrain.generation = 12
	coordinator.advance(invalidate, invalidate_global)
	check(coordinator.capture_generation() == 0, "unaccounted generation")
	# E7: independent consumers isolate sticky identity faults.
	for mode in ["replacement", "missing", "reconfigure", "reset"]:
		var t := FakeTerrain.new()
		var f := preload("res://scripts/hydraulics/geometry_change_feed.gd").new()
		f.configure(t)
		f.poll()
		check(f.capture_generation() == 1, "E7 initial " + mode)
		match mode:
			"replacement":
				t.identity = 2
			"missing":
				t.identity = 0
			"reconfigure":
				f.configure(FakeTerrain.new())
			"reset":
				t.generation = 3
				t.global_dirty = true
				check(f.capture_generation() == 0, "E7 reset pending")
				var reset_batch: Dictionary = f.poll()
				check(reset_batch.get("global", false), "E7 reset global")
				check(f.acknowledge(3), "E7 reset ack")
				check(f.capture_generation() == 3, "E7 reset recovery")
				continue
		check(f.capture_generation() == 0, "E7 reject " + mode)
		t.identity = 1
		f.poll()
		check(f.capture_generation() == 0, "E7 sticky " + mode)
	print("GEO7_E7 identity/reset ", "FAIL" if failed else "PASS")
	print("GEO7_C5 ", "FAIL" if failed else "PASS")
	quit(1 if failed else 0)
