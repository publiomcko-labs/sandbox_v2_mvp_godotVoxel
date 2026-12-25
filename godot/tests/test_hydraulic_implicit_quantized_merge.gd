extends SceneTree
# Native companion to the exact signed-grid saddle Core fixture.
func _initialize() -> void:
    call_deferred("_run")

func _model(seed: Vector3,ceiling: int,ridge_extra: float=0.0) -> RefCounted:
    var origin:=Vector3i(-6,-6,-5)
    var size:=Vector3i(13,10,11)
    var bytes:=PackedByteArray()
    bytes.resize(size.x*size.y*size.z*2)
    for z in range(size.z):
        for x in range(size.x):
            for y in range(size.y):
                var wx:=x+origin.x
                var wy:=y+origin.y
                var wz:=z+origin.z
                var dx:=mini(absi(wx-2),absi(wx+2))
                var raw:=roundi(64.0*(wy+4.0-0.5*(dx*dx+wz*wz)-(ridge_extra if wx==0 else 0.0)))
                bytes.encode_s16(2*((z*size.x+x)*size.y+y),raw)
    var query: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    if query==null:
        return null
    var result: Dictionary=query.begin_implicit(bytes,origin,size,7,3,seed,ceiling)
    if result.get("status")!="PENDING":
        return null
    for i in range(30000):
        result=query.step_implicit(7,3,256,2000)
        if result.get("status")!="PENDING":
            break
    if result.get("status")!="READY":
        print("HYD QUANTIZED NATIVE MODEL FAIL ",result)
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

func _chain(a: RefCounted,b: RefCounted) -> RefCounted:
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    if flow==null or not flow.configure_implicit_cascade(a,2):
        return null
    if not _fill(flow,1,int(a.water_profile(7,3).capacity_ml)) or not flow.append_implicit_cascade(b,120,5.0,10000000) or not _fill(flow,2,int(b.water_profile(7,3).capacity_ml)):
        return null
    return flow

func _check() -> bool:
    var left:=Vector3(-2,-3.8,0)
    var right:=Vector3(2,-3.8,0)
    var a:=_model(left,-33)
    var b:=_model(right,-33)
    var at:=_model(right,-32)
    var above:=_model(right,-24)
    var ha:=_model(left,-33,0.125)
    var hb:=_model(right,-33,0.125)
    var high:=_model(right,-24,0.125)
    if a==null or b==null or at==null or above==null or ha==null or hb==null or high==null:
        return false
    var rejected:=_chain(ha,hb)
    if rejected==null:
        return false
    var high_before: Dictionary=rejected.state()
    if rejected.merge_implicit_tail(high,-32)!=null or rejected.state().total_ml!=high_before.total_ml or rejected.state().basin_count!=2:
        return false
    var flow:=_chain(a,b)
    if flow==null:
        return false
    var before: Dictionary=flow.state()
    if flow.merge_implicit_tail(at,-32)!=null or flow.state().total_ml!=before.total_ml or flow.state().basin_count!=2:
        return false
    var joined: RefCounted=flow.merge_implicit_tail(above,-32)
    var after: Dictionary=flow.state()
    if joined==null or after.total_ml!=before.total_ml or after.input_ml!=before.input_ml or after.basin_count!=1 or after.link_count!=0 or after.source_identity!=1 or after.source_group!=3 or after.merge_count!=1 or not after.conserved or not is_equal_approx(float(after.basins[0].height_m),-33.0/16.0):
        return false
    if not _fill(flow,3,int(after.remaining_ml)):
        return false
    var last: Dictionary=flow.state()
    return last.total_ml==joined.water_profile(7,3).capacity_ml and last.source_identity==1 and last.source_group==3 and not last.authorized and not last.certified

func _run() -> void:
    var ok:=_check()
    print("HYD QUANTIZED MERGE NATIVE PASS" if ok else "HYD QUANTIZED MERGE NATIVE FAIL")
    quit(0 if ok else 1)
