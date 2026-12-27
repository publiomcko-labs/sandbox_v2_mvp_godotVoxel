extends RefCounted
# Local SDF witness, not a downstream route/receiver certificate. Keep the
# locked transverse cut. Search both sides of it independently, with bounded
# rays, and never discharge below the highest sampled bed on their paths.
const STEP:=0.25
const MAX_LENGTH:=6.0
const MAX_RISE:=0.125
const MIN_DROP:=0.025
const ANGLES:=[0.0,15.0,-15.0,30.0,-30.0,45.0,-45.0]
const MAX_STARTS:=7
var status:="IDLE"
var result: Dictionary={}
var _job: RefCounted
var _s: Dictionary
var _mouth: Dictionary
var _starts: Array[Dictionary]=[]
var _start_index:=0
var _side:=-1
var _directions: Array[Vector2]=[]
var _direction_index:=0
var _sample_index:=1
var _peak:=0.0
var _path:=PackedVector3Array()
var _sides: Dictionary={}
var _best_side: Dictionary={}
var _best: Dictionary={}
var _cache: Dictionary={}
var _samples:=0
var _unknown:=0
var _ridges:=0
var _rays:=0
var _limit:=0.0

func begin(job: RefCounted,section: Dictionary,mouth: Dictionary) -> bool:
    _job=job
    _s=section
    _mouth=mouth
    var anchor: Vector3=section.anchor
    var normal: Vector2=section.normal
    var center:=Vector2(anchor.x,anchor.z)
    var sill: float=section.sill_m
    _limit=minf(sill+MAX_RISE,float(section.level_m)-0.000001)
    if sill>=float(section.level_m):
        status="CLOSED"
        result={"status":status,"control_m":sill,"path":PackedVector3Array()}
        return true
    var all: Array[Dictionary]=[]
    for sign_dir in [-1,1]:
        var hs: PackedFloat64Array=section.left if sign_dir<0 else section.right
        for k in range(0 if sign_dir<0 else 1,hs.size()-1):
            var offset: float=sign_dir*k*float(section.step_m)
            var bed: float=hs[k]
            if bed<=_limit:
                all.append({"offset":offset,"bed":bed,"point":center+normal*offset})
    if all.is_empty():
        status="INCONCLUSIVE"
        result={"status":status,"reason":"NO_WET_START"}
        return false
    all.sort_custom(func(a: Dictionary,b: Dictionary)->bool:
        return a.bed<b.bed if absf(a.bed-b.bed)>0.0000001 else absf(a.offset)<absf(b.offset))
    # The calibrated centre has an independent saddle witness; the lowest
    # transverse sample is not necessarily aligned with its runoff axis.
    for c in all:
        if absf(c.offset)<0.0000001:
            _starts.append(c)
            break
    for c in all:
        if _starts.size()>=MAX_STARTS:
            break
        var distinct:=true
        for existing in _starts:
            if absf(float(c.offset)-float(existing.offset))<0.375:
                distinct=false
                break
        if distinct or (c==all[0] and not _starts.has(c)):
            _starts.append(c)
    status="PENDING"
    _begin_side()
    return true

func _begin_side() -> void:
    _directions.clear()
    _direction_index=0
    _best_side={}
    var start: Dictionary=_starts[_start_index]
    var f: Vector2=_s.forward
    var forward:=f*float(_side)
    var target: Vector3=_mouth.get("approach" if _side<0 else "downstream",Vector3.INF)
    if target.is_finite():
        var toward: Vector2=(Vector2(target.x,target.z)-Vector2(start.point)).normalized()
        if toward.dot(forward)>=0.707106:
            _directions.append(toward)
    for angle in ANGLES:
        var direction:=forward.rotated(deg_to_rad(angle))
        var duplicate:=false
        for prior in _directions:
            if prior.dot(direction)>0.9999:
                duplicate=true
                break
        if not duplicate:
            _directions.append(direction)
    _begin_ray()

func _begin_ray() -> void:
    _sample_index=1
    var start: Dictionary=_starts[_start_index]
    _peak=start.bed
    var point: Vector2=start.point
    _path=PackedVector3Array([Vector3(point.x,_peak,point.y)])

func _finish() -> void:
    status="OBSERVED" if not _best.is_empty() else "INCONCLUSIVE"
    result=_best.duplicate(true)
    result["status"]=status
    result["reason"]="OBSERVED_LOCAL_DESCENT" if status=="OBSERVED" else "NO_CONNECTED_SAMPLED_DESCENT"
    result["samples"]=_samples
    result["unknown"]=_unknown
    result["ridges"]=_ridges
    result["rays"]=_rays
    result["starts"]=_starts.size()

func _next_start() -> void:
    _start_index+=1
    if _start_index>=_starts.size():
        _finish()
        return
    _side=-1
    _sides={}
    _begin_side()

func _finish_ray(success: bool) -> void:
    _rays+=1
    if success:
        var candidate: Dictionary={"peak":_peak,"path":_path.duplicate()}
        if _best_side.is_empty() or _peak<float(_best_side.peak)-0.0000001:
            _best_side=candidate
    # If the path never rose above the start, its barrier cannot improve.
    if not _best_side.is_empty() and float(_best_side.peak)<=float(_starts[_start_index].bed)+0.0000001:
        _direction_index=_directions.size()
    else:
        _direction_index+=1
    if _direction_index<_directions.size():
        _begin_ray()
        return
    if _best_side.is_empty():
        _next_start()
        return
    _sides[_side]=_best_side.duplicate(true)
    if _side<0:
        _side=1
        _begin_side()
        return
    var up: PackedVector3Array=_sides[-1].path.duplicate()
    up.reverse()
    var outlet_index:=up.size()-1
    var down: PackedVector3Array=_sides[1].path
    up.append_array(down.slice(1))
    var control:=maxf(float(_sides[-1].peak),float(_sides[1].peak))
    if _best.is_empty() or control<float(_best.control_m)-0.0000001:
        _best={"control_m":control,"path":up,"outlet_index":outlet_index,"offset_m":_starts[_start_index].offset}
    if control<=float(_s.sill_m)+0.0000001:
        _finish()
    else:
        _next_start()

# Bound actual column sampling and wall time per frame (one column may
# perform SDF reads). Unknown columns break the current ray, never bridge.
func work(budget: int=24,time_us: int=2000) -> bool:
    if status!="PENDING":
        return true
    var deadline:=Time.get_ticks_usec()+maxi(1,time_us)
    for i in maxi(1,budget):
        if Time.get_ticks_usec()>=deadline:
            break
        if status!="PENDING":
            return true
        var start: Dictionary=_starts[_start_index]
        var distance:=float(_sample_index)*STEP
        var p: Vector2=Vector2(start.point)+_directions[_direction_index]*distance
        var bed: float
        if _cache.has(p):
            bed=_cache[p]
        else:
            bed=_job._height(p)
            _cache[p]=bed
            _samples+=1
        if not is_finite(bed):
            _unknown+=1
            _finish_ray(false)
            continue
        _peak=maxf(_peak,bed)
        if _peak>_limit:
            _ridges+=1
            _finish_ray(false)
            continue
        _path.append(Vector3(p.x,bed,p.y))
        # Real saddles can be shallow or long; search up to 6 m rather than
        # demanding a drop at exactly 1 m upstream and 2 m downstream.
        var minimum_length:=1.0 if _side<0 else 2.0
        if distance>=minimum_length and bed<=float(start.bed)-MIN_DROP:
            _finish_ray(true)
        elif distance>=MAX_LENGTH:
            _finish_ray(false)
        else:
            _sample_index+=1
    return status!="PENDING"
