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
# Auto-network only: the retained DOM capture provides a finite envelope
# for a genuinely wider section. The standalone editable-mouth lab keeps
# its existing locked 32 m policy. No unobserved endpoint is made dry.
const BANK_ALTERNATIVES:=3
var _bank_network:=false
var _bank_reorient:=false
var _bank_envelope:=Rect2()
var _bank_choices: Array[Dictionary]=[]
var _bank_trial:=0
var _bank_side:=0
var _native_affine:=false
var _native_preferred_trial:=-1
var _retained_crest_cap:=NAN
var _retained_bank_spans:=Vector2.ZERO
var _bank_peaks: Dictionary={}
const CREST_MAX_LOOKAHEAD_M:=8.0

# Only for an uncommitted cut rejected by the native geometry. Keep the
# anchor, and resurvey both actual banks and the downstream route.
func retry_native_section() -> bool:
    if _bank_choices.is_empty():
        return false
    if not _native_affine:
        # Exact affine resurvey is legal even for a committed direction.
        # Reorientation remains forbidden once the cut is published.
        _native_affine=true
        _native_preferred_trial=_bank_trial
    elif _bank_reorient and _bank_trial+1<mini(_bank_choices.size(),BANK_ALTERNATIVES+1):
        _native_preferred_trial=_bank_trial+1
    else:
        return false
    return true


func configure_bank_search(lo: Vector3i,hi: Vector3i,allow_reorient: bool) -> void:
    _bank_network=true
    _bank_reorient=allow_reorient
    _bank_envelope=Rect2(Vector2(lo.x,lo.z),Vector2(hi.x-lo.x,hi.z-lo.z))

# Only the already published native cut can stop growing at a measured
# adjacent crest. Never stop the initial discovery or a new candidate.
func configure_crest_cap(cap: float,left_span: float=NAN,right_span: float=NAN) -> void:
    _retained_crest_cap=cap
    _retained_bank_spans=Vector2(left_span if is_finite(left_span) else float(_extent_left)*STEP,right_span if is_finite(right_span) else float(_extent_right)*STEP)
    if is_finite(cap):
        # A survey that later failed native admission is not a committed bank.
        _extent_left=maxi(1,roundi(_retained_bank_spans.x/STEP))
        _extent_right=maxi(1,roundi(_retained_bank_spans.y/STEP))

func _select_bank_cut(trial: Dictionary) -> void:
    _calibration_receipt=trial.duplicate(true)
    _crest=trial.center
    _forward=trial.forward
    _normal=trial.normal
    _extent_left=1
    _extent_right=1
    _left.clear()
    _right.clear()
    _minimum=INF
    _intervals=0

func _bank_extension_allowed(p: Vector2,side_samples: int) -> bool:
    if side_samples<LOCAL_MAX_SIDE:
        return true
    # Require the actual point AND its interpolation neighbourhood to
    # remain in the retained observation envelope. The regular cache and
    # MAX_SIDE resource guards still apply; every sample is reread at H.
    return _bank_network and side_samples<MAX_SIDE and _bank_envelope.has_point(p.floor()) and _bank_envelope.has_point(p.floor()+Vector2(0.9999,0.9999))

func _bank_alternative(side: int) -> bool:
    _bank_side=side
    var r:=_bank_detail()
    if _bank_network:
        print("HYD_LAB VARIABLE_BANK_LIMIT anchor=",_crest," forward=",_forward," level_m=",_level," side=",side," left_end=",r.left_end," right_end=",r.right_end," left_span_m=",r.left_span_m," right_span_m=",r.right_span_m," envelope=",_bank_envelope," trial=",_bank_trial+1," tiles=",_tiles.size())
    if not _bank_reorient or _bank_trial+1>=mini(_bank_choices.size(),BANK_ALTERNATIVES+1):
        return false
    _bank_trial+=1
    _select_bank_cut(_bank_choices[_bank_trial])
    _bank_side=0
    print("HYD_LAB VARIABLE_BANK_REORIENT trial=",_bank_trial+1," anchor=",_crest," forward=",_forward," level_m=",_level)
    return true

func _bank_detail() -> Dictionary:
    var l:=maxi(0,_left.size()-1)*STEP
    var r:=maxi(0,_right.size()-1)*STEP
    var a:=_crest-Vector3(_normal.x*l,0,_normal.y*l)
    var b:=_crest+Vector3(_normal.x*r,0,_normal.y*r)
    a.y=_left[-1] if not _left.is_empty() else INF
    b.y=_right[-1] if not _right.is_empty() else INF
    return {"left_end":a,"right_end":b,"left_span_m":l,"right_span_m":r,"bank_side":_bank_side,"bank_trial":_bank_trial+1}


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
    _bank_choices.clear()
    _bank_trial=0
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
        _bank_choices.clear()
        return
    var angle: float=CALIBRATION_ANGLES[_calibration_angle]
    _calibration_trials+=1
    var trial:=_test_cut(center,h,angle)
    if not trial.is_empty():
        if _bank_network:
            _bank_choices.append(trial)
        if _calibration_best.is_empty() or trial.score>float(_calibration_best.score)+EPS:
            _calibration_best=trial
    _calibration_angle+=1
    if _calibration_angle<CALIBRATION_ANGLES.size():
        return
    if _calibration_best.is_empty():
        _calibration_center+=1
        _calibration_angle=0
        _bank_choices.clear()
        return
    # Nearest viable centre (distance-ordered); stable XZ and normal from
    # this point onward, including level changes, edits and re-selection.
    if _bank_network:
        # Original winner first; fallback cuts at this SAME calibrated
        # centre, independently witnessed on both sides of the saddle.
        _bank_choices.erase(_calibration_best)
        _bank_choices.sort_custom(func(a: Dictionary,b: Dictionary)->bool: return float(a.score)>float(b.score))
        _bank_choices.push_front(_calibration_best)
    _select_bank_cut(_calibration_best)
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
    _bank_side=0
    _bank_peaks.clear()
    if _bank_reorient and not _bank_choices.is_empty():
        _bank_trial=maxi(0,_native_preferred_trial)
        _select_bank_cut(_bank_choices[_bank_trial])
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

# Conforming Freudenthal tetrahedra: sorted coordinates select the
# 000 -> axis -> two axes -> 111 chain used by implicit_geometry::affine.
static func affine_sample(c: PackedFloat64Array, f: Vector3) -> float:
    var order: Array[int]=[0,1,2]
    order.sort_custom(func(a: int,b: int)->bool: return f[a]>f[b] if f[a]!=f[b] else a<b)
    var bits: Array[int]=[2,1,4]
    var index:=0
    var value:=c[0]
    for axis in order:
        var next:=index+bits[axis]
        value+=float(f[axis])*(c[next]-c[index])
        index=next
    return value

func _row_stride() -> int:
    return 3 if _native_affine else 1

func _row_height(p: Vector2,y0: int,index: int) -> float:
    if not _native_affine:
        return float(y0+index)
    var fx:=p.x-floorf(p.x)
    var fz:=p.y-floorf(p.y)
    var fraction: Array[float]=[0.0,minf(fx,fz),maxf(fx,fz)]
    return float(y0+(index-index%3)/3)+fraction[index%3]

func _rows(p: Vector2,origin: Vector3i,size: Vector3i,f: Dictionary) -> PackedFloat64Array:
    var bytes: PackedByteArray=f.bytes
    var x:=floori(p.x)
    var z:=floori(p.y)
    var ix:=x-origin.x
    var iz:=z-origin.z
    var fx:=p.x-float(x)
    var fz:=p.y-float(z)
    var rows:=PackedFloat64Array()
    if _native_affine:
        for y in range(size.y-1):
            var c:=PackedFloat64Array()
            for dz in 2:
                for dx in 2:
                    for dy in 2:
                        c.append(_raw(bytes,size,ix+dx,y+dy,iz+dz))
            for fy in [0.0,minf(fx,fz),maxf(fx,fz)]:
                rows.append(affine_sample(c,Vector3(fx,fy,fz)))
            if y==size.y-2:
                rows.append(affine_sample(c,Vector3(fx,1.0,fz)))
        return rows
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
        rows.append_array(pair.slice(1))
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
        lower.resize(LOCAL_PAGE*_row_stride())
        lower.append_array(rows)
        rows=lower
        y0-=LOCAL_PAGE
        pages+=1
    while (rows[-1]<=0.0 or _row_height(p,y0,rows.size()-1)<_level+1.0) and pages<LOCAL_MAX_PAGES:
        var upper:=_column_page(p,roundi(_row_height(p,y0,rows.size()-1)))
        if upper.is_empty():
            return NAN
        if absf(upper[0]-rows[-1])>EPS:
            _column_reason="SDF_SEAM_MISMATCH"
            return NAN
        rows.append_array(upper.slice(1))
        pages+=1
    if rows[0]>0.0 or rows[-1]<=0.0 or _row_height(p,y0,rows.size()-1)<_level+1.0:
        _column_reason="SECTION_VERTICAL_LIMIT"
        return NAN
    var h:=NAN
    for i in range(rows.size()-1):
        if rows[i]<=0.0 and rows[i+1]>0.0:
            if is_finite(h):
                _column_reason="MULTIPLE_SURFACE_CROSSINGS"
                return NAN
            h=lerpf(_row_height(p,y0,i),_row_height(p,y0,i+1),-rows[i]/(rows[i+1]-rows[i]))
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
        # A sample exactly at the waterline is not a dry-bank bracket.
        # Observe the next genuinely dry sample for finite native cuts.
        var dry_level:=_level+(0.001 if _bank_network else 0.0)
        var ld:=_bank_peaks.has(-1) or (_left.size()>_extent_left and _left[-1]>=dry_level)
        var rd:=_bank_peaks.has(1) or (_right.size()>_extent_right and _right[-1]>=dry_level)
        if ld and rd:
            if not _bank_peaks.is_empty():
                # A higher crest on the opposite bank cannot authorize a
                # cut through a lower crest and an intervening valley.
                _bank_side=-1 if _bank_peaks.has(-1) else 1
                if _bank_peaks.has(1) and float(_bank_peaks[1].peak_m)<float(_bank_peaks[_bank_side].peak_m):
                    _bank_side=1
                print("HYD_LAB VARIABLE_BANK_FIRST_CRESTS anchor=",_crest," cap_m=",_retained_crest_cap," requested_m=",_level," left=",_bank_peaks.get(-1,{})," right=",_bank_peaks.get(1,{})," selected_side=",_bank_side," retained_spans=",_retained_bank_spans)
                _fail("OBSERVED_BANK_CREST_AT_RETAINED_CAP")
                return true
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
                if _bank_network:
                    var detail:=_bank_detail()
                    print("HYD_LAB VARIABLE_BANK_SECTION PASS anchor=",_crest," forward=",_forward," level_m=",_level," left_end=",detail.left_end," right_end=",detail.right_end," left_span_m=",detail.left_span_m," right_span_m=",detail.right_span_m," trial=",_bank_trial+1)
            return true
        var side: int=-1 if not ld else 1
        var hs: PackedFloat64Array=_left if side<0 else _right
        var p:=Vector2(_crest.x,_crest.z)+_normal*(float(hs.size())*STEP*side)
        if not _bank_extension_allowed(p,hs.size()):
            if _bank_alternative(side):
                continue
            _fail("NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE" if _bank_network else "NO_DRY_BANK_WITHIN_LOCAL_32M")
            return true
        var h:=_height(p)
        if not current() or not is_finite(h):
            _fail(_column_reason if not _column_reason.is_empty() else "STALE_OR_MISSING_COLUMN")
            return true
        hs.append(h)
        if side<0:
            _left=hs
        else:
            _right=hs
        # A shallow shoulder can descend for several metres before the
        # drop is large enough to distinguish a ridge from sampling noise.
        # Never widen a committed cut across that intervening low valley.
        if _bank_network and is_finite(_retained_crest_cap) and _level>_retained_crest_cap+0.000001:
            var span:=_retained_bank_spans.x if side<0 else _retained_bank_spans.y
            var peak:=adjacent_bank_peak(hs,_retained_crest_cap,STEP,span,_level)
            if not peak.is_empty():
                _bank_peaks[side]=peak
    return false

# First local ridge next to the previous dry bracket; remote higher terrain
# is a different bank, not evidence that this original cut can widen.
# All samples involved must be observed and finite, with sustained drop.
static func adjacent_bank_peak(hs: PackedFloat64Array,cap: float,step: float,prior_span: float,requested: float) -> Dictionary:
    if not is_finite(cap) or not is_finite(step) or step<=0.0 or not is_finite(prior_span) or prior_span<step or not is_finite(requested) or requested<=cap+0.000001:
        return {}
    var lo:=maxi(1,floori((prior_span-0.25)/step))
    var hi:=mini(hs.size()-3,ceili((prior_span+CREST_MAX_LOOKAHEAD_M)/step))
    var descent:=maxi(2,ceili(0.5/step))
    if hs.size()<descent+2:
        return {}
    # No holes in the connected witness, and no actually dry sample before
    # the crest at this requested head. Reject a plateau, wall or unknown.
    for i in mini(hs.size(),hi+descent+1):
        if not is_finite(hs[i]):
            return {}
    for i in range(lo,hi+1):
        var peak:=hs[i]
        if peak<cap-0.001 or peak>cap+0.0626 or peak>=requested+0.001 or peak-hs[0]<0.05 or peak<hs[i-1] or hs[i+1]>peak:
            continue
        var valid:=true
        for k in range(i):
            if hs[k]>peak+0.001:
                valid=false
                break
        if not valid:
            continue
        # Measure at least half a metre after the peak; allow a gradual
        # descent without confusing a distant higher hill with this crest.
        for j in range(i+1,mini(hs.size(),i+ceili(CREST_MAX_LOOKAHEAD_M/step)+1)):
            if not is_finite(hs[j]):
                return {}
            if hs[j]>peak+0.001:
                break
            if j>=i+descent and peak-hs[j]>=0.125:
                return {"at":i,"peak_m":peak,"drop_m":peak-hs[j],"span_m":float(j-i)*step}
    return {}

# A budget failure is NOT evidence of a ridge. Require an actual peak
# on the failed transverse side, close to the last admitted waterline,
# with measured descent beyond it. A wall/unknown/flat bank cannot arm
# the optional through-flow approximation.
static func observed_bank_crest(s: Dictionary,cap: float) -> Dictionary:
    if s.get("reason") not in ["NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE","OBSERVED_BANK_CREST_AT_RETAINED_CAP"] or not s.get("anchor_locked",false) or not is_finite(cap):
        return {}
    var side:=int(s.get("bank_side",0))
    if side not in [-1,1]:
        return {}
    var hs: PackedFloat64Array=s.get("left" if side<0 else "right",PackedFloat64Array())
    if hs.size()<5:
        return {}
    if s.has("retained_bank_span_m"):
        var near:=adjacent_bank_peak(hs,cap,float(s.step_m),float(s.get("retained_bank_span_m",NAN)),float(s.get("level_m",NAN)))
        if near.is_empty():
            return {}
        var anchor: Vector3=s.anchor
        var normal_v: Vector2=s.normal
        var p:=anchor+Vector3(normal_v.x,0,normal_v.y)*float(s.step_m)*int(near.at)*side
        p.y=near.peak_m
        return {"peak_m":near.peak_m,"point":p,"side":side,"drop_m":near.drop_m,"span_m":near.span_m,"anchor":anchor,"forward":s.forward,"cap_m":cap}
    # Legacy detached transcript without a retained span (not produced by
    # the automatic network) still supports the original focal verifier.
    if s.get("reason")=="OBSERVED_BANK_CREST_AT_RETAINED_CAP":
        return {}
    var peak:=-INF
    var at:=-1
    for i in hs.size():
        if not is_finite(hs[i]):
            return {}
        if hs[i]>=peak:
            peak=hs[i]
            at=i
    if at<1 or at>hs.size()-3 or peak<cap-0.001 or peak>cap+0.0626 or peak-hs[0]<0.05 or peak-hs[-1]<0.125:
        return {}
    var step:=float(s.get("step_m",0.0))
    if step<=0.0 or float(hs.size()-1-at)*step<0.5:
        return {}
    var a: Vector3=s.anchor
    var normal: Vector2=s.normal
    var point:=a+Vector3(normal.x,0,normal.y)*step*at*side
    point.y=peak
    return {"peak_m":peak,"point":point,"side":side,"drop_m":peak-hs[-1],"span_m":float(hs.size()-1-at)*step,"anchor":a,"forward":s.forward,"cap_m":cap}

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
    r.merge(_bank_detail(),true)
    r["retained_bank_span_m"]=_retained_bank_spans.x if _bank_side<0 else _retained_bank_spans.y
    r["model"]="ANCHORED_NATIVE_AFFINE_FREE_OUTFALL" if _native_affine else "ANCHORED_SDF16_FREE_OUTFALL"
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
