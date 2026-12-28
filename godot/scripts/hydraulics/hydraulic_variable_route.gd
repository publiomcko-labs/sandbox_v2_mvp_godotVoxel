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
# Only used after a native cut rejects the preferred route. Alternatives
# are independently sampled on the same locked section and epoch.
var _collect_all:=false
var _ray_first: Dictionary={}
var _ray_last: Dictionary={}
var _side_routes: Array[Dictionary]=[]
var _alternatives_up: Array[Dictionary]=[]
var _alternatives: Array[Dictionary]=[]

func begin(job: RefCounted,section: Dictionary,mouth: Dictionary,collect_all: bool=false) -> bool:
    _collect_all=collect_all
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
    _side_routes.clear()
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
    _ray_first={}
    _ray_last={}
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
    if _collect_all:
        result["alternatives"]=_alternatives

func _next_start() -> void:
    _start_index+=1
    if _start_index>=_starts.size():
        _finish()
        return
    _side=-1
    _sides={}
    _begin_side()

func _joined(upstream: Dictionary,downstream: Dictionary) -> Dictionary:
    var up: PackedVector3Array=upstream.path.duplicate()
    up.reverse()
    var outlet_index:=up.size()-1
    var down: PackedVector3Array=downstream.path
    up.append_array(down.slice(1))
    return {"control_m":maxf(float(upstream.peak),float(downstream.peak)),"path":up,"outlet_index":outlet_index,"offset_m":_starts[_start_index].offset}

func _finish_ray(success: bool) -> void:
    _rays+=1
    var candidate: Dictionary={}
    if _collect_all:
        # Never extend across a ridge or unknown column. Retain the first
        # valid descent AND the longest actually observed descending end.
        candidate=_ray_first
        if not candidate.is_empty():
            _side_routes.append(candidate)
            if _ray_last!=candidate:
                _side_routes.append(_ray_last)
    elif success:
        candidate={"peak":_peak,"path":_path.duplicate()}
    if not candidate.is_empty() and (_best_side.is_empty() or float(candidate.peak)<float(_best_side.peak)-0.0000001):
        _best_side=candidate
    # Preserve the fast original nomination policy except on recovery.
    if not _collect_all and not _best_side.is_empty() and float(_best_side.peak)<=float(_starts[_start_index].bed)+0.0000001:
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
        if _collect_all:
            _alternatives_up.assign(_side_routes)
        _side=1
        _begin_side()
        return
    var joined:=_joined(_sides[-1],_sides[1])
    if _best.is_empty() or float(joined.control_m)<float(_best.control_m)-0.0000001:
        _best=joined
    if _collect_all:
        # A cut crossing is on one side of the locked mouth; pair each
        # observed side with the lowest-barrier opposite side. No Cartesian
        # explosion and no interpolation between different start samples.
        for up in _alternatives_up:
            _alternatives.append(_joined(up,_sides[1]))
        for down in _side_routes:
            _alternatives.append(_joined(_sides[-1],down))
    if not _collect_all and float(joined.control_m)<=float(_s.sill_m)+0.0000001:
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
            if not _collect_all:
                _finish_ray(true)
                continue
            var receipt: Dictionary={"peak":_peak,"path":_path.duplicate()}
            if _ray_first.is_empty():
                _ray_first=receipt
            _ray_last=receipt
        if distance>=MAX_LENGTH:
            _finish_ray(false)
        else:
            _sample_index+=1
    return status!="PENDING"
