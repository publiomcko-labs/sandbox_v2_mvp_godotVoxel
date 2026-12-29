extends RefCounted
# Three bounded, adjacent control volumes. No Scout flight delay interpreted
# as a hydraulic pressure signal. Exchange crosses a shared measured plane,
# in the same atomic step, conserving integer millilitres.
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const RATING := preload("res://scripts/hydraulics/hydraulic_backwater_rating.gd")
const DT:=0.1
const MAX_ML:=1000000000000
var _profiles: Array[Dictionary]=[]
var _sections: Array[Dictionary]=[]
var _stocks:=PackedInt64Array()
var _crest_stocks:=PackedInt64Array()
var _revision: int
var _generation: int
var _crest: float
var _input:=0
var _tick:=0
var _last: Dictionary={}

static func volume_at(p: Dictionary,h: float) -> int:
    var curve: PackedInt64Array=p.capacity_samples_ml
    var x:=STORAGE.sample_coordinate(p,h)
    if x<=0.0:
        return 0
    if x>=float(curve.size()-1):
        return curve[-1]
    var n:=floori(x)
    return roundi(lerpf(float(curve[n]),float(curve[n+1]),x-float(n)))

static func level_at(p: Dictionary,ml: int) -> float:
    var curve: PackedInt64Array=p.capacity_samples_ml
    if ml<=0:
        return float(p.floor_ticks)/16.0
    if ml>=curve[-1]:
        return STORAGE.cap_m(p)
    var lo:=0
    var hi:=curve.size()-1
    while hi-lo>1:
        var mid: int=(lo+hi)>>1
        if curve[mid]<=ml:
            lo=mid
        else:
            hi=mid
    return lerpf(STORAGE.sample_height(p,lo),STORAGE.sample_height(p,hi),float(ml-curve[lo])/float(curve[hi]-curve[lo]))

func begin(profiles: Array[Dictionary],sections: Array[Dictionary],initial: PackedInt64Array,revision: int,generation: int) -> bool:
    if not _profiles.is_empty() or profiles.size()!=3 or sections.size()!=2 or initial.size()!=3 or revision<0 or generation<=0:
        return false
    var crest: Vector3=sections[0].get("crest",Vector3.INF)
    if not crest.is_finite() or not is_finite(float(sections[1].get("crest",Vector3.INF).y)) or absf(crest.y-float(sections[1].crest.y))>0.00001:
        return false
    var levels:=PackedInt64Array()
    var initial_total:=0
    for i in range(3):
        var p: Dictionary=profiles[i]
        var curve: PackedInt64Array=p.get("capacity_samples_ml",PackedInt64Array())
        if not STORAGE.valid_cap(p) or STORAGE.cap_m(p)!=float(p.get("ceiling_ticks",0))/16.0 or p.get("status")!="OBSERVED_PROFILE" or not p.get("partitioned_control",false) or p.get("authorized",true) or p.get("certified",true) or p.get("revision")!=revision or p.get("generation")!=generation or curve.size()<2 or curve.size()>513 or curve[0]!=0 or curve[-1]<=0 or curve[-1]>MAX_ML/3.0 or p.get("ceiling_ticks",-1)!=int(p.get("floor_ticks",0))+curve.size()-1 or p.get("capacity_ml")!=curve[-1] or initial[i]<0 or initial[i]>curve[-1] or float(p.floor_ticks)/16.0>=crest.y or float(p.ceiling_ticks)/16.0!=crest.y+0.5:
            return false
        for j in range(1,curve.size()):
            if curve[j]<curve[j-1]:
                return false
        levels.append(volume_at(p,crest.y))
        initial_total+=initial[i]
    for section in sections:
        if RATING.evaluate(section,crest.y+0.5,crest.y,revision,generation).get("status")!="OBSERVED_LOCAL_EXCHANGE":
            return false
    _profiles=profiles.duplicate(true)
    _sections=sections.duplicate(true)
    _stocks=initial.duplicate()
    _crest_stocks=levels
    _revision=revision
    _generation=generation
    _crest=crest.y
    _input=initial_total
    return true

func _levels(stocks: PackedInt64Array) -> PackedFloat64Array:
    var levels:=PackedFloat64Array()
    for i in range(3):
        levels.append(level_at(_profiles[i],stocks[i]))
    return levels

func _trial(staged: PackedInt64Array,moved: PackedInt64Array) -> PackedInt64Array:
    var candidate:=staged.duplicate()
    for j in range(2):
        candidate[0]-=moved[j]
        candidate[j+1]+=moved[j]
    for i in range(3):
        if candidate[i]<0 or candidate[i]>int(_profiles[i].capacity_ml):
            return PackedInt64Array()
        if candidate[i]<staged[i] and candidate[i]<_crest_stocks[i]:
            return PackedInt64Array()
    var h:=_levels(candidate)
    for j in range(2):
        if float(moved[j])*(h[0]-h[j+1])< -0.000000001:
            return PackedInt64Array() # no discrete overshoot of equal head
    return candidate

func step(dose_ml: int,revision: int,generation: int,destination: int=0) -> bool:
    if _profiles.size()!=3 or revision!=_revision or generation!=_generation or destination<0 or destination>2 or dose_ml<0 or dose_ml>MAX_ML-_input or dose_ml>int(_profiles[destination].capacity_ml)-_stocks[destination]:
        return false
    var staged:=_stocks.duplicate()
    staged[destination]+=dose_ml
    var h:=_levels(staged)
    var desired:=PackedInt64Array()
    var free:=PackedFloat64Array()
    var regimes:=PackedStringArray()
    var raw:=PackedFloat64Array()
    for j in range(2):
        var r:=RATING.evaluate(_sections[j],h[0],h[j+1],revision,generation)
        if r.get("status")!="OBSERVED_LOCAL_EXCHANGE":
            return false
        var q:=float(r.q_lps)
        raw.append(q)
        desired.append(int(q*DT*1000.0))
        free.append(float(r.free_lps))
        regimes.append(str(r.regime))
    # Both mouths are assessed on pre-exchange heads. Shrink the simultaneous
    # flux only if capacity, donor crest or head ordering would be violated.
    var moved:=desired.duplicate()
    var after:=_trial(staged,moved)
    for i in range(64):
        if not after.is_empty():
            break
        for j in range(2):
            moved[j]=int(float(moved[j])*0.5)
        after=_trial(staged,moved)
    if after.is_empty() or after[0]+after[1]+after[2]!=_input+dose_ml:
        return false
    _stocks=after
    _input+=dose_ml
    _tick+=1
    _last={"before_levels":h,"moved_ml":moved,"raw_lps":raw,"free_lps":free,"regimes":regimes,"limited":moved!=desired,"q_lps":PackedFloat64Array([float(moved[0])/(DT*1000.0),float(moved[1])/(DT*1000.0)])}
    return true

func state() -> Dictionary:
    return {"stock_ml":_stocks.duplicate(),"levels":_levels(_stocks),"input_ml":_input,"tick":_tick,"last":_last.duplicate(true),"conserved":_stocks[0]+_stocks[1]+_stocks[2]==_input,"authorized":false,"certified":false,"transit_ml":0,"pending_ml":0}
