extends SceneTree
const PARTITION=preload("res://scripts/hydraulics/hydraulic_variable_partition.gd")
const DRIVER=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const ROUTE=preload("res://scripts/hydraulics/hydraulic_variable_route.gd")

func _initialize() -> void:
    call_deferred("_run")

func section(x: float) -> Dictionary:
    return {"status":"OBSERVED_ADAPTIVE_SECTION","anchor":Vector3(x,0,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"sill_m":0.0,"control_m":0.0,"level_m":1.0,"step_m":0.25,"left":PackedFloat64Array([0.,0.,0.,0.,0.,0.5,1.1]),"right":PackedFloat64Array([0.,0.,0.,0.,0.,0.5,1.1]),"left_span_m":1.5,"right_span_m":1.5,"route_outlet_index":1}

func receipt(x: float,z: float,up: float=1.0) -> Dictionary:
    return {"path":PackedVector3Array([Vector3(x-up,-0.05,z),Vector3(x,0,z),Vector3(x+2,-0.05,z)]),"control_m":0.0,"outlet_index":1}

func face(lo: float,hi: float) -> PackedFloat64Array:
    return PackedFloat64Array([lo,0,hi,0,hi,1,0,lo,0,hi,1,lo,1,0])

class Geo extends RefCounted:
    var revision:=0
    func _generation_matches(g: int) -> bool:
        return g==1

class Bed extends RefCounted:
    var x: float
    var unknown_right: bool
    func _init(center: float,unknown: bool=false) -> void:
        x=center
        unknown_right=unknown
    func _height(p: Vector2) -> float:
        if unknown_right and p.x>x+2.25:
            return NAN
        # broad saddle, downhill both directions, known missing distant cells
        return -minf(absf(p.x-x)*0.08,0.3)

class Model extends RefCounted:
    func water_section(_r: int,_g: int,h: float) -> Dictionary:
        return {"status":"OBSERVED_WATER_SECTION","vertices":PackedVector3Array([Vector3(0,h,0),Vector3(1,h,0),Vector3(0,h,1)])}

class Probe extends RefCounted:
    var result: Dictionary
    var profile: Dictionary
    func step_implicit(_r: int,_g: int,_ops: int,_us: int) -> Dictionary:
        return result
    func implicit_profile(_r: int,_g: int) -> Dictionary:
        return profile
    func implicit_water_model(_r: int,_g: int) -> RefCounted:
        return Model.new()

class Trial extends DRIVER:
    var captures:=0
    var bad_prefix:=false
    var witness_only:=false
    var shape: PackedFloat64Array
    var target_profile: Dictionary
    func _capture() -> bool:
        captures+=1
        var p:=Probe.new()
        # Simulate native clipping of competing planes, then an actual
        # positive retained cut only for the supported single hypothesis.
        # The backend is a double; native receipts are not certified here.
        var areas:=PackedFloat64Array()
        var faces: Array=[]
        for i in _active:
            var retained:=_active.size()==1 and (i==1 or witness_only)
            areas.append(0.5 if retained else 0.0)
            faces.append(shape if retained else PackedFloat64Array())
        p.result={"status":"READY","section_cut_areas":areas,"section_cut_faces":faces}
        p.profile=target_profile.duplicate(true)
        p.profile.status="OBSERVED_PROFILE"
        if bad_prefix:
            p.profile.capacity_samples_ml[4]+=1
        _probe=p
        status="GEOMETRY"
        return true

func curve(cap: int) -> Dictionary:
    var samples:=PackedInt64Array()
    for i in cap+1:
        samples.append(i*1000)
    return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":0,"generation":1,"floor_ticks":0,"ceiling_ticks":cap,"capacity_samples_ml":samples,"capacity_ml":samples[-1],"origin":Vector3i(-3,0,-3),"size":Vector3i(7,3,7),"partitioned_control":true}

func driver_case(bad_prefix: bool,stale: bool=false,witness_only: bool=false) -> bool:
    var t:=Trial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t._candidate.assign([section(0.0),section(0.8)])
    t._paths.assign([receipt(0,-0.75).path,receipt(0.8,0.75,0.4).path])
    t._groups=[[0],[1]]
    t._group_choice.assign([0,0])
    t._active.assign([0,1])
    t.jobs.assign([Bed.new(0),Bed.new(0.8)])
    t._mouths.assign([{},{}])
    if witness_only:
        t.witness_only=true
        t._candidate.resize(1)
        t._paths.resize(1)
        t._groups=[[0]]
        t._group_choice.resize(1)
        t._active.resize(1)
        t.jobs.resize(1)
        t._mouths.resize(1)
    t._requested=16
    t._base=curve(8)
    t.base_model=Model.new()
    t.stock_ml=6000
    t.input_ml=6000
    t._lo=Vector3i(-3,0,-3)
    t._hi=Vector3i(3,2,3)
    t.shape=face(0.5,1.0)
    t.target_profile=curve(16)
    t.bad_prefix=bad_prefix
    t._capture()
    t.work() # initial occluded -> incremental route recovery
    if stale:
        t.geo.revision=1
    for i in 5000:
        if t.status in ["READY","BASE_ONLY","INCONCLUSIVE"]:
            break
        t.work()
    if t.stock_ml!=6000 or not t.conserved() or t.export_ml!=0:
        return false
    if bad_prefix or stale:
        return t.status!="READY" and t.profile.is_empty() and t.sections.is_empty()
    if witness_only:
        return t.status=="READY" and t.captures>=2 and t.distinct_cuts()==1 and t.routes[0]!=t._paths[0] and DRIVER.port_rate(t.sections[0],0.5).free_lps>0.0
    return t.status=="READY" and t.captures>=3 and t.distinct_cuts()==1 and t.canonical_index(0)==1 and t.canonical_index(1)==1 and t.routes.size()==2 and DRIVER.port_rate(t.sections[0],0.5).free_lps==0.0 and DRIVER.port_rate(t.sections[1],0.5).free_lps>0.0

func _run() -> void:
    var sections: Array[Dictionary]=[section(0),section(0.8)]
    var a:=receipt(0,-0.75)
    var b:=receipt(0.8,0.75,0.4)
    var alternative:=receipt(0,0.75)
    var options: Array=[[a,alternative],[b]]
    var plans:=PARTITION.recovery_hypotheses(sections,options,[[0],[1]])
    var retained: Array[int]=[1]
    var faces: Array=[face(.5,1)]
    var area:=PackedFloat64Array([.5])
    var proof:=PARTITION.reconcile(sections,options,[[1,0]],retained,area,faces)
    var reject:=PARTITION.reconcile(sections,[[a],[b]],[[1,0]],retained,area,faces)
    var displaced:=PARTITION.reconcile(sections,options,[[1,0]],retained,area,[face(-1,-.5)])
    # Nearby but independent route: stays entirely on the other side of
    # the representative rather than crossing its measured wet boundary.
    var independent:=receipt(-3,0.75)
    var no_group:=PARTITION.recovery_hypotheses(sections,[[independent],[b]],[[0],[1]])
    var ok: bool=plans.has([[1,0]]) and proof.ok and proof.owners=={1:1,0:1} and proof.routes[0]==alternative.path and not reject.ok and not displaced.ok and no_group.size()==1 and not sections[0].has("alias_of")
    # Positive native independent cuts remain independent; no forced alias.
    var both: Array[int]=[0,1]
    var independent_proof:=PARTITION.reconcile(sections,[[a],[b]],[[0],[1]],both,PackedFloat64Array([.5,.5]),[face(-1,-.5),face(.5,1)])
    ok=ok and independent_proof.ok and independent_proof.owners=={0:0,1:1}
    var r:=ROUTE.new()
    r.begin(Bed.new(0,true),sections[0],{},true)
    for i in 2000:
        if r.work(24,2000):
            break
    var alternatives: Array=r.result.get("alternatives",[])
    var varied:=false
    var no_unknown:=true
    for alt: Dictionary in alternatives:
        varied=varied or absf(float(alt.offset_m))>=0.5
        for pt: Vector3 in alt.path:
            no_unknown=no_unknown and pt.x<=2.25
    ok=ok and r.result.status=="OBSERVED" and alternatives.size()>1 and varied and no_unknown and r.result.unknown>0
    var driver_ok:=driver_case(false)
    var witness_driver:=driver_case(false,false,true)
    var prefix_guard:=driver_case(true)
    var epoch_guard:=driver_case(false,true)
    print("HYD AUTO CUT RECOVERY FOCAL ","PASS" if ok and driver_ok and witness_driver and prefix_guard and epoch_guard else "FAIL"," hypotheses=",plans," alternatives=",alternatives.size()," native_witness=",proof.ok," clipped_rejected=",not reject.ok," independent_retained=",independent_proof.ok," no_unknown=",no_unknown," driver=",driver_ok," alternate_witness_driver=",witness_driver," prefix_guard=",prefix_guard," stale_guard=",epoch_guard)
    quit(0 if ok and driver_ok and witness_driver and prefix_guard and epoch_guard else 1)
