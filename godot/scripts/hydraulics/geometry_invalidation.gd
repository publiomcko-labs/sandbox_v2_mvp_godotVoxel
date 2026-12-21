extends RefCounted
# Main-thread coordinator. Consumers must not mutate the index during a batch.
const MAX_OPS := 256
const MAX_US := 2000
var _feed: RefCounted
var _index: RefCounted
var _batch: Dictionary = {}
var _roots: Array = []
var _cursor := 0
var _block_cursor := 0
var _fault := false
var _acknowledged_generation := 0
var _global_since_event := false
var _event_pending := false

func configure(feed: RefCounted, index: RefCounted) -> void:
	_feed = feed
	_index = index
	_batch = {}
	_roots = []
	_cursor = 0
	_block_cursor = 0
	_fault = false
	_acknowledged_generation = 0
	_global_since_event = false
	_event_pending = false

func advance(invalidate: Callable, invalidate_global: Callable, budget: int = MAX_OPS, time_budget_us: int = MAX_US) -> int:
	if _fault or _feed == null or _index == null or not invalidate.is_valid() or not invalidate_global.is_valid():
		return 0
	var remaining := clampi(budget, 0, MAX_OPS)
	var used := 0
	var deadline := Time.get_ticks_usec() + clampi(time_budget_us, 0, MAX_US)
	while remaining > 0 and Time.get_ticks_usec() < deadline:
		if _batch.is_empty():
			_batch = _feed.poll()
			if _batch.is_empty():
				break
			_block_cursor = 0
			_cursor = 0
			_roots = []
			remaining -= 1
			used += 1
			if _batch.global:
				if not invalidate_global.call():
					_fault = true
					break
				if not _feed.acknowledge(_batch.generation):
					_fault = true
					break
				_acknowledged_generation = int(_batch.generation)
				_global_since_event = true
				_event_pending = true
				_batch = {}
				continue
		elif _cursor < _roots.size():
			if not invalidate.call(_roots[_cursor]):
				_fault = true
				break
			_cursor += 1
			remaining -= 1
			used += 1
		elif _block_cursor < _batch.blocks.size():
			_roots = _index.roots_for_block(_batch.blocks[_block_cursor])
			_cursor = 0
			_block_cursor += 1
			remaining -= 1
			used += 1
		else:
			if not _feed.acknowledge(_batch.generation):
				_fault = true
				break
			_acknowledged_generation = int(_batch.generation)
			_event_pending = true
			_batch = {}
			_roots = []
			remaining -= 1
			used += 1
	return used

func capture_generation() -> int:
	if _fault or _feed == null or not _batch.is_empty():
		return 0
	return _feed.capture_generation()

# Consume only after all batches have been acknowledged and the gate is open.
# A local batch is NOT proof of availability-only change; consumers must
# revalidate original geometry. Global changes dominate coalesced events.
func take_acknowledged_event() -> Dictionary:
	if not _event_pending:
		return {}
	var generation := capture_generation()
	if generation == 0 or generation != _acknowledged_generation:
		return {}
	var event := {"generation": generation, "global": _global_since_event}
	_event_pending = false
	_global_since_event = false
	return event
