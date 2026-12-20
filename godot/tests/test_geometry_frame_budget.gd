extends SceneTree
var failed := false
var calls: Array = []
func check(ok: bool, label: String) -> void:
	if not ok:
		failed = true
		push_error("GEO7_E8 FAIL " + label)
func worker(ops: int, us: int) -> int:
	calls.append(Vector2i(ops, us))
	return ops
func overrun(ops: int, _us: int) -> int:
	return ops + 1
func slow(_ops: int, us: int) -> int:
	OS.delay_usec(us + 100)
	return 1
func _initialize() -> void:
	var b := preload("res://scripts/hydraulics/geometry_frame_budget.gd").new()
	check(b.advance(worker, 256) == 0, "inactive")
	b.begin_frame()
	check(b.advance(worker, 256) == 256, "geometry first")
	check(b.advance(worker, 2048) == 2048, "second consumer")
	check(b.advance(worker, 4096) == 1792, "remaining cap")
	check(b.advance(worker, 1) == 0 and b.remaining_ops() == 0, "exhausted")
	check(calls.size() == 3, "no extra calls")
	b.end_frame()
	b.begin_frame()
	check(b.advance(overrun, 1) == -1, "invalid accounting")
	check(b.advance(worker, 1) == 0, "invalid accounting closes frame")
	b.end_frame()
	b.begin_frame()
	check(b.advance(slow, 1) == 1, "cooperative worker")
	check(b.remaining_us() == 0 and b.advance(worker, 1) == 0, "deadline")
	b.end_frame()
	check(b.remaining_ops() == 0 and b.remaining_us() == 0, "closed")
	print("GEO7_E8 ", "FAIL" if failed else "PASS")
	quit(1 if failed else 0)
