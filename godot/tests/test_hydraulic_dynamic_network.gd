extends SceneTree
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const INVENTORY=preload("res://scripts/hydraulics/hydraulic_lab_mouth_inventory.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const FIXTURE=preload("res://scripts/hydraulics/hydraulic_dynamic_fixture.gd")
const SHORELINE=preload("res://scripts/hydraulics/hydraulic_expanded_shoreline.gd")
const SURCHARGE=preload("res://scripts/hydraulics/hydraulic_surcharge.gd")
const GEOMETRY=preload("res://scripts/hydraulics/hydraulic_dynamic_geometry.gd")
const CONTROL=preload("res://scripts/hydraulics/hydraulic_dynamic_control.gd")
const CURVE=preload("res://scripts/hydraulics/hydraulic_backwater_control.gd")

class FixtureField extends RefCounted:
    var revision:=7
    var cache: Dictionary={}
    func _generation_matches(g: int) -> bool:
        return g==3
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        var key:=str(origin)+str(size)
        if cache.has(key):
            return cache[key]
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        for z in range(size.z):
            for x in range(size.x):
                var h: float=FIXTURE.height(origin.x+x,origin.z+z)
                for y in range(size.y):
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),clampi(roundi(64.0*(origin.y+y-h)),-32767,32767))
        var out: Dictionary={"available":true,"origin":origin,"size":size,"revision":7,"generation":3,"bytes":bytes}
        cache[key]=out
        return out

class Footprint extends RefCounted:
    var id: int
    func water_covers(_r: int,_g: int,p: Vector3) -> bool:
        var c: Vector3=FIXTURE.center(id)
        return c.y-0.25+0.5*absf(p.x-c.x)+0.5*absf(p.z-c.z)<14.4375

func _analytic_inventory(field: RefCounted,i: int) -> bool:
    var seed: Vector3=FIXTURE.center(i)
    var survey:=_survey(field,seed)
    if survey.is_empty():
        return false
    var result: Dictionary=survey.result
    var path: PackedVector3Array=result.path
    var ci:=path.find(result.crest)
    if ci<=0 or ci>=path.size()-1:
        return false
    var primary: Dictionary={"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"revision":7,"generation":3,"position":result.crest,"approach":result.approach,"downstream":result.downstream,"launch_direction":path[ci+1]-path[ci],"launch_path":path.slice(ci),"activation_ticks":231}
    var footprint:=Footprint.new()
    footprint.id=i
    var vertices:=PackedVector3Array()
    # Inventory only uses the triangle-centroid root to enumerate surface
    # samples; analytic footprint checks coverage of each sample.
    for x in range(floori(seed.x)-6,floori(seed.x)+7):
        for z in range(floori(seed.z)-6,floori(seed.z)+7):
            if footprint.water_covers(7,3,Vector3(x,14.4375,z)) or footprint.water_covers(7,3,Vector3(x+1,14.4375,z+1)):
                vertices.append(Vector3(x,14.4375,z))
                vertices.append(Vector3(x+1,14.4375,z))
                vertices.append(Vector3(x,14.4375,z+1))
    var job:=INVENTORY.new()
    job.begin(survey.rim,footprint,vertices,primary,7,3,231,true)
    for j in range(512):
        if job.work(128,2000):
            break
    var out: Dictionary=job.result()
    if out.get("status")!="OBSERVED_LOCAL_INVENTORY" or out.get("partial",true) or out.mouths.size()!=(2 if i in [0,1] else 1):
        print("DYNAMIC ANALYTIC INVENTORY ",i," ",out)
        return false
    for mouth: Dictionary in out.mouths:
        if mouth.rating_section.get("status")!="OBSERVED_SECTION":
            return false
    print("HYD DYNAMIC INVENTORY FOCAL PASS basin=",i," mouths=",out.mouths.size())
    return true

func _survey(field: RefCounted,seed: Vector3) -> Dictionary:
    var rim:=RIM.new()
    if not rim.begin(field,seed,7,3):
        return {}
    var result: Dictionary={}
    for i in range(256):
        result=rim.work(128,2000)
        if result.get("status")!="PENDING":
            break
    if result.get("status")!="RIM_CANDIDATE" or result.get("ceiling_ticks")!=231:
        print("DYNAMIC RIM ",result)
        return {}
    return {"rim":rim,"result":result}

func _base(field: RefCounted,i: int) -> Dictionary:
    var seed: Vector3=FIXTURE.center(i)
    var survey:=_survey(field,seed)
    if survey.is_empty():
        return {}
    var result: Dictionary=survey.result
    var path: PackedVector3Array=result.path
    var ci:=path.find(result.crest)
    if ci<=0 or ci>=path.size()-1:
        return {}
    var primary: Dictionary={"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"revision":7,"generation":3,"position":result.crest,"approach":result.approach,"downstream":result.downstream,"launch_direction":path[ci+1]-path[ci],"launch_path":path.slice(ci),"activation_ticks":231}
    var center:=Vector3i(seed.floor())
    var origin:=center-Vector3i(8,2,8)
    var size:=Vector3i(17,17-center.y+2,17)
    var f: Dictionary=field.capture_field(origin,size)
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var work: Dictionary=native.begin_implicit(f.bytes,origin,size,7,3,seed,231)
    for j in range(256):
        if work.get("status")!="PENDING":
            break
        work=native.step_implicit(7,3,256,2000)
    if work.get("status")!="READY":
        print("DYNAMIC BASE ",i," ",work)
        return {}
    var model: RefCounted=native.implicit_water_model(7,3)
    if not is_instance_valid(model):
        return {}
    var top: Dictionary=model.water_section(7,3,14.4375)
    if top.get("status")!="OBSERVED_WATER_SECTION":
        return {}
    var inventory:=INVENTORY.new()
    inventory.begin(survey.rim,model,top.vertices,primary,7,3,231,true)
    for j in range(256):
        if inventory.work(128,2000):
            break
    var m: Dictionary=inventory.result()
    if m.get("status")!="OBSERVED_LOCAL_INVENTORY" or m.get("partial",true) or m.mouths.size()!=(2 if i in [0,1] else 1) or not survey.rim.current():
        print("DYNAMIC INVENTORY ",i," ",m)
        return {}
    return {"model":model,"mouths":m.mouths,"top":top.vertices,"seed":seed}

func _rating(field: RefCounted,x: float) -> Dictionary:
    var rim:=RIM.new()
    if not rim.begin(field,FIXTURE.center(0),7,3):
        return {}
    var p:=Vector3(x,14.5,-8)
    var direction:=Vector3(1 if x>0 else -1,0,0)
    var mouth: Dictionary={"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"revision":7,"generation":3,"position":p,"approach":p-direction*0.5-Vector3.UP*0.25,"launch_direction":direction}
    var job:=RATING.new()
    job.begin(rim,mouth,7,3)
    for j in range(300):
        if job.work(16,2000):
            return job.result()
    return {}

func _analytic(i: int) -> Dictionary:
    var floor_tick:=192 if i==0 else 208
    var curve:=PackedInt64Array()
    for t in range(floor_tick,241):
        var d:=float(t-floor_tick)/16.0
        var extra:=maxf(0.0,d-(2.5 if i==0 else 1.5))
        var sides:=2 if i in [0,1] else 1
        curve.append(roundi(8000000.0/3.0*pow(d,3)-float(sides)*4000000.0/3.0*pow(extra,3)))
    return {"status":"OBSERVED_PROFILE","partitioned_control":true,"authorized":false,"certified":false,"revision":7,"generation":3,"floor_ticks":floor_tick,"ceiling_ticks":240,"capacity_ml":curve[-1],"capacity_samples_ml":curve}

func _run() -> bool:
    var field:=FixtureField.new()
    var native_mode: bool="--native" in OS.get_cmdline_user_args()
    var sections: Array[Dictionary]=[]
    for x: float in [-5,5,-11]:
        var section:=_rating(field,x)
        if section.get("status")!="OBSERVED_SECTION":
            return false
        sections.append(section)
    var profiles: Array[Dictionary]=[]
    if native_mode:
        if not ClassDB.class_exists("DomainSnapshotProbe"):
            return false
        var a:=_base(field,0)
        if a.is_empty():
            return false
        var source_sections: Array[Dictionary]=[]
        for m: Dictionary in a.mouths:
            source_sections.append(m.rating_section)
        var proof:=SURCHARGE.capture_planform(field,a.top,14.4375,15.0,7,3)
        proof["vertices"]=a.top
        var built:=SHORELINE.capture(field,a.model,proof,source_sections,a.seed,7,3)
        if built.get("status")!="OBSERVED_EXPANDED_SHORELINE":
            print("DYNAMIC SOURCE ",built)
            return false
        var models: Array[RefCounted]=[built.model]
        profiles.append(built.model.water_profile(7,3))
        for i in range(1,4):
            var b:=_base(field,i)
            if b.is_empty():
                return false
            var upstream: RefCounted=models[1 if i==3 else 0]
            var g:=GEOMETRY.expand(field,upstream,sections[i-1],b.model,b.mouths,false,b.seed,7,3)
            if g.get("status")!="OBSERVED_DYNAMIC_CONTROL" or (not g.frontier.is_empty())!=(i==1):
                print("DYNAMIC RECEIVER ",i," ",g)
                return false
            if i==1 and g.frontier.rating_section!=sections[2]:
                # The section is measured from the opposite normal but the
                # transverse bed must be identical (reason/status included).
                print("DYNAMIC FRONTIER MISMATCH ",g.frontier)
                return false
            for other in models:
                if g.model.water_overlaps(other):
                    return false
            profiles.append(g.profile)
            models.append(g.model)
            print("HYD DYNAMIC NATIVE GEOMETRY PASS target=",i," frontier=",not g.frontier.is_empty()," widths=",g.widths," base_ml=",g.base_ml," limit_ml=",g.profile.capacity_ml)
    else:
        for i in range(4):
            if not _analytic_inventory(field,i):
                return false
            profiles.append(_analytic(i))
    var edges: Array[Dictionary]=[{"a":0,"b":1,"section":sections[0]},{"a":0,"b":2,"section":sections[1]}]
    var first: Array[Dictionary]=[profiles[0],profiles[1],profiles[2]]
    var frontier: Dictionary={"a":1,"section":sections[2]}
    var initial:=PackedInt64Array([CURVE.volume_at(profiles[0],14.4375),0,0])
    var control:=CONTROL.new()
    if not control.begin(first,edges,initial,frontier,7,3):
        return false
    var start:=control.state()
    if control.append_receiver(1,sections[2],profiles[3],7,3) or control.merge_all(7,3) or control.step(1,8,3) or control.state()!=start:
        return false
    var dose:=120000
    var peaked:=false
    var appended:=false
    var drained:=false
    var due_input:=0
    var received_input:=0
    var q_seen:=false
    for i in range(60000):
        if not control.step(dose,7,3):
            print("DYNAMIC STEP FAIL ",control.state())
            return false
        var st:=control.state()
        if not st.conserved:
            return false
        if not peaked and st.levels[0]>=14.95:
            peaked=true
            dose=10000
            print("HYD DYNAMIC FOCAL PEAK levels=",st.levels," input_ml=",st.input_ml)
        if st.frontier_due:
            if appended or st.levels[1]<14.5 or st.edge_count!=2 or not peaked:
                return false
            due_input=st.input_ml
            if control.step(10000,7,3) or control.append_receiver(0,sections[2],profiles[3],7,3) or control.append_receiver(1,sections[2],profiles[3],8,3) or control.append_receiver(1,sections[0],profiles[3],7,3) or control.merge_all(7,3) or control.state()!=st:
                return false
            if not control.append_receiver(1,sections[2],profiles[3],7,3):
                return false
            var after:=control.state()
            if after.input_ml!=st.input_ml or after.tick!=st.tick or after.stock_ml.slice(0,3)!=st.stock_ml or after.stock_ml[3]!=0 or after.edge_count!=3 or after.frontier_due or after.source_identity!=1 or not after.conserved:
                return false
            appended=true
            print("HYD DYNAMIC FOCAL APPEND stock_ml=",after.stock_ml," input_ml=",after.input_ml," tick=",after.tick)
            continue
        if appended and st.last.q_lps[2]>0.0 and st.stock_ml[3]>0:
            q_seen=true
        if appended and not drained and st.stock_ml[3]>=5000000:
            dose=0
            drained=true
            received_input=st.input_ml
            print("HYD DYNAMIC FOCAL SOURCE OFF levels=",st.levels," stock_ml=",st.stock_ml," input_ml=",st.input_ml)
        if drained and control.can_merge():
            break
    var pre:=control.state()
    if not peaked or not appended or not drained or not q_seen or received_input<=due_input or not control.can_merge() or control.merge_all(8,3) or control.state()!=pre or not control.merge_all(7,3):
        print("DYNAMIC SETTLE FAIL ",pre)
        return false
    var merged:=control.state()
    if merged.account_count!=1 or merged.edge_count!=0 or merged.input_ml!=pre.input_ml or merged.stock_ml[0]!=pre.input_ml or merged.tick!=pre.tick or merged.source_identity!=1 or merged.source_group!=5 or merged.merge_history.child_stocks_ml!=pre.stock_ml or merged.merge_history.retired_edges.size()!=3 or not merged.conserved:
        return false
    for j in range(20):
        if not control.step(100000,7,3):
            return false
    var final:=control.state()
    if not final.conserved or final.input_ml!=merged.input_ml+2000000 or final.stock_ml[0]!=merged.stock_ml[0]+2000000 or final.levels[0]<=merged.levels[0] or final.source_identity!=1 or final.source_group!=5 or final.merge_history!=merged.merge_history or control.merge_all(7,3):
        return false
    print("HYD DYNAMIC FOCAL PASS native=",native_mode," append_atomic=true frontier_guard=true source_identity=1 source_group=",final.source_group," retired_edges=3 input_ml=",final.input_ml," merge_ml=",merged.input_ml," refill_ml=2000000 levels=",final.levels," conserved=true")
    return true

func _initialize() -> void:
    call_deferred("_finish")
func _finish() -> void:
    var ok:=_run()
    if not ok:
        printerr("HYD DYNAMIC FOCAL FAIL")
    quit(0 if ok else 1)
