extends RefCounted
# Visual-lab nomination only. Flood a bounded sampled top surface of the
# same live SDF16 capture, using minimax elevation (not distance). A path
# must cross an interior higher point and descend into a different
# sublevel component. Edges of the survey never become outlets.
# The 3D DOM subsequently admits the actual FREE volume and joins its
# retained source chain to the nomination. No hydraulic/global certificate.
const MIN_DROP_TICKS := 4
const MAX_RADIUS := 15
const STEP_M := 0.5
const UNREACHED := 2147483647
var _geo: RefCounted
var _rest: Vector3
var _revision := -1
var _generation := 0
var _radius := 4
var _origin: Vector3i
var _size: Vector3i
var _field: Dictionary={}
var _bytes := PackedByteArray()
var _width := 0
var _heights := PackedFloat64Array()
var _ticks := PackedInt32Array()
var _distance := PackedInt32Array()
var _parent := PackedInt32Array()
var _buckets: Array=[]
var _bucket := 0
var _base := 0
var _start := -1
var _scan := 0
var _popped := 0
var _phase := "IDLE"
var _result: Dictionary={}

func begin(geo: RefCounted,rest: Vector3,revision: int,generation: int,radius: int) -> bool:
    if not is_instance_valid(geo) or not rest.is_finite() or generation<=0 or radius<4 or radius>MAX_RADIUS:
        return false
    _geo=geo
    _rest=rest
    _revision=revision
    _generation=generation
    _radius=radius
    _phase="CAPTURE"
    _result={}
    return true

func _live() -> bool:
    return is_instance_valid(_geo) and _geo.revision==_revision and _geo._generation_matches(_generation)

func _exact(field: Dictionary) -> bool:
    return _live() and field.get("available",false) and field.get("revision")==_revision and field.get("generation")==_generation and field.get("origin")==_origin and field.get("size")==_size

func current() -> bool:
    if not _live() or _field.is_empty():
        return false
    var fresh: Dictionary=_geo.capture_field(_origin,_size)
    return _exact(fresh) and fresh.get("bytes")==_bytes

func _finish(status: String,reason: String,extra: Dictionary={}) -> Dictionary:
    _phase="DONE"
    _result={"status":status,"reason":reason,"authorized":false,"certified":false,"minimum_proven":false,"revision":_revision,"generation":_generation,"radius":_radius,"grid_m":STEP_M}
    _result.merge(extra,true)
    return _result

func _retry(reason: String) -> Dictionary:
    if _radius==MAX_RADIUS:
        return _finish("INCONCLUSIVE",reason)
    _radius=mini(MAX_RADIUS,_radius+4)
    _phase="CAPTURE"
    return {"status":"PENDING","phase":"EXPAND","radius":_radius,"reason":reason,"operations":1}

func _capture() -> Dictionary:
    var root:=Vector3i(_rest.floor())
    # Capture up to the existing 32^3 snapshot envelope, never arbitrary
    # unbounded terrain reads. A buried rest or out-of-range surface fails.
    _origin=root-Vector3i(_radius,15,_radius)
    _size=Vector3i(_radius*2+2,32,_radius*2+2)
    _field=_geo.capture_field(_origin,_size)
    if not _exact(_field):
        return _finish("INCONCLUSIVE","SURVEY_CAPTURE_UNAVAILABLE")
    _bytes=_field.get("bytes",PackedByteArray())
    if _bytes.size()!=_size.x*_size.y*_size.z*2:
        return _finish("INCONCLUSIVE","SURVEY_CAPTURE_INVALID")
    _width=_radius*4+1
    var count:=_width*_width
    _heights.resize(count)
    _ticks.resize(count)
    _distance.resize(count)
    _distance.fill(UNREACHED)
    _parent.resize(count)
    _parent.fill(-1)
    _scan=0
    _popped=0
    _phase="SURFACE"
    return {"status":"PENDING","phase":_phase,"radius":_radius,"operations":1}

func _raw(x: int,y: int,z: int) -> float:
    return float(maxi(-32767,_bytes.decode_s16(2*((z*_size.x+x)*_size.y+y))))

# Native capture layout ZXY. On a half-meter sample column, trilinear
# interpolation reduces to bilinear XZ at each integer Y, then linear Y.
func _row(ix: int,iz: int,y: int) -> float:
    var x:=ix>>1
    var z:=iz>>1
    var tx:=float(ix&1)*0.5
    var tz:=float(iz&1)*0.5
    return lerpf(lerpf(_raw(x,y,z),_raw(x+1,y,z),tx),lerpf(_raw(x,y,z+1),_raw(x+1,y,z+1),tx),tz)

func _column(ix: int,iz: int) -> float:
    var upper:=_row(ix,iz,_size.y-1)
    if upper<=0.0:
        return NAN
    # Topmost visible terrain crossing. This intentionally cannot claim a
    # cavern/overhang as a surface depression.
    for y in range(_size.y-2,-1,-1):
        var lower:=_row(ix,iz,y)
        if lower<=0.0 and upper>0.0:
            return float(_origin.y+y)-lower/(upper-lower)
        upper=lower
    return NAN

func _point(id: int) -> Vector3:
    return Vector3(float(_origin.x)+float(id%_width)*STEP_M,_heights[id],float(_origin.z)+float(int(id/_width))*STEP_M)

func _edge(id: int) -> bool:
    var x:=id%_width
    var z:=int(id/_width)
    return x==0 or z==0 or x==_width-1 or z==_width-1

func _start_flood() -> Dictionary:
    var x:=clampi(roundi((_rest.x-float(_origin.x))/STEP_M),1,_width-2)
    var z:=clampi(roundi((_rest.z-float(_origin.z))/STEP_M),1,_width-2)
    _start=z*_width+x
    if absf(_heights[_start]-_rest.y)>0.75:
        return _finish("INCONCLUSIVE","REST_NOT_OBSERVED_TOP_SURFACE")
    _base=_origin.y*16
    _buckets=[]
    _buckets.resize(_size.y*16+1)
    for i in range(_buckets.size()):
        _buckets[i]=[]
    _distance[_start]=_ticks[_start]
    _bucket=_distance[_start]-_base
    _buckets[_bucket].append(_start)
    _phase="FLOOD"
    return {"status":"PENDING","phase":_phase,"radius":_radius,"operations":1}

func _nominate(target: int,cost: int) -> Dictionary:
    var ids:=PackedInt32Array()
    var at:=target
    while at>=0 and ids.size()<=_heights.size():
        ids.append(at)
        if at==_start:
            break
        at=_parent[at]
    if ids.is_empty() or ids[-1]!=_start:
        return _finish("INCONCLUSIVE","RIM_PATH_INVALID")
    ids.reverse()
    var peak:=-INF
    var crest_index:=-1
    var path:=PackedVector3Array()
    for i in range(ids.size()):
        var point:=_point(ids[i])
        path.append(point)
        if point.y>=peak:
            peak=point.y
            crest_index=i
    # Exclude seed, edge and a monotonic slope. The target must be lower
    # than the interior crest; a guaranteed global minimum is not implied.
    if crest_index<=0 or crest_index>=ids.size()-1 or _edge(ids[crest_index]) or peak-path[-1].y<0.20 or peak-path[0].y<0.10:
        return _finish("INCONCLUSIVE","NO_INTERIOR_RIDGE_DESCENT")
    # Keep the 3D volume at the exact grid tick immediately below the
    # sampled crest. At most one 1/16-m tick below, never above.
    var ceiling:=ceili(peak*16.0)-1
    if ceiling<=_ticks[_start] or cost!=ceili(peak*16.0):
        return _finish("INCONCLUSIVE","RIM_TOO_SHALLOW")
    var approach:=path[0]
    for i in range(crest_index-1,-1,-1):
        if path[i].y<float(ceiling)/16.0-0.0625:
            approach=path[i]
            break
    return _finish("RIM_CANDIDATE","INTERIOR_RISE_AND_DESCENT",{"crest":path[crest_index],"approach":approach,"downstream":path[-1],"path":path,"ceiling_ticks":ceiling,"crest_upper_ticks":cost,"source_surface":path[0]})

# Each column (<=32 rows) or queue pop has bounded cost; time slice
# applies at each iteration. Capture/revalidation is the existing GEO API.
func work(budget: int,time_us: int) -> Dictionary:
    if _phase=="DONE":
        return _result
    if not _live():
        return _finish("STALE","SURVEY_EPOCH_CHANGED")
    if budget<=0 or time_us<=0:
        return {"status":"PENDING","phase":_phase,"radius":_radius,"operations":0}
    if _phase=="CAPTURE":
        return _capture()
    var started:=Time.get_ticks_usec()
    var used:=0
    while used<budget and Time.get_ticks_usec()-started<time_us:
        if _phase=="SURFACE":
            if _scan==_heights.size():
                var next:=_start_flood()
                next["operations"]=used+1
                return next
            var h:=_column(_scan%_width,int(_scan/_width))
            if not is_finite(h):
                return _finish("INCONCLUSIVE","SURFACE_OUTSIDE_CAPTURE")
            _heights[_scan]=h
            _ticks[_scan]=ceili(h*16.0)
            _scan+=1
            used+=1
            continue
        while _bucket<_buckets.size() and _buckets[_bucket].is_empty():
            _bucket+=1
        if _bucket>=_buckets.size():
            var retry:=_retry("NO_INTERIOR_ESCAPE")
            retry["operations"]=maxi(1,used)
            return retry
        var id: int=_buckets[_bucket].pop_back()
        var cost:=_base+_bucket
        used+=1
        if _distance[id]!=cost:
            continue
        _popped+=1
        # Lower terrain already connected at the source level is still the
        # same basin. Only a higher interior saddle can nominate an outlet.
        if _edge(id):
            var retry:=_retry("BOUNDARY_REACHED_BEFORE_INTERIOR_ESCAPE")
            retry["operations"]=maxi(1,used)
            return retry
        if cost>_ticks[_start]+1 and _ticks[id]<=cost-MIN_DROP_TICKS:
            var result:=_nominate(id,cost)
            if result.get("status")=="RIM_CANDIDATE" and not current():
                return _finish("STALE","SURVEY_CAPTURE_CHANGED")
            result["operations"]=used
            return result
        for offset in [-1,1,-_width,_width]:
            var next_id:=id+int(offset)
            var next_cost:=maxi(cost,_ticks[next_id])
            if next_cost<_distance[next_id]:
                _distance[next_id]=next_cost
                _parent[next_id]=id
                _buckets[next_cost-_base].append(next_id)
    return {"status":"PENDING","phase":_phase,"radius":_radius,"columns":_scan,"popped":_popped,"operations":used}
