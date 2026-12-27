extends RefCounted
# Experimental finite source, explicit infinite receivers. A measured mouth
# is a logical cut through observed SDF, not an invented solid wall.
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const ROUTE=preload("res://scripts/hydraulics/hydraulic_variable_route.gd")
const MOUTH=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")
const SAMPLE_BUDGET:=262144
const TICK_SECONDS:=0.1
const MAX_PORTS:=16
const MAX_RECAPTURES:=4
var geo: RefCounted
var jobs: Array[RefCounted]=[]
var sections: Array[Dictionary]=[]
var routes: Array[PackedVector3Array]=[]
var _candidate: Array[Dictionary]=[]
var _paths: Array[PackedVector3Array]=[]
var model: RefCounted
var base_model: RefCounted
var _mouths: Array[Dictionary]=[]
var _route_job: RefCounted
var _route_section: Dictionary={}
var _probe: RefCounted
var profile: Dictionary={}
var _base: Dictionary={}
var _seed:=Vector3.ZERO
var origin:=Vector3i.ZERO
var upper:=Vector3i.ZERO
var _lo:=Vector3i.ZERO
var _hi:=Vector3i.ZERO
var revision: int
var generation: int
var model_revision: int
var limit_ticks: int
var _requested: int
var _scan:=0
var _expansions:=0
var status:="IDLE"
var reason:=""
var stock_ml:=0
var input_ml:=0
var export_ml:=0
var port_ml:=PackedInt64Array()
var actual_lps:=PackedFloat64Array()
var _remainder:=PackedFloat64Array()
var _in_remainder:=0.0
var ticks:=0
var source_on:=false
var source_lps:=100.0
var initial_ml:=0
var _same_epoch_extension:=false
var blocked_input_ml:=0
var ready_count:=0

func conserved() -> bool:
    var total:=0
    for amount in port_ml:
        if amount<0:
            return false
        total+=amount
    return stock_ml>=0 and stock_ml+export_ml==input_ml and total==export_ml

static func height_at(p: Dictionary,ml: int) -> float:
    var c: PackedInt64Array=p.capacity_samples_ml
    var v:=clampi(ml,0,c[-1])
    var lo:=0
    var hi:=c.size()-1
    while lo<hi:
        var mid:=lo+((hi-lo)>>1)
        if c[mid]<v:
            lo=mid+1
        else:
            hi=mid
    if lo==0 or c[lo]==v:
        return float(int(p.floor_ticks)+lo)/16.0
    return (float(int(p.floor_ticks)+lo-1)+float(v-c[lo-1])/float(c[lo]-c[lo-1]))/16.0

static func volume_at(p: Dictionary,h: float) -> int:
    var c: PackedInt64Array=p.capacity_samples_ml
    var u:=clampf(h*16.0-float(p.floor_ticks),0.0,float(c.size()-1))
    var i:=floori(u)
    if i>=c.size()-1:
        return c[-1]
    return ceili(lerpf(float(c[i]),float(c[i+1]),u-float(i)))

func level() -> float:
    return height_at(profile,stock_ml) if not profile.is_empty() else height_at(_base,stock_ml)

func _fail(why: String,allow_base: bool=true) -> bool:
    status="BASE_ONLY" if allow_base and base_available() else "INCONCLUSIVE"
    reason=why
    if status!="BASE_ONLY":
        source_on=false
    _route_job=null
    _probe=null
    actual_lps.fill(0)
    return false

func current() -> bool:
    return is_instance_valid(geo) and geo.revision==revision and geo._generation_matches(generation)

func open(g: RefCounted,base: Dictionary,mouths: Array[Dictionary],seed: Vector3,initial: int,retained_base: RefCounted=null) -> bool:
    if not STORAGE.valid(base) or base.get("partitioned_water",false) or mouths.is_empty() or mouths.size()>MAX_PORTS or initial<0 or initial>int(base.capacity_ml):
        return _fail("BASE_OR_PORT_INVENTORY")
    geo=g
    _base=base.duplicate(true)
    base_model=retained_base
    _mouths=mouths.duplicate(true)
    _seed=seed
    revision=int(base.revision)
    generation=int(base.generation)
    stock_ml=initial
    input_ml=initial
    initial_ml=initial
    if not current() or not seed.is_finite():
        return _fail("BASE_EPOCH")
    var min_limit:=int(base.ceiling_ticks)+9
    for mouth in mouths:
        var j:=MOUTH.new()
        if not j.open_anchor(geo,mouth,revision,generation,true):
            return _fail("PORT_ANCHOR")
        jobs.append(j)
        min_limit=maxi(min_limit,ceili(float(mouth.position.y)*16.0)+8)
    port_ml.resize(jobs.size())
    actual_lps.resize(jobs.size())
    _remainder.resize(jobs.size())
    origin=Vector3i(base.origin)-Vector3i(2,0,2)
    upper=Vector3i(base.origin)+Vector3i(base.size)-Vector3i.ONE+Vector3i(2,0,2)
    return _request(min_limit)

func _request(wanted: int) -> bool:
    if not current() or wanted<=int(_base.ceiling_ticks):
        return _fail("REQUEST_EPOCH_OR_LIMIT")
    _requested=wanted
    _lo=origin
    _hi=upper
    _hi.y=maxi(_hi.y,ceili(float(wanted)/16.0)+1)
    _candidate.clear()
    _paths.clear()
    _route_job=null
    _route_section={}
    _scan=0
    _expansions=0
    _probe=null
    actual_lps.fill(0)
    reason=""
    status="PORTS"
    return jobs[0].request_absolute(float(_requested)/16.0) or _fail("PORT_REQUEST")

func expand() -> bool:
    if status!="READY" or not current():
        return false
    _same_epoch_extension=true
    return _request(limit_ticks+8)

func edit(bounds: AABB,next_revision: int,command: int) -> bool:
    if next_revision!=revision+1 or status!="READY" or not geo._generation_matches(generation):
        return _fail("EDIT_SEQUENCE_OR_EPOCH")
    var event: Dictionary={"bounds":bounds,"revision":next_revision,"command":command}
    revision=next_revision
    for job in jobs:
        if job.apply_epoch(revision,generation,[event])=="UNAVAILABLE":
            return _fail("PORT_EDIT_EPOCH")
    _same_epoch_extension=false
    # Only the bounded source control is reobserved in this lab. Retain its
    # identity, locked cut directions, old mesh and exact stock, no Scout.
    return _request(limit_ticks)

# Retain the initial cap model while its revision/epoch is current. A
# rejected mouth cannot make this previously observed storage disappear.
# Never use it after an edit, or above its original observed cap.
func base_available() -> bool:
    return model==null and is_instance_valid(base_model) and not _base.is_empty() and current() and revision==int(_base.revision) and generation==int(_base.generation) and stock_ml<=int(_base.capacity_ml)

func can_toggle_source() -> bool:
    return current() and (status=="READY" or (status in ["PORTS","ROUTE","GEOMETRY","BASE_ONLY"] and base_available()))

func base_full() -> bool:
    return base_available() and stock_ml>=int(_base.capacity_ml)

func base_tick() -> bool:
    if not base_available() or not status in ["PORTS","ROUTE","GEOMETRY","BASE_ONLY"]:
        return false
    if not source_on or base_full():
        return true
    var zero:=PackedFloat64Array()
    zero.resize(port_ml.size())
    return balance_tick(zero,zero,source_lps)

func retry_base() -> bool:
    if status!="BASE_ONLY" or not base_available():
        return false
    return _request(_requested)

# Local free-outfall estimate; the highest observed longitudinal bed is a
# gate. Evaluate the transverse curve at reduced head, never pretend a
# slightly higher measured sill is lower. Not a global channel rating.
static func port_rate(s: Dictionary,h: float) -> Dictionary:
    var sill:=float(s.sill_m)
    var control:=float(s.get("control_m",sill))
    if not is_finite(control) or control<sill-0.000001:
        return {"status":"INCONCLUSIVE"}
    var q:=STORAGE.rate(s,h-maxf(0.0,control-sill))
    if q.status=="OBSERVED_LOCAL_ESTIMATE" and h<=control:
        q.free_lps=0.0
    return q

func _capture() -> bool:
    var size:=_hi-_lo+Vector3i.ONE
    if mini(size.x,mini(size.y,size.z))<2 or int(size.x)*int(size.y)*int(size.z)>SAMPLE_BUDGET:
        return _fail("SOURCE_CAPTURE_BUDGET")
    var data: Dictionary=geo.capture_field(_lo,size)
    if not current() or not data.get("available",false) or data.get("revision")!=revision or data.get("generation")!=generation or data.get("origin")!=_lo or data.get("size")!=size or data.get("bytes",PackedByteArray()).size()!=2*size.x*size.y*size.z:
        return _fail("SOURCE_CAPTURE_UNAVAILABLE")
    var cuts:=PackedFloat64Array()
    for s in _candidate:
        var a: Vector3=s.anchor
        var f: Vector2=s.forward
        cuts.append_array(PackedFloat64Array([a.x,a.z,f.x,f.y,float(s.left_span_m),float(s.right_span_m),float(s.sill_m)]))
    _probe=ClassDB.instantiate("DomainSnapshotProbe")
    if not is_instance_valid(_probe) or not _probe.has_method("begin_implicit_sections"):
        return _fail("SOURCE_NATIVE_CUT_UNAVAILABLE")
    var begin: Dictionary=_probe.begin_implicit_sections(data.bytes,_lo,size,revision,generation,_seed,_requested,cuts)
    if begin.get("status")!="PENDING":
        return _fail("SOURCE_CUT_START_"+str(begin.get("status")))
    status="GEOMETRY"
    return true

# One work dispatch per rendered frame; publish only after every section and
# the entire bounded shape agree. Unlisted boundary is not a dry wall.
func work() -> bool:
    if not current():
        return _fail("SOURCE_EPOCH")
    if status=="PORTS":
        var job: RefCounted=jobs[_scan]
        if not job.work(24,2000):
            return false
        var s: Dictionary=job.result()
        if s.get("status")!="OBSERVED_ADAPTIVE_SECTION":
            return _fail("PORT_"+str(_scan+1)+"_"+str(s.get("reason")))
        var q:=STORAGE.rate(s,float(_requested)/16.0)
        if q.status!="OBSERVED_LOCAL_ESTIMATE":
            return _fail("PORT_SECTION_RATE")
        _route_section=s.duplicate(true)
        _route_job=ROUTE.new()
        if not _route_job.begin(job,s,_mouths[_scan]):
            return _fail("PORT_ROUTE_START_"+str(_scan+1))
        status="ROUTE"
        return false
    if status=="ROUTE":
        if not _route_job.work(24,2000):
            return false
        var route: Dictionary=_route_job.result
        print("HYD_LAB VARIABLE_ROUTE ",route.status," mouth=",_scan+1," revision=",revision," anchor=",_route_section.anchor," sill_m=",_route_section.sill_m," control_m=",route.get("control_m",NAN)," reason=",route.get("reason","")," samples=",route.get("samples",0)," unknown=",route.get("unknown",0)," ridges=",route.get("ridges",0)," rays=",route.get("rays",0)," starts=",route.get("starts",0)," offset_m=",route.get("offset_m",0.0))
        if route.status not in ["OBSERVED","CLOSED"]:
            return _fail("PORT_LONGITUDINAL_WITNESS_"+str(_scan+1))
        _route_section.control_m=route.control_m
        _route_section.route_outlet_index=int(route.get("outlet_index",0))
        _paths.append(route.path)
        _candidate.append(_route_section)
        _route_section={}
        _route_job=null
        _scan+=1
        if _scan<jobs.size():
            if not jobs[_scan].request_absolute(float(_requested)/16.0):
                return _fail("PORT_NEXT_REQUEST")
            status="PORTS"
            return false
        # The full measured banks must lie inside the observation envelope.
        for section in _candidate:
            for v: Vector3 in section.points:
                _lo.x=mini(_lo.x,floori(v.x)-1)
                _lo.z=mini(_lo.z,floori(v.z)-1)
                _hi.x=maxi(_hi.x,ceili(v.x)+1)
                _hi.z=maxi(_hi.z,ceili(v.z)+1)
        _capture()
        return false
    if status!="GEOMETRY":
        return status=="READY"
    var w: Dictionary=_probe.step_implicit(revision,generation,512,2000)
    if w.status=="PENDING":
        return false
    if w.has("target") and w.status!="READY":
        if _expansions>=MAX_RECAPTURES:
            return _fail("UNLISTED_OUTLET_OR_CAPTURE_LIMIT")
        var t: Vector3i=w.target
        if t.y<_lo.y:
            return _fail("UNOBSERVED_LOWER_SOURCE")
        _lo=_lo.min(t-Vector3i(2,0,2))
        _hi=_hi.max(t+Vector3i(3,2,3))
        _expansions+=1
        _capture()
        return false
    if w.status!="READY":
        return _fail("SOURCE_BOUNDARY_"+str(w.status))
    var expanded: Dictionary=_probe.implicit_profile(revision,generation)
    var candidate_model: RefCounted=_probe.implicit_water_model(revision,generation)
    var areas: PackedFloat64Array=w.get("section_cut_areas",PackedFloat64Array())
    if expanded.get("status")!="OBSERVED_PROFILE" or not expanded.get("partitioned_control",false) or expanded.get("authorized",true) or not is_instance_valid(candidate_model) or areas.size()!=jobs.size():
        return _fail("SOURCE_PROFILE")
    for i in areas.size():
        var q:=STORAGE.rate(_candidate[i],float(_requested)/16.0)
        # SDF transverse survey uses bilinear XZ; native uses affine tetra.
        # A mismatch beyond tolerance cannot authorize this boundary.
        if absf(areas[i]-float(q.area_m2))>maxf(0.025,float(q.area_m2)*0.12):
            return _fail("PORT_CUT_AREA_MISMATCH_"+str(i+1)+" native="+str(areas[i])+" measured="+str(q.area_m2))
    var next:=expanded.duplicate(true)
    next.status="OBSERVED_STORAGE"
    next.origin=_lo
    next.size=_hi-_lo+Vector3i.ONE
    if not STORAGE.valid(next) or stock_ml>int(next.capacity_ml):
        return _fail("SOURCE_CAPACITY_OR_STOCK")
    if model==null or _same_epoch_extension:
        var prior: Dictionary=_base if model==null else profile
        var old_curve: PackedInt64Array=prior.capacity_samples_ml
        var new_curve: PackedInt64Array=next.capacity_samples_ml
        if next.floor_ticks!=prior.floor_ticks or new_curve.size()<old_curve.size() or new_curve.slice(0,old_curve.size())!=old_curve:
            return _fail("SOURCE_PREFIX_MISMATCH")
    elif not candidate_model.water_retains_wet_connection(model,level(),height_at(next,stock_ml)):
        return _fail("WET_TOPOLOGY_RECONCILE_REQUIRED")
    var surface: Dictionary=candidate_model.water_section(revision,generation,height_at(next,stock_ml))
    if surface.get("status")!="OBSERVED_WATER_SECTION" or (stock_ml>0 and surface.get("vertices",PackedVector3Array()).is_empty()):
        return _fail("SOURCE_WATER_SECTION")
    model=candidate_model
    model_revision=revision
    profile=next
    limit_ticks=_requested
    origin=_lo
    upper=_hi
    sections=_candidate.duplicate(true)
    routes=_paths.duplicate(true)
    _probe=null
    _same_epoch_extension=false
    status="READY"
    ready_count+=1
    return true

# A pure integer-mL tick with simultaneous per-port estimates. Higher mouths
# cannot take mass below their own sill, and unavailable inflow isn't counted.
func balance_tick(rates: PackedFloat64Array,sills: PackedFloat64Array,requested_lps: float) -> bool:
    var p: Dictionary=profile if not profile.is_empty() else _base
    if p.is_empty() or rates.size()!=port_ml.size() or sills.size()!=port_ml.size() or not is_finite(requested_lps) or requested_lps<0.0 or requested_lps>1000000.0:
        return false
    var order: Array[int]=[]
    for i in rates.size():
        if not is_finite(rates[i]) or rates[i]<0.0 or rates[i]>1000000.0 or not is_finite(sills[i]):
            return false
        order.append(i)
    order.sort_custom(func(a: int,b: int)->bool: return sills[a]>sills[b] if sills[a]!=sills[b] else a<b)
    var available:=stock_ml
    var next_remainders:=_remainder.duplicate()
    var takes:=PackedInt64Array()
    takes.resize(rates.size())
    for i in order:
        var demand:=rates[i]*100.0+_remainder[i]
        var desired:=floori(demand)
        takes[i]=mini(desired,maxi(0,available-volume_at(p,sills[i]))) if rates[i]>0.0 else 0
        available-=takes[i]
        next_remainders[i]=demand-float(desired) if rates[i]>0.0 else 0.0
    var total:=stock_ml-available
    var dose:=requested_lps*100.0+_in_remainder
    var asked:=floori(dose)
    var add:=mini(asked,maxi(0,int(p.capacity_ml)-available))
    if input_ml>STORAGE.LIMIT_ML-add:
        return false
    stock_ml=available+add
    input_ml+=add
    export_ml+=total
    blocked_input_ml+=asked-add
    _in_remainder=dose-float(asked)
    _remainder=next_remainders
    actual_lps.resize(takes.size())
    for i in takes.size():
        port_ml[i]+=takes[i]
        actual_lps[i]=float(takes[i])/100.0
    ticks+=1
    return conserved()

func tick() -> bool:
    if status!="READY" or not current():
        return false
    var rates:=PackedFloat64Array()
    var sills:=PackedFloat64Array()
    for s in sections:
        var q:=port_rate(s,level())
        if q.status!="OBSERVED_LOCAL_ESTIMATE":
            return _fail("PORT_RATE_AT_CURRENT_LEVEL")
        rates.append(q.free_lps)
        sills.append(s.get("control_m",s.sill_m))
    return balance_tick(rates,sills,source_lps if source_on else 0.0)

func water_vertices() -> PackedVector3Array:
    if base_available() and status in ["PORTS","ROUTE","GEOMETRY","BASE_ONLY"]:
        var base_section: Dictionary=base_model.storage_section(revision,generation,level())
        return base_section.get("vertices",PackedVector3Array()) if base_section.get("status")=="OBSERVED_STORAGE_SECTION" else PackedVector3Array()
    if status!="READY" or not current() or not is_instance_valid(model):
        return PackedVector3Array()
    var s: Dictionary=model.water_section(model_revision,generation,level())
    return s.get("vertices",PackedVector3Array()) if s.get("status")=="OBSERVED_WATER_SECTION" else PackedVector3Array()
