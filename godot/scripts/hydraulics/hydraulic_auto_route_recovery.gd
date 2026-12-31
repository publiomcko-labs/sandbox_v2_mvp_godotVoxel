extends RefCounted
# Bounded local ray alternatives on the SAME native plane. No DOM rebuild,
# no bank extrapolation, no movement of the canonical mouth.
const REPAIR=preload("res://scripts/hydraulics/hydraulic_auto_route_revision.gd")
const RAYS=preload("res://scripts/hydraulics/hydraulic_variable_route.gd")
const OVERFLOW=preload("res://scripts/hydraulics/hydraulic_overflow_launch.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const STEP:=0.25
const MAX_SIDE:=128
const MAX_ALTERNATIVES:=96
class Column extends RefCounted:
    var sampler: RefCounted
    var anchor_y: float
    func _height(xz: Vector2) -> float:
        if not sampler._live():
            return NAN
        return sampler._floor(Vector3(xz.x,anchor_y,xz.y))

var sampler:=REPAIR.new()
var rays=RAYS.new()
var section: Dictionary={}
var result: Dictionary={}
var _state:="CUT"
var _left:=PackedFloat64Array()
var _right:=PackedFloat64Array()
var _side:=-1
var _index:=0
var _limits:=Vector2i.ZERO
var _opts: Array[Dictionary]=[]
var _option:=0
var _span:=1
var _model: RefCounted

func begin(geo: RefCounted,s: Dictionary,r: int,g: int,model: RefCounted=null) -> bool:
    _model=model
    section=s.duplicate(true)
    var faces: PackedFloat64Array=s.get("native_faces",PackedFloat64Array())
    if faces.is_empty() or not s.get("anchor",Vector3.INF).is_finite() or not is_finite(float(s.get("sill_m",NAN))):
        return false
    var lo:=0.0
    var hi:=0.0
    for k in range(0,faces.size(),7):
        for j in [0,2,4]:
            lo=minf(lo,faces[k+j])
            hi=maxf(hi,faces[k+j])
    _limits=Vector2i(ceili(-lo/STEP)+1,ceili(hi/STEP)+1)
    if maxi(_limits.x,_limits.y)>MAX_SIDE:
        return false
    # The sampler is only used for its exact current-epoch local columns
    # and chord checks. The seed path is not an accepted route.
    var a: Vector3=s.anchor
    var dirty: Array[AABB]=[AABB(a-Vector3.ONE,Vector3.ONE*2.0)]
    return sampler.begin(geo,PackedVector3Array([a,a+Vector3.RIGHT]),dirty,r,g,float(s.level_m),true)

func _height(xz: Vector2) -> float:
    if not sampler._live():
        return NAN
    return sampler._floor(Vector3(xz.x,float(section.anchor.y),xz.y))

func _finish(reason: String) -> bool:
    result={"status":"INCONCLUSIVE","reason":reason,"cells":sampler._tiles.size()}
    return true

func work(budget: int=12,time_us: int=2000) -> bool:
    if not result.is_empty():
        return true
    if not sampler._live():
        return _finish("STALE")
    var deadline:=Time.get_ticks_usec()+maxi(1,time_us)
    if _state=="RAYS":
        if not rays.work(budget,time_us):
            return false
        if rays.result.status!="OBSERVED":
            return _finish("NO_LOCAL_RAY")
        _opts.append(rays.result)
        _opts.append_array(rays.result.get("alternatives",[]))
        _state="VERIFY"
        return false
    for op in maxi(1,budget):
        if Time.get_ticks_usec()>=deadline:
            break
        if _state=="CUT":
            var a: Vector3=section.anchor
            var at:=Vector2(a.x,a.z)+Vector2(section.normal)*float(_side*_index)*STEP
            var h:=_height(at)
            # Unknown cannot become a launch point. Native support is also
            # required independently, even if a different wet ray exists.
            if not is_finite(h) or not RATING.supports(section.native_faces,float(_side*_index)*STEP,h,float(section.level_m)):
                h=INF
            if _side<0:
                _left.append(h)
            else:
                _right.append(h)
            _index+=1
            if _index>(_limits.x if _side<0 else _limits.y):
                if _side<0:
                    _side=1
                    _index=0
                else:
                    section.left=_left
                    section.right=_right
                    section.step_m=STEP
                    var column:=Column.new()
                    column.sampler=sampler
                    column.anchor_y=section.anchor.y
                    if not rays.begin(column,section,{},true):
                        return _finish("NO_NATIVE_WET_START")
                    _state="RAYS"
                    return false
        elif _state=="VERIFY":
            if _option>=mini(_opts.size(),MAX_ALTERNATIVES):
                return _finish("NO_EXACT_LOCAL_CONNECTOR")
            var candidate:=_opts[_option]
            var path: PackedVector3Array=candidate.path
            if _span>=path.size():
                var next:=section.duplicate(true)
                next.route_outlet_index=candidate.outlet_index
                next.control_m=candidate.control_m
                if is_instance_valid(_model) and OVERFLOW.plans_after_crest(next,path,_model,sampler._revision,sampler._generation).is_empty():
                    _option+=1
                    _span=1
                    continue
                result={"status":"OBSERVED","path":path,"outlet_index":candidate.outlet_index,"control_m":candidate.control_m,"cells":sampler._tiles.size(),"reason":"LOCAL_ALTERNATE_RAY","left":_left.duplicate(),"right":_right.duplicate(),"step_m":STEP}
                # Avoid an owner/reference cycle through RAYS._job.
                rays._job=null
                return true
            if not sampler._free(path[_span-1],path[_span]):
                _option+=1
                _span=1
            else:
                _span+=1
    return false
