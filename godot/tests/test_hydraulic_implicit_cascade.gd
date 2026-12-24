extends SceneTree

func _initialize() -> void:
    call_deferred("_run")

# Three actual native implicit volumes from a compact SDF field. The
# fixture is independent of the real procedural-world campaign below.
func _model(x_offset: int,ceiling: int,revision: int=7) -> RefCounted:
    if not ClassDB.class_exists("DomainSnapshotProbe"):
        return null
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe") as RefCounted
    var origin:=Vector3i(x_offset-4,-3,-4)
    var size:=Vector3i(9,7,9)
    var bytes:=PackedByteArray()
    bytes.resize(size.x*size.y*size.z*2)
    for z in range(size.z):
        for x in range(size.x):
            for y in range(size.y):
                var dx:=x-4
                var dz:=z-4
                var h:=origin.y+y
                var raw:=roundi(64.0*(float(h)+1.5-float(dx*dx+dz*dz)/2.0))
                bytes.encode_s16(2*((z*size.x+x)*size.y+y),raw)
    var result: Dictionary=native.begin_implicit(bytes,origin,size,revision,3,Vector3(float(x_offset)+0.03125,-1.34375,0.03125),ceiling)
    if result.get("status")!="PENDING":
        return null
    for i in range(30000):
        result=native.step_implicit(revision,3,256,2000)
        if result.get("status")!="PENDING":
            break
    if result.get("status")!="READY":
        print("HYD CASCADE MODEL FAIL ",result)
        return null
    var model: RefCounted=native.implicit_water_model(revision,3)
    native.cancel_session()
    return model

func _test() -> bool:
    var a:=_model(0,24)
    var b:=_model(20,23)
    var c:=_model(40,22)
    var stale:=_model(60,21,8)
    var higher:=_model(80,25)
    if a==null or b==null or c==null or stale==null or higher==null:
        return false
    var pa: Dictionary=a.water_profile(7,3)
    var pb: Dictionary=b.water_profile(7,3)
    var pc: Dictionary=c.water_profile(7,3)
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    if flow==null or not flow.configure_implicit_cascade(a,2):
        return false
    if flow.append_implicit_cascade(b,24,5.0,10000000) or flow.input(1,pa.capacity_ml)!=0 or not flow.step() or not flow.state().full:
        return false
    if flow.append_implicit_cascade(a,24,5.0,10000000) or flow.append_implicit_cascade(stale,24,5.0,10000000) or flow.append_implicit_cascade(higher,24,5.0,10000000):
        return false
    if not flow.append_implicit_cascade(b,24,5.0,10000000) or flow.input(2,pb.capacity_ml)!=0:
        return false
    for i in range(100):
        if not flow.step() or not flow.state().conserved:
            return false
        if flow.state().full:
            break
    if not flow.state().full or flow.state().basins[1].stock_ml!=pb.capacity_ml:
        return false
    if flow.append_implicit_cascade(a,36,4.0,10000000) or flow.append_implicit_cascade(b,36,4.0,10000000):
        return false
    if not flow.append_implicit_cascade(c,36,4.0,10000000) or flow.input(3,pc.capacity_ml)!=0:
        return false
    if flow.state().basins[2].stock_ml!=0:
        return false
    for i in range(5):
        if not flow.step() or flow.state().basins[2].stock_ml!=0 or not flow.state().conserved:
            return false
    if not flow.step() or flow.state().basins[2].stock_ml<=0:
        return false
    for i in range(100):
        if flow.state().full:
            break
        if not flow.step() or not flow.state().conserved:
            return false
    var state: Dictionary=flow.state()
    var expected:=int(pa.capacity_ml)+int(pb.capacity_ml)+int(pc.capacity_ml)
    if not state.full or state.basin_count!=3 or state.link_count!=2 or state.total_ml!=expected or state.input_ml!=expected or state.pending_ml!=0 or state.transit_ml!=0 or state.authorized or state.certified:
        return false
    if state.basins[0].stock_ml!=pa.capacity_ml or state.basins[1].stock_ml!=pb.capacity_ml or state.basins[2].stock_ml!=pc.capacity_ml or state.links[0].arrived_ml!=int(pb.capacity_ml)+int(pc.capacity_ml) or state.links[1].arrived_ml!=pc.capacity_ml:
        return false
    var water: Dictionary=c.water_section(7,3,float(state.basins[2].height_m))
    if water.get("status")!="OBSERVED_WATER_SECTION" or water.vertices.is_empty():
        return false
    flow.freeze()
    return not flow.step() and flow.state().conserved and flow.state().status=="FROZEN"

func _run() -> void:
    var ok:=_test()
    print("HYD CASCADE NATIVE PASS" if ok else "HYD CASCADE NATIVE FAIL")
    quit(0 if ok else 1)
