extends SceneTree
const FIXTURE=preload("res://scripts/hydraulics/hydraulic_network_fixture.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const INVENTORY=preload("res://scripts/hydraulics/hydraulic_lab_mouth_inventory.gd")

# Captured integer grid for the SAME graph definition. The runtime test
# uses the engine-owned SDF instead of this independent fixture provider.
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

func _native_profile(field: RefCounted,id: int,ceiling: int) -> Dictionary:
    var origin:=Vector3i(-40,-3,-35)
    var size:=Vector3i(81,24,76)
    var capture: Dictionary=field.capture_field(origin,size)
    var probe: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    if probe==null:
        return {}
    var result: Dictionary=probe.begin_implicit(capture.bytes,origin,size,7,3,FIXTURE.center(id),ceiling)
    if result.get("status")!="PENDING":
        return {}
    for i in range(30000):
        result=probe.step_implicit(7,3,256,2000)
        if result.get("status")!="PENDING":
            break
    if result.get("status")!="READY":
        return {}
    var model: RefCounted=probe.implicit_water_model(7,3)
    if not is_instance_valid(model):
        return {}
    var top:=PackedVector3Array()
    var cursor:=0
    while cursor<int(result.admitted):
        var page: Dictionary=probe.implicit_geometry_page(7,3,cursor,512)
        if page.get("status")!="OBSERVED_GEOMETRY" or int(page.get("cursor",0))<=cursor:
            return {}
        top.append_array(page.top)
        cursor=int(page.cursor)
    probe.cancel_session()
    return {"model":model,"top":top}

func _source_ports(rim: RefCounted,primary: Dictionary,water: RefCounted,top: PackedVector3Array,ceiling: int) -> bool:
    var inventory:=INVENTORY.new()
    inventory.begin(rim,water,top,primary,7,3,ceiling)
    for i in range(30000):
        if inventory.work(128,10000):
            break
    var result: Dictionary=inventory.result()
    var targets: Array[int]=[]
    for outlet: Dictionary in result.mouths:
        var target: int=FIXTURE.outlet_target(0,outlet.position)
        if target not in targets:
            targets.append(target)
    targets.sort()
    print("HYD FIXTURE SOURCE PORTS groups=",result.mouths.size()," targets=",targets," partial=",result.partial)
    return result.status=="OBSERVED_LOCAL_INVENTORY" and targets==[1,2] and not result.partial and not result.authorized and not result.certified

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var field:=FixtureField.new()
    var ok:=true
    var native: bool="--native" in OS.get_cmdline_user_args()
    var expected_ceilings: Array[int]=[231,215,215,107]
    if native and not ClassDB.class_exists("DomainSnapshotProbe"):
        print("HYD FIXTURE NATIVE PROFILE FAIL: extension missing")
        quit(1)
        return
    var models: Array[RefCounted]=[]
    for id in range(4):
        var rim:=RIM.new()
        if not rim.begin(field,FIXTURE.center(id),7,3):
            ok=false
            break
        var result: Dictionary={}
        for j in range(50000):
            result=rim.work(128,10000)
            if result.get("status")!="PENDING":
                break
        print("HYD FIXTURE RIM ",FIXTURE.NAMES[id]," ",result.get("status")," crest=",result.get("crest")," ceiling=",result.get("ceiling_ticks")," downstream=",result.get("downstream"))
        if result.get("status")!="RIM_CANDIDATE" or int(result.get("ceiling_ticks",0))!=expected_ceilings[id]:
            ok=false
            break
        if id<3 and FIXTURE.outlet_target(id,result.crest)<0:
            ok=false
            break
        var profile: Dictionary={}
        if native:
            profile=_native_profile(field,id,expected_ceilings[id])
            if profile.is_empty():
                ok=false
                break
            var model: RefCounted=profile.model
            models.append(model)
            for other in range(5):
                if model.water_contains(7,3,FIXTURE.center(other))!=(other==id):
                    ok=false
            print("HYD FIXTURE NATIVE PROFILE basin=",FIXTURE.NAMES[id]," capacity_ml=",model.water_profile(7,3).capacity_ml)
        if id==0:
            # The focal checks both observed outlet groups; the native run
            # uses the actual native water footprint and triangulated top.
            var primary: Dictionary={"position":result.crest,"approach":result.approach,"downstream":result.downstream,"activation_ticks":result.ceiling_ticks}
            var top:=PackedVector3Array()
            if native:
                top=profile.top
            else:
                for x in range(-5,5):
                    for z in range(-13,-3):
                        var a:=Vector3(x,14.4375,z)
                        var b:=a+Vector3.RIGHT
                        var c:=b+Vector3.BACK
                        var d:=a+Vector3.BACK
                        top.append_array(PackedVector3Array([a,b,c,a,c,d]))
            if not _source_ports(rim,primary,profile.model if native else SourceFootprint.new(),top,expected_ceilings[id]):
                ok=false
                break
    if native:
        print("HYD FIXTURE NATIVE GEOMETRY ","PASS" if ok else "FAIL")
    print("HYD FIXTURE RIM GEOMETRY ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
