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

# Covers every lattice root intersecting the original horizontal section.
# In the native six-tetrahedra interpolant, each Y gradient is a vertical
# lattice-edge difference. Nonnegative differences imply that rising at
# fixed XZ cannot enter solid from an already free top point.
static func capture_planform(geo: RefCounted,top: PackedVector3Array,cap: float,limit: float,revision: int,generation: int) -> Dictionary:
    if not is_instance_valid(geo) or top.is_empty() or top.size()%3!=0 or not is_finite(cap) or not is_finite(limit) or limit<=cap or limit-cap>1.0 or generation<=0:
        return {}
    var lo:=top[0]
    var hi:=top[0]
    var area:=0.0
    for i in range(0,top.size(),3):
        for j in range(3):
            var v:=top[i+j]
            if not v.is_finite() or absf(v.y-cap)>0.0001:
                return {}
            lo=lo.min(v)
            hi=hi.max(v)
        area+=absf((top[i+1]-top[i]).cross(top[i+2]-top[i]).y)*0.5
    if not is_finite(area) or area<=EPS:
        return {}
    var origin:=Vector3i(floori(lo.x),floori(cap),floori(lo.z))
    var upper:=Vector3i(ceili(hi.x),ceili(limit),ceili(hi.z))
    var size:=upper-origin+Vector3i.ONE
    if size.x<2 or size.y<2 or size.z<2 or int(size.x)*size.y*size.z>MAX_SAMPLES:
        return {}
    var field: Dictionary=geo.capture_field(origin,size)
    if not field.get("available",false) or field.get("origin")!=origin or field.get("size")!=size or field.get("revision")!=revision or field.get("generation")!=generation:
        return {}
    var bytes: PackedByteArray=field.get("bytes",PackedByteArray())
    if bytes.size()!=size.x*size.y*size.z*2 or not monotone_y(bytes,size):
        return {}
    if geo.revision!=revision or not geo._generation_matches(generation):
        return {}
    return {"status":"OBSERVED_FIXED_PLANFORM","area_m2":area,"cap_m":cap,"limit_m":limit,"revision":revision,"generation":generation,"samples":int(bytes.size()/2),"authorized":false,"certified":false}

static func monotone_y(bytes: PackedByteArray,size: Vector3i) -> bool:
    if size.x<2 or size.y<2 or size.z<2 or bytes.size()!=size.x*size.y*size.z*2:
        return false
    for z in range(size.z):
        for x in range(size.x):
            var offset:=2*((z*size.x+x)*size.y)
            var previous:=maxi(-32767,bytes.decode_s16(offset))
            for y in range(1,size.y):
                var value:=maxi(-32767,bytes.decode_s16(offset+2*y))
                if value<previous:
                    return false
                previous=value
    return true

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

func height() -> float:
    return _cap+float(_extra_ml)/(_area*1000000.0)

func water() -> PackedVector3Array:
    var vertices:=_footprint.duplicate()
    var h:=height()
    for i in range(vertices.size()):
        vertices[i].y=h
    return vertices

# Explicit fixed 100ms simulation tick. Simultaneous port demands share
# available stock above the common crest; the unaccepted dose never enters.
# Cumulative port accounts are boundary export, NOT destination basin stock.
func step(request_ml: int,revision: int,generation: int) -> bool:
    if not _ready or revision!=_revision or generation!=_generation or request_ml<0 or request_ml>MAX_STOCK or _accepted_ml>MAX_STOCK-_base_ml-request_ml or _rejected_ml>MAX_STOCK-request_ml:
        return false
    var admitted:=mini(request_ml,_limit_ml-_extra_ml)
    var staged:=_extra_ml+admitted
    var level:=_cap+float(staged)/(_area*1000000.0)
    var available:=maxi(0,staged-_crest_ml)
    var demands:=PackedInt64Array()
    var fractions:=PackedFloat64Array()
    var demand_total:=0
    for i in range(_sections.size()):
        var section:=_sections[i]
        var r:=RATING.evaluate(section,level,_crest,9.81,1000.0,1.0,revision,generation)
        if r.get("status") not in ["ESTIMATED_FREE_DISCHARGE","ZERO_FORWARD_FLOW"]:
            return false
        var exact:=float(r.q_m3_s)*DT*1000000.0+_fraction[i]
        if not is_finite(exact) or exact<0.0 or exact>MAX_STOCK:
            return false
        var demand:=floori(exact)
        demands.append(demand)
        fractions.append(exact-float(demand) if available>0 else 0.0)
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
    return {"tick":_tick,"area_m2":_area,"level_m":height(),"head_m":maxf(0.0,height()-_crest),"base_ml":_base_ml,"extra_ml":_extra_ml,"stock_ml":_base_ml+_extra_ml,"input_ml":_base_ml+_accepted_ml,"accepted_ml":_accepted_ml,"rejected_ml":_rejected_ml,"port_ml":_out.duplicate(),"port_lps":_q.duplicate(),"exported_ml":exported,"conserved":_ready and _extra_ml>=0 and _extra_ml<=_limit_ml and _extra_ml+exported==_accepted_ml,"authorized":false,"certified":false,"transfer_authorized":false}
