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
