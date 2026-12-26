extends RefCounted
# Isolated control volume above a retired, full native source. The base
# stock remains in the native ledger. Only additional input is owned here.
# Constant planform = conservative storage approximation, not expanded DOM.
const RATING := preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const DT := 0.1
const MAX_SAMPLES := 262144
const MAX_STOCK := 1000000000000
const EPS := 0.00001
var _base_ml: int
var _area: float
var _cap: float
var _crest: float
var _limit_ml: int
var _crest_ml: int
var _revision: int
var _generation: int
var _sections: Array[Dictionary]=[]
var _footprint:=PackedVector3Array()
var _extra_ml:=0
var _accepted_ml:=0
var _rejected_ml:=0
var _out:=PackedInt64Array()
var _q:=PackedFloat64Array()
var _fraction:=PackedFloat64Array()
var _tick:=0
var _ready:=false
var _expanded_model: RefCounted
var _extra_curve:=PackedInt64Array()
var _evaluated_level:=0.0

static func _refused(reason: String,details: Dictionary={}) -> Dictionary:
    var result: Dictionary={"status":"INCONCLUSIVE","reason":reason,"authorized":false,"certified":false}
    result.merge(details)
    return result

# Obtain the cap from the RETIRED native model, not the transient
# discovery/drawing buffer (cleared before filling starts). Verify that the
# same retained model owns the geometry represented by the full ledger.
static func capture_full_source(geo: RefCounted,model: RefCounted,base: Dictionary,limit: float,revision: int,generation: int) -> Dictionary:
    if not is_instance_valid(model) or not model.has_method("water_profile") or not model.has_method("water_section"):
        return _refused("SOURCE_MODEL_UNAVAILABLE")
    var basins: Array=base.get("basins",[])
    var stock:=int(base.get("source_ml",-1))
    if base.get("status")!="EXPERIMENTAL" or not base.get("source_only",false) or not base.get("full",false) or not base.get("conserved",false) or base.get("authorized",true) or base.get("certified",true) or base.get("transfer_authorized",true) or basins.size()!=1 or base.get("link_count",-1)!=0 or base.get("pending_ml",-1)!=0 or base.get("transit_ml",-1)!=0 or stock<=0 or base.get("total_ml")!=stock or base.get("input_ml")!=stock or base.get("source_capacity_ml")!=stock:
        return _refused("SOURCE_LEDGER_NOT_FULL")
    var profile: Dictionary=model.water_profile(revision,generation)
    if profile.get("status")!="OBSERVED_PROFILE" or not profile.get("implicit_sdf",false) or profile.get("authorized",true) or profile.get("certified",true) or profile.get("revision")!=revision or profile.get("generation")!=generation or profile.get("capacity_ml")!=stock or not profile.has("ceiling_ticks"):
        return _refused("SOURCE_PROFILE_MISMATCH",{"profile_status":profile.get("status","MISSING"),"expected_stock_ml":stock,"profile_capacity_ml":profile.get("capacity_ml",-1)})
    var cap:=float(profile.ceiling_ticks)/16.0
    var basin_level:=float(basins[0].get("height_m",INF))
    var source_level:=float(base.get("source_height_m",INF))
    if not is_finite(cap) or not is_finite(basin_level) or not is_finite(source_level) or basins[0].get("stock_ml")!=stock or basins[0].get("capacity_ml")!=stock or absf(basin_level-cap)>EPS or absf(source_level-cap)>EPS:
        return _refused("SOURCE_LEVEL_MISMATCH",{"profile_cap_m":cap,"ledger_level_m":base.get("source_height_m","MISSING")})
    var section: Dictionary=model.water_section(revision,generation,cap)
    var section_height:=float(section.get("height_m",INF))
    if section.get("status")!="OBSERVED_WATER_SECTION" or section.get("authorized",true) or section.get("certified",true) or section.get("revision")!=revision or section.get("generation")!=generation or not is_finite(section_height) or absf(section_height-cap)>EPS:
        return _refused("SOURCE_SECTION_MISMATCH",{"section_status":section.get("status","MISSING"),"cap_m":cap})
    var vertices: PackedVector3Array=section.get("vertices",PackedVector3Array())
    var result:=capture_planform(geo,vertices,cap,limit,revision,generation)
    if result.get("status")=="OBSERVED_FIXED_PLANFORM":
        result["vertices"]=vertices
        result["base_ml"]=stock
        result["section_source"]="RETIRED_NATIVE_WATER_MODEL"
    return result

# Covers every lattice root intersecting the original horizontal section.
# In the native six-tetrahedra interpolant, each Y gradient is a vertical
# lattice-edge difference. Nonnegative differences imply that rising at
# fixed XZ cannot enter solid from an already free top point.
static func capture_planform(geo: RefCounted,top: PackedVector3Array,cap: float,limit: float,revision: int,generation: int) -> Dictionary:
    if not is_instance_valid(geo) or not is_finite(cap) or not is_finite(limit) or limit<=cap or limit-cap>1.0 or generation<=0:
        return _refused("INVALID_ENVELOPE",{"cap_m":cap,"limit_m":limit})
    if top.is_empty() or top.size()%3!=0:
        return _refused("SOURCE_SECTION_EMPTY_OR_MALFORMED",{"vertices":top.size()})
    var lo:=top[0]
    var hi:=top[0]
    var area:=0.0
    for i in range(0,top.size(),3):
        for j in range(3):
            var v:=top[i+j]
            if not v.is_finite() or absf(v.y-cap)>0.0001:
                return _refused("SOURCE_SECTION_NONPLANAR",{"vertex_index":i+j,"cap_m":cap,"vertex":v})
            lo=lo.min(v)
            hi=hi.max(v)
        area+=absf((top[i+1]-top[i]).cross(top[i+2]-top[i]).y)*0.5
    if not is_finite(area) or area<=EPS:
        return _refused("SOURCE_SECTION_ZERO_AREA",{"area_m2":area})
    var origin:=Vector3i(floori(lo.x),floori(cap),floori(lo.z))
    var upper:=Vector3i(ceili(hi.x),ceili(limit),ceili(hi.z))
    var size:=upper-origin+Vector3i.ONE
    if size.x<2 or size.y<2 or size.z<2 or int(size.x)*size.y*size.z>MAX_SAMPLES:
        return _refused("ENVELOPE_SAMPLE_LIMIT",{"origin":origin,"size":size})
    var field: Dictionary=geo.capture_field(origin,size)
    if not field.get("available",false):
        return _refused("SDF_CAPTURE_UNAVAILABLE",{"origin":origin,"size":size,"capture_revision":field.get("revision",-1),"capture_generation":field.get("generation",0)})
    if field.get("origin")!=origin or field.get("size")!=size or field.get("revision")!=revision or field.get("generation")!=generation:
        return _refused("SDF_CAPTURE_MISMATCH",{"origin":origin,"size":size,"capture_revision":field.get("revision",-1),"capture_generation":field.get("generation",0)})
    var bytes: PackedByteArray=field.get("bytes",PackedByteArray())
    if bytes.size()!=size.x*size.y*size.z*2:
        return _refused("SDF_BYTE_COUNT_MISMATCH",{"origin":origin,"size":size,"bytes":bytes.size()})
    var violation:=first_decreasing_edge(bytes,size)
    if not violation.is_empty():
        violation["grid_point"]=origin+Vector3i(violation.local_point)
        return _refused("SDF_NONMONOTONE_Y",violation)
    if geo.revision!=revision or not geo._generation_matches(generation):
        return _refused("SDF_EPOCH_CHANGED",{"origin":origin,"size":size})
    return {"status":"OBSERVED_FIXED_PLANFORM","area_m2":area,"cap_m":cap,"limit_m":limit,"revision":revision,"generation":generation,"samples":int(bytes.size()/2),"authorized":false,"certified":false}

# Only called after exact size validation; witness the first decreasing
# vertical edge. The monotonicity threshold and signed decode are unchanged.
static func first_decreasing_edge(bytes: PackedByteArray,size: Vector3i) -> Dictionary:
    for z in range(size.z):
        for x in range(size.x):
            var offset:=2*((z*size.x+x)*size.y)
            var previous:=maxi(-32767,bytes.decode_s16(offset))
            for y in range(1,size.y):
                var value:=maxi(-32767,bytes.decode_s16(offset+2*y))
                if value<previous:
                    return {"local_point":Vector3i(x,y-1,z),"lower_raw":previous,"upper_raw":value}
                previous=value
    return {}

func begin(proof: Dictionary,top: PackedVector3Array,base_ml: int,sections: Array[Dictionary],revision: int,generation: int) -> bool:
    if _ready or base_ml<=0 or base_ml>MAX_STOCK or sections.size()<1 or sections.size()>16 or proof.get("status")!="OBSERVED_FIXED_PLANFORM" or proof.get("revision")!=revision or proof.get("generation")!=generation or proof.get("authorized",true) or proof.get("certified",true):
        return false
    var area:=float(proof.get("area_m2",0.0))
    var cap:=float(proof.get("cap_m",NAN))
    var limit:=float(proof.get("limit_m",NAN))
    var first: Vector3=sections[0].get("crest",Vector3.INF)
    if not first.is_finite() or not is_finite(area) or area<=0.0 or not is_finite(cap) or not is_finite(limit) or cap>first.y or limit<=first.y or limit-cap>1.0 or top.is_empty() or top.size()%3!=0:
        return false
    var maximum: float=area*(limit-cap)*1000000.0
    if not is_finite(maximum) or maximum<1.0 or maximum>MAX_STOCK-base_ml:
        return false
    var seen: Array[Vector3]=[]
    for section in sections:
        var crest: Vector3=section.get("crest",Vector3.INF)
        if not crest.is_finite() or absf(crest.y-first.y)>EPS or seen.has(crest):
            return false
        var rating:=RATING.evaluate(section,limit,crest.y,9.81,1000.0,1.0,revision,generation)
        if rating.get("status")!="ESTIMATED_FREE_DISCHARGE":
            return false
        seen.append(crest)
    _base_ml=base_ml
    _area=area
    _cap=cap
    _crest=first.y
    _limit_ml=floori(maximum)
    _crest_ml=ceili(area*(_crest-cap)*1000000.0)
    _revision=revision
    _generation=generation
    _sections=sections.duplicate(true)
    _footprint=top.duplicate()
    _out.resize(sections.size())
    _q.resize(sections.size())
    _fraction.resize(sections.size())
    _ready=true
    return true

# Attach only before any new input. Existing source ledger and stock stay
# unchanged across the switch from a fixed footprint to an observed curve.
func attach_expanded(proof: Dictionary) -> bool:
    if not _ready or _tick!=0 or is_instance_valid(_expanded_model) or proof.get("status")!="OBSERVED_EXPANDED_SHORELINE" or proof.get("revision")!=_revision or proof.get("generation")!=_generation or proof.get("base_ml")!=_base_ml or int(proof.get("cap_tick",0))!=roundi(_cap*16.0):
        return false
    var curve: PackedInt64Array=proof.get("extra_curve_ml",PackedInt64Array())
    var model: RefCounted=proof.get("model")
    if curve.size()<2 or curve[0]!=0 or curve[-1]>MAX_STOCK-_base_ml or not is_instance_valid(model) or not model.has_method("water_section"):
        return false
    for i in range(1,curve.size()):
        if curve[i]<=curve[i-1]:
            return false
    var crest_index:=roundi((_crest-_cap)*16.0)
    if absf(float(crest_index)/16.0-(_crest-_cap))>EPS or crest_index<0 or crest_index>=curve.size()-1 or absf(_cap+float(curve.size()-1)/16.0-(_cap+float(_limit_ml)/(_area*1000000.0)))>EPS:
        return false
    _extra_curve=curve.duplicate()
    _expanded_model=model
    _limit_ml=curve[-1]
    _crest_ml=curve[crest_index]
    return true

func expanded_model() -> RefCounted:
    return _expanded_model

func _height_for(stock: int) -> float:
    if _extra_curve.is_empty():
        return _cap+float(stock)/(_area*1000000.0)
    if stock>=_extra_curve[-1]:
        return _cap+float(_extra_curve.size()-1)/16.0
    var lo:=0
    var hi:=_extra_curve.size()-1
    while hi-lo>1:
        var mid: int=(lo+hi)>>1
        if _extra_curve[mid]<=stock:
            lo=mid
        else:
            hi=mid
    return _cap+(float(lo)+float(stock-_extra_curve[lo])/float(_extra_curve[hi]-_extra_curve[lo]))/16.0

func height() -> float:
    return _height_for(_extra_ml)

func water() -> PackedVector3Array:
    var h:=height()
    if is_instance_valid(_expanded_model):
        var section: Dictionary=_expanded_model.water_section(_revision,_generation,h)
        if section.get("status")!="OBSERVED_WATER_SECTION":
            return PackedVector3Array()
        return section.get("vertices",PackedVector3Array())
    var vertices:=_footprint.duplicate()
    for i in range(vertices.size()):
        vertices[i].y=h
    return vertices

# Explicit fixed 100ms simulation tick. Simultaneous port demands share
# available stock above the common crest; the unaccepted dose never enters.
# Cumulative port accounts are boundary export, NOT destination basin stock.
func step(request_ml: int,revision: int,generation: int,room: PackedInt64Array=PackedInt64Array(),tails: PackedFloat64Array=PackedFloat64Array(),handoff: Callable=Callable()) -> bool:
    if not _ready or revision!=_revision or generation!=_generation or request_ml<0 or request_ml>MAX_STOCK or _accepted_ml>MAX_STOCK-_base_ml-request_ml or _rejected_ml>MAX_STOCK-request_ml:
        return false
    var coupled:=not room.is_empty() or not tails.is_empty() or handoff.is_valid()
    if coupled and (room.size()!=_sections.size() or tails.size()!=_sections.size() or not handoff.is_valid()):
        return false
    var admitted:=mini(request_ml,_limit_ml-_extra_ml)
    var staged:=_extra_ml+admitted
    var level:=_height_for(staged)
    var available:=maxi(0,staged-_crest_ml)
    var demands:=PackedInt64Array()
    var fractions:=PackedFloat64Array()
    var demand_total:=0
    for i in range(_sections.size()):
        var section:=_sections[i]
        var tail:=_crest
        if coupled:
            tail=tails[i]
            if room[i]<0 or not is_finite(tail) or tail>_crest:
                return false
        var r:=RATING.evaluate(section,level,tail,9.81,1000.0,1.0,revision,generation)
        if r.get("status") not in ["ESTIMATED_FREE_DISCHARGE","ZERO_FORWARD_FLOW"]:
            return false
        var exact:=float(r.q_m3_s)*DT*1000000.0+_fraction[i]
        if not is_finite(exact) or exact<0.0 or exact>MAX_STOCK:
            return false
        var demand:=floori(exact)
        var bounded:=mini(demand,room[i]) if coupled else demand
        demands.append(bounded)
        fractions.append(exact-float(demand) if available>0 and (not coupled or room[i]>bounded) else 0.0)
        demand_total+=demand
    var moved:=PackedInt64Array()
    moved.resize(demands.size())
    var total:=0
    for i in range(demands.size()):
        moved[i]=demands[i] if demand_total<=available else floori(float(demands[i])*float(available)/float(demand_total))
        moved[i]=mini(moved[i],mini(demands[i],available-total))
        total+=moved[i]
    # Rotate tie allocation; never assign more than demand or available.
    for j in range(demands.size()):
        var i:=(_tick+j)%demands.size()
        if total<available and moved[i]<demands[i]:
            moved[i]+=1
            total+=1
    # Native admission is the transaction boundary. A refused reservation
    # leaves the source stock, fractions and cumulative export untouched.
    if coupled and total>0 and not bool(handoff.call(moved)):
        return false
    _evaluated_level=level
    _extra_ml=staged-total
    _accepted_ml+=admitted
    _rejected_ml+=request_ml-admitted
    _fraction=fractions
    for i in range(moved.size()):
        _out[i]+=moved[i]
        _q[i]=float(moved[i])/(DT*1000.0)
    _tick+=1
    return state().conserved

func state() -> Dictionary:
    var exported:=0
    for value in _out:
        exported+=value
    return {"tick":_tick,"area_m2":_area,"expanded":not _extra_curve.is_empty(),"evaluated_level_m":_evaluated_level,"level_m":height(),"head_m":maxf(0.0,height()-_crest),"base_ml":_base_ml,"extra_ml":_extra_ml,"stock_ml":_base_ml+_extra_ml,"input_ml":_base_ml+_accepted_ml,"accepted_ml":_accepted_ml,"rejected_ml":_rejected_ml,"port_ml":_out.duplicate(),"port_lps":_q.duplicate(),"exported_ml":exported,"conserved":_ready and _extra_ml>=0 and _extra_ml<=_limit_ml and _extra_ml+exported==_accepted_ml,"authorized":false,"certified":false,"transfer_authorized":false}
