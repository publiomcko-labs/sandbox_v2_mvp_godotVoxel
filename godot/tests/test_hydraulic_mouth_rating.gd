extends SceneTree
const RATING=preload("res://scripts/hydraulics/hydraulic_mouth_rating.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const INVENTORY=preload("res://scripts/hydraulics/hydraulic_lab_mouth_inventory.gd")
const FIXTURE=preload("res://scripts/hydraulics/hydraulic_network_merge_fixture.gd")

class SectionField extends RefCounted:
    var kind: String
    func _init(k: String) -> void:
        kind=k
    func _height(id: Vector2i,_reference: float) -> float:
        var x:=absf(float(id.y)*0.5)
        if kind=="unknown" and x>=1.0:
            return NAN
        if kind=="unbounded":
            return 0.0
        if kind=="lower" and x>=0.5:
            return -0.01
        if kind=="flat":
            return maxf(0.0,x-1.0)
        if kind=="wide":
            return 0.25*x
        return 0.5*x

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

class SourceFootprint extends RefCounted:
    func water_covers(revision: int,generation: int,p: Vector3) -> bool:
        return revision==7 and generation==3 and absf(p.x)+absf(p.z+8.0)<=4.875

func witness(pos: Vector3,dir: Vector3) -> Dictionary:
    return {"status":"OBSERVED_LOCAL_RIM","position":pos,"launch_direction":dir,"approach":pos-dir*0.5-Vector3.UP*0.25,"downstream":pos+dir*0.5-Vector3.UP*0.25,"revision":7,"generation":3,"authorized":false,"certified":false,"activation_ticks":ceili(pos.y*16)-1}

func section(field: RefCounted,mouth: Dictionary) -> Dictionary:
    var job:=RATING.new()
    job.begin(field,mouth,7,3)
    for i in range(300):
        if job.work(1,10000):
            return job.result()
    return {}

func rate(s: Dictionary,h: float,tail: float=0.0,density: float=1000.0,cd: float=1.0,revision: int=7) -> Dictionary:
    return RATING.evaluate(s,h,tail,9.81,density,cd,revision,3)

func near(a: float,b: float) -> bool:
    return absf(a-b)<=1e-7*maxf(1.0,absf(b))

func _run() -> bool:
    var m:=witness(Vector3.ZERO,Vector3.RIGHT)
    var s:=section(SectionField.new("triangle"),m)
    var q:=rate(s,0.25)
    var k:=sqrt(9.81)*pow(2.0/3.0,1.5)
    var exact:=k*2.0/0.5*0.4*pow(0.25,2.5)
    if q.get("status")!="ESTIMATED_FREE_DISCHARGE" or not near(q.q_m3_s,exact) or not near(q.width_m,1.0) or not near(q.area_m2,0.125):
        return false
    var wide:=rate(section(SectionField.new("wide"),m),0.25)
    var flat:=rate(section(SectionField.new("flat"),m),0.25)
    var flat_exact:=k*(2.0*pow(0.25,1.5)+0.8*pow(0.25,2.5))
    if not near(wide.q_m3_s,2.0*exact) or not near(flat.q_m3_s,flat_exact) or not near(rate(s,0.125).q_m3_s,exact/pow(2.0,2.5)):
        return false
    if rate(s,0.0).q_l_s!=0.0 or rate(s,-0.1).q_l_s!=0.0 or rate(s,0.25,0.3).q_l_s!=0.0 or rate(s,0.25,0.1).get("reason")!="SUBMERGED_OUTLET" or rate(s,0.51).get("reason")!="ABOVE_OBSERVED_BANKS" or rate(s,0.25,0.0,1000.0,1.0,8).get("reason")!="SECTION_INVALID_OR_STALE":
        return false
    var alternate:=rate(s,0.25,0.0,800.0,0.5)
    if not near(alternate.q_m3_s,exact/2.0) or not near(alternate.mass_kg_s,exact*400.0):
        return false
    for kind in ["unknown","unbounded","lower"]:
        if section(SectionField.new(kind),m).get("status")!="INCONCLUSIVE":
            return false
    if section(SectionField.new("triangle"),witness(Vector3.ZERO,Vector3(1,0,1))).get("status")!="INCONCLUSIVE":
        return false
    # Real signed capture through the same rim interpolator and grouping
    # used by the owner runtime. No native DLL required for this focal.
    var field:=FixtureField.new()
    var rim:=RIM.new()
    if not rim.begin(field,FIXTURE.center(0),7,3):
        return false
    var result: Dictionary={}
    for j in range(50000):
        result=rim.work(128,10000)
        if result.get("status")!="PENDING":
            break
    if result.get("status")!="RIM_CANDIDATE":
        return false
    var top:=PackedVector3Array()
    for x in range(-5,5):
        for z in range(-13,-3):
            var a:=Vector3(x,14.4375,z)
            var b:=a+Vector3.RIGHT
            var c:=b+Vector3.BACK
            var d:=a+Vector3.BACK
            top.append_array(PackedVector3Array([a,b,c,a,c,d]))
    var crest: Vector3=result.crest
    var primary:=witness(crest,Vector3(-1,0,0) if crest.x<0 else Vector3.RIGHT)
    var inventory:=INVENTORY.new()
    inventory.begin(rim,SourceFootprint.new(),top,primary,7,3,int(result.ceiling_ticks),true)
    for i in range(30000):
        if inventory.work(7,10000):
            break
    var receipt: Dictionary=inventory.result()
    if receipt.get("status")!="OBSERVED_LOCAL_INVENTORY" or receipt.partial or receipt.mouths.size()!=2 or not rim.current():
        return false
    for outlet: Dictionary in receipt.mouths:
        var local: Dictionary=outlet.rating_section
        var candidate:=rate(local,outlet.position.y+0.25,outlet.position.y)
        print("HYD RATING CAPTURE crest=",outlet.position," status=",local.status," q_lps=",candidate.get("q_l_s",-1)," samples=",local.points.size())
        if candidate.get("status")!="ESTIMATED_FREE_DISCHARGE" or not near(candidate.q_m3_s,exact):
            return false
    print("HYD MOUTH RATING FOCAL PASS narrow_lps=",q.q_l_s," wide_lps=",wide.q_l_s," flat_lps=",flat.q_l_s," capture_mouths=2")
    return true

func _initialize() -> void:
    var ok:=_run()
    if not ok:
        print("HYD MOUTH RATING FOCAL FAIL")
    quit(0 if ok else 1)
