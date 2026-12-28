extends RefCounted
# Visual-lab only: dispatch more fixed-DT steps when rendering has spare
# wall time. CPU integration, gravity and native proof limits are unchanged.
const MAX_DISPATCHES:=48
const MIN_US:=3000
const MAX_US:=24000
const TARGET_FRAME_US:=33333
const SAFETY_US:=3000

static func adapt(previous_us: int,frame_us: int,scout_us: int) -> int:
    if frame_us<=0:
        return clampi(previous_us,MIN_US,MAX_US)
    var other:=maxi(0,frame_us-maxi(0,scout_us))
    var target:=clampi(TARGET_FRAME_US-SAFETY_US-other,MIN_US,MAX_US)
    # Back off immediately on costly frames, recover gradually. A single
    # dispatch may exceed a cooperative budget; never interrupt its proof.
    if frame_us>TARGET_FRAME_US:
        return clampi(mini(target,roundi(previous_us*0.75)),MIN_US,MAX_US)
    return clampi(mini(target,previous_us+1500),MIN_US,MAX_US)

# Opt-in AUTO throughput mode. More sequential guarded 120 Hz
# microsteps per rendered frame, rather than a larger integration dt.
# Preserve the former responsive turbo policy for comparison.
const BATCH_MAX_DISPATCHES:=96
const BATCH_INITIAL_US:=36000
const BATCH_MIN_US:=12000
const BATCH_MAX_US:=56000
const BATCH_TARGET_FRAME_US:=66667
const BATCH_OVERLOAD_FRAME_US:=110000
const BATCH_RESERVE_US:=4000
const AUTO_STALL_MS:=90000
const AUTO_WALL_MAX_MS:=900000

static func adapt_batch(previous_us: int,frame_us: int,scout_us: int) -> int:
    if frame_us<=0:
        return clampi(previous_us,BATCH_MIN_US,BATCH_MAX_US)
    var other:=maxi(0,frame_us-maxi(0,scout_us))
    var target:=clampi(BATCH_TARGET_FRAME_US-BATCH_RESERVE_US-other,BATCH_MIN_US,BATCH_MAX_US)
    if frame_us>BATCH_OVERLOAD_FRAME_US:
        return clampi(mini(target,roundi(previous_us*0.60)),BATCH_MIN_US,BATCH_MAX_US)
    return clampi(mini(target,previous_us+4000),BATCH_MIN_US,BATCH_MAX_US)

static func batch_allows(dispatches: int,charged_us: int,charged_ops: int,reserve: int,wall_us: int,budget_us: int) -> bool:
    var budget:=clampi(budget_us,BATCH_MIN_US,BATCH_MAX_US)
    return dispatches<BATCH_MAX_DISPATCHES and charged_us<budget and wall_us<budget and charged_ops+maxi(1,reserve)<=BATCH_MAX_DISPATCHES*4096

# Only completed physical steps or real phase transitions renew the
# inactivity timer. Polling/attempted dispatches alone never renew it.
# An overall bounded wall lifetime and the original step/distance caps
# remain. Clock arguments also make this contract deterministically testable.
static func watchdog(state: Dictionary,now_ms: int,steps: int,phase: String) -> String:
    if state.is_empty():
        state.merge({"started_ms":now_ms,"last_progress_ms":now_ms,"steps":steps,"phase":phase})
    if now_ms-int(state.started_ms)>=AUTO_WALL_MAX_MS:
        return "AUTO_SCOUT_WALL_LIMIT"
    if steps>int(state.steps) or phase!=str(state.phase):
        state.steps=steps
        state.phase=phase
        state.last_progress_ms=now_ms
    if now_ms-int(state.last_progress_ms)>=AUTO_STALL_MS:
        return "AUTO_SCOUT_NO_PROGRESS"
    return ""

# Specific to a single unchanged collider request/receipt. This is not
# a physical rest test and cannot produce a route or water authority.
const AUTO_COLLIDER_WAIT_MS:=20000

static func collider_wait(state: Dictionary,now_ms: int,steps: int,pending: Dictionary) -> bool:
    if pending.get("stage") not in ["COLLIDER_REQUEST_NOT_ADMITTED","COLLIDER_RECEIPT_PENDING"]:
        state.clear()
        return false
    if state.is_empty() or state.get("steps")!=steps or state.get("pending")!=pending:
        state.clear()
        state.merge({"steps":steps,"pending":pending.duplicate(true),"since_ms":now_ms})
    return now_ms-int(state.since_ms)>=AUTO_COLLIDER_WAIT_MS
