extends RefCounted
# Observational cross section of a nominated terrain mouth. Reads real SDF16
# at arbitrary XZ coordinates; banks are extended only when a higher level
# requires it. Never treats an unknown sample or exhausted budget as solid.
const RATING=preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const BACKWATER=preload("res://scripts/hydraulics/hydraulic_backwater_rating.gd")
const STEP:=0.125
const TILE:=4
const PAGE:=16
const MAX_TILES:=512
const MAX_SIDE:=4096
const MAX_PAGES:=16
const EPS:=0.00001
const MODEL:="ADAPTIVE_SDF16_LOCAL_SECTION"
var _geo: RefCounted
var _revision: int
var _generation: int
var _crest:=Vector3.INF
var _normal:=Vector2.ZERO
var _forward:=Vector2.ZERO
var _level:=0.0
var _left:=PackedFloat64Array()
var _right:=PackedFloat64Array()
var _tiles: Dictionary={}
var _status:="IDLE"
var _reason:=""
var _reads:=0
var _samples:=0
var _initial_reads:=0

func current() -> bool:
    return is_instance_valid(_geo) and _geo.revision==_revision and _geo._generation_matches(_generation)

func _fail(reason: String) -> bool:
    _status="INCONCLUSIVE"
    _reason=reason
    return false

func _exact(f: Dictionary,origin: Vector3i,size: Vector3i) -> bool:
    return current() and f.get("available",false) and f.get("origin") == origin and f.get("size") == size and f.get("revision") == _revision and f.get("generation") == _generation and f.get("bytes",PackedByteArray()).size()==2*size.x*size.y*size.z

func _field(origin: Vector3i,size: Vector3i) -> Dictionary:
    var key:=Vector4i(origin.x,origin.y,origin.z,size.x)
    if _tiles.has(key):
        return _tiles[key]
    if _tiles.size()>=MAX_TILES or not current():
        return {}
    _reads+=1
    var f: Dictionary=_geo.capture_field(origin,size)
    if not _exact(f,origin,size):
        return {}
    _tiles[key]=f
    return f

static func _raw(bytes: PackedByteArray,size: Vector3i,x: int,y: int,z: int) -> float:
    return float(maxi(-32767,bytes.decode_s16(2*((z*size.x+x)*size.y+y))))

func _column_page(p: Vector2,y0: int) -> PackedFloat64Array:
    var x:=floori(p.x)
    var z:=floori(p.y)
    var tx:=floori(float(x)/TILE)*TILE
    var tz:=floori(float(z)/TILE)*TILE
    var origin:=Vector3i(tx,y0,tz)
    var size:=Vector3i(TILE+1,PAGE+1,TILE+1)
    var f:=_field(origin,size)
    if f.is_empty():
        origin=Vector3i(x,y0,z)
        size=Vector3i(2,PAGE+1,2)
        f=_field(origin,size)
    if f.is_empty():
        return PackedFloat64Array()
    var bytes: PackedByteArray=f.bytes
    var ix:=x-origin.x
    var iz:=z-origin.z
    var fx:=p.x-float(x)
    var fz:=p.y-float(z)
    var rows:=PackedFloat64Array()
    for y in range(PAGE+1):
        rows.append(lerpf(lerpf(_raw(bytes,size,ix,y,iz),_raw(bytes,size,ix+1,y,iz),fx),lerpf(_raw(bytes,size,ix,y,iz+1),_raw(bytes,size,ix+1,y,iz+1),fx),fz))
    return rows

# Find a solid-to-air transition in the local band. Adjacent vertical pages
# share a row. Refuse a second transition/overhang in the observed band.
func _height(p: Vector2) -> float:
    _samples+=1
    var y0:=floori((_crest.y-4.0)/PAGE)*PAGE
    var rows:=_column_page(p,y0)
    if rows.is_empty():
        return NAN
    var pages:=1
    while rows[0]>0.0 and pages<MAX_PAGES:
        var lower:=_column_page(p,y0-PAGE)
        if lower.is_empty() or absf(lower[-1]-rows[0])>EPS:
            return NAN
        lower.resize(PAGE)
        lower.append_array(rows)
        rows=lower
        y0-=PAGE
        pages+=1
    while (rows[-1]<=0.0 or float(y0+rows.size()-1)<_level+1.0) and pages<MAX_PAGES:
        var upper:=_column_page(p,y0+rows.size()-1)
        if upper.is_empty() or absf(upper[0]-rows[-1])>EPS:
            return NAN
        rows.append_array(upper.slice(1))
        pages+=1
    if rows[0]>0.0 or rows[-1]<=0.0 or float(y0+rows.size()-1)<_level+1.0:
        return NAN
    var h:=NAN
    for i in range(rows.size()-1):
        if rows[i]<=0.0 and rows[i+1]>0.0:
            if is_finite(h):
                return NAN
            h=float(y0+i)-rows[i]/(rows[i+1]-rows[i])
        elif rows[i]>0.0 and rows[i+1]<=0.0:
            return NAN
    return h

func begin(geo: RefCounted,mouth: Dictionary,revision: int,generation: int) -> bool:
    _geo=geo
    _revision=revision
    _generation=generation
    _left.clear()
    _right.clear()
    _tiles.clear()
    _reads=0
    _samples=0
    _status="IDLE"
    _reason=""
    _crest=mouth.get("position",Vector3.INF)
    var approach: Vector3=mouth.get("approach",Vector3.INF)
    var downstream: Vector3=mouth.get("downstream",Vector3.INF)
    var launch: Vector3=mouth.get("launch_direction",Vector3.ZERO)
    if not current() or mouth.get("status")!="OBSERVED_LOCAL_RIM" or mouth.get("revision")!=revision or mouth.get("generation")!=generation or mouth.get("authorized",true) or mouth.get("certified",true) or not _crest.is_finite() or not approach.is_finite() or not downstream.is_finite() or not launch.is_finite():
        return _fail("STALE_OR_INVALID_MOUTH")
    # Chord between actual approach and downstream witness; can be diagonal.
    # Retain its actual orientation, never snap to X or Z.
    _forward=Vector2(downstream.x-approach.x,downstream.z-approach.z).normalized()
    var local:=Vector2(launch.x,launch.z)
    if _forward.length_squared()<0.9 or local.length_squared()<EPS or _forward.dot(local)<=EPS or _forward.dot(Vector2(_crest.x-approach.x,_crest.z-approach.z))<=EPS:
        return _fail("AMBIGUOUS_DIRECTION")
    _normal=Vector2(-_forward.y,_forward.x)
    _level=_crest.y
    var h:=_height(Vector2(_crest.x,_crest.z))
    if not is_finite(h) or absf(h-_crest.y)>0.0002:
        return _fail("CREST_UNKNOWN_OR_CHANGED")
    _left.append(h)
    _right.append(h)
    _status="PENDING"
    return true

func request(level: float) -> bool:
    if not current() or not is_finite(level) or _left.is_empty() or _right.is_empty() or level<_crest.y:
        return _fail("STALE_OR_INVALID_LEVEL")
    # Revalidate all previously sampled columns if the vertical envelope
    # extends beyond the prior observed page; do not reuse a shallow height
    # certificate at a higher unobserved ceiling (possible overhead solid).
    var extend_vertical:=level>_level and ceili((level+1.0)/PAGE)>ceili((_level+1.0)/PAGE)
    _level=level
    if extend_vertical:
        var h:=_height(Vector2(_crest.x,_crest.z))
        if not is_finite(h) or absf(h-_crest.y)>0.0002:
            return _fail("CREST_VERTICAL_ENVELOPE_UNKNOWN")
        _left=PackedFloat64Array([h])
        _right=PackedFloat64Array([h])
    _status="PENDING"
    _reason=""
    _initial_reads=_reads
    return true

func work(budget: int=24,time_us: int=2000) -> bool:
    if not current():
        _fail("STALE_EPOCH")
        return true
    if _status!="PENDING":
        return true
    var deadline:=Time.get_ticks_usec()+maxi(1,time_us)
    for i in range(maxi(1,budget)):
        if Time.get_ticks_usec()>=deadline:
            break
        # At head zero retain one sample on each side for the section view.
        var left_done:=_left.size()>1 and _left[-1]>=_level
        var right_done:=_right.size()>1 and _right[-1]>=_level
        if left_done and right_done:
            _status="OBSERVED_ADAPTIVE_SECTION"
            return true
        var side: int=-1 if not left_done else 1
        var hs: PackedFloat64Array=_left if side<0 else _right
        if hs.size()>=MAX_SIDE or _tiles.size()>=MAX_TILES:
            _fail("SECTION_RESOURCE_LIMIT")
            return true
        var p:=Vector2(_crest.x,_crest.z)+_normal*(float(hs.size())*STEP*side)
        var h:=_height(p)
        if not current() or not is_finite(h):
            _fail("UNKNOWN_OR_NON_MONOTONE_COLUMN")
            return true
        hs.append(h)
        if side<0:
            _left=hs
        else:
            _right=hs
    return false

func result() -> Dictionary:
    if not current():
        _fail("STALE_EPOCH")
    var points:=PackedVector3Array()
    if _status=="OBSERVED_ADAPTIVE_SECTION":
        for i in range(_left.size()-1,0,-1):
            points.append(_crest+Vector3(-_normal.x*i*STEP,_left[i]-_crest.y,-_normal.y*i*STEP))
        for i in range(_right.size()):
            points.append(_crest+Vector3(_normal.x*i*STEP,_right[i]-_crest.y,_normal.y*i*STEP))
    return {"status":_status,"reason":_reason,"model":MODEL,"revision":_revision,"generation":_generation,"crest":_crest,"normal":_normal,"forward":_forward,"covered_level_m":_level,"step_m":STEP,"left":_left,"right":_right,"points":points,"samples":_samples,"reads":_reads,"new_reads":_reads-_initial_reads,"tiles":_tiles.size(),"authorized":false,"certified":false}

# Integral over the connected wet interval only; retain the actual signed
# bed rather than substituting the nominated height for irregular samples.
func evaluate(level: float,tail: float) -> Dictionary:
    if not current() or _status!="OBSERVED_ADAPTIVE_SECTION" or not is_finite(level) or not is_finite(tail) or maxf(level,tail)>_level+EPS:
        return {"status":"INCONCLUSIVE","reason":"OUTSIDE_OBSERVED_SECTION_OR_EPOCH"}
    var high:=maxf(level,tail)
    var low:=minf(level,tail)
    var a:=RATING._side_integrals(_left,high,STEP)
    var b:=RATING._side_integrals(_right,high,STEP)
    var ideal:=1000.0*sqrt(9.81)*pow(2.0/3.0,1.5)*(a[2]+b[2])
    var q:=1000.0*(BACKWATER._side(_left,high,low,9.81,STEP)+BACKWATER._side(_right,high,low,9.81,STEP))
    var lower:=false
    # A lower transverse sample suggests this nominated rim may not be the
    # hydraulic control. Keep geometric observation; flag all rates estimated.
    for hs in [_left,_right]:
        for h: float in hs:
            if h>=high:
                break
            if h<_crest.y-0.001:
                lower=true
    if not is_finite(q) or q>ideal+0.0001 or q<0.0:
        return {"status":"INCONCLUSIVE","reason":"NUMERIC_RANGE"}
    return {"status":"OBSERVED_LOCAL_ESTIMATE","width_m":a[0]+b[0],"area_m2":a[1]+b[1],"free_lps":ideal,"q_lps":signf(level-tail)*minf(q,ideal),"lower_transverse":lower,"head_m":level-_crest.y,"hypothetical":true,"authorized":false}
