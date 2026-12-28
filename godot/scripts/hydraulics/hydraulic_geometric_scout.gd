extends RefCounted
# Massless, observational SDF descent. NOT a motion/collider certificate.
# Y is vertical; alternate X/Z coordinate descent, then refine the step.
# The native DOM must still discover and validate the receiving domain.
const TILE := 4
const MIN_STEP := 0.125
const CLEARANCE := 0.12
const MIN_DROP := 0.004
const MAX_TILES := 1024
const MAX_SAMPLES := 100000
const MAX_MOVES := 512
const MAX_RADIUS := 128.0
const MAX_FLOOR_DEPTH := 16.0
var _geo: RefCounted
var _revision: int
var _generation: int
var _start: Vector3
var _position: Vector3
var _bed := INF
var _step := 1.0
var _axis := 0
var _direction := 0
var _best: Dictionary={}
var _tiles: Dictionary={}
var _small_only: Dictionary={}
var _keys: Array=[]
var _verify := 0
var _path := PackedVector3Array()
var _phase := "IDLE"
var _failure := ""
var _result: Dictionary={}
var _moves := 0
var _samples := 0
var _captures := 0
var _peak_us := 0
var _started := 0

func begin(geo: RefCounted,start: Vector3,revision: int,generation: int) -> bool:
    if _phase!="IDLE" or not is_instance_valid(geo) or not start.is_finite() or generation<=0:
        return false
    _geo=geo
    _revision=revision
    _generation=generation
    _start=start
    _position=start
    _path.append(start)
    _started=Time.get_ticks_msec()
    _phase="START"
    return _live()

func _live() -> bool:
    return is_instance_valid(_geo) and _geo.revision==_revision and _geo._generation_matches(_generation)

func _exact(field: Dictionary,origin: Vector3i,size: Vector3i) -> bool:
    return _live() and field.get("available",false) and field.get("revision")==_revision and field.get("generation")==_generation and field.get("origin")==origin and field.get("size")==size and field.get("bytes",PackedByteArray()).size()==size.x*size.y*size.z*2

func _tile(cell: Vector3i) -> Dictionary:
    var origin:=Vector3i(floori(float(cell.x)/TILE)*TILE,floori(float(cell.y)/TILE)*TILE,floori(float(cell.z)/TILE)*TILE)
    var key:=Vector4i(origin.x,origin.y,origin.z,TILE+1)
    if _tiles.has(key):
        return _tiles[key]
    # Smaller capture at a streaming boundary; never synthesize missing SDF.
    var small_key:=Vector4i(cell.x,cell.y,cell.z,2)
    if _tiles.has(small_key):
        return _tiles[small_key]
    if _tiles.size()>=MAX_TILES:
        _failure="TILE_BUDGET"
        return {}
    var size:=Vector3i.ONE*(TILE+1)
    var field: Dictionary={}
    if not _small_only.has(key):
        field=_geo.capture_field(origin,size)
        _captures+=1
    if not _exact(field,origin,size):
        _small_only[key]=true
        origin=cell
        key=small_key
        size=Vector3i.ONE*2
        field=_geo.capture_field(origin,size)
        _captures+=1
    if not _exact(field,origin,size):
        _failure="SDF_UNAVAILABLE_OR_STALE"
        return {}
    _tiles[key]=field
    return field

func _sample(p: Vector3) -> float:
    if not _failure.is_empty():
        return NAN
    _samples+=1
    if _samples>MAX_SAMPLES:
        _failure="SAMPLE_BUDGET"
        return NAN
    if not _live() or not p.is_finite():
        _failure="STALE_OR_INVALID"
        return NAN
    if Vector2(p.x-_start.x,p.z-_start.z).length()>MAX_RADIUS:
        _failure="RADIUS_BUDGET"
        return NAN
    var cell:=Vector3i(p.floor())
    var f: Dictionary=_tile(cell)
    if f.is_empty():
        return NAN
    var local: Vector3i=cell-f.origin
    var size: Vector3i=f.size
    var bytes: PackedByteArray=f.bytes
    var frac:=p-Vector3(cell)
    var value:=0.0
    for z in 2:
        for x in 2:
            for y in 2:
                var index:=2*(((local.z+z)*size.x+local.x+x)*size.y+local.y+y)
                var raw:=float(maxi(-32767,bytes.decode_s16(index)))
                value+=raw*(frac.x if x==1 else 1.0-frac.x)*(frac.y if y==1 else 1.0-frac.y)*(frac.z if z==1 else 1.0-frac.z)
    return value

# First solid crossing BELOW the supported air point, not the bottom of a
# deeper cavern. At fixed XZ the trilinear SDF is linear per integer Y cell.
func _floor_at(p: Vector3) -> float:
    if not (_sample(p)>0.0):
        return INF
    var upper:=p.y
    var lower:=ceilf(upper)-1.0
    while p.y-lower<=MAX_FLOOR_DEPTH:
        var v:=_sample(Vector3(p.x,lower,p.z))
        if not is_finite(v):
            return INF
        if v<=0.0:
            for i in 8:
                var mid: float=(upper+lower)*0.5
                var m:=_sample(Vector3(p.x,mid,p.z))
                if not is_finite(m):
                    return INF
                if m>0.0:
                    upper=mid
                else:
                    lower=mid
            return upper # conservative air-side bracket
        upper=lower
        lower-=1.0
    _failure="NO_LOCAL_FLOOR"
    return INF

# Axis-aligned segment: check each integer boundary and endpoint. Between
# those points the trilinear interpolant is linear along the varying axis.
func _free_axis(a: Vector3,b: Vector3,axis: int) -> bool:
    if not (_sample(a)>0.0 and _sample(b)>0.0):
        return false
    var lo:=minf(a[axis],b[axis])
    var hi:=maxf(a[axis],b[axis])
    for i in range(floori(lo)+1,ceili(hi)):
        var p:=a
        p[axis]=float(i)
        if not (_sample(p)>0.0):
            return false
    return true

func _candidate(axis: int,sign: float) -> Dictionary:
    var p:=_position
    var bed:=_bed
    var points:=PackedVector3Array()
    var count:=ceili(_step/0.25)
    for i in count:
        var next:=p
        next[axis]+=sign*_step/float(count)
        if not _free_axis(p,next,axis):
            return {}
        var floor_y:=_floor_at(next)
        if not is_finite(floor_y) or floor_y>bed+MIN_DROP:
            return {}
        var down:=next
        down.y=minf(next.y,floor_y+CLEARANCE)
        if not _free_axis(next,down,1):
            return {}
        points.append(next)
        if not next.is_equal_approx(down):
            points.append(down)
        bed=floor_y
        p=down
    if _bed-bed<MIN_DROP:
        return {}
    return {"position":p,"bed":bed,"path":points,"axis":axis}

func _finish(status: String,reason: String) -> void:
    _phase="DONE"
    _result={"status":status,"reason":reason,"authorized":false,"certified":false,"physical_route":false,"minimum_proven":false,"revision":_revision,"generation":_generation,"trace":_path,"rest":_position,"bed_y":_bed,"moves":_moves,"samples":_samples,"tiles":_tiles.size(),"captures":_captures,"elapsed_ms":Time.get_ticks_msec()-_started,"peak_work_us":_peak_us}

func work(max_ops: int=4,budget_us: int=3000) -> Dictionary:
    if _phase=="DONE":
        return _result
    var started:=Time.get_ticks_usec()
    for i in maxi(1,max_ops):
        if not _live():
            _finish("INCONCLUSIVE","STALE")
            break
        if not _failure.is_empty():
            _finish("INCONCLUSIVE",_failure)
            break
        match _phase:
            "START":
                _bed=_floor_at(_position)
                if not is_finite(_bed):
                    _finish("INCONCLUSIVE",_failure if not _failure.is_empty() else "START_NOT_SUPPORTED")
                    break
                var down:=_position
                down.y=minf(down.y,_bed+CLEARANCE)
                if not _free_axis(_position,down,1):
                    _finish("INCONCLUSIVE","START_PATH")
                    break
                if not _position.is_equal_approx(down):
                    _path.append(down)
                _position=down
                _phase="SEARCH"
            "SEARCH":
                var axis:=_axis if _direction<2 else 2-_axis
                var candidate:=_candidate(axis,1.0 if _direction%2==0 else -1.0)
                if not candidate.is_empty() and (_best.is_empty() or float(candidate.bed)<float(_best.bed)):
                    _best=candidate
                _direction+=1
                if _direction==4:
                    _direction=0
                    if not _best.is_empty():
                        _position=_best.position
                        _bed=_best.bed
                        _path.append_array(_best.path)
                        _axis=2-int(_best.axis) # prefer the other horizontal axis next
                        _best={}
                        _moves+=1
                        if _moves>=MAX_MOVES:
                            _failure="MOVE_BUDGET"
                    elif _step>MIN_STEP:
                        _step*=0.5
                        _axis=2-_axis
                    elif _moves==0 or _start.y-_position.y<MIN_DROP:
                        _finish("INCONCLUSIVE","NO_OBSERVED_DESCENT")
                        break
                    else:
                        _keys=_tiles.keys()
                        _phase="VERIFY"
            "VERIFY":
                if _verify>=_keys.size():
                    _finish("OBSERVED_GEOMETRIC_DESCENT","LOCAL_MINIMUM_CANDIDATE")
                    break
                var cached: Dictionary=_tiles[_keys[_verify]]
                var origin: Vector3i=cached.origin
                var fresh: Dictionary=_geo.capture_field(origin,cached.size)
                _captures+=1
                if not _exact(fresh,origin,cached.size) or fresh.get("bytes")!=cached.bytes:
                    _finish("INCONCLUSIVE","SDF_REVALIDATION_CHANGED")
                    break
                _verify+=1
        if Time.get_ticks_usec()-started>=maxi(1,budget_us):
            break
    _peak_us=maxi(_peak_us,Time.get_ticks_usec()-started)
    if _phase=="DONE":
        _result.peak_work_us=_peak_us
        return _result
    return {"status":"PENDING","trace":_path,"rest":_position,"moves":_moves,"samples":_samples,"phase":_phase,"step_m":_step}
