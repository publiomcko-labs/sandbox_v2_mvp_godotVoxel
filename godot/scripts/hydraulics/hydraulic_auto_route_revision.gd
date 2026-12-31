extends RefCounted
# Reobserve only the affected polyline spans and their interpolation halo.
# This is an observational route repair, not a channel-flow or collision certificate.
const LOCAL=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")
const STEP:=0.25
const CLEARANCE:=0.04
const MAX_CELLS:=2048
const MAX_POINTS:=4096
const MAX_SPAN_SAMPLES:=128
const EPS:=0.0001
var _geo: RefCounted
var _revision: int
var _generation: int
var _path: PackedVector3Array
var _dirty: Array[AABB]=[]
var _cap: float
var _bed_path: bool
var _control_limit: float
var _old_cut: int
var _new_cut:=-1
var _segment:=0
var _sub:=0
var _count:=1
var _hit:=false
var _tiles: Dictionary={}
var _out:=PackedVector3Array()
var _previous_bed:=NAN
var _previous_old:=NAN
var _samples:=0
var _reused:=0
var _repaired:=0
var _failure:=""
var result: Dictionary={}

func begin(geo: RefCounted,path: PackedVector3Array,dirty: Array[AABB],revision: int,generation: int,cap: float,bed_path: bool,cut: int=-1,control_limit: float=INF) -> bool:
    if path.size()<2 or dirty.is_empty() or not is_finite(cap) or not is_instance_valid(geo):
        return false
    for p in path:
        if not p.is_finite():
            return false
    _geo=geo
    _path=path
    _cap=cap
    _revision=revision
    _generation=generation
    _bed_path=bed_path
    _control_limit=control_limit
    _old_cut=cut
    for box in dirty:
        _dirty.append(AABB(box.position.floor(),box.end.ceil()-box.position.floor()).grow(1.001))
    return _live()

func _live() -> bool:
    return _geo.revision==_revision and _geo._generation_matches(_generation)

func _point_hit(p: Vector3) -> bool:
    for b in _dirty:
        if b.has_point(p):
            return true
    return false

func _segment_hit(a: Vector3,b: Vector3) -> bool:
    var box:=AABB(a.min(b),a.max(b)-a.min(b)).grow(EPS)
    for dirty in _dirty:
        if dirty.intersects(box):
            return true
    return false

# Use precisely the native affine/tetrahedral convention, not trilinear SDF.
func _sample(p: Vector3) -> float:
    if not _live() or not p.is_finite():
        _failure="STALE"
        return NAN
    var o:=Vector3i(p.floor())
    if not _tiles.has(o):
        if _tiles.size()>=MAX_CELLS:
            _failure="LOCAL_CELL_BUDGET"
            return NAN
        var f: Dictionary=_geo.capture_field(o,Vector3i(2,2,2))
        if not _live() or not f.get("available",false) or f.get("origin")!=o or f.get("size")!=Vector3i(2,2,2) or f.get("revision")!=_revision or f.get("generation")!=_generation or f.get("bytes",PackedByteArray()).size()!=16:
            _failure="LOCAL_SDF_UNAVAILABLE"
            return NAN
        var values:=PackedFloat64Array()
        for k in 8:
            values.append(float(maxi(-32767,f.bytes.decode_s16(k*2))))
        _tiles[o]=values
    return LOCAL.affine_sample(_tiles[o],p-Vector3(o))

# Vertical affine breakpoints: integers and both horizontal fractions.
# Only accept one solid-to-air crossing in the local band. Deep edits or
# overhangs are a new route discovery problem, not a guessed surface.
func _floor(p: Vector3) -> float:
    var lo:=floori(p.y-2.0)
    var hi:=ceili(p.y+2.0)
    var fx:=p.x-floorf(p.x)
    var fz:=p.z-floorf(p.z)
    var last_y:=float(lo)
    var last:=_sample(Vector3(p.x,last_y,p.z))
    if not is_finite(last) or last>0.0:
        return NAN
    var h:=NAN
    for n in range(lo,hi):
        for delta in [minf(fx,fz),maxf(fx,fz),1.0]:
            var y:=float(n)+float(delta)
            if y<=last_y+0.000001:
                continue
            var v:=_sample(Vector3(p.x,y,p.z))
            if not is_finite(v):
                return NAN
            if last<=0.0 and v>0.0:
                if is_finite(h):
                    return NAN
                h=lerpf(last_y,y,-last/(v-last))
            elif last>0.0 and v<=0.0:
                return NAN
            last_y=y
            last=v
    return h if last>0.0 else NAN

# Exact affine line checks at every integer coordinate AND every pairwise
# coordinate-difference integer (tetrahedron boundary). Between breakpoints
# the SDF is affine. This rejects an unobserved solid connector.
func _breaks(a: float,b: float,ts: Array[float]) -> void:
    if absf(b-a)<0.00000001:
        return
    for v in range(floori(minf(a,b))+1,ceili(maxf(a,b))):
        ts.append((float(v)-a)/(b-a))

func _free(a: Vector3,b: Vector3) -> bool:
    return _free_exact(a+Vector3.UP*CLEARANCE,b+Vector3.UP*CLEARANCE)

func _free_exact(x: Vector3,y: Vector3) -> bool:
    var ts: Array[float]=[0.0,1.0]
    for k in 3:
        _breaks(x[k],y[k],ts)
        for j in range(k+1,3):
            _breaks(x[k]-x[j],y[k]-y[j],ts)
    for t in ts:
        if not (_sample(x.lerp(y,t))>0.0):
            return false
    return true

func _finish(reason: String) -> bool:
    result={"status":"OBSERVED" if reason.is_empty() else "INCONCLUSIVE","reason":reason,"revision":_revision,"generation":_generation,"path":_out if reason.is_empty() else PackedVector3Array(),"outlet_index":_new_cut,"cells":_tiles.size(),"sampled_points":_samples,"reused_segments":_reused,"repaired_segments":_repaired,"authorized":false}
    return true

# One bounded span sample at a time; work never polls the rest of terrain.
func work(budget: int=12,time_us: int=2000) -> bool:
    if not result.is_empty():
        return true
    var start:=Time.get_ticks_usec()
    for op in maxi(1,budget):
        if not _live():
            return _finish("STALE")
        if _segment>=_path.size()-1:
            return _finish("")
        var a:=_path[_segment]
        var b:=_path[_segment+1]
        if _sub==0:
            _hit=_segment_hit(a,b)
            _count=maxi(1,ceili(maxf(0.0,a.distance_to(b)-EPS)/STEP)) if _hit else 1
            _previous_bed=NAN
            _previous_old=NAN
            if _count>MAX_SPAN_SAMPLES:
                return _finish("LOCAL_SPAN_BUDGET")
            if _hit:
                _repaired+=1
            else:
                _reused+=1
        var old:=a.lerp(b,float(_sub)/float(_count))
        var point:=old
        if _hit:
            _samples+=1
            if _samples>MAX_POINTS:
                return _finish("LOCAL_POINT_BUDGET")
            var bed:=_floor(old)
            if not is_finite(bed) or bed>=_cap-EPS or bed>_control_limit+EPS:
                return _finish(_failure if not _failure.is_empty() else "LOCAL_BED_OR_HEAD_BLOCKED")
            # A new uphill obstruction on a long route requires a fresh
            # destination search. A local mouth witness can have a crest.
            if not _bed_path and is_finite(_previous_bed) and bed-_previous_bed>maxf(0.025,old.y-_previous_old+0.025):
                return _finish("NEW_DOWNSTREAM_RISE")
            _previous_bed=bed
            _previous_old=old.y
            # Keep old untouched seam endpoints and the precise receiver
            # endpoint. The latter is checked against the current DOM.
            if _point_hit(old) and (_bed_path or _segment!=_path.size()-2 or _sub!=_count):
                point.y=bed
            if _sub>0 and not _free(_out[-1],point):
                return _finish(_failure if not _failure.is_empty() else "LOCAL_CONNECTOR_BLOCKED")
        if _sub==0 and not _out.is_empty():
            # Adjacent segments must actually meet, including after edits.
            if not _out[-1].is_equal_approx(point):
                return _finish("RETAINED_SEAM_CHANGED")
        else:
            _out.append(point)
        if _sub==0 and _segment==_old_cut:
            _new_cut=_out.size()-1
        if _sub==_count:
            if _segment+1==_old_cut:
                _new_cut=_out.size()-1
            _segment+=1
            _sub=0
        else:
            _sub+=1
        if Time.get_ticks_usec()-start>=maxi(1,time_us):
            break
    return false

# A stranded dose starts at its exact frozen AIR point, never a lifted
# bed sample or a snapped route. Validate every affine breakpoint of the
# observed descent, with the same bounded cell cache as retained repair.
func begin_exact_trace(g: RefCounted,path: PackedVector3Array,revision: int,generation: int) -> bool:
    if not is_instance_valid(g) or path.size()<2 or path.size()>MAX_POINTS or generation<=0:
        return false
    for i in path.size():
        if not path[i].is_finite():
            return false
        if i>0 and (path[i].y>path[i-1].y or path[i].distance_to(path[i-1])>16.001):
            return false
    if path[0].y-path[-1].y<0.004:
        return false
    _geo=g
    _path=path.duplicate()
    _revision=revision
    _generation=generation
    return _live()

func work_exact_trace(budget: int=8,time_us: int=2000) -> bool:
    if not result.is_empty():
        return true
    var started:=Time.get_ticks_usec()
    for op in maxi(1,budget):
        if not _live():
            return _finish("STALE")
        if _segment>=_path.size()-1:
            _out=_path.duplicate()
            _finish("")
            result.exact_trace=true
            return true
        if not _free_exact(_path[_segment],_path[_segment+1]):
            return _finish(_failure if not _failure.is_empty() else "EXACT_TRACE_BLOCKED")
        _segment+=1
        if Time.get_ticks_usec()-started>=maxi(1,time_us):
            break
    return false
