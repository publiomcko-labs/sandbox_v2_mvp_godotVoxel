extends "res://scripts/hydraulics/hydraulic_adaptive_mouth.gd"
# Fixed horizontal section identity, mutable measured bed. This is a local
# free-outfall boundary experiment, not a current native reservoir profile.
# The previous 17-row pages could require unrelated deep or unloaded
# terrain. Measure the near-sill band with four-metre slabs; use exact
# individual cell-height captures only if a larger capture is unavailable.
const LOCAL_PAGE:=4
const LOCAL_MAX_PAGES:=64
const LOCAL_MAX_SIDE:=256
# Initial localization is bounded to the nominated mouth only. A chord
# through two path witnesses is not necessarily the flow axis at a saddle.
# Search a few nearby centres and rotations BEFORE locking the cut.
const CALIBRATION_OFFSETS:=3 # 0.5 m lattice, radius 1.5 m
const CALIBRATION_ANGLES:=[0.0,15.0,-15.0,30.0,-30.0,45.0,-45.0,60.0,-60.0,75.0,-75.0]
const CALIBRATION_RADII:=[0.5,1.0,2.0,3.0,4.0]
const CALIBRATION_RISE:=0.025
const CALIBRATION_DROP:=0.025
const CALIBRATION_ELEVATION:=0.125
const CALIBRATION_RIM_TOL:=0.0625
var _nomination:=Vector3.INF
var _approach:=Vector2.INF
var _downstream:=Vector2.INF
var _nominal_forward:=Vector2.ZERO
var _anchor_locked:=false
var _calibration_centers: Array[Vector2]=[]
var _calibration_center:=0
var _calibration_angle:=0
var _calibration_trials:=0
var _calibration_unknown:=0
var _calibration_heights: Dictionary={}
var _calibration_best: Dictionary={}
var _calibration_receipt: Dictionary={}
var _column_reason: String=""
var _column_failure:=Vector2.INF
var _capture_failure:=Vector3i.ZERO
var _capture_size:=Vector3i.ZERO
var _extent_left:=1
var _extent_right:=1
var _intervals:=0
var _minimum:=INF

# Rendering only: never extrude a vertical side from the fixed cap.
# The caller may instead supply a fresh native section at the same H.
static func flat_preview(top: PackedVector3Array,level: float) -> PackedVector3Array:
    if not is_finite(level) or top.size()%3!=0:
        return PackedVector3Array()
    var vertices:=top.duplicate()
    for i in range(vertices.size()):
        if not vertices[i].is_finite():
            return PackedVector3Array()
        vertices[i].y=level
    return vertices

func open_anchor(geo: RefCounted,mouth: Dictionary,revision: int,generation: int,refine: bool=false) -> bool:
    # The original mouth witness defines identity/orientation, not a new
    # current rim certificate. Re-read its bed even after accepted edits.
    _geo=geo
    _revision=revision
    _generation=generation
    _crest=mouth.get("position",Vector3.INF)
    var a: Vector3=mouth.get("approach",Vector3.INF)
    var b: Vector3=mouth.get("downstream",Vector3.INF)
    if not current() or mouth.get("status")!="OBSERVED_LOCAL_RIM" or mouth.get("authorized",true) or mouth.get("certified",true) or not _crest.is_finite() or not a.is_finite() or not b.is_finite():
        return _fail("INVALID_ANCHOR")
    _forward=Vector2(b.x-a.x,b.z-a.z).normalized()
    if _forward.length_squared()<0.9 or _forward.dot(Vector2(_crest.x-a.x,_crest.z-a.z))<=EPS:
        return _fail("AMBIGUOUS_ANCHOR")
    _normal=Vector2(-_forward.y,_forward.x)
    _nomination=_crest
    _approach=Vector2(a.x,a.z)
    _downstream=Vector2(b.x,b.z)
    _nominal_forward=_forward
    _anchor_locked=not refine
    _calibration_receipt={}
    return true

# Receipt is legal even if a user explicitly edits an unmeasured candidate.
# The accepted terrain transaction's old revision is independent of any
# prior measured section. Never dereference an empty estimate dictionary.
static func edit_receipt(old_revision: int,new_revision: int,before: Dictionary) -> Dictionary:
    return {"old_revision":old_revision,"revision":new_revision,"measured_before":not before.is_empty() and before.get("revision",-1)==old_revision}

func _start_calibration() -> void:
    _calibration_centers.clear()
    for x in range(-CALIBRATION_OFFSETS,CALIBRATION_OFFSETS+1):
        for z in range(-CALIBRATION_OFFSETS,CALIBRATION_OFFSETS+1):
            if x*x+z*z<=CALIBRATION_OFFSETS*CALIBRATION_OFFSETS:
                _calibration_centers.append(Vector2(x,z)*0.5)
    _calibration_centers.sort_custom(func(a: Vector2,b: Vector2) -> bool:
        if not is_equal_approx(a.length_squared(),b.length_squared()):
            return a.length_squared()<b.length_squared()
        if a.x!=b.x:
            return a.x<b.x
        return a.y<b.y)
    _calibration_center=0
    _calibration_angle=0
    _calibration_trials=0
    _calibration_unknown=0
    _calibration_best={}
    _calibration_heights.clear()
    _calibration_receipt={}

func _probe(p: Vector2) -> float:
    if _calibration_heights.has(p):
        return float(_calibration_heights[p])
    var h:=_height(p)
    _calibration_heights[p]=h
    if not is_finite(h):
        _calibration_unknown+=1
    return h

# For a local cross-saddle, both transverse shoulders must actually rise
# and become dry at the nominated H. Both longitudinal sides must descend
# without an intervening higher ridge. A broad slope or arbitrary trace
# through the basin does not satisfy this witness. Evidence is provisional,
# not a global minimax or continuity certificate.
func _test_cut(center: Vector2,h: float,angle: float) -> Dictionary:
    var f:=_nominal_forward.rotated(deg_to_rad(angle))
    if f.dot(_approach-center)>=-0.10 or f.dot(_downstream-center)<=0.10:
        return {}
    var n:=Vector2(-f.y,f.x)
    var shoulder:=PackedFloat64Array()
    var drop:=PackedFloat64Array()
    var banks:=PackedVector2Array()
    var dry_h:=maxf(h+CALIBRATION_RISE,_nomination.y+0.005)
    for side: float in [-1.0,1.0]:
        var rise:=0.0
        var reached:=false
        for radius: float in CALIBRATION_RADII:
            var point:=center+n*side*radius
            var bed:=_probe(point)
            if not is_finite(bed) or bed<h-CALIBRATION_ELEVATION:
                return {}
            if bed>=dry_h:
                rise=bed-h
                banks.append(point)
                reached=true
                break
        if not reached:
            return {}
        shoulder.append(rise)
        reached=false
        var descent:=0.0
        for radius: float in CALIBRATION_RADII:
            var bed:=_probe(center+f*side*radius)
            if not is_finite(bed) or bed>h+CALIBRATION_RIM_TOL:
                return {}
            if bed<=h-CALIBRATION_DROP:
                descent=h-bed
                reached=true
                break
        if not reached:
            return {}
        drop.append(descent)
    # Rank local topographic evidence, never a fabricated discharge or
    # arbitrary short width. Prefer aligned orientation on equal evidence.
    var score:=minf(shoulder[0],shoulder[1])+minf(drop[0],drop[1])
    return {"center":Vector3(center.x,h,center.y),"forward":f,"normal":n,"angle_deg":angle,"banks":banks,"rise_m":shoulder,"drop_m":drop,"score":score}

func _calibrate_step() -> void:
    if _calibration_center>=_calibration_centers.size():
        _fail("NO_LOCAL_SADDLE_CUT")
        return
    var center:=Vector2(_nomination.x,_nomination.z)+_calibration_centers[_calibration_center]
    var h:=_probe(center)
    if not is_finite(h) or absf(h-_nomination.y)>CALIBRATION_ELEVATION:
        _calibration_center+=1
        _calibration_angle=0
        _calibration_best={}
        return
    var angle: float=CALIBRATION_ANGLES[_calibration_angle]
    _calibration_trials+=1
    var trial:=_test_cut(center,h,angle)
    if not trial.is_empty() and (_calibration_best.is_empty() or trial.score>float(_calibration_best.score)+EPS):
        _calibration_best=trial
    _calibration_angle+=1
    if _calibration_angle<CALIBRATION_ANGLES.size():
        return
    if _calibration_best.is_empty():
        _calibration_center+=1
        _calibration_angle=0
        return
    # Nearest viable centre (distance-ordered); stable XZ and normal from
    # this point onward, including level changes, edits and re-selection.
    _calibration_receipt=_calibration_best.duplicate(true)
    _crest=_calibration_receipt.center
    _forward=_calibration_receipt.forward
    _normal=_calibration_receipt.normal
    _anchor_locked=true
    _calibration_heights.clear()
    _column_reason=""
    _column_failure=Vector2.INF

func anchor_position() -> Vector3:
    return _crest

func request_absolute(level: float) -> bool:
    if not current() or not is_finite(level):
        return _fail("STALE_OR_INVALID_LEVEL")
    _level=level
    _initial_reads=_reads
    _left.clear()
    _right.clear()
    _minimum=INF
    _intervals=0
    _column_reason=""
    _column_failure=Vector2.INF
    _status="PENDING"
    _reason=""
    if not _anchor_locked:
        _start_calibration()
    return true

# Committed edit bounds are in terrain coordinates. A one-lattice-cell
# halo protects interpolation and integer endpoint dependencies; entire
# captured tiles (including shared rows) are considered, conservatively.
func apply_epoch(revision: int,generation: int,events: Array) -> String:
    var cursor:=_revision
    var complete:=true
    for e: Dictionary in events:
        if e.revision!=cursor+1 or not e.bounds is AABB or not e.bounds.position.is_finite() or not e.bounds.size.is_finite() or not e.bounds.has_volume():
            complete=false
            break
        cursor=e.revision
    complete=complete and cursor==revision
    var reset:=not complete or generation!=_generation
    var invalidated:=0
    for key in _tiles.keys():
        var f: Dictionary=_tiles[key]
        var bounds:=AABB(Vector3(f.origin),Vector3(f.size)).grow(1.0)
        var hit:=reset
        for e: Dictionary in events:
            if e.bounds is AABB and bounds.intersects(e.bounds.grow(1.0)):
                hit=true
        if hit:
            _tiles.erase(key)
            invalidated+=1
        else:
            f.revision=revision
    _revision=revision
    _generation=generation
    if not current():
        _fail("EPOCH_NOT_READY")
        return "UNAVAILABLE"
    if not reset and invalidated==0 and _status=="OBSERVED_ADAPTIVE_SECTION":
        _initial_reads=_reads
        return "DISJOINT_REUSED"
    request_absolute(_level)
    return "LOCAL_RECAPTURE" if reset else "LOCAL_PATCH"

# Full shape key: a small vertical fallback may overlap a normal slab
# at the same origin; never reinterpret one cached byte array as another.
func _field(origin: Vector3i,size: Vector3i) -> Dictionary:
    var key:=str(origin)+":"+str(size)
    if _tiles.has(key):
        return _tiles[key]
    if _tiles.size()>=MAX_TILES or not current():
        return {}
    _reads+=1
    var f: Dictionary=_geo.capture_field(origin,size)
    if not _exact(f,origin,size):
        _capture_failure=origin
        _capture_size=size
        return {}
    _tiles[key]=f
    return f

func _rows(p: Vector2,origin: Vector3i,size: Vector3i,f: Dictionary) -> PackedFloat64Array:
    var bytes: PackedByteArray=f.bytes
    var x:=floori(p.x)
    var z:=floori(p.y)
    var ix:=x-origin.x
    var iz:=z-origin.z
    var fx:=p.x-float(x)
    var fz:=p.y-float(z)
    var rows:=PackedFloat64Array()
    for y in range(size.y):
        rows.append(lerpf(lerpf(_raw(bytes,size,ix,y,iz),_raw(bytes,size,ix+1,y,iz),fx),lerpf(_raw(bytes,size,ix,y,iz+1),_raw(bytes,size,ix+1,y,iz+1),fx),fz))
    return rows

func _column_page(p: Vector2,y0: int) -> PackedFloat64Array:
    var x:=floori(p.x)
    var z:=floori(p.y)
    var tx:=floori(float(x)/TILE)*TILE
    var tz:=floori(float(z)/TILE)*TILE
    var origin:=Vector3i(tx,y0,tz)
    var size:=Vector3i(TILE+1,LOCAL_PAGE+1,TILE+1)
    var f:=_field(origin,size)
    if not f.is_empty():
        return _rows(p,origin,size,f)
    origin=Vector3i(x,y0,z)
    size=Vector3i(2,LOCAL_PAGE+1,2)
    f=_field(origin,size)
    if not f.is_empty():
        return _rows(p,origin,size,f)
    # Minimal SDF cells are still exact full interpolation neighborhoods.
    # Do not accept incomplete rows or fabricate a dry endpoint.
    var rows:=PackedFloat64Array()
    size=Vector3i(2,2,2)
    for step in range(LOCAL_PAGE):
        origin=Vector3i(x,y0+step,z)
        f=_field(origin,size)
        if f.is_empty():
            _column_reason="SECTION_CACHE_LIMIT" if _tiles.size()>=MAX_TILES else "SDF_CELL_UNAVAILABLE"
            return PackedFloat64Array()
        var pair:=_rows(p,origin,size,f)
        if rows.is_empty():
            rows.append(pair[0])
        elif absf(rows[-1]-pair[0])>EPS:
            _column_reason="SDF_SEAM_MISMATCH"
            return PackedFloat64Array()
        rows.append(pair[1])
    return rows

func _height(p: Vector2) -> float:
    _samples+=1
    _column_reason=""
    _column_failure=p
    # Begin close to the original saddle. Only follow actual crossings
    # up/down as required for a solid lower row and air above imposed H.
    # Deep caves outside this observed band are not measured/certified.
    var y0:=floori((minf(_crest.y,_level)-2.0)/LOCAL_PAGE)*LOCAL_PAGE
    var rows:=_column_page(p,y0)
    if rows.is_empty():
        return NAN
    var pages:=1
    while rows[0]>0.0 and pages<LOCAL_MAX_PAGES:
        var lower:=_column_page(p,y0-LOCAL_PAGE)
        if lower.is_empty():
            return NAN
        if absf(lower[-1]-rows[0])>EPS:
            _column_reason="SDF_SEAM_MISMATCH"
            return NAN
        lower.resize(LOCAL_PAGE)
        lower.append_array(rows)
        rows=lower
        y0-=LOCAL_PAGE
        pages+=1
    while (rows[-1]<=0.0 or float(y0+rows.size()-1)<_level+1.0) and pages<LOCAL_MAX_PAGES:
        var upper:=_column_page(p,y0+rows.size()-1)
        if upper.is_empty():
            return NAN
        if absf(upper[0]-rows[-1])>EPS:
            _column_reason="SDF_SEAM_MISMATCH"
            return NAN
        rows.append_array(upper.slice(1))
        pages+=1
    if rows[0]>0.0 or rows[-1]<=0.0 or float(y0+rows.size()-1)<_level+1.0:
        _column_reason="SECTION_VERTICAL_LIMIT"
        return NAN
    var h:=NAN
    for i in range(rows.size()-1):
        if rows[i]<=0.0 and rows[i+1]>0.0:
            if is_finite(h):
                _column_reason="MULTIPLE_SURFACE_CROSSINGS"
                return NAN
            h=float(y0+i)-rows[i]/(rows[i+1]-rows[i])
        elif rows[i]>0.0 and rows[i+1]<=0.0:
            _column_reason="OVERHANG_OR_CAVITY_IN_LOCAL_BAND"
            return NAN
    if not is_finite(h):
        _column_reason="NO_SURFACE_CROSSING"
    return h

# Retain the previously observed transverse span even when the centre is
# raised above water; do not miss a remaining opening on either shoulder.
# Extend only at wet ends, never skip over a dry bank into another valley.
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
        if not _anchor_locked:
            _calibrate_step()
            if _status!="PENDING":
                return true
            continue
        if _left.is_empty():
            var h:=_height(Vector2(_crest.x,_crest.z))
            if not is_finite(h):
                _fail(_column_reason if not _column_reason.is_empty() else "STALE_OR_MISSING_COLUMN")
                return true
            _left.append(h)
            _right.append(h)
            continue
        var ld:=_left.size()>_extent_left and _left[-1]>=_level
        var rd:=_right.size()>_extent_right and _right[-1]>=_level
        if ld and rd:
            _extent_left=maxi(_extent_left,_left.size()-1)
            _extent_right=maxi(_extent_right,_right.size()-1)
            var active:=false
            _intervals=0
            _minimum=INF
            var reversed:=_left.duplicate()
            reversed.reverse()
            for hs in [reversed,_right]:
                for h: float in hs:
                    _minimum=minf(_minimum,h)
                    if h<_level and not active:
                        _intervals+=1
                    active=h<_level
            if _intervals>1:
                _fail("SECTION_SPLIT_NEEDS_TOPOLOGY")
            else:
                _status="OBSERVED_ADAPTIVE_SECTION"
            return true
        var side: int=-1 if not ld else 1
        var hs: PackedFloat64Array=_left if side<0 else _right
        if hs.size()>=LOCAL_MAX_SIDE:
            _fail("NO_DRY_BANK_WITHIN_LOCAL_32M")
            return true
        var p:=Vector2(_crest.x,_crest.z)+_normal*(float(hs.size())*STEP*side)
        var h:=_height(p)
        if not current() or not is_finite(h):
            _fail(_column_reason if not _column_reason.is_empty() else "STALE_OR_MISSING_COLUMN")
            return true
        hs.append(h)
        if side<0:
            _left=hs
        else:
            _right=hs
    return false

func result() -> Dictionary:
    var r:=super.result()
    r["anchor"]=_crest
    r["nomination"]=_nomination
    r["anchor_locked"]=_anchor_locked
    r["calibration"]=_calibration_receipt
    r["calibration_trials"]=_calibration_trials
    r["calibration_unknown"]=_calibration_unknown
    r["level_m"]=_level
    r["sill_m"]=_minimum
    r["intervals"]=_intervals
    r["center_observed"]=Vector3(_crest.x,_left[0],_crest.z) if current() and not _left.is_empty() else Vector3.INF
    r["column_failure"]=_column_failure if not _column_reason.is_empty() else Vector2.INF
    r["capture_failure"]=_capture_failure
    r["capture_size"]=_capture_size
    r["left_span_m"]=maxi(0,_left.size()-1)*STEP
    r["right_span_m"]=maxi(0,_right.size()-1)*STEP
    r["model"]="ANCHORED_SDF16_FREE_OUTFALL"
    if r.status=="OBSERVED_ADAPTIVE_SECTION":
        # Anchor stays fixed in XZ even if the bed at that point changes.
        r.crest=Vector3(_crest.x,_left[0],_crest.z)
    return r

func wet_estimate() -> Dictionary:
    if not current() or _status!="OBSERVED_ADAPTIVE_SECTION":
        return {"status":"INCONCLUSIVE","reason":_reason}
    var width:=0.0
    var area:=0.0
    var integral:=0.0
    for hs in [_left,_right]:
        for i in range(hs.size()-1):
            var a:=_level-float(hs[i])
            var b:=_level-float(hs[i+1])
            if a<=0.0 and b<=0.0:
                continue
            # Orient each partial segment wet->dry before exact integral.
            var pair:=PackedFloat64Array([_level-maxf(a,b),_level-minf(a,b)])
            var v:=RATING._side_integrals(pair,_level,STEP)
            width+=v[0]
            area+=v[1]
            integral+=v[2]
    var q:=1000.0*sqrt(9.81)*pow(2.0/3.0,1.5)*integral
    if not is_finite(q) or not is_finite(area):
        return {"status":"INCONCLUSIVE","reason":"NUMERIC_RANGE"}
    return {"status":"OBSERVED_LOCAL_ESTIMATE","width_m":width,"area_m2":area,"free_lps":q,"head_m":_level-_minimum,"authorized":false}
