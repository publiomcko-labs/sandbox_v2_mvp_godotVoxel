extends SceneTree
const RATING=preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const FIXTURE=preload("res://scripts/hydraulics/hydraulic_network_merge_fixture.gd")
const SURCHARGE=preload("res://scripts/hydraulics/hydraulic_surcharge.gd")
const SHORELINE=preload("res://scripts/hydraulics/hydraulic_expanded_shoreline.gd")
const SWEEP=preload("res://scripts/hydraulics/hydraulic_head_sweep.gd")

class FixtureField extends RefCounted:
    var revision:=7
    var cache: Dictionary={}
    func _generation_matches(g: int) -> bool:
        return g==3
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        var key: String=str(origin)+str(size)
        if cache.has(key):
            return cache[key]
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        for z in range(size.z):
            for x in range(size.x):
                var h: float=FIXTURE.height(origin.x+x,origin.z+z)
                for y in range(size.y):
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),clampi(roundi(64.0*(origin.y+y-h)),-32767,32767))
        var result: Dictionary={"available":true,"revision":7,"generation":3,"origin":origin,"size":size,"bytes":bytes}
        cache[key]=result
        return result

# Analytic independent oracle for the source diamond, clipped at x=+/-5.
# Only used by the script-only test; the owner focal uses native SDF.
class AnalyticSection extends RefCounted:
    func water_section(_revision: int,_generation: int,h: float) -> Dictionary:
        var radius: float=2.0*(h-12.0)
        var x:=minf(radius,5.0)
        var z:=radius-x
        var poly: PackedVector3Array=PackedVector3Array([Vector3(0,h,-8-radius),Vector3(x,h,-8-z),Vector3(x,h,-8+z),Vector3(0,h,-8+radius),Vector3(-x,h,-8+z),Vector3(-x,h,-8-z)])
        var vertices:=PackedVector3Array()
        for i in range(1,poly.size()-1):
            if absf((poly[i]-poly[0]).cross(poly[i+1]-poly[0]).y)>0.000001:
                vertices.append_array(PackedVector3Array([poly[0],poly[i],poly[i+1]]))
        return {"status":"OBSERVED_WATER_SECTION","vertices":vertices}

func volume_ml(h: float) -> int:
    var d:=h-12.0
    return roundi(8000000.0/3.0*(pow(d,3)-pow(maxf(0.0,d-2.5),3)))

func witness(pos: Vector3,dir: Vector3) -> Dictionary:
    return {"status":"OBSERVED_LOCAL_RIM","position":pos,"launch_direction":dir,"approach":pos-dir*0.5-Vector3.UP*0.25,"downstream":pos+dir*0.5-Vector3.UP*0.25,"revision":7,"generation":3,"authorized":false,"certified":false,"activation_ticks":ceili(pos.y*16)-1}

func section(field: RefCounted,mouth: Dictionary) -> Dictionary:
    var job:=RATING.new()
    job.begin(field,mouth,7,3)
    for i in range(300):
        if job.work(1,10000):
            return job.result()
    return {}

func _run() -> bool:
    var field:=FixtureField.new()
    var rim:=RIM.new()
    if not rim.begin(field,FIXTURE.center(0),7,3):
        return false
    var sections: Array[Dictionary]=[]
    for x: float in [-5.0,5.0]:
        var measured:=section(rim,witness(Vector3(x,14.5,-8),Vector3(signf(x),0,0)))
        if measured.get("status")!="OBSERVED_SECTION":
            print("HEAD SWEEP SECTION ",measured)
            return false
        sections.append(measured)
    var base_ml:=volume_ml(14.4375)
    var model: RefCounted=AnalyticSection.new()
    var expansion: Dictionary={}
    var native_mode: bool="--native" in OS.get_cmdline_user_args()
    if native_mode:
        if not ClassDB.class_exists("DomainSnapshotProbe"):
            return false
        var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
        var capture: Dictionary=field.capture_field(Vector3i(-8,11,-16),Vector3i(17,6,17))
        var seed:=Vector3(0.03125,12.125,-7.96875)
        var result: Dictionary=native.begin_implicit(capture.bytes,capture.origin,capture.size,7,3,seed,231)
        for i in range(200):
            if result.get("status")!="PENDING":
                break
            result=native.step_implicit(7,3,256,2000)
        if result.get("status")!="READY":
            print("SHORELINE OLD MODEL ",result)
            return false
        model=native.implicit_water_model(7,3)
        if not is_instance_valid(model):
            return false
        base_ml=int(model.water_profile(7,3).capacity_ml)
    var top: PackedVector3Array=model.water_section(7,3,14.4375).vertices
    var proof:=SURCHARGE.capture_planform(field,top,14.4375,15.0,7,3)
    if proof.get("status")!="OBSERVED_FIXED_PLANFORM":
        return false
    proof["vertices"]=top
    proof["base_ml"]=base_ml
    if native_mode:
        expansion=SHORELINE.capture(field,model,proof,sections,Vector3(0.03125,12.125,-7.96875),7,3)
        if expansion.get("status")!="OBSERVED_EXPANDED_SHORELINE":
            print("SHORELINE EXPANSION ",expansion)
            return false
    else:
        var curve:=PackedInt64Array()
        for tick in range(231,241):
            curve.append(volume_ml(float(tick)/16.0)-base_ml)
        expansion={"status":"OBSERVED_EXPANDED_SHORELINE","model":model,"revision":7,"generation":3,"base_ml":base_ml,"cap_tick":231,"extra_curve_ml":curve}
    var core:=SURCHARGE.new()
    if not core.begin(proof,top,base_ml,sections,7,3):
        return false
    var invalid: Dictionary=expansion.duplicate()
    var invalid_curve: PackedInt64Array=expansion.extra_curve_ml.duplicate()
    invalid_curve[1]=0
    invalid["extra_curve_ml"]=invalid_curve
    if core.attach_expanded(invalid) or not core.attach_expanded(expansion) or core.attach_expanded(expansion):
        return false
    if core.state().stock_ml!=base_ml or absf(core.height()-14.4375)>0.000001:
        return false
    var receiver:=PackedInt64Array([0,0])
    var handoff:=func(amounts: PackedInt64Array) -> bool:
        receiver[0]+=amounts[0]
        receiver[1]+=amounts[1]
        return true
    var tails:=PackedFloat64Array([8.0,8.0])
    var previous: Dictionary={}
    var rising: Array[Dictionary]=[]
    var falling: Array[Dictionary]=[]
    for phase in range(2):
        var landmarks: Array=SWEEP.UP if phase==0 else SWEEP.DOWN
        var samples: Array[Dictionary]=rising if phase==0 else falling
        var input_before:=int(core.state().input_ml)
        for tick in range(20000):
            var before:=core.state()
            if not core.step(SWEEP.SOURCE_LPS*100 if phase==0 else 0,7,3,PackedInt64Array([214000000-receiver[0],252000000-receiver[1]]),tails,handoff):
                return false
            var after:=core.state()
            if after.port_ml!=receiver or int(after.stock_ml)+receiver[0]+receiver[1]!=after.input_ml or after.rejected_ml!=0:
                return false
            if phase==1 and int(after.input_ml)!=input_before:
                return false
            var h:=float(landmarks[samples.size()])
            if (phase==0 and after.head_m>=h) or (phase==1 and after.head_m<=h):
                var recorded:=SWEEP.sample(before,after,sections,tails,7,3)
                if not SWEEP.monotonic(previous,recorded,phase==0):
                    print("HEAD SWEEP SAMPLE FAIL ",after," previous ",previous," recorded ",recorded)
                    return false
                var wrong:=after.duplicate(true)
                wrong.port_lps=PackedFloat64Array([1.0,1.0])
                if not SWEEP.sample(before,wrong,sections,tails,7,3).is_empty() or not SWEEP.sample(before,after,sections,PackedFloat64Array([14.6,8.0]),7,3).is_empty():
                    return false
                var measured_area:=SHORELINE.area(core.water())
                if measured_area<=float(proof.area_m2) or (not previous.is_empty() and ((measured_area>float(previous.area_m2))!=(phase==0))):
                    return false
                recorded["area_m2"]=measured_area
                previous=recorded
                samples.append(recorded)
                print("HYD SHORELINE FOCAL SAMPLE phase=",phase," target_m=",h," head_m=",recorded.head_m," q_lps=",recorded.q_lps," expected_lps=",recorded.expected_lps," area_m2=",measured_area)
                if samples.size()==landmarks.size():
                    break
        if samples.size()!=landmarks.size():
            return false
    var final:=core.state()
    if rising[-1].head_m<0.45 or rising[-1].head_m>=0.5 or final.head_m>0.12 or not final.conserved:
        return false
    print("HYD SHORELINE FOCAL PASS rise=4 fall=3 peak_head_m=",rising[-1].head_m," peak_q_lps=",rising[-1].q_lps," final_q_lps=",falling[-1].q_lps," receiver_ml=",receiver," base_area=",proof.area_m2," peak_area=",rising[-1].area_m2," final_area=",falling[-1].area_m2," native=",native_mode," conserved=true")
    return true

func _initialize() -> void:
    call_deferred("_finish")

func _finish() -> void:
    var passed:=_run()
    if not passed:
        printerr("HYD SHORELINE FOCAL FAIL")
    quit(0 if passed else 1)
