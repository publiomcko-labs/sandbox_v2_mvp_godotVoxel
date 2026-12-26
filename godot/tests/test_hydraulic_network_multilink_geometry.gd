extends SceneTree
const FIXTURE=preload("res://scripts/hydraulics/hydraulic_network_multilink_fixture.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const MERGE=preload("res://scripts/hydraulics/hydraulic_merge_nomination.gd")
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

class RasterFootprint extends RefCounted:
    var cells: Dictionary={}
    func _init(field: RefCounted,id: int,ceiling: int) -> void:
        var seed: Vector3=FIXTURE.center(id)
        var rim:=RIM.new()
        rim.begin(field,seed,7,3)
        var q: Array[Vector2i]=[Vector2i(roundi(seed.x*2),roundi(seed.z*2))]
        cells[q[0]]=true
        var seen: Dictionary=cells.duplicate()
        var cursor:=0
        while cursor<q.size():
            var at:=q[cursor]
            cursor+=1
            for offset in [Vector2i.UP,Vector2i.DOWN,Vector2i.LEFT,Vector2i.RIGHT]:
                var p: Vector2i=at+offset
                if seen.has(p) or absi(p.x)>75 or absi(p.y)>65:
                    continue
                seen[p]=true
                var h: float=rim._height(p,seed.y)
                if is_finite(h) and h<float(ceiling)/16.0-0.00001:
                    cells[p]=true
                    q.append(p)
    func water_covers(revision: int,generation: int,p: Vector3) -> bool:
        return revision==7 and generation==3 and cells.has(Vector2i(roundi(p.x*2),roundi(p.z*2)))

func _survey_union(field: RefCounted,models: Array,upstream: RefCounted,upper: int,next_ceiling: int) -> bool:
    var rim:=RIM.new()
    if not rim.begin(field,FIXTURE.center(3),7,3,4,upper,models,upstream,next_ceiling):
        return false
    var result: Dictionary={}
    for j in range(50000):
        result=rim.work(128,10000)
        if result.get("status")!="PENDING":
            break
    print("HYD MERGE FIXTURE UNION upper=",upper," ",result.get("status")," reason=",result.get("reason")," ceiling=",result.get("ceiling_ticks")," crest=",result.get("crest")," downstream=",result.get("downstream"))
    return result.get("status")=="RIM_CANDIDATE" and result.get("ceiling_ticks")==next_ceiling and result.get("upstream_contact",false)==is_instance_valid(upstream)

func _fill(flow: RefCounted,cmd: int) -> bool:
    var remaining: int=flow.state().remaining_ml
    if remaining<=0 or flow.input(cmd,remaining)!=0:
        return false
    for j in range(10000):
        if flow.state().full:
            return flow.state().conserved
        if not flow.step():
            return false
    return false

func _native_unions(field: RefCounted,models: Array) -> bool:
    var bd:=_native_profile(field,3,227)
    var bcd:=_native_profile(field,3,231)
    if bd.is_empty() or bcd.is_empty():
        return false
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview")
    if not is_instance_valid(flow) or not flow.configure_implicit_cascade(models[0],2) or not _fill(flow,1) or not flow.append_implicit_branch(0,models[1],120,5.0,10000000) or not flow.append_implicit_branch(0,models[2],120,5.0,10000000) or not _fill(flow,2) or not flow.append_implicit_branch(1,models[3],120,5.0,10000000) or not flow.connect_implicit_receiver(2,3,120,5.0,10000000,7,3,FIXTURE.center(3)) or not _fill(flow,3):
        return false
    var before: Dictionary=flow.state()
    var joined: RefCounted=flow.merge_implicit_pair(1,3,bd.model,216)
    if not is_instance_valid(joined):
        print("HYD MERGE FIXTURE NATIVE REJECT ",flow.state().merge_reason)
        return false
    var mid: Dictionary=flow.state()
    if MERGE.audit_pair(before,mid,1,3).is_empty() or not _fill(flow,4):
        return false
    if not _survey_union(field,[models[2],joined],models[0],228,231):
        return false
    mid=flow.state()
    var final: RefCounted=flow.merge_implicit_pair(2,1,bcd.model,228)
    if not is_instance_valid(final):
        print("HYD MERGE FIXTURE NATIVE REJECT ",flow.state().merge_reason)
        return false
    var after: Dictionary=flow.state()
    if MERGE.audit_pair(mid,after,2,1).is_empty() or not _fill(flow,5):
        return false
    var last: Dictionary=flow.state()
    var both: bool=int(last.links[0].arrived_ml)>int(mid.links[0].arrived_ml) and int(last.links[1].arrived_ml)>int(mid.links[1].arrived_ml)
    print("HYD MERGE FIXTURE NATIVE UNIONS merges=",last.merge_count," total_ml=",last.total_ml," parallel=",both)
    if not (last.full and last.conserved and last.total_ml==last.input_ml and last.source_identity==1 and last.source_group==1 and last.merge_count==2 and both):
        return false
    if not _survey_union(field,[models[0],final],null,232,239):
        return false
    var abcd:=_native_profile(field,3,239)
    var e:=_native_profile(field,7,239)
    if abcd.is_empty() or e.is_empty():
        return false
    var united: RefCounted=flow.merge_implicit_pair(0,1,abcd.model,232)
    if not is_instance_valid(united):
        print("HYD MULTILINK NATIVE REJECT ",flow.state().merge_reason)
        return false
    var merged: Dictionary=flow.state()
    var audit:=MERGE.audit_pair(last,merged,0,1)
    if audit.is_empty() or audit.removed_indices!=[0,1] or merged.link_count!=0 or merged.source_identity!=1 or merged.source_group!=7 or not _fill(flow,6):
        return false
    var refilled: Dictionary=flow.state()
    if not flow.append_implicit_branch(0,e.model,120,5.0,10000000) or not _fill(flow,7):
        return false
    var completed: Dictionary=flow.state()
    var history: Array=flow.implicit_merge_history()
    var ok: bool=history.size()==3 and history[-1].retired_links==merged.last_merge.retired_links and completed.full and completed.conserved and completed.source_identity==1 and completed.source_group==7 and completed.total_ml==completed.input_ml and completed.total_ml==int(refilled.total_ml)+int(completed.basins[1].stock_ml) and completed.links[0].arrived_ml==completed.basins[1].stock_ml and completed.links[0].link_id==5
    print("HYD MULTILINK NATIVE FLOW ","PASS" if ok else "FAIL"," retired=",history[-1].retired_links," final_ml=",completed.total_ml)
    return ok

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
    var expected_ceilings: Array[int]=[231,215,227,215]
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
        if FIXTURE.outlet_target(id,result.crest)<0:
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
            for other in range(4):
                if model.water_contains(7,3,FIXTURE.center(other))!=(other==id):
                    ok=false
            print("HYD FIXTURE NATIVE PROFILE basin=",FIXTURE.NAMES[id]," capacity_ml=",model.water_profile(7,3).capacity_ml)
        else:
            models.append(RasterFootprint.new(field,id,expected_ceilings[id]))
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
    if ok:
        ok=_survey_union(field,[models[1],models[3]],models[2],216,227)
    if ok and native:
        ok=_native_unions(field,models)
    elif ok:
        ok=_survey_union(field,[models[2],RasterFootprint.new(field,3,227)],models[0],228,231) and _survey_union(field,[models[0],RasterFootprint.new(field,3,231)],null,232,239)
    if native:
        print("HYD MULTILINK FIXTURE NATIVE GEOMETRY ","PASS" if ok else "FAIL")
    print("HYD MULTILINK FIXTURE RIM GEOMETRY ","PASS" if ok else "FAIL")
    quit(0 if ok else 1)
