extends RefCounted
# Secondary *observational* rest candidate for a contact-constrained scout.
# The original low-energy 24/240-step tests remain independent. A transient
# speed spike no longer destroys the longer, fixed-position observation.
const DT:=1.0/120.0
const STEPS:=480
const HALF:=240
const RADIUS_M:=0.15
const SPEED_CEILING_MPS:=1.5
const LOW_MPS:=0.45
const MAX_STEP_M:=0.015
const MAX_GAP:=12
const DRIFT_M:=0.012
const VERTICAL_DRIFT_M:=0.008
const LOW_STEPS_PER_HALF:=24
var steps:=0
var anchor:=Vector3.ZERO
var last:=Vector3.ZERO
var sums: Array[Vector3]=[Vector3.ZERO,Vector3.ZERO]
var supports: Array[int]=[0,0]
var low: Array[int]=[0,0]
var high: Array[int]=[0,0]
var gap:=0
var radius:=0.0
var path:=0.0
var peak:=0.0
var minimum:=INF
var drift:=-1.0
var vertical_drift:=-1.0
var last_reject:="INITIAL"
var longest:=0
var rejections: Dictionary={}

func _reset(reason: String) -> void:
    steps=0
    sums.fill(Vector3.ZERO)
    supports.fill(0)
    low.fill(0)
    high.fill(0)
    gap=0
    radius=0.0
    path=0.0
    peak=0.0
    minimum=INF
    drift=-1.0
    vertical_drift=-1.0
    last_reject=reason
    rejections[reason]=int(rejections.get(reason,0))+1

func observe(from: Vector3,to: Vector3,velocity: Vector3,terrain_hit: bool,supported: bool,dt: float) -> bool:
    if not terrain_hit or not from.is_finite() or not to.is_finite() or not velocity.is_finite() or absf(dt-DT)>0.0000001:
        _reset("INVALID_SAMPLE")
        return false
    var speed:=velocity.length()
    var distance:=from.distance_to(to)
    if speed>SPEED_CEILING_MPS or distance>MAX_STEP_M:
        _reset("HIGH_ENERGY_OR_STEP")
        return false
    if steps==STEPS:
        _reset(last_reject)
    if steps==0:
        anchor=from
    elif last.distance_to(from)>0.0001:
        _reset("DISCONTINUITY")
        return false
    var r:=to.distance_to(anchor)
    if r>RADIUS_M:
        _reset("RADIUS_EXIT")
        return false
    gap=0 if supported else gap+1
    if gap>MAX_GAP:
        _reset("SUPPORT_GAP")
        return false
    var half:=0 if steps<HALF else 1
    last=to
    sums[half]+=to-anchor
    supports[half]+=int(supported)
    low[half]+=int(speed<=LOW_MPS)
    high[half]+=int(speed>LOW_MPS)
    radius=maxf(radius,r)
    path+=distance
    peak=maxf(peak,speed)
    minimum=minf(minimum,speed)
    steps+=1
    longest=maxi(longest,steps)
    if steps!=STEPS:
        return false
    # Actual recurrent support in each half, never just a stationary apex.
    if supports[0]<HALF/2 or supports[1]<HALF/2 or gap>3:
        last_reject="INSUFFICIENT_SUPPORT"
        return false
    # A sustained fast orbit or high velocity with no quiet phase is not
    # rest. Require both low and high phases in each independent half.
    if low[0]<LOW_STEPS_PER_HALF or low[1]<LOW_STEPS_PER_HALF or high[0]<2 or high[1]<2:
        last_reject="NO_RECURRENT_LOW_HIGH_PHASES"
        return false
    var delta: Vector3=(sums[1]-sums[0])/float(HALF)
    drift=delta.length()
    vertical_drift=absf(delta.y)
    if drift>DRIFT_M or vertical_drift>VERTICAL_DRIFT_M or drift>maxf(0.0005,0.20*path):
        last_reject="DIRECTIONAL_DRIFT"
        return false
    last_reject="NONE"
    return true

func diagnostics() -> Dictionary:
    return {"steps":steps,"required":STEPS,"longest":longest,"support":supports[0]+supports[1],"gap":gap,
        "radius_m":radius,"path_m":path,"peak_mps":peak,"min_mps":minimum if is_finite(minimum) else 0.0,
        "low_steps":low.duplicate(),"high_steps":high.duplicate(),"drift_m":drift,"vertical_drift_m":vertical_drift,
        "last_reject":last_reject,"rejections":rejections.duplicate()}
