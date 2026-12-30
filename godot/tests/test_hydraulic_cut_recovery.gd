extends SceneTree
const PARTITION=preload("res://scripts/hydraulics/hydraulic_variable_partition.gd")
const DRIVER=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const ROUTE=preload("res://scripts/hydraulics/hydraulic_variable_route.gd")

func _initialize() -> void:
    call_deferred("_run")

func section(x: float) -> Dictionary:
    return {"status":"OBSERVED_ADAPTIVE_SECTION","anchor":Vector3(x,0,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"sill_m":0.0,"control_m":0.0,"level_m":1.0,"step_m":0.25,"left":PackedFloat64Array([0.,0.,0.,0.,0.,0.5,1.1]),"right":PackedFloat64Array([0.,0.,0.,0.,0.,0.5,1.1]),"left_span_m":1.5,"right_span_m":1.5,"route_outlet_index":1,"points":PackedVector3Array([Vector3(x,1,-1.5),Vector3(x,1,1.5)])}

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

# The same terrain epoch must not resurrect an alias when the water
# reaches a new cap. Model double deliberately rejects competing cuts.
func extension_case(bad_prefix: bool,occluded: bool=false) -> bool:
    var t:=Trial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t.model_revision=0
    t.model=Model.new()
    t.profile=curve(16)
    t._base=curve(8)
    t.limit_ticks=16
    t._requested=24
    t._same_epoch_extension=true
    t.stock_ml=15000
    t.input_ml=15000
    t.sections.assign([section(0.0),section(0.8)])
    t.sections[0].alias_of=1
    t.routes.assign([receipt(0,0.75).path,receipt(0.8,0.75,0.4).path])
    t._candidate.assign(t.sections.duplicate(true))
    t._candidate[1].level_m=1.5
    t._candidate[1].left=PackedFloat64Array([0.,0.,0.,0.,0.,0.5,1.6])
    t._candidate[1].right=t._candidate[1].left.duplicate()
    t._paths.assign(t.routes.duplicate())
    t._lo=Vector3i(-3,0,-3)
    t._hi=Vector3i(3,2,3)
    t.shape=face(0.5,1.0)
    t.target_profile=curve(24)
    t.bad_prefix=bad_prefix
    if occluded:
        # Area inconsistent with face receipt must fail, not switch owner.
        t.shape=PackedFloat64Array()
    if not t._start_cuts() or t._active!=[1]:
        return false
    t.work()
    if t.stock_ml!=15000 or not t.conserved() or t.captures!=1 or t.canonical_index(0)!=1:
        return false
    if bad_prefix or occluded:
        return t.status!="READY" and t.profile.ceiling_ticks==16
    return t.status=="READY" and t.profile.ceiling_ticks==24 and t.sections[1].control_m==0.0 and t.distinct_cuts()==1 and DRIVER.port_rate(t.sections[1],1.25).free_lps>DRIVER.port_rate(t.sections[1],0.5).free_lps

# Actual inventory search at the last admitted shoreline. A higher saddle
# with connected outward descent is discovered; a wall or unknown exterior
# is never promoted to a mouth merely because capture reached a limit.
class Shore extends RefCounted:
    func water_covers(_r: int,_g: int,p: Vector3) -> bool:
        return p.x>=0.0 and p.x<=0.5 and absf(p.z)<=0.5

class HigherRim extends RefCounted:
    var blocked:=false
    var unknown:=false
    func _height(id: Vector2i,_level: float) -> float:
        if abs(id.y)>1 or id.x<0:
            return 2.0
        if id.x<=1:
            return 0.9
        if id.x==2:
            return 1.04
        if unknown:
            return NAN
        return 1.3 if blocked else maxf(0.4,1.04-float(id.x-2)*0.15)

func inventory_case(blocked: bool=false,unknown: bool=false) -> bool:
    var scan:=DRIVER.INVENTORY.new()
    var rim:=HigherRim.new()
    rim.blocked=blocked
    rim.unknown=unknown
    scan.begin(rim,Shore.new(),PackedVector3Array([Vector3(0,1,-0.5),Vector3(0.5,1,0),Vector3(0.5,1,0.5)]),{},0,1,16,false)
    for i in 200:
        if scan.work(64,1500):
            break
    var receipt: Dictionary=scan.result()
    if receipt.status!="OBSERVED_LOCAL_INVENTORY":
        return false
    if blocked or unknown:
        return receipt.mouths.is_empty()
    if receipt.mouths.size()!=1:
        return false
    var m: Dictionary=receipt.mouths[0]
    return m.position.x==1.0 and m.position.y>1.0 and m.downstream.y<m.position.y-0.19 and not m.authorized

class OutletReceipt extends RefCounted:
    var mouths: Array[Dictionary]=[]
    func work(_n: int,_us: int) -> bool:
        return true
    func result() -> Dictionary:
        return {"mouths":mouths,"partial":true,"samples":10}

class ScanTrial extends DRIVER:
    var requested:=0
    func _request(wanted: int) -> bool:
        requested=wanted
        return true

func outlet_case() -> bool:
    var t:=ScanTrial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t.model_revision=0
    t.model=Model.new()
    t.profile=curve(16)
    t._base=curve(8)
    t.limit_ticks=16
    t._same_epoch_extension=true
    t.bank_recovery_enabled=true
    t.sections.assign([section(0)])
    t._mouths.assign([{"position":Vector3.ZERO}])
    t.jobs.append(Bed.new(0))
    t.stock_ml=15000
    t.input_ml=15000
    t.port_ml.resize(1)
    t._frontier_activation_m=1.03
    if not t._start_outlet_scan() or t.status!="OUTLET_SCAN" or t._start_outlet_scan():
        return false
    var fake:=OutletReceipt.new()
    fake.mouths.assign([{"position":Vector3.ZERO},{"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"position":Vector3(5,1.04,0),"approach":Vector3(4.5,0.9,0),"downstream":Vector3(5.5,0.7,0),"revision":0,"generation":1}])
    t._outlet_scan=fake
    if not t._work_outlet_scan() or t.requested!=19 or t.jobs.size()!=2 or t.port_ml.size()!=2 or t.sections.size()!=1 or t.stock_ml!=15000 or not t.conserved():
        return false
    var measured: Array[Dictionary]=[section(0),section(5)]
    var paths: Array[PackedVector3Array]=[receipt(0,0).path,receipt(5,0).path]
    var group:=PARTITION.committed_groups(t.sections,measured,paths)
    return group==[[0],[1]] and t.profile.ceiling_ticks==16 and not t._start_outlet_scan()

func crest_case() -> bool:
    var sample:={"reason":"NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE","anchor_locked":true,"bank_side":-1,"left":PackedFloat64Array([0.5,0.8,1.03,0.98,0.88,0.8]),"step_m":0.25,"anchor":Vector3.ZERO,"forward":Vector2.RIGHT,"normal":Vector2(0,1)}
    var witness:=DRIVER.MOUTH.observed_bank_crest(sample,1.0)
    if witness.is_empty() or witness.side!=-1 or absf(float(witness.peak_m)-1.03)>0.00001:
        return false
    sample.reason="SDF_CELL_UNAVAILABLE"
    if not DRIVER.MOUTH.observed_bank_crest(sample,1.0).is_empty():
        return false
    sample.reason="NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE"
    sample.left=PackedFloat64Array([0.5,0.8,0.9,1.0,1.02,1.03])
    if not DRIVER.MOUTH.observed_bank_crest(sample,1.0).is_empty():
        return false
    sample.left=PackedFloat64Array([0.5,0.8,1.03,0.98,NAN,0.8])
    return DRIVER.MOUTH.observed_bank_crest(sample,1.0).is_empty()

class RidgeMouth extends DRIVER.MOUTH:
    func _height(p: Vector2) -> float:
        var z:=absf(p.y)
        if p.y>=0:
            return 0.5+z
        if z<=1.0:
            return 0.5+0.54*z
        if z<=2.0:
            return 1.04-0.32*(z-1.0)
        # A remote hill must NOT be substituted for the first bank crest.
        return 0.72+(z-2.0)

# Reproduce a low, slowly descending near bank and a higher fast
# descending opposite bank. A remote dry shoulder is not the near bank.
class GradualRidgeMouth extends DRIVER.MOUTH:
    func _height(p: Vector2) -> float:
        var z:=absf(p.y)
        var top:=1.027 if p.y<0 else 1.055
        if z<=1.0:
            return lerpf(0.65,top,z)
        if p.y<0:
            if z<6.0:
                return top-0.04*(z-1.0)
            return top-0.2+0.1*(z-6.0)
        if z<2.0:
            return top-0.25*(z-1.0)
        return top-0.25+(z-2.0)

func gradual_crest_case() -> bool:
    var job:=GradualRidgeMouth.new()
    job._geo=Geo.new()
    job._revision=0
    job._generation=1
    job._crest=Vector3(0,0.65,0)
    job._forward=Vector2.RIGHT
    job._normal=Vector2(0,1)
    job._anchor_locked=true
    job.configure_bank_search(Vector3i(-20,-2,-20),Vector3i(20,4,20),false)
    job.request_absolute(1.0)
    for i in 100:
        if job.work(24,2000):
            break
    var prior:=job.result()
    if prior.status!="OBSERVED_ADAPTIVE_SECTION":
        return false
    for h in [1.0625,1.038]:
        # Simulate a previously surveyed, but never admitted, wide section.
        job._extent_left=100
        job.configure_crest_cap(1.0,prior.left_span_m,prior.right_span_m)
        job.request_absolute(h)
        for i in 200:
            if job.work(24,2000):
                break
        var r:=job.result()
        var proof:=DRIVER.MOUTH.observed_bank_crest(r,1.0)
        if r.reason!="OBSERVED_BANK_CREST_AT_RETAINED_CAP" or proof.is_empty() or proof.side!=-1 or absf(float(proof.peak_m)-1.027)>0.00001 or r.left_span_m>=6.0 or r.retained_bank_span_m!=prior.left_span_m:
            return false
    # An actual dry near bank below the crest should still produce a cut.
    job.configure_crest_cap(1.0,prior.left_span_m,prior.right_span_m)
    job.request_absolute(1.024)
    for i in 100:
        if job.work(24,2000):
            break
    if job.result().status!="OBSERVED_ADAPTIVE_SECTION":
        return false
    print("HYD AUTO GRADUAL CREST FOCAL PASS lowest_bank=true gradual_descent=true subband_guard=true committed_span=true dry_bank_retained=true")
    return true

func higher_candidate(y: float) -> Dictionary:
    var pos:=Vector3(5,y,0)
    var down:=Vector3(5.5,y-0.25,0)
    return {"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"revision":0,"generation":1,"position":pos,"approach":Vector3(4.5,0.9,0),"downstream":down,"launch_path":PackedVector3Array([pos,down])}

func adjacent_crest_case() -> bool:
    var job:=RidgeMouth.new()
    job._geo=Geo.new()
    job._revision=0
    job._generation=1
    job._crest=Vector3(0,0.5,0)
    job._forward=Vector2.RIGHT
    job._normal=Vector2(0,1)
    job._anchor_locked=true
    job.configure_bank_search(Vector3i(-8,-2,-8),Vector3i(8,4,8),false)
    job.request_absolute(1.0)
    for i in 100:
        if job.work(24,2000):
            break
    if job.result().status!="OBSERVED_ADAPTIVE_SECTION":
        return false
    job.configure_crest_cap(1.0)
    job.request_absolute(1.5)
    for i in 100:
        if job.work(24,2000):
            break
    var r:=job.result()
    var proof:=DRIVER.MOUTH.observed_bank_crest(r,1.0)
    if r.reason!="OBSERVED_BANK_CREST_AT_RETAINED_CAP" or r.left_span_m>2.0 or proof.is_empty() or absf(float(proof.peak_m)-1.04)>0.0001 or proof.side!=-1:
        return false
    # Finite observations only: plateau, higher bank, and unknown reject.
    var dry:=PackedFloat64Array([0.5,0.8,1.08,1.01,0.8,0.7])
    if not DRIVER.MOUTH.adjacent_bank_peak(dry,1.0,0.25,0.5,1.0625).is_empty():
        return false
    dry[2]=1.04
    dry[4]=NAN
    if not DRIVER.MOUTH.adjacent_bank_peak(dry,1.0,0.25,0.5,1.5).is_empty():
        return false
    var t:=ScanTrial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t.model_revision=0
    t.model=Model.new()
    t.profile=curve(16)
    t._base=curve(8)
    t.limit_ticks=16
    t._same_epoch_extension=true
    t.bank_recovery_enabled=true
    var s:=section(0)
    s.anchor=r.anchor
    t.sections.assign([s])
    t.jobs.assign([job,Bed.new(5)]) # pending higher nomination
    t._mouths.assign([{"position":r.anchor},higher_candidate(1.055)])
    t.stock_ml=16000
    t.input_ml=16000
    t.port_ml.resize(2)
    t._remember_ridge(r)
    if not t._ridge_matches_cap():
        return false
    var receipt: Dictionary={"status":"OBSERVED_LOCAL_INVENTORY","authorized":false,"partial":false,"samples":20,"mouths":[higher_candidate(1.055)]}
    t._outlet_receipt={"receipt":receipt,"revision":0,"generation":1,"cap_ticks":16}
    if not t._finish_crest_cache() or t.reason!="CREST_FLOW_CACHE_OBSERVED" or t.cache_receipt.higher_candidates.size()!=1 or t.stock_ml!=16000 or not t.conserved():
        return false
    receipt.mouths=[]
    if not t._crest_inventory_proof(receipt).is_empty():
        return false
    receipt.mouths=[higher_candidate(1.055),higher_candidate(1.03)]
    if not t._crest_inventory_proof(receipt).is_empty():
        return false
    receipt.mouths=[higher_candidate(1.055),higher_candidate(1.04)]
    if not t._crest_inventory_proof(receipt).is_empty():
        return false
    receipt.mouths=[higher_candidate(1.055)]
    receipt.partial=true
    if not t._crest_inventory_proof(receipt).is_empty():
        return false
    receipt.partial=false
    receipt.mouths[0].generation=2
    if not t._crest_inventory_proof(receipt).is_empty():
        return false
    receipt.mouths=[higher_candidate(1.055)]
    t.geo.revision=1
    return t._crest_inventory_proof(receipt).is_empty()

func subband_case(mode: String="valid") -> bool:
    var t:=ScanTrial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t.model_revision=0
    t.model=Model.new()
    t.profile=curve(16)
    t._base=curve(8)
    t.limit_ticks=16
    t._same_epoch_extension=true
    t.bank_recovery_enabled=true
    var old:=section(0)
    var fresh:=higher_candidate(1.03)
    t.sections.assign([old])
    t._mouths.assign([{"position":old.anchor},fresh,higher_candidate(1.055)])
    t.jobs.assign([Bed.new(0),Bed.new(5),Bed.new(5)])
    t.routes.assign([receipt(0,0.0).path])
    t.port_ml.resize(3)
    t.actual_lps.resize(3)
    t._remainder.resize(3)
    t.stock_ml=16000
    t.input_ml=16000
    t._ridge_candidate={"port":0,"cap_m":1.0,"peak_m":1.04,"drop_m":0.16,"revision":0,"generation":1,"anchor":old.anchor,"forward":old.forward}
    var inventory: Dictionary={"status":"OBSERVED_LOCAL_INVENTORY","authorized":false,"partial":mode=="partial","samples":20,"mouths":[fresh,t._mouths[2]]}
    if mode=="too_high":
        fresh.position.y=1.039
    if mode=="stale":
        t.geo.revision=1
    t._outlet_receipt={"receipt":inventory,"revision":0,"generation":1,"cap_ticks":16}
    var began:=t._try_subband()
    if mode in ["partial","too_high","stale"]:
        return not began and t.cache_receipt.is_empty() and t.stock_ml==16000 and t.conserved()
    if not began or t.requested!=17 or absf(t._requested_exact-1.038)>0.000001 or t.jobs.size()!=2 or t.sections.size()!=1 or not t.cache_receipt.is_empty():
        return false
    t._requested=17
    var cap:=t._request_height()
    var a:=old.duplicate(true)
    a.level_m=cap
    var b:=section(5)
    b.anchor=fresh.position
    b.level_m=cap
    b.sill_m=1.02
    b.control_m=1.03
    b.left=PackedFloat64Array([1.02,1.02,1.06])
    b.right=b.left.duplicate()
    var path:=PackedVector3Array([Vector3(4.5,1.02,0),Vector3(5,1.02,0),Vector3(5.5,0.78,0)])
    t._candidate.assign([a,b])
    t._paths.assign([t.routes[0],path])
    t._groups=[[0],[1]]
    t._active.assign([0,1])
    t._lo=Vector3i(-3,0,-3)
    t._hi=Vector3i(8,3,3)
    var probe:=Probe.new()
    var f0:=PackedFloat64Array([-.5,0,.5,0,.5,cap,0,-.5,0,.5,cap,-.5,cap,0])
    var f1:=PackedFloat64Array([-.5,1.02,.5,1.02,.5,cap,1.02,-.5,1.02,.5,cap,-.5,cap,1.02])
    probe.result={"status":"READY","section_cut_areas":PackedFloat64Array([cap,cap-1.02]),"section_cut_faces":[f0,f1]}
    probe.profile=curve(17)
    probe.profile.status="OBSERVED_PROFILE"
    probe.profile.ceiling_m=cap
    probe.profile.capacity_samples_ml[-1]=16608
    probe.profile.capacity_ml=16608
    if mode=="prefix":
        probe.profile.capacity_samples_ml[4]+=1
    if mode=="unresolved":
        inventory.mouths.append(higher_candidate(1.025).merged({"position":Vector3(10,1.025,0),"approach":Vector3(9.5,1.0,0),"downstream":Vector3(10.5,0.775,0),"launch_path":PackedVector3Array([Vector3(10,1.025,0),Vector3(10.5,0.775,0)])},true))
    t._probe=probe
    t.status="GEOMETRY"
    t.work()
    if mode in ["prefix","unresolved"]:
        return t.status!="READY" and t.limit_ticks==16 and t.profile.capacity_ml==16000 and t.cache_receipt.is_empty() and t.conserved()
    return t.status=="READY" and t.reason=="CREST_FLOW_CACHE_OBSERVED" and t.cache_receipt.get("subband",false) and t.cache_receipt.higher_candidates.size()==1 and t.sections.size()==2 and t.distinct_cuts()==2 and t.profile.capacity_ml==16608 and t.stock_ml==16000 and t.conserved() and DRIVER.port_rate(t.sections[1],cap).free_lps>0.0

class DeferredTrial extends DRIVER:
    func _next_port() -> bool:
        return true

func deferred_nomination_case() -> bool:
    var t:=DeferredTrial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t.model_revision=0
    t.model=Model.new()
    t.profile=curve(16)
    t._base=curve(8)
    t.limit_ticks=16
    t._same_epoch_extension=true
    var old:=section(0)
    t.sections.assign([old])
    t.jobs.assign([Bed.new(0),Bed.new(0)])
    var pos:=Vector3(0,1.03,0.75)
    var down:=Vector3(0.5,0.78,0.75)
    var fresh: Dictionary={"status":"OBSERVED_LOCAL_RIM","authorized":false,"revision":0,"generation":1,"position":pos,"approach":Vector3(-0.5,1.02,0.75),"downstream":down,"launch_path":PackedVector3Array([pos,down])}
    t._mouths.assign([{"position":old.anchor},fresh])
    t.port_ml.resize(2)
    t.actual_lps.resize(2)
    t._remainder.resize(2)
    t.stock_ml=15000
    t.input_ml=15000
    t._requested_exact=1.038
    t._scan=1
    t._ridge_candidate={"port":0,"cap_m":1.0,"peak_m":1.04,"drop_m":0.16,"revision":0,"generation":1,"anchor":old.anchor,"forward":old.forward}
    var inv: Dictionary={"status":"OBSERVED_LOCAL_INVENTORY","authorized":false,"partial":false,"samples":20,"mouths":[fresh.duplicate(true)]}
    t._outlet_receipt={"receipt":inv,"revision":0,"generation":1,"cap_ticks":16}
    if t._defer_subband_nomination("SDF_CELL_UNAVAILABLE") or not t._defer_subband_nomination("NO_LOCAL_SADDLE_CUT") or t.jobs.size()!=1 or t.sections.size()!=1 or not t.conserved():
        return false
    var measured:=old.duplicate(true)
    measured.level_m=1.038
    measured.right=PackedFloat64Array([0.,0.4,0.8,1.025,1.1])
    measured.native_faces=PackedFloat64Array([0.5,0.8,1.0,0.8,1.0,1.038,0,0.5,0.8,1.0,1.038,0.5,1.038,0])
    var cuts: Array[Dictionary]=[measured]
    if t._crest_inventory_proof(inv,cuts,[],1.038).is_empty():
        return false
    measured.native_faces=PackedFloat64Array([-1.,0.8,-0.5,0.8,-0.5,1.038,0])
    if not t._crest_inventory_proof(inv,cuts,[],1.038).is_empty():
        return false
    inv.mouths=[]
    if not t._crest_inventory_proof(inv,cuts,[],1.038).is_empty():
        return false
    print("HYD AUTO DEFERRED NOMINATION FOCAL PASS no_saddle_only=true widened_native_face=true unowned_and_missing_rejected=true conserved=true")
    return true

func extension_nomination_case() -> bool:
    var t:=DeferredTrial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t.model_revision=0
    t.model=Model.new()
    t.profile=curve(16)
    t._base=curve(8)
    t.limit_ticks=16
    t._requested=19
    t._same_epoch_extension=true
    var old:=section(0)
    t.sections.assign([old])
    t.jobs.assign([Bed.new(0),Bed.new(0)])
    var pos:=Vector3(0,1.03,0.75)
    var down:=Vector3(0.5,0.78,0.75)
    var fresh: Dictionary={"status":"OBSERVED_LOCAL_RIM","authorized":false,"revision":0,"generation":1,"position":pos,"approach":Vector3(-0.5,1.02,0.75),"downstream":down,"launch_path":PackedVector3Array([pos,down])}
    t._mouths.assign([{"position":old.anchor},fresh])
    t.port_ml.resize(2)
    t.actual_lps.resize(2)
    t._remainder.resize(2)
    t.stock_ml=15000
    t.input_ml=15000
    t._scan=1
    var inv: Dictionary={"status":"OBSERVED_LOCAL_INVENTORY","authorized":false,"partial":true,"samples":20,"mouths":[fresh.duplicate(true)]}
    t._outlet_receipt={"receipt":inv,"revision":0,"generation":1,"cap_ticks":16,"jobs_complete":true}
    if t._defer_extension_nomination("NO_LOCAL_SADDLE_CUT"):
        return false
    inv.partial=false
    if t._defer_extension_nomination("SDF_CELL_UNAVAILABLE") or not t._defer_extension_nomination("NO_LOCAL_SADDLE_CUT") or t.jobs.size()!=1 or t.sections.size()!=1 or t.stock_ml!=15000 or not t.conserved():
        return false
    var measured:=old.duplicate(true)
    measured.level_m=19.0/16.0
    measured.right=PackedFloat64Array([0.,0.4,0.8,1.025,1.2])
    measured.native_faces=PackedFloat64Array([0.5,0.8,1.0,0.8,1.0,1.1875,0,0.5,0.8,1.0,1.1875,0.5,1.1875,0])
    var cuts: Array[Dictionary]=[measured]
    var proof:=t._extension_alias_proof(cuts,measured.level_m)
    if not proof.ok or proof.aliases.size()!=1 or proof.aliases[0].owner!=0:
        return false
    # Two possible owners or a clipped-away native face are not aliases.
    var both: Array[Dictionary]=[measured,measured.duplicate(true)]
    if t._extension_alias_proof(both,measured.level_m).ok:
        return false
    var invalid:=measured.duplicate(true)
    invalid.native_faces=face(-1.0,-0.5)
    var disjoint: Array[Dictionary]=[invalid]
    if t._extension_alias_proof(disjoint,measured.level_m).ok:
        return false
    t.outlet_aliases.assign(proof.aliases)
    t._extension_deferred.clear()
    if not t._extension_alias_proof(cuts,measured.level_m).ok or t._extension_alias_proof(disjoint,measured.level_m).ok:
        return false
    t.geo.revision=1
    if t._extension_alias_proof(cuts,measured.level_m).ok:
        return false
    print("HYD AUTO EXTENSION NOMINATION FOCAL PASS complete_inventory=true unique_native_crossing=true partial_unknown_ambiguous_disjoint_stale_rejected=true retained_owner_rechecked=true conserved=true")
    return true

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
    var extension:=extension_case(false)
    var extension_prefix:=extension_case(true)
    var extension_witness:=extension_case(false,true)
    var higher_outlet:=outlet_case()
    var actual_inventory:=inventory_case() and inventory_case(true) and inventory_case(false,true)
    var crest_ok:=crest_case()
    print("HYD AUTO CREST WITNESS FOCAL ","PASS" if crest_ok else "FAIL"," downhill_after_peak=true monotone_and_unknown_rejected=true")
    var adjacent_ok:=adjacent_crest_case()
    print("HYD AUTO ADJACENT CREST FOCAL ","PASS" if adjacent_ok else "FAIL"," first_bank=true higher_candidates_retained=true lower_and_equal_block=true partial_stale_unknown_rejected=true")
    var subband_ok:=subband_case() and subband_case("partial") and subband_case("too_high") and subband_case("stale") and subband_case("prefix") and subband_case("unresolved")
    print("HYD AUTO SUBBAND RECONCILIATION FOCAL ","PASS" if subband_ok else "FAIL"," fractional=true two_ports=true high_deferred=true partial_stale_prefix_unresolved_rejected=true")
    var all_ok:=extension_nomination_case() and gradual_crest_case() and deferred_nomination_case() and subband_ok and extension and extension_prefix and extension_witness and higher_outlet and actual_inventory and crest_ok and adjacent_ok
    print("HYD AUTO COMMITTED EXTENSION FOCAL ","PASS" if all_ok else "FAIL"," canonical_retained=",extension," prefix_guard=",extension_prefix," witness_guard=",extension_witness," higher_outlet_candidate=",higher_outlet," higher_inventory_guard=",actual_inventory)
    quit(0 if ok and driver_ok and witness_driver and prefix_guard and epoch_guard and all_ok else 1)
