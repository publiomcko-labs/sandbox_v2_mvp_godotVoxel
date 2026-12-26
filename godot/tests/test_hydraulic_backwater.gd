extends SceneTree
const RATING=preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const FIXTURE=preload("res://scripts/hydraulics/hydraulic_backwater_fixture.gd")
const SURCHARGE=preload("res://scripts/hydraulics/hydraulic_surcharge.gd")
const SHORELINE=preload("res://scripts/hydraulics/hydraulic_expanded_shoreline.gd")
const CONTROL=preload("res://scripts/hydraulics/hydraulic_backwater_control.gd")
const BACK=preload("res://scripts/hydraulics/hydraulic_backwater_rating.gd")
const GEOMETRY=preload("res://scripts/hydraulics/hydraulic_backwater_geometry.gd")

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
            print("BACKWATER SECTION ",measured)
            return false
        sections.append(measured)
    var native_mode: bool="--native" in OS.get_cmdline_user_args()
    var profiles: Array[Dictionary]=[]
    var base_ml:=0
    if native_mode:
        if not ClassDB.class_exists("DomainSnapshotProbe"):
            return false
        var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
        var field_data: Dictionary=field.capture_field(Vector3i(-8,11,-16),Vector3i(17,6,17))
        var seed:=Vector3(0.03125,12.125,-7.96875)
        var result: Dictionary=native.begin_implicit(field_data.bytes,field_data.origin,field_data.size,7,3,seed,231)
        for i in range(200):
            if result.get("status")!="PENDING":
                break
            result=native.step_implicit(7,3,256,2000)
        if result.get("status")!="READY":
            print("BACKWATER SOURCE BASE ",result)
            return false
        var model: RefCounted=native.implicit_water_model(7,3)
        if not is_instance_valid(model):
            return false
        base_ml=int(model.water_profile(7,3).capacity_ml)
        var top: PackedVector3Array=model.water_section(7,3,14.4375).vertices
        var proof:=SURCHARGE.capture_planform(field,top,14.4375,15.0,7,3)
        if proof.get("status")!="OBSERVED_FIXED_PLANFORM":
            return false
        proof["vertices"]=top
        proof["base_ml"]=base_ml
        var expanded:=SHORELINE.capture(field,model,proof,sections,seed,7,3)
        if expanded.get("status")!="OBSERVED_EXPANDED_SHORELINE":
            print("BACKWATER SOURCE EXPANSION ",expanded)
            return false
        var source: RefCounted=expanded.model
        profiles.append(source.water_profile(7,3))
        var receivers: Array[RefCounted]=[]
        for j in range(2):
            var receptor:=GEOMETRY.receiver(field,source,sections[j],FIXTURE.center(j+1),7,3)
            if receptor.get("status")!="OBSERVED_RECEIVER_CONTROL":
                print("BACKWATER RECEIVER ",receptor)
                return false
            receivers.append(receptor.model)
            profiles.append(receptor.profile)
            print("HYD BACKWATER NATIVE GEOMETRY PASS receiver=",j+1," widths=",receptor.widths," capacity_ml=",receptor.profile.capacity_ml)
        if receivers[0].water_overlaps(receivers[1]):
            return false
    else:
        for j in range(3):
            var floor_tick:=192 if j==0 else 208
            var curve:=PackedInt64Array()
            for tick in range(floor_tick,241):
                var d:=float(tick-floor_tick)/16.0
                var excess:=maxf(0.0,d-(2.5 if j==0 else 1.5))
                curve.append(roundi(8000000.0/3.0*pow(d,3)-(8000000.0 if j==0 else 4000000.0)/3.0*pow(excess,3)))
            profiles.append({"status":"OBSERVED_PROFILE","partitioned_control":true,"authorized":false,"certified":false,"revision":7,"generation":3,"floor_ticks":floor_tick,"ceiling_ticks":240,"capacity_ml":curve[-1],"capacity_samples_ml":curve})
        base_ml=CONTROL.volume_at(profiles[0],14.4375)
    var free:=BACK.evaluate(sections[0],14.95,14.0,7,3)
    var critical:=BACK.evaluate(sections[0],14.95,14.8,7,3)
    var sub:=BACK.evaluate(sections[0],14.95,14.93,7,3)
    var reverse:=BACK.evaluate(sections[0],14.93,14.95,7,3)
    var equal:=BACK.evaluate(sections[0],14.95,14.95,7,3)
    if free.get("regime")!="FREE_CRITICAL" or absf(float(critical.q_lps)-float(free.q_lps))>0.000001 or sub.get("regime")!="SUBMERGED" or not (sub.q_lps>0.0 and sub.q_lps<free.q_lps) or absf(float(sub.q_lps)+float(reverse.q_lps))>0.000001 or equal.q_lps!=0.0:
        print("BACKWATER LAW ",free," ",critical," ",sub," ",reverse," ",equal)
        return false
    if BACK.evaluate(sections[0],15.01,14.9,7,3).get("status")!="INCONCLUSIVE" or BACK.evaluate(sections[0],14.9,14.8,8,3).get("status")!="INCONCLUSIVE":
        return false
    var control:=CONTROL.new()
    if not control.begin(profiles,sections,PackedInt64Array([base_ml,0,0]),7,3):
        return false
    var before:=control.state()
    if control.step(1000,8,3) or control.step(int(profiles[0].capacity_ml),7,3) or control.state()!=before:
        return false
    var peak:=0.0
    var source_on:=true
    var saw_free:=false
    var saw_sub:=false
    var smallest_ratio:=1.0
    var settled:=false
    for i in range(50000):
        if not control.step(120000 if source_on else 0,7,3):
            print("BACKWATER STEP FAIL ",control.state())
            return false
        var st:=control.state()
        if not st.conserved or st.stock_ml[1]!=st.stock_ml[2] or st.last.moved_ml[0]!=st.last.moved_ml[1]:
            return false
        var q: float=st.last.q_lps[0]
        var qfree: float=st.last.free_lps[0]
        if st.last.regimes[0]=="FREE_CRITICAL" and q>0.1:
            saw_free=true
        if st.last.regimes[0]=="SUBMERGED" and q>0.0 and qfree>0.0:
            saw_sub=true
            smallest_ratio=minf(smallest_ratio,q/qfree)
        if source_on and st.levels[0]>=14.95:
            peak=st.levels[0]
            source_on=false
            print("HYD BACKWATER FOCAL SOURCE OFF levels=",st.levels," stock_ml=",st.stock_ml," q_lps=",st.last.q_lps)
        if not source_on and st.levels[1]>14.5 and st.levels[2]>14.5 and absf(st.levels[0]-st.levels[1])<=0.0005 and absf(st.levels[0]-st.levels[2])<=0.0005 and absf(q)<=5.0:
            settled=true
            break
    var final:=control.state()
    if not settled or not saw_free or not saw_sub or smallest_ratio>0.75 or peak<14.95 or peak>15.0 or not final.conserved:
        print("BACKWATER FOCAL FINAL ",final," settled=",settled," free=",saw_free," sub=",saw_sub," ratio=",smallest_ratio)
        return false
    # Independent reverse flow above a shared sill, with zero added mass.
    var backwards:=CONTROL.new()
    var initial:=PackedInt64Array([CONTROL.volume_at(profiles[0],14.7),CONTROL.volume_at(profiles[1],14.9),CONTROL.volume_at(profiles[2],14.7)])
    if not backwards.begin(profiles,sections,initial,7,3) or not backwards.step(0,7,3):
        return false
    var re:=backwards.state()
    if re.stock_ml[0]<=initial[0] or re.stock_ml[1]>=initial[1] or re.last.q_lps[0]>=0 or not re.conserved or re.input_ml!=initial[0]+initial[1]+initial[2]:
        return false
    print("HYD BACKWATER FOCAL PASS native=",native_mode," free_lps=",free.q_lps," submerged_lps=",sub.q_lps," reverse_lps=",re.last.q_lps[0]," equal_zero=true peak_m=",peak," final_levels=",final.levels," ratio=",smallest_ratio," stock_ml=",final.stock_ml," input_ml=",final.input_ml," ticks=",final.tick," conserved=true")
    return true

func _initialize() -> void:
    call_deferred("_finish")

func _finish() -> void:
    var ok:=_run()
    if not ok:
        printerr("HYD BACKWATER FOCAL FAIL")
    quit(0 if ok else 1)
