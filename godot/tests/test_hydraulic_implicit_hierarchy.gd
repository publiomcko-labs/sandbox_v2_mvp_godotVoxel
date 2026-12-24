extends SceneTree
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")

# Identical to C++ three-lobe fixture. The source is only ~11 cm deep
# at the intermediate cap, below the normal 20 cm descent requirement.
class Field extends RefCounted:
    var revision:=7
    func _generation_matches(generation: int) -> bool:
        return generation==3
    static func raw(x: int,y: int,z: int) -> int:
        var left:=2.45+(0.5 if x< -8 else 0.04)*float((x+8)*(x+8))
        var middle:=-1.9+0.5*float((x+2)*(x+2))
        var right:=-1.9+0.5*float((x-2)*(x-2))
        return roundi(64.0*(float(y)-minf(left,minf(middle,right))-0.5*float(z*z)))
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        for z in range(size.z):
            for x in range(size.x):
                for y in range(size.y):
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),raw(x+origin.x,y+origin.y,z+origin.z))
        return {"available":true,"revision":revision,"generation":3,"origin":origin,"size":size,"bytes":bytes}
    static func surface(x: float,z: float) -> float:
        var i:=floori(x)
        var j:=floori(z)
        var a:=lerpf(float(-raw(i,0,j))/64.0,float(-raw(i+1,0,j))/64.0,x-i)
        var b:=lerpf(float(-raw(i,0,j+1))/64.0,float(-raw(i+1,0,j+1))/64.0,x-i)
        return lerpf(a,b,z-j)

# Standalone parser/survey control only, not a substitute for native water.
class MockCoverage extends RefCounted:
    var region: int
    var ceiling: int
    func _init(r: int,c: int) -> void:
        region=r
        ceiling=c
    func water_covers(revision: int,generation: int,point: Vector3) -> bool:
        if revision!=7 or generation!=3:
            return false
        var inside:=point.x< -5.5 if region==0 else (point.x>= -5.5 and point.x<0.0 if region==1 else point.x>=0.0)
        return inside and Field.surface(point.x,point.z)<float(ceiling)/16.0

func _initialize() -> void:
    call_deferred("_run")

func _rim(a: RefCounted,b: RefCounted,c: RefCounted,cap: int=41,expect: bool=true,limited: RefCounted=null) -> bool:
    var survey=RIM.new()
    if not survey.begin(Field.new(),Vector3(2,-1.9,0),7,3,4,2,[b,c],a,cap):
        return false
    var result: Dictionary={}
    for i in range(30000):
        result=survey.work(128,4000)
        if result.get("status")!="PENDING":
            break
    print("HYD HIERARCHY SURVEY status=",result.get("status")," reason=",result.get("reason")," ceiling_ticks=",result.get("ceiling_ticks")," upstream_contact=",result.get("upstream_contact",false)," approach=",result.get("approach")," downstream=",result.get("downstream"))
    if not expect:
        return result.get("status")=="INCONCLUSIVE" and result.get("reason")=="UPSTREAM_CEILING_REACHED_WITHOUT_CONTACT"
    var ok: bool=result.get("status")=="RIM_CANDIDATE" and result.get("upstream_contact")==true and result.get("ceiling_ticks")==41 and result.crest.y-result.downstream.y<0.20 and survey.current()
    if ok and is_instance_valid(limited):
        ok=limited.water_covers(7,3,result.approach) and not limited.water_covers(7,3,result.downstream) and a.water_covers(7,3,result.downstream)
        print("HYD HIERARCHY NATIVE RIM JOIN ", "PASS" if ok else "FAIL")
    return ok

func _model(seed: Vector3,ceiling: int) -> RefCounted:
    var query: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if query==null:
        return null
    var origin:=Vector3i(-14,-5,-8)
    var size:=Vector3i(25,14,17)
    var field:=Field.new()
    var result: Dictionary=query.begin_implicit(field.capture_field(origin,size).bytes,origin,size,7,3,seed,ceiling)
    if result.get("status")!="PENDING":
        return null
    for i in range(30000):
        result=query.step_implicit(7,3,256,2000)
        if result.get("status")!="PENDING":
            break
    if result.get("status")!="READY":
        print("HYD HIERARCHY MODEL FAIL ",result)
        return null
    var model: RefCounted=query.implicit_water_model(7,3)
    query.cancel_session()
    return model

func _fill(flow: RefCounted,command: int,ml: int) -> bool:
    if flow.input(command,ml)!=0:
        return false
    for i in range(200):
        if flow.state().full:
            break
        if not flow.step() or not flow.state().conserved:
            return false
    return flow.state().full and flow.state().conserved

func _native() -> bool:
    var a:=_model(Vector3(-8,2.5,0),41)
    var b:=_model(Vector3(-2,-1.75,0),1)
    var c:=_model(Vector3(2,-1.75,0),1)
    var limited:=_model(Vector3(2,-1.75,0),41)
    var outer:=_model(Vector3(2,-1.75,0),60)
    if a==null or b==null or c==null or limited==null or outer==null:
        return false
    if not _rim(a,b,c,41,true,limited):
        return false
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    if flow==null or not flow.configure_implicit_cascade(a,2):
        return false
    if not _fill(flow,1,int(a.water_profile(7,3).capacity_ml)):
        return false
    if not flow.append_implicit_cascade(b,12,1.0,10000000) or not _fill(flow,2,int(b.water_profile(7,3).capacity_ml)):
        return false
    if not flow.append_implicit_cascade(c,12,1.0,10000000) or not _fill(flow,3,int(c.water_profile(7,3).capacity_ml)):
        return false
    var old: Dictionary=flow.state()
    if flow.merge_implicit_tail(outer,2)!=null or flow.state().total_ml!=old.total_ml:
        return false
    var merged: RefCounted=flow.merge_implicit_tail(limited,2)
    var first: Dictionary=flow.state()
    if merged==null or first.total_ml!=old.total_ml or first.basin_count!=2 or first.link_count!=1 or first.source_identity!=1 or first.source_group!=1 or first.merge_count!=1 or first.last_merge.left!=2 or first.last_merge.right!=3:
        return false
    if not _fill(flow,4,int(first.remaining_ml)):
        return false
    var up: Dictionary=flow.state()
    if not is_equal_approx(float(up.basins[-1].height_m),41.0/16.0):
        return false
    var final_model: RefCounted=flow.merge_implicit_tail(outer,42)
    var second: Dictionary=flow.state()
    if final_model==null or second.total_ml!=up.total_ml or second.basin_count!=1 or second.link_count!=0 or second.source_identity!=1 or second.source_group!=5 or second.merge_count!=2 or second.last_merge.left!=1 or second.last_merge.right!=4:
        return false
    if not is_equal_approx(float(second.basins[0].height_m),41.0/16.0):
        return false
    var history: Array=flow.implicit_merge_history()
    if history.size()!=2 or history[0].group!=4 or history[1].group!=5:
        return false
    if not _fill(flow,5,int(second.remaining_ml)):
        return false
    var last: Dictionary=flow.state()
    return last.total_ml==final_model.water_profile(7,3).capacity_ml and last.source_identity==1 and last.source_group==5 and not last.authorized and not last.certified

func _run() -> void:
    var a:=MockCoverage.new(0,41)
    var b:=MockCoverage.new(1,1)
    var c:=MockCoverage.new(2,1)
    var ok:=_rim(a,b,c) and _rim(a,b,c,40,false)
    print("HYD HIERARCHY RIM FOCAL PASS" if ok else "HYD HIERARCHY RIM FOCAL FAIL")
    if not ok or "--rim-only" in OS.get_cmdline_user_args():
        quit(0 if ok else 1)
        return
    ok=_native()
    print("HYD HIERARCHY NATIVE PASS" if ok else "HYD HIERARCHY NATIVE FAIL")
    quit(0 if ok else 1)
