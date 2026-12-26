extends SceneTree
const RATING=preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const FIXTURE=preload("res://scripts/hydraulics/hydraulic_network_merge_fixture.gd")
const SURCHARGE=preload("res://scripts/hydraulics/hydraulic_surcharge.gd")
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
    var top:=PackedVector3Array([Vector3(-4.875,14.4375,-8),Vector3(0,14.4375,-12.875),Vector3(4.875,14.4375,-8),Vector3(-4.875,14.4375,-8),Vector3(4.875,14.4375,-8),Vector3(0,14.4375,-3.125)])
    var proof:=SURCHARGE.capture_planform(field,top,14.4375,15.0,7,3)
    if proof.get("status")!="OBSERVED_FIXED_PLANFORM":
        print("HEAD SWEEP PROOF ",proof)
        return false
    var core:=SURCHARGE.new()
    if not core.begin(proof,top,38626664,sections,7,3):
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
                previous=recorded
                samples.append(recorded)
                print("HYD HEAD SWEEP FOCAL SAMPLE phase=",phase," target_m=",h," head_m=",recorded.head_m," q_lps=",recorded.q_lps," expected_lps=",recorded.expected_lps)
                if samples.size()==landmarks.size():
                    break
        if samples.size()!=landmarks.size():
            return false
    var final:=core.state()
    if rising[-1].head_m<0.45 or rising[-1].head_m>=0.5 or final.head_m>0.12 or not final.conserved:
        return false
    print("HYD HEAD SWEEP FOCAL PASS rise=4 fall=3 peak_head_m=",rising[-1].head_m," peak_q_lps=",rising[-1].q_lps," final_q_lps=",falling[-1].q_lps," receiver_ml=",receiver," conserved=true")
    return true

func _initialize() -> void:
    call_deferred("_finish")

func _finish() -> void:
    var passed:=_run()
    if not passed:
        printerr("HYD HEAD SWEEP FOCAL FAIL")
    quit(0 if passed else 1)
