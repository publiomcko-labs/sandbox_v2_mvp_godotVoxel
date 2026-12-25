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

func _fill(flow: RefCounted,command: int,volume: int) -> bool:
    if flow.input(command,volume)!=0:
        return false
    for i in range(500):
        if flow.state().full:
            return flow.state().conserved
        if not flow.step() or not flow.state().conserved:
            return false
    return false

func _test() -> bool:
    var a:=_model(0,24)
    var b:=_model(20,23)
    var c:=_model(40,22)
    var d:=_model(60,21)
    var stale:=_model(80,20,8)
    if a==null or b==null or c==null or d==null or stale==null:
        return false
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview")
    if not flow.configure_implicit_cascade(a,2) or not _fill(flow,1,int(a.water_profile(7,3).capacity_ml)):
        return false
    if flow.append_implicit_branch(0,a,24,2.0,10000000) or flow.append_implicit_branch(0,stale,24,2.0,10000000):
        return false
    if not flow.append_implicit_branch(0,b,24,2.0,10000000) or not flow.append_implicit_branch(0,c,24,2.0,10000000):
        return false
    if not _fill(flow,2,int(b.water_profile(7,3).capacity_ml)+int(c.water_profile(7,3).capacity_ml)):
        return false
    if not flow.append_implicit_branch(1,d,24,2.0,10000000):
        return false
    var rest:=Vector3(60,-1.34375,0)
    if not d.water_contains(7,3,rest) or d.water_contains(8,3,rest) or d.water_contains(7,3,Vector3(60,-2.5,0)):
        return false
    if flow.connect_implicit_receiver(2,3,24,2.0,10000000,8,3,rest) or not flow.connect_implicit_receiver(2,3,24,2.0,10000000,7,3,rest):
        return false
    if flow.connect_implicit_receiver(2,3,24,2.0,10000000,7,3,rest):
        return false
    if not _fill(flow,3,int(d.water_profile(7,3).capacity_ml)):
        return false
    var state: Dictionary=flow.state()
    return state.conserved and state.full and not state.serial and not state.authorized and state.basin_count==4 and state.link_count==4 and state.links[0].from==0 and state.links[1].from==0 and state.links[2].arrived_ml>0 and state.links[3].arrived_ml>0 and state.links[2].arrived_ml+state.links[3].arrived_ml==int(d.water_profile(7,3).capacity_ml)

func _run() -> void:
    var ok:=_test()
    print("HYD NETWORK NATIVE PASS" if ok else "HYD NETWORK NATIVE FAIL")
    quit(0 if ok else 1)
