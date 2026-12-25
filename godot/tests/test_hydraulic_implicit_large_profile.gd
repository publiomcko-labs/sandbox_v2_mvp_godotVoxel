extends SceneTree
# Native large connected profile, same bounded SDF as the Core focal.
func _initialize() -> void:
    call_deferred("_run")

func _model(seed: Vector3,ceiling: int) -> RefCounted:
    var origin:=Vector3i(-26,-5,-26)
    var size:=Vector3i(53,9,53)
    var bytes:=PackedByteArray()
    bytes.resize(size.x*size.y*size.z*2)
    for z in range(size.z):
        for x in range(size.x):
            for y in range(size.y):
                var wx:=x+origin.x
                var wy:=y+origin.y
                var wz:=z+origin.z
                var floor_y:=0 if wx==0 else -3
                var raw:=64*mini(mini(24-absi(wx),24-absi(wz)),wy-floor_y)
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
        print("HYD LARGE NATIVE MODEL FAIL ",result)
        return null
    var model: RefCounted=query.implicit_water_model(7,3)
    query.cancel_session()
    return model


func _check() -> bool:
    var model:=_model(Vector3(12,-2.5,0),16)
    if model==null:
        return false
    var profile: Dictionary=model.water_profile(7,3)
    var cap:=int(profile.get("capacity_ml",0))
    if cap<=4096000000 or profile.get("status")!="OBSERVED_PROFILE":
        return false
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview") as RefCounted
    if flow==null or not flow.configure_implicit_cascade(model,2):
        return false
    if flow.input(1,cap)!=0 or not flow.step():
        return false
    var state: Dictionary=flow.state()
    var section: Dictionary=model.water_section(7,3,1.0)
    if not state.full or not state.conserved or state.total_ml!=cap or state.input_ml!=cap or section.get("status")!="OBSERVED_WATER_SECTION" or section.get("vertices",PackedVector3Array()).is_empty() or state.authorized or state.certified:
        return false
    print("HYD LARGE PROFILE NATIVE PASS capacity_ml=",cap," triangles=",int(section.vertices.size()/3.0))
    return true

func _run() -> void:
    var ok:=_check()
    quit(0 if ok else 1)
