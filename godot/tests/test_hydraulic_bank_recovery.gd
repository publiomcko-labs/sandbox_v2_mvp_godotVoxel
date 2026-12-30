extends SceneTree
const MOUTH=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")
const CONTROL=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")

class Geo extends RefCounted:
    var revision:=0
    var unknown:=false
    var bankless:=false
    var captures:=0
    func _generation_matches(g: int) -> bool:
        return g==1
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        captures+=1
        if unknown and origin.z+size.z-1>34:
            return {}
        var bytes:=PackedByteArray()
        bytes.resize(2*size.x*size.y*size.z)
        for z in size.z:
            for x in size.x:
                var lateral:=absf(float(origin.z+z))
                var bed:=minf(lateral*0.012,0.25 if bankless else 1.0)-minf(absf(float(origin.x+x))*0.08,1.0)
                for y in size.y:
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),clampi(roundi((float(origin.y+y)-bed)*1024.0),-32767,32767))
        return {"available":true,"origin":origin,"size":size,"revision":revision,"generation":1,"bytes":bytes}

# Analytic bed for the orientation policy. The two trials are observed
# near-sill saddles at the same centre. Along the original normal the wet
# band never closes at H=0.5, while the rotated cut meets two actual banks.
class RotatedMouth extends MOUTH:
    func _height(p: Vector2) -> float:
        var normal:=Vector2(-0.5,0.8660254)
        var forward:=Vector2(0.8660254,0.5)
        var u:=absf(p.dot(normal))
        var v:=absf(p.dot(forward))
        return minf(u*0.12,0.2)+maxf(0.0,u-v*2.0-1.0)*0.2-minf(v*0.12,0.15)

class Model extends RefCounted:
    pass

class Trial extends CONTROL:
    var requests: Array[int]=[]
    func _request(wanted: int) -> bool:
        requests.append(wanted)
        _requested=wanted
        status="PORTS"
        return true

class ResumeProbe extends RefCounted:
    var calls:=0
    var accepted:=true
    func extend_implicit(bytes: PackedByteArray,_lo: Vector3i,size: Vector3i,r: int,g: int) -> bool:
        calls+=1
        return accepted and r==0 and g==1 and bytes.size()==2*size.x*size.y*size.z

func _capture_case() -> bool:
    var lo:=Vector3i(-10,-2,-10)
    var hi:=Vector3i(10,5,10)
    var target:=Vector3i(10,0,1)
    var grow:=CONTROL.capture_growth(lo,hi,target)
    if grow.is_empty() or grow.lo!=lo or grow.hi.y!=hi.y or grow.hi.z!=hi.z or grow.hi.x<=target.x:
        return false
    var rotated:=CONTROL.capture_growth(Vector3i(lo.z,lo.y,lo.x),Vector3i(hi.z,hi.y,hi.x),Vector3i(target.z,target.y,target.x))
    if rotated.lo!=Vector3i(grow.lo.z,grow.lo.y,grow.lo.x) or rotated.hi!=Vector3i(grow.hi.z,grow.hi.y,grow.hi.x):
        return false
    # Exact minimum root fits, but large padding does not. A completely
    # exhausted sample budget must not invent a closed boundary.
    var tight:=CONTROL.capture_growth(Vector3i.ZERO,Vector3i(125,15,126),Vector3i(125,1,0))
    if tight.is_empty() or tight.hi.x<=125 or not CONTROL._valid_capture_size(tight.hi-tight.lo+Vector3i.ONE):
        return false
    if not CONTROL.capture_growth(Vector3i.ZERO,Vector3i(127,15,127),Vector3i(127,1,0)).is_empty():
        return false
    if CONTROL.capture_growth(lo,hi,Vector3i(0,-3,0)).is_empty() or not CONTROL.capture_growth(lo,hi,Vector3i.ZERO).is_empty():
        return false
    var t:=Trial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t.bank_recovery_enabled=true
    t._base=curve(40)
    t.base_model=Model.new()
    t.stock_ml=30000
    t.input_ml=30000
    t._requested=43
    t._bank_min_ticks=41
    t._lo=lo
    t._hi=hi
    var probe:=ResumeProbe.new()
    t._probe=probe
    t.status="GEOMETRY"
    var w: Dictionary={"status":"CAPTURE_REQUIRED","target":target,"boundary_activation_m":2.55}
    t._continue_capture(w)
    if t._probe!=probe or probe.calls!=1 or t._expansions!=1 or t._hi!=grow.hi or not t.conserved():
        return false
    # Exhaustion searches a lower still-unpublished band, not a fake
    # receiver or a capacity reduction of an admitted reservoir.
    t._expansions=CONTROL.NETWORK_MAX_RECAPTURES
    w.target=Vector3i(t._hi.x,0,1)
    if not t._continue_capture(w) or t.requests!=[42] or t._base.ceiling_ticks!=40 or not t.conserved():
        return false
    t.model=Model.new()
    t.profile=curve(42)
    t.limit_ticks=42
    t._requested=50
    t._bank_failed_ticks=2147483647
    t._expansions=CONTROL.NETWORK_MAX_RECAPTURES
    t._continue_capture(w)
    if t.requests[-1]!=46 or t.profile.ceiling_ticks!=42 or not t.conserved():
        return false
    t._expansions=0
    t._lo=lo
    t._hi=hi
    t._probe=probe
    probe.accepted=false
    w.target=target
    var count:=t.requests.size()
    t._continue_capture(w)
    if t.reason!="SOURCE_CAPTURE_RESUME_REJECTED" or t.requests.size()!=count or not t.conserved():
        return false
    # Padding alone may cross an unavailable neighbour. The minimum
    # required root can be accepted only if actually observed.
    var missing:=Geo.new()
    missing.unknown=true
    t.geo=missing
    t._probe=probe
    probe.accepted=true
    t._lo=Vector3i(-3,-2,20)
    t._hi=Vector3i(3,5,32)
    t._expansions=0
    w.target=Vector3i(0,0,32)
    var calls:=probe.calls
    t._continue_capture(w)
    if t._hi.z!=33 or probe.calls!=calls+1 or missing.captures!=2:
        return false
    w.target=Vector3i(0,0,34)
    t._continue_capture(w)
    if t.reason!="SOURCE_CAPTURE_UNAVAILABLE" or probe.calls!=calls+1 or not t.conserved():
        return false
    print("HYD AUTO CAPTURE RECOVERY FOCAL PASS directional=true transposed=true budget_fit=true resume_same_probe=true lower_unpublished_cap=true no_fake_capacity=true stale_guard=true conserved=true")
    return true

func _lower_capture_case() -> bool:
    var t:=Trial.new()
    t.geo=Geo.new()
    t.revision=0
    t.generation=1
    t.model_revision=0
    t.bank_recovery_enabled=true
    t._same_epoch_extension=true
    t._base=curve(40)
    t.profile=curve(42)
    t.model=Model.new()
    t.sections.assign([{}])
    t.limit_ticks=42
    t._requested=50
    t.stock_ml=30000
    t.input_ml=30000
    t._lo=Vector3i(-3,-2,-3)
    t._hi=Vector3i(3,5,3)
    var probe:=ResumeProbe.new()
    t._probe=probe
    t.status="GEOMETRY"
    var w: Dictionary={"target":Vector3i(0,-3,0),"boundary_activation_m":2.9}
    t._continue_capture(w)
    if probe.calls!=1 or t._lo.y>-3 or t._probe!=probe or not t.conserved() or t.profile.ceiling_ticks!=42:
        return false
    w.target=Vector3i(0,t._lo.y-1,0)
    w.boundary_activation_m=2.625
    t._continue_capture(w)
    if probe.calls!=1 or t.reason!="UNOBSERVED_LOWER_SOURCE" or not t.conserved():
        return false
    print("HYD AUTO LOWER CAPTURE FOCAL PASS identical_frontier=true above_retained_cap=true lower_prefix_guard=true conserved=true")
    return true

func nomination() -> Dictionary:
    return {"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"position":Vector3.ZERO,"approach":Vector3(-1,-0.08,0),"downstream":Vector3(2,-0.16,0)}

func finish(job: RefCounted) -> Dictionary:
    for i in 2000:
        if job.work(24,2000):
            return job.result()
    return {}

func make_job(geo: RefCounted,network: bool,extent: int) -> RefCounted:
    var j:=MOUTH.new()
    j.open_anchor(geo,nomination(),0,1,false)
    if network:
        j.configure_bank_search(Vector3i(-4,-4,-extent),Vector3i(4,4,extent),false)
    j.request_absolute(0.5)
    return j

func curve(cap: int) -> Dictionary:
    var samples:=PackedInt64Array()
    for i in cap+1:
        samples.append(i*1000)
    return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":0,"generation":1,"floor_ticks":0,"ceiling_ticks":cap,"capacity_samples_ml":samples,"capacity_ml":samples[-1],"origin":Vector3i(-3,0,-3),"size":Vector3i(7,3,7)}

func check(ok: bool,why: String) -> bool:
    if not ok:
        push_error("HYD AUTO BANK FAIL "+why)
        quit(1)
    return ok

func _initialize() -> void:
    call_deferred("_run")

# Exact tetra interpolation differs from bilinear interpolation of a
# non-affine cell. A vertical ray crosses the two tetra boundaries.
func _native_boundary_case() -> bool:
    var c:=PackedFloat64Array([0,0,0,0,0,0,0,8])
    if not is_equal_approx(MOUTH.affine_sample(c,Vector3(0.25,0.5,0.75)),2.0):
        return false
    var g:=Geo.new()
    var j:=make_job(g,true,50)
    j._native_affine=true
    var h: float=j._height(Vector2(0.25,0.75))
    if not is_equal_approx(h,0.75*12.0/1024.0-0.25*82.0/1024.0):
        return false
    # One rejection tries the exact native field on the same cut, then
    # alternative observed directions, then a smaller uncommitted cap.
    var t:=Trial.new()
    t.geo=g
    t.revision=0
    t.generation=1
    t.bank_recovery_enabled=true
    t._base=curve(40)
    t.base_model=Model.new()
    t.stock_ml=30000
    t.input_ml=30000
    t._requested=43
    t._bank_min_ticks=41
    j._native_affine=false
    j._bank_reorient=true
    j._bank_choices.assign([{"center":Vector3.ZERO},{"center":Vector3.ZERO}])
    t.jobs.append(j)
    t._candidate.append({})
    t._active.append(0)
    var f: Dictionary={"reason":"CUT_BELOW_BOTTOM","cut":0}
    if not t._native_boundary_retry(f) or not j._native_affine or t.requests!=[43]:
        return false
    if not t._native_boundary_retry(f) or j._native_preferred_trial!=1:
        return false
    j._bank_trial=1
    if not t._native_boundary_retry(f) or t.requests!=[43,43,42] or not t.conserved():
        return false
    var before:=t.requests.size()
    if t._native_boundary_retry({"reason":"RECIPROCAL_PORTAL_MISSING","cut":-1}) or t.requests.size()!=before or not t.conserved():
        return false
    print("HYD AUTO NATIVE BOUNDARY RECOVERY FOCAL PASS affine=true same_anchor=true bounded=true portal_guard=true conserved=true")
    return true

func _native_binding_case() -> bool:
    var origin:=Vector3i(-7,10,-17)
    var size:=Vector3i(15,7,19)
    var bytes:=PackedByteArray()
    bytes.resize(2*size.x*size.y*size.z)
    for z in size.z:
        for x in size.x:
            var a:=absf(float(origin.x+x))
            var h:=12.0+0.5*(a if a<=5 else 10-a)+0.5*absf(float(origin.z+z+8))
            for y in size.y:
                bytes.encode_s16(2*((z*size.x+x)*size.y+y),roundi(64*(origin.y+y-h)))
    var probe: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var cuts:=PackedFloat64Array([-5,-8,-1,0,0.05,0.05,14.5,5,-8,1,0,2,2,14.5])
    var w: Dictionary=probe.begin_implicit_sections(bytes,origin,size,7,3,Vector3(0.03125,12.125,-7.96875),240,cuts)
    for i in 10000:
        if w.status!="PENDING":
            break
        w=probe.step_implicit(7,3,256,2000)
    if w.status!="INVALID" or not w.has("failure") or not str(w.failure.reason).begins_with("CUT_OUTSIDE_") or w.failure.cut!=0 or w.failure.ceiling_ticks!=240:
        return false
    print("HYD AUTO NATIVE BOUNDARY BINDING PASS receipt=",w.failure)
    return true

func _native_finite_binding_case() -> bool:
    # A connected winding source has water on both sides of the plane,
    # but only the measured saddle leads to the independent receiver.
    var origin:=Vector3i(-10,-2,-10)
    var size:=Vector3i(30,10,30)
    var bytes:=PackedByteArray()
    bytes.resize(2*size.x*size.y*size.z)
    for z in size.z:
        for x in size.x:
            var wx:=origin.x+x
            var wz:=origin.z+z
            var h:=5.0
            if wx>=-4 and wx<=4 and wz>=-2 and wz<=9:
                h=0.0
            if wx>=3 and wx<=9 and wz>=6 and wz<=9:
                h=0.0
            if wx>=4 and wx<=12 and absi(wz)<=1:
                h=minf(h,float(wx-3) if wx<=5 else maxf(0.0,2.0-(wx-5)*0.5))
            for y in size.y:
                bytes.encode_s16(2*((z*size.x+x)*size.y+y),roundi(64*(origin.y+y-h)))
    var seed:=Vector3(0.125,0.125,0.125)
    var base: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var main: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var w: Dictionary=base.begin_implicit(bytes,origin,size,7,3,seed,32)
    for i in 10000:
        if w.status!="PENDING":
            break
        w=base.step_implicit(7,3,256,2000)
    if w.status!="READY":
        return false
    var prior: Dictionary=base.implicit_profile(7,3)
    w=main.begin_implicit_sections(bytes,origin,size,7,3,seed,36,PackedFloat64Array([5,0,1,0,2.5,2.5,2]))
    for i in 10000:
        if w.status!="PENDING":
            break
        w=main.step_implicit(7,3,256,2000)
    if w.status!="READY" or w.section_cut_areas.size()!=1 or absf(float(w.section_cut_areas[0])-0.5208333333333333)>0.000001:
        print("HYD AUTO FINITE BINDING FAILURE ",w)
        return false
    var next: Dictionary=main.implicit_profile(7,3)
    var old_curve: PackedInt64Array=prior.capacity_samples_ml
    var new_curve: PackedInt64Array=next.capacity_samples_ml
    var model: RefCounted=main.implicit_water_model(7,3)
    if next.floor_ticks!=prior.floor_ticks or new_curve.slice(0,old_curve.size())!=old_curve or not is_instance_valid(model):
        return false
    if not model.water_contains(7,3,Vector3(8.5,0.5,7.5)) or model.water_contains(7,3,Vector3(10.25,1,0.25)):
        return false
    print("HYD AUTO FINITE CUT BINDING PASS prefix_exact=true remote_preserved=true receiver_excluded=true base_ml=",prior.capacity_ml," expanded_ml=",next.capacity_ml)
    # Exercise the real binding with a smaller capture and a remote
    # connected lobe extending beyond it. No new probe on recapture.
    var lo:=Vector3i(-6,-2,-4)
    var small_size:=Vector3i(14,10,8)
    var partial:=PackedByteArray()
    for z in small_size.z:
        for x in small_size.x:
            var offset:=2*((lo.z-origin.z+z)*size.x+lo.x-origin.x+x)*size.y
            partial.append_array(bytes.slice(offset,offset+2*small_size.y))
    var probe: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    w=probe.begin_implicit_sections(partial,lo,small_size,7,3,seed,36,PackedFloat64Array([5,0,1,0,2.5,2.5,2]))
    for i in 10000:
        if w.status!="PENDING":
            break
        w=probe.step_implicit(7,3,17,2000)
    if w.status!="CAPTURE_REQUIRED" or not w.has("boundary_activation_m") or not is_finite(float(w.boundary_activation_m)) or w.get("boundary_face",[]).size()!=3 or w.admitted<=0:
        return false
    if not probe.extend_implicit(bytes,origin,size,7,3):
        return false
    for i in 10000:
        w=probe.step_implicit(7,3,17,2000)
        if w.status!="PENDING":
            break
    if w.status!="READY" or w.expansions!=1:
        return false
    var continued: Dictionary=probe.implicit_profile(7,3)
    if continued.capacity_samples_ml!=new_curve or continued.floor_ticks!=next.floor_ticks:
        return false
    print("HYD AUTO FINITE RESUME BINDING PASS same_native_probe=true exact_profile=true receipt=true recaptures=",w.expansions)
    var exact: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var cap:=2.038
    w=exact.begin_implicit_sections(bytes,origin,size,7,3,seed,33,PackedFloat64Array([5,0,1,0,2.5,2.5,2]),cap)
    for i in 10000:
        if w.status!="PENDING":
            break
        w=exact.step_implicit(7,3,17,2000)
    if w.status!="READY" or absf(float(w.ceiling_m)-cap)>0.00000001 or w.section_cut_areas[0]<=0.0:
        return false
    var p: Dictionary=exact.implicit_profile(7,3)
    var m: RefCounted=exact.implicit_water_model(7,3)
    if not is_instance_valid(m) or p.capacity_samples_ml.slice(0,old_curve.size())!=old_curve or p.capacity_ml<=prior.capacity_ml or p.capacity_ml>=new_curve[old_curve.size()] or absf(float(m.water_profile(7,3).ceiling_m)-cap)>0.00000001:
        return false
    if m.water_section(7,3,cap).get("vertices",PackedVector3Array()).is_empty() or m.water_section(7,3,2.0625).get("status")=="OBSERVED_WATER_SECTION":
        return false
    print("HYD AUTO FRACTIONAL TERMINAL BINDING PASS cap_m=",cap," capacity_ml=",p.capacity_ml," exact_prefix=true bounded=true")
    return true

func _native_near_lattice_case() -> bool:
    # Same closed SDF oracle as the native Core differential. Explicit
    # float32-derived normal components reproduce an actual tiny wedge
    # while the finite aperture itself stays far outside the wet region.
    var origin:=Vector3i(-6,-2,-6)
    var size:=Vector3i(23,7,23)
    var bytes:=PackedByteArray()
    bytes.resize(2*size.x*size.y*size.z)
    for z in size.z:
        for x in size.x:
            var bed_raw:=1 if absi(origin.x+x)<=2 and absi(origin.z+z)<=2 else 256
            for y in size.y:
                bytes.encode_s16(2*((z*size.x+x)*size.y+y),64*(origin.y+y)-bed_raw)
    var seed:=Vector3(-0.125,0.125,-0.125)
    var other:=Vector3(0.125,0.125,0.125)
    var base: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var trial: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var w: Dictionary=base.begin_implicit(bytes,origin,size,7,3,seed,35)
    for i in 10000:
        if w.status!="PENDING":
            break
        w=base.step_implicit(7,3,256,2000)
    if w.status!="READY":
        return false
    var expected: Dictionary=base.implicit_profile(7,3)
    var cuts:=PackedFloat64Array([10,0,1,0,0.5,0.5,4,12,-2,-0.16439898312091827,-0.986393928527832,0.5,0.5,4])
    w=trial.begin_implicit_sections(bytes,origin,size,7,3,seed,35,cuts)
    for i in 10000:
        if w.status!="PENDING":
            break
        w=trial.step_implicit(7,3,17,2000)
    if w.status!="READY" or w.section_cut_areas.size()!=2 or float(w.section_cut_areas[0])!=0.0 or float(w.section_cut_areas[1])!=0.0:
        print("HYD AUTO NEAR LATTICE BINDING FAILURE ",w)
        return false
    var actual: Dictionary=trial.implicit_profile(7,3)
    var model: RefCounted=trial.implicit_water_model(7,3)
    if actual.floor_ticks!=expected.floor_ticks or actual.capacity_samples_ml!=expected.capacity_samples_ml or not is_instance_valid(model):
        return false
    if not model.water_contains(7,3,seed) or not model.water_contains(7,3,other) or model.water_contains(7,3,Vector3(12,0.125,-2)):
        return false
    print("HYD AUTO NEAR LATTICE PORTAL BINDING PASS capacity_ml=",actual.capacity_ml," exact_curve=true remote_cut_dry=true")
    return true

func _run() -> void:
    if not check(_capture_case() and _lower_capture_case(),"capture recovery"):
        return
    if not check(_native_boundary_case(),"native boundary recovery"):
        return
    if "--native" in OS.get_cmdline_user_args():
        if not check(ClassDB.class_exists("DomainSnapshotProbe") and _native_binding_case(),"native binding receipt"):
            return
        if not check(_native_finite_binding_case(),"finite cut native binding"):
            return
        if not check(_native_near_lattice_case(),"near lattice native binding"):
            return
    var g:=Geo.new()
    var old:=finish(make_job(g,false,50))
    var wide_job:=make_job(g,true,50)
    var wide:=finish(wide_job)
    if not check(old.get("reason")=="NO_DRY_BANK_WITHIN_LOCAL_32M" and wide.get("status")=="OBSERVED_ADAPTIVE_SECTION" and wide.left_span_m>32 and wide.right_span_m>32 and wide.left_end.y>=0.5 and wide.right_end.y>=0.5 and wide.anchor==Vector3.ZERO,"measured wide actual banks"):
        return
    var q:=STORAGE.rate(wide,0.5)
    if not check(q.status=="OBSERVED_LOCAL_ESTIMATE" and q.width_m>64.0 and q.free_lps>0.0,"wide rating"):
        return
    var limited:=finish(make_job(g,true,36))
    if not check(limited.get("reason")=="NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE" and limited.get("left_span_m",0.0)<=36.0 and STORAGE.rate(limited,0.5).status=="INCONCLUSIVE","observed envelope"):
        return
    var unknown:=Geo.new()
    unknown.unknown=true
    var missing:=finish(make_job(unknown,true,50))
    if not check(missing.get("reason")=="SDF_CELL_UNAVAILABLE" and STORAGE.rate(missing,0.5).status=="INCONCLUSIVE","missing SDF"):
        return
    var flat:=Geo.new()
    flat.bankless=true
    var no_bank:=finish(make_job(flat,true,50))
    if not check(no_bank.get("reason")=="NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE","no invented bank"):
        return
    var stale:=make_job(g,true,50)
    stale.work(24,2000)
    g.revision=1
    if not check(finish(stale).get("reason")=="STALE_EPOCH","epoch guard"):
        return
    g.revision=0
    var rotation:=RotatedMouth.new()
    rotation.open_anchor(g,nomination(),0,1,false)
    rotation._level=0.5
    # Explicitly record two independently measured calibration trials.
    var a:=rotation._test_cut(Vector2.ZERO,0.0,0.0)
    var b:=rotation._test_cut(Vector2.ZERO,0.0,30.0)
    if not check(not a.is_empty() and not b.is_empty(),"two witnessed orientations"):
        return
    rotation._bank_choices.assign([a,b])
    rotation.configure_bank_search(Vector3i(-4,-4,-4),Vector3i(4,4,4),true)
    rotation.request_absolute(0.5)
    var rotated:=finish(rotation)
    if not check(rotated.get("status")=="OBSERVED_ADAPTIVE_SECTION" and rotated.bank_trial==2 and rotated.anchor==Vector3.ZERO and rotated.forward==b.forward,"alternative cut"):
        return
    var locked:=RotatedMouth.new()
    locked.open_anchor(g,nomination(),0,1,false)
    locked._bank_choices.assign([a,b])
    locked._select_bank_cut(a)
    locked.configure_bank_search(Vector3i(-4,-4,-4),Vector3i(4,4,4),false)
    locked.request_absolute(0.5)
    if not check(finish(locked).get("reason")=="NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE" and locked._forward==a.forward,"committed cut cannot move"):
        return
    if not check(locked.retry_native_section() and locked._native_affine and not locked.retry_native_section() and locked._forward==a.forward,"committed cut affine only"):
        return
    print("HYD AUTO BANK SECTION FOCAL PASS width_m=",q.width_m," banks=[",wide.left_span_m,",",wide.right_span_m,"] bounded=true unknown=true stale=true reorient=true locked=true")
    var t:=Trial.new()
    t.geo=g
    t.revision=0
    t.generation=1
    t.bank_recovery_enabled=true
    t._base=curve(40)
    t.base_model=Model.new()
    t.stock_ml=30000
    t.input_ml=30000
    t._requested=43
    t._bank_min_ticks=41
    t.initial_wide_limit=49
    var reason:="PORT_1_NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE"
    if not check(t._bank_retry(reason) and t.requests==[42] and not t.can_retry_wide() and t.conserved(),"lower cap above prefix"):
        return
    if not check(t._bank_retry(reason) and t.requests==[42,41],"adjacent cap retry"):
        return
    if not check(not t._bank_retry(reason) and t.status=="BASE_ONLY" and t.stock_ml==30000 and t.conserved(),"minimum retained without export"):
        return
    t.model=Model.new()
    t.profile=curve(86)
    t.limit_ticks=86
    t._requested=94
    t._bank_failed_ticks=2147483647
    t.status="READY"
    if not check(t._bank_retry(reason) and t.requests[-1]==90 and t.profile.ceiling_ticks==86 and t.stock_ml==30000,"smaller extension, no rollback"):
        return
    t.status="READY"
    t.limit_ticks=90
    t.profile=curve(90)
    if not check(t.expand() and t.requests[-1]==93,"do not repeat known rejected cap"):
        return
    t.status="READY"
    t.limit_ticks=93
    t.profile=curve(93)
    if not check(not t.expand() and t.reason=="OBSERVED_BANK_CAP_LIMIT" and t.conserved(),"no oscillation at bound"):
        return
    var count:=t.requests.size()
    if not check(not t._bank_retry("PORT_1_SDF_CELL_UNAVAILABLE") and t.requests.size()==count and t.conserved(),"unknown not bank recovery"):
        return
    print("HYD AUTO BANK CAP FOCAL PASS requests=",t.requests," preserved_stock_ml=",t.stock_ml," no_rollback=true no_retry_loop=true unknown_guard=true conserved=true")
    quit(0)
