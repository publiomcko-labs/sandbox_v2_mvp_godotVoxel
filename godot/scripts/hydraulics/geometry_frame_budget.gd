extends RefCounted
const MAX_US := 2000
const MAX_OPS := 4096
# Reserve wall-clock margin for dispatch, cooperative worker tail and frame bookkeeping.
const DISPATCH_RESERVE_US := 200
var _deadline := 0
var _remaining := 0
var _active := false

func begin_frame(prior_us: int = 0, prior_ops: int = 0) -> void:
	_deadline = Time.get_ticks_usec() + maxi(0, MAX_US - prior_us)
	_remaining = maxi(0, MAX_OPS - prior_ops)
	_active = true

func remaining_us() -> int:
	return maxi(0, _deadline - Time.get_ticks_usec()) if _active else 0

func remaining_ops() -> int:
	return _remaining if _active else 0

func advance(worker: Callable, cap: int) -> int:
	var ops := mini(maxi(0, cap), remaining_ops())
	var us := maxi(0, remaining_us() - DISPATCH_RESERVE_US)
	if ops == 0 or us == 0 or not worker.is_valid():
		return 0
	var used: int = worker.call(ops, us)
	if used < 0 or used > ops:
		_remaining = 0
		_active = false
		return -1
	_remaining -= used
	return used

func end_frame() -> void:
	_active = false
