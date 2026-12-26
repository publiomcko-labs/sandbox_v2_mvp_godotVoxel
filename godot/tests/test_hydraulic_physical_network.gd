extends SceneTree
const SURCHARGE := preload("res://scripts/hydraulics/hydraulic_surcharge.gd")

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

func _native() -> bool:
    var a:=_model(0,24)
    var b:=_model(20,23)
    var c:=_model(40,22)
    if a==null or b==null or c==null:
        return false
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview")
    var base: int=a.water_profile(7,3).capacity_ml
    if not flow.configure_implicit_cascade(a,2) or not _fill(flow,1,base):
        return false
    if not flow.append_implicit_branch(0,b,24,2.0,1) or not flow.append_implicit_branch(0,c,36,3.0,1) or not flow.enable_physical_direct():
        return false
    if flow.state().rate_model!="PHYSICAL_DIRECT_OBSERVED_SCOUT_DELAY" or flow.input(2,1)==0 or flow.input_physical(1,PackedInt64Array([100,200]))==0:
        return false
    if flow.input_physical(2,PackedInt64Array([100,200]))!=0 or not flow.step():
        return false
    var n: Dictionary=flow.state()
    if n.transit_ml!=300 or n.links[0].emitted_ml!=100 or n.links[1].emitted_ml!=200 or flow.input_physical(2,PackedInt64Array([200,100]))==0:
        return false
    for i in range(3):
        if not flow.step():
            return false
    n=flow.state()
    return n.conserved and n.total_ml==base+300 and n.basins[0].stock_ml==base and n.basins[1].stock_ml==100 and n.basins[2].stock_ml==200 and n.transit_ml==0

func _section(x: float) -> Dictionary:
    var heights:=PackedFloat64Array([1.0,1.5,2.0])
    return {"status":"OBSERVED_SECTION","revision":1,"generation":7,"crest":Vector3(x,1,0),"step_m":0.5,"max_head_m":0.5,"left":heights,"right":heights,"authorized":false,"certified":false}

func _control() -> bool:
    var top:=PackedVector3Array([Vector3(0,0.9375,0),Vector3(0,0.9375,4),Vector3(4,0.9375,0),Vector3(4,0.9375,0),Vector3(0,0.9375,4),Vector3(4,0.9375,4)])
    var proof: Dictionary={"status":"OBSERVED_FIXED_PLANFORM","area_m2":16.0,"cap_m":0.9375,"limit_m":1.25,"revision":1,"generation":7,"authorized":false,"certified":false}
    var ports: Array[Dictionary]=[_section(-1),_section(1)]
    var core:=SURCHARGE.new()
    if not core.begin(proof,top,1000000,ports,1,7):
        return false
    var received:=PackedInt64Array([0,0])
    var accepted:=func(amounts: PackedInt64Array) -> bool:
        received[0]+=amounts[0]
        received[1]+=amounts[1]
        return true
    var room:=PackedInt64Array([100000,123])
    var tails:=PackedFloat64Array([0.5,0.6])
    var before:=core.state()
    if core.step(4000000,1,7,room,tails,func(_amounts: PackedInt64Array) -> bool: return false) or core.state()!=before:
        return false
    if core.step(4000000,1,7,room,PackedFloat64Array([0.5,1.01]),accepted) or core.state()!=before:
        return false
    if not core.step(4000000,1,7,room,tails,accepted):
        return false
    var after:=core.state()
    if not after.conserved or after.port_ml[1]!=123 or after.port_ml[0]<=123 or after.port_ml!=received:
        return false
    if not core.step(0,1,7,PackedInt64Array([0,0]),tails,accepted):
        return false
    return core.state().stock_ml==after.stock_ml and core.state().port_ml==received and core.state().conserved

func _run() -> void:
    if not _control():
        printerr("HYD PHYSICAL NETWORK CONTROL FAIL")
        quit(1)
        return
    print("HYD PHYSICAL NETWORK CONTROL PASS reject_atomic=true capacity_guard=true tail_guard=true")
    if "--native" in OS.get_cmdline_user_args():
        if not _native():
            printerr("HYD PHYSICAL NETWORK NATIVE FAIL")
            quit(1)
            return
        print("HYD PHYSICAL NETWORK NATIVE PASS exact_ports=true delay=true conserved=true")
    quit()
