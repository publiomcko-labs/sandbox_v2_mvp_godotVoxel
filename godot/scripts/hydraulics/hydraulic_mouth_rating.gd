extends RefCounted
# Provisional free-overflow rating at a locally observed terrain saddle.
# No stock, transfer authorization, global bottleneck or viscosity claim.
# Each lateral sample is a SDF-derived surface column on the 0.5m grid.
const STEP_M := 0.5
const MAX_SIDE_STEPS := 128
const DESIGN_HEAD_M := 0.5
const EPS := 0.00001
const MODEL := "IDEAL_CRITICAL_FREE_OVERFLOW"
var _rim: RefCounted
var _mouth: Dictionary
var _origin: Vector2i
var _normal: Vector2i
var _side: int=-1
var _step: int=1
var _left:=PackedFloat64Array()
var _right:=PackedFloat64Array()
var _status: String="PENDING"
var _reason: String=""

func _fail(reason: String) -> void:
    _status="INCONCLUSIVE"
    _reason=reason

func begin(rim: RefCounted,mouth: Dictionary,revision: int,generation: int) -> void:
    _rim=rim
    _mouth=mouth.duplicate(true)
    _left.clear()
    _right.clear()
    _side=-1
    _step=1
    _status="PENDING"
    _reason=""
    if not is_instance_valid(rim) or mouth.get("status")!="OBSERVED_LOCAL_RIM" or mouth.get("revision")!=revision or mouth.get("generation")!=generation or mouth.get("authorized",true) or mouth.get("certified",true):
        _fail("INVALID_OR_STALE_MOUTH")
        return
    var pos: Vector3=mouth.get("position",Vector3.INF)
    var launch: Vector3=mouth.get("launch_direction",Vector3.ZERO)
    var approach: Vector3=mouth.get("approach",Vector3.INF)
    if not pos.is_finite() or not launch.is_finite() or not approach.is_finite():
        _fail("INVALID_DIRECTION")
        return
    # The observed first outward step is cardinal. Do not approximate a
    # diagonal channel by a falsely wider axial cross section.
    var direction:=Vector2(launch.x,launch.z)
    if direction.length()<EPS or (absf(direction.x)>EPS and absf(direction.y)>EPS) or direction.dot(Vector2(pos.x-approach.x,pos.z-approach.z))<=0:
        _fail("NON_CARDINAL_OR_AMBIGUOUS_SECTION")
        return
    _normal=Vector2i(0,1) if absf(direction.x)>EPS else Vector2i(1,0)
    _origin=Vector2i(roundi(pos.x/STEP_M),roundi(pos.z/STEP_M))
    if Vector2(_origin).distance_to(Vector2(pos.x,pos.z)/STEP_M)>EPS:
        _fail("CREST_NOT_ON_CAPTURE_GRID")
        return
    var center: float=_rim._height(_origin,pos.y)
    if not is_finite(center) or absf(center-pos.y)>EPS:
        _fail("CREST_HEIGHT_UNAVAILABLE")
        return
    _left.append(center)
    _right.append(center)

func work(budget: int=16,time_us: int=1000) -> bool:
    if _status!="PENDING":
        return true
    var deadline:=Time.get_ticks_usec()+maxi(1,time_us)
    for i in range(maxi(1,budget)):
        if Time.get_ticks_usec()>=deadline:
            break
        var crest: Vector3=_mouth.position
        var h: float=_rim._height(_origin+_normal*_side*_step,crest.y)
        if not is_finite(h):
            _fail("UNKNOWN_SECTION")
            break
        if h<crest.y-EPS:
            _fail("LOWER_TRANSVERSE_SURFACE")
            break
        if _side<0:
            _left.append(h)
        else:
            _right.append(h)
        if h>=crest.y+DESIGN_HEAD_M:
            if _side>0:
                _status="OBSERVED_SECTION"
                break
            _side=1
            _step=1
        elif _step>=MAX_SIDE_STEPS:
            _fail("BANK_NOT_FOUND_WITHIN_SECTION_BUDGET")
            break
        else:
            _step+=1
    return _status!="PENDING"

func result() -> Dictionary:
    var crest: Vector3=_mouth.get("position",Vector3.INF)
    var points:=PackedVector3Array()
    if _status=="OBSERVED_SECTION":
        for i in range(_left.size()-1,0,-1):
            points.append(Vector3(crest.x-float(_normal.x*i)*STEP_M,_left[i],crest.z-float(_normal.y*i)*STEP_M))
        for i in range(_right.size()):
            points.append(Vector3(crest.x+float(_normal.x*i)*STEP_M,_right[i],crest.z+float(_normal.y*i)*STEP_M))
    return {"status":_status,"reason":_reason,"model":MODEL,"revision":_mouth.get("revision",-1),"generation":_mouth.get("generation",0),"crest":crest,"max_head_m":DESIGN_HEAD_M,"step_m":STEP_M,"left":_left,"right":_right,"points":points,"authorized":false,"certified":false}

# Connected wet width, area and integral of local depth**1.5. Stop at
# first dry bank; do not include a disconnected lower pocket beyond it.
static func _side_integrals(heights: PackedFloat64Array,level: float,dx: float) -> PackedFloat64Array:
    var width:=0.0
    var area:=0.0
    var integral:=0.0
    for i in range(heights.size()-1):
        var d0:=level-heights[i]
        if d0<=0.0:
            break
        var d1:=level-heights[i+1]
        var span:=dx
        var bank:=d1<=0.0
        if bank:
            span*=d0/(d0-d1)
            d1=0.0
        width+=span
        area+=span*(d0+d1)*0.5
        if absf(d1-d0)<=1e-9:
            integral+=span*pow(0.5*(d0+d1),1.5)
        else:
            integral+=span*0.4*(pow(d1,2.5)-pow(d0,2.5))/(d1-d0)
        if bank:
            break
    return PackedFloat64Array([width,area,integral])

# Ideal critical-depth free overflow: y_c=2/3*(upstream level-bed).
# Q = Cd * sqrt(g)*(2/3)^1.5 * integral(depth^1.5 dx).
# Density converts volume rate to mass rate; viscosity/friction/backwater
# are not modeled. For unknown tailwater, caller must explicitly label the
# result a hypothetical free-discharge curve, not an observed actual rate.
static func evaluate(section: Dictionary,upstream_m: float,downstream_m: float,gravity: float,density: float,coefficient: float,revision: int,generation: int) -> Dictionary:
    if section.get("status")!="OBSERVED_SECTION" or section.get("revision")!=revision or section.get("generation")!=generation or section.get("authorized",true) or section.get("certified",true):
        return {"status":"INCONCLUSIVE","reason":"SECTION_INVALID_OR_STALE"}
    if not is_finite(upstream_m) or not is_finite(downstream_m) or not is_finite(gravity) or gravity<=0.0 or not is_finite(density) or density<=0.0 or not is_finite(coefficient) or coefficient<=0.0 or coefficient>1.0:
        return {"status":"INCONCLUSIVE","reason":"INVALID_MATERIAL_OR_LEVEL"}
    var crest: Vector3=section.get("crest",Vector3.INF)
    if not crest.is_finite() or float(section.get("step_m",0.0))!=STEP_M or float(section.get("max_head_m",0.0))!=DESIGN_HEAD_M:
        return {"status":"INCONCLUSIVE","reason":"SECTION_GEOMETRY_INVALID"}
    var left: PackedFloat64Array=section.get("left",PackedFloat64Array())
    var right: PackedFloat64Array=section.get("right",PackedFloat64Array())
    for side in [left,right]:
        if side.size()<2 or side.size()>MAX_SIDE_STEPS+1 or absf(side[0]-crest.y)>EPS or side[-1]<crest.y+DESIGN_HEAD_M:
            return {"status":"INCONCLUSIVE","reason":"UNKNOWN_BANK"}
        for height: float in side:
            if not is_finite(height) or height<crest.y-EPS:
                return {"status":"INCONCLUSIVE","reason":"SECTION_GEOMETRY_INVALID"}
    var head:=upstream_m-crest.y
    if head>float(section.max_head_m)+EPS:
        return {"status":"INCONCLUSIVE","reason":"ABOVE_OBSERVED_BANKS"}
    if head<=0.0 or downstream_m>=upstream_m:
        return {"status":"ZERO_FORWARD_FLOW","head_m":maxf(0.0,head),"q_m3_s":0.0,"q_l_s":0.0,"mass_kg_s":0.0,"width_m":0.0,"area_m2":0.0}
    if downstream_m>crest.y:
        return {"status":"INCONCLUSIVE","reason":"SUBMERGED_OUTLET"}
    if left.size()<2 or right.size()<2 or left[-1]<upstream_m or right[-1]<upstream_m:
        return {"status":"INCONCLUSIVE","reason":"UNKNOWN_BANK"}
    var a:=_side_integrals(left,upstream_m,float(section.step_m))
    var b:=_side_integrals(right,upstream_m,float(section.step_m))
    var q:=coefficient*sqrt(gravity)*pow(2.0/3.0,1.5)*(a[2]+b[2])
    if not is_finite(q) or q<0.0 or not is_finite(q*density):
        return {"status":"INCONCLUSIVE","reason":"NUMERIC_RANGE"}
    return {"status":"ESTIMATED_FREE_DISCHARGE","head_m":head,"q_m3_s":q,"q_l_s":q*1000.0,"mass_kg_s":q*density,"width_m":a[0]+b[0],"area_m2":a[1]+b[1],"coefficient":coefficient,"authorized":false,"certified":false}
