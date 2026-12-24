extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

# Match the Core fixture: two disjoint low lobes, shared saddle between
# ticks 1 and 2, and a higher outer rim. A separate barrier blocks joining.
func _model(x_seed: int, ceiling: int, revision: int=7, barrier: bool=false) -> RefCounted:
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if native==null:
        return null
    var origin:=Vector3i(-6,-4,-5)
    var size:=Vector3i(13,9,11)
    var bytes:=PackedByteArray()
    bytes.resize(size.x*size.y*size.z*2)
    for z in range(size.z):
        for x in range(size.x):
            for y in range(size.y):
                var xx:=x+origin.x
                var zz:=z+origin.z
                var dx:=mini(absi(xx-2),absi(xx+2))
                var h:=y+origin.y
                var raw:=roundi(64.0*(h+1.9-0.5*(dx*dx+zz*zz)-(3.0 if barrier and xx==0 else 0.0)))
                bytes.encode_s16(2*((z*size.x+x)*size.y+y),raw)
    var result: Dictionary=native.begin_implicit(bytes,origin,size,revision,3,Vector3(x_seed,-1.75,0),ceiling)
    if result.get("status")!="PENDING":
        return null
    for i in range(30000):
        result=native.step_implicit(revision,3,256,2000)
        if result.get("status")!="PENDING":
            break
    if result.get("status")!="READY":
        print("HYD MERGE MODEL FAIL ",result)
        return null
    var model: RefCounted=native.implicit_water_model(revision,3)
    native.cancel_session()
    return model

func _test() -> bool:
    var a:=_model(-2,1)
    var b:=_model(2,1)
    var expanded:=_model(2,12)
    var stale:=_model(2,12,8)
    if a==null or b==null or expanded==null or stale==null:
        return false
    var pa: Dictionary=a.water_profile(7,3)
    var pb: Dictionary=b.water_profile(7,3)
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    if flow==null or not flow.configure_implicit_cascade(a,2):
        return false
    if flow.input(1,pa.capacity_ml)!=0 or not flow.step() or not flow.state().full:
        return false
    if not flow.append_implicit_cascade(b,12,1.0,10000000) or flow.input(2,pb.capacity_ml)!=0:
        return false
    if flow.merge_implicit_tail(expanded,2)!=null:
        return false
    for i in range(100):
        if not flow.step() or not flow.state().conserved:
            return false
        if flow.state().full:
            break
    var before: Dictionary=flow.state()
    if not before.full or before.basin_count!=2 or before.link_count!=1:
        return false
    if flow.merge_implicit_tail(stale,2)!=null or flow.merge_implicit_tail(expanded,3)!=null or flow.merge_implicit_tail(b,2)!=null:
        return false
    var joined: RefCounted=flow.merge_implicit_tail(expanded,2)
    if joined==null:
        return false
    var after: Dictionary=flow.state()
    if not after.conserved or after.full or after.basin_count!=1 or after.link_count!=0 or after.total_ml!=before.total_ml or after.input_ml!=before.input_ml or after.basins[0].stock_ml!=int(pa.capacity_ml)+int(pb.capacity_ml):
        return false
    if absf(float(after.basins[0].height_m)-0.0625)>0.000001:
        return false
    var section: Dictionary=joined.water_section(7,3,float(after.basins[0].height_m))
    if section.get("status")!="OBSERVED_WATER_SECTION" or section.vertices.is_empty():
        return false
    var left:=false
    var right:=false
    for v in section.vertices:
        left=left or v.x<-1.0
        right=right or v.x>1.0
    if not left or not right:
        return false
    var p: Dictionary=joined.water_profile(7,3)
    if flow.input(3,int(p.capacity_ml)-int(after.total_ml))!=0 or not flow.step():
        return false
    var final: Dictionary=flow.state()
    if not final.full or not final.conserved or final.total_ml!=p.capacity_ml or final.authorized or final.certified:
        return false
    flow.freeze()
    return not flow.step() and flow.state().conserved

func _run() -> void:
    var ok:=_test()
    print("HYD MERGE NATIVE PASS" if ok else "HYD MERGE NATIVE FAIL")
    quit(0 if ok else 1)
