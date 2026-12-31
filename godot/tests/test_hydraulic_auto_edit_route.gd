extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const NETWORK=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const REPAIR=preload("res://scripts/hydraulics/hydraulic_auto_route_revision.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
class Geo extends RefCounted:
    var revision:=0
    var reads:=0
    var unknown:=false
    func _generation_matches(g: int) -> bool:
        return g==1
    func capture_field(o: Vector3i,size: Vector3i) -> Dictionary:
        reads+=1
        if unknown:
            return {}
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        var k:=0
        for z in range(o.z,o.z+size.z):
            for x in range(o.x,o.x+size.x):
                for y in range(o.y,o.y+size.y):
                    var h:=maxf(0.0,2.0-absf(float(x))*0.25)
                    if x==6 and z==0:
                        h+=-0.0625 if revision==1 else 3.0 if revision==2 else 0.0
                    bytes.encode_s16(k,roundi((y-h)*64.0))
                    k+=2
        return {"available":true,"origin":o,"size":size,"revision":revision,"generation":1,"bytes":bytes}
class Model extends RefCounted:
    var id: int
    func _init(i: int) -> void:
        id=i
    func water_overlaps(other: RefCounted) -> bool:
        return other.id==id
    func water_contains(_r: int,_g: int,p: Vector3) -> bool:
        return p.x<=0.0 and p.x>=-4.0 if id==0 else absf(p.x-float(8+(id-1)*8))<0.9
    func water_covers(r: int,g: int,p: Vector3) -> bool:
        return water_contains(r,g,p)
    func storage_profile(r: int,_g: int) -> Dictionary:
        var p:=curve(r)
        p.origin=Vector3i(-4,-1,-2) if id==0 else Vector3i(8+(id-1)*8,-1,-2)
        p.size=Vector3i(5 if id==0 else 3,5,5)
        return p
    func network_rebase_disjoint(_lo: Vector3i,_hi: Vector3i,_r: int,_g: int)->bool:
        return true
    func storage_section(_r: int,_g: int,h: float)->Dictionary:
        return {"status":"OBSERVED_STORAGE_SECTION","vertices":PackedVector3Array([Vector3(id*8,h,0),Vector3(id*8+1,h,0),Vector3(id*8,h,1)])}
    func water_section(r: int,g: int,h: float)->Dictionary:
        var s:=storage_section(r,g,h)
        s.status="OBSERVED_WATER_SECTION"
        return s
    static func curve(r: int)->Dictionary:
        var v:=PackedInt64Array()
        for i in 49:
            v.append(i*1000)
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":r,"generation":1,"origin":Vector3i.ZERO,"size":Vector3i(2,5,2),"floor_ticks":0,"ceiling_ticks":48,"capacity_samples_ml":v,"capacity_ml":v[-1]}

func _initialize()->void:
    call_deferred("_run")

func _path()->PackedVector3Array:
    var p:=PackedVector3Array()
    for x in range(9):
        p.append(Vector3(x,2.0-float(x)*0.25,0))
    return p

func _proof(g: Geo,path: PackedVector3Array,bounds: AABB)->Dictionary:
    var job:=REPAIR.new()
    var dirty: Array[AABB]=[bounds]
    if not job.begin(g,path,dirty,g.revision,1,3.0,false,-1,2.0):
        return {}
    for i in 500:
        if job.work(8,2000):
            return job.result
    return {}

func _geometry()->bool:
    var geo:=Geo.new()
    var p:=_path()
    var b:=AABB(Vector3(5.9,0.45,-0.1),Vector3(.2,.2,.2))
    geo.revision=1
    var pass1:=_proof(geo,p,b)
    if pass1.get("status")!="OBSERVED" or pass1.reused_segments<=0 or pass1.cells<=0 or pass1.path[0]!=p[0] or pass1.path[-1]!=p[-1] or not pass1.path.has(Vector3(6,.4375,0)):
        print("geometry FAIL ",pass1)
        return false
    var reads:=geo.reads
    var disjoint:=_proof(geo,p,AABB(Vector3(100,0,100),Vector3.ONE))
    if disjoint.get("status")!="OBSERVED" or disjoint.path!=p or geo.reads!=reads:
        return false
    geo.revision=2
    var blocked:=_proof(geo,p,b)
    if blocked.get("status")!="INCONCLUSIVE":
        return false
    geo.unknown=true
    if _proof(geo,p,b).get("status")!="INCONCLUSIVE":
        return false
    var stale:=REPAIR.new()
    var dirty: Array[AABB]=[b]
    if not stale.begin(geo,p,dirty,2,1,3.0,false):
        return false
    geo.revision=3
    if not stale.work() or stale.result.get("reason")!="STALE":
        return false
    print("HYD AUTO EDIT ROUTE GEOMETRY FOCAL PASS local_cells=",pass1.cells," reused_segments=",pass1.reused_segments," disjoint_reads=0 blocked=true unknown=true stale=true")
    return true

func _ledger()->bool:
    var l:=NETWORK.new()
    l.streaming_forward=true
    for i in 4:
        l.add_basin(Model.curve(1),40000 if i==0 else 0)
    var receipt: Dictionary={"revision":1,"generation":1,"route":_path()}
    l.add_link(0,1,0,1.0,10,false,receipt)
    l.add_link(0,2,1,0.0,2,false,receipt)
    if not l.step(0,0.0,PackedFloat64Array([10,10])):
        return false
    l.held_edges[0]=true
    var old_packets:=l.packets.filter(func(p: Dictionary)->bool:return p.edge==0).duplicate(true)
    var before:=l.stocks.duplicate()
    if l.repair_forward_link(0,1,1.2,3,receipt)!=0 or l.stocks!=before or l.packets.filter(func(p: Dictionary)->bool:return p.edge==0)!=old_packets or l.edge_held(0):
        return false
    l.held_edges[0]=true
    var old_count:=l.links.size()
    var changed:=receipt.duplicate(true)
    changed.route=PackedVector3Array([Vector3.ZERO,Vector3(12,0,0)])
    var stale:=changed.duplicate(true)
    stale.revision=0
    if l.repair_forward_link(0,3,1.2,4,stale)>=0 or l.links.size()!=old_count or not l.edge_held(0):
        return false
    var edge:=l.repair_forward_link(0,3,1.2,4,changed)
    if edge!=2 or l.stocks!=before or l.links[0].b!=1 or l.links[2].b!=3 or not l.edge_held(0) or l.edge_held(2) or l.packets.filter(func(p: Dictionary)->bool:return p.edge==0)!=old_packets or l.quarantined_route_ml()!=1000 or l.incoming_ml(1)!=0:
        return false
    for i in 15:
        if not l.step(0,10.0,PackedFloat64Array([100,1,5])):
            return false
    if l.stocks[1]!=0 or l.stocks[2]<=0 or l.stocks[3]<=0 or l.quarantined_route_ml()!=1000 or not l.conserved():
        return false
    print("HYD AUTO EDIT ROUTE LEDGER FOCAL PASS same_edge=true original_due=true changed_receiver_new_edge=true quarantine_ml=",l.quarantined_route_ml()," independent_delivery=true conserved=true")
    return true

func _session(terrain: Node3D)->bool:
    var geo:=Geo.new()
    var s:=SESSION.new(geo,terrain,0,1)
    s.ledger.streaming_forward=true
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3(-2,1.6,0))!=0 or s.admit(Model.new(1),empty,Vector3(8,.1,0))!=1 or s.admit(Model.new(2),empty,Vector3(16,.1,0))!=2:
        return false
    var faces:=PackedFloat64Array([-1,2,1,2,1,3,2,-1,2,1,3,-1,3,2])
    var section: Dictionary={"anchor":Vector3(0,2,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"sill_m":2.0,"control_m":2.0,"level_m":3.0,"revision":0,"generation":1,"native_faces":faces,"native_rating":RATING.prepare(faces,2.0),"route_outlet_index":2}
    var local:=PackedVector3Array([Vector3(-2,1.5,0),Vector3(-1,1.75,0),Vector3(0,2,0),Vector3(1,1.75,0),Vector3(2,1.5,0)])
    var n:=s.nodes[0]
    n.base=false
    n.sections=[section]
    n.routes=[local]
    n.control.model=n.model
    n.control.profile=s.ledger.profiles[0].duplicate(true)
    n.control.sections.assign([section.duplicate(true)])
    n.control.routes.assign([local])
    n.control.status="READY"
    s._index_basin(0)
    var key:=Vector2i(0,0)
    s.ports[key]={"state":"SCOUT"}
    if not s.connect_receiver(key,1,_path(),true,{"scout_method":"GEOMETRIC"}):
        return false
    if not s.ledger.step(0,0.0,PackedFloat64Array([10])):
        return false
    var p:=s.ledger.packets.duplicate(true)
    var b:=AABB(Vector3(5.9,.45,-.1),Vector3(.2,.2,.2))
    geo.revision=1
    if not s.terrain_edit(b,1,1):
        return false
    for i in 100:
        if s.edit_work():
            break
    if not s.edit_event.is_empty() or not s.ledger.edge_held(0):
        return false
    var amounts:=s.ledger.stocks.duplicate()
    for i in 500:
        s._route_repair_work()
        if s.route_repairs.is_empty() or s.route_repairs[key].state=="BLOCKED":
            break
    if not s.route_repairs.is_empty() or s.ledger.edge_held(0) or s.ledger.stocks!=amounts or s.ledger.packets!=p or s.ledger.links.size()!=1 or s.ports[key].state!="LINKED" or s.ledger.links[0].receipt.revision!=1 or s.ledger.links[0].route_history.size()!=1 or not s.ledger.conserved():
        print("session repair FAIL ",s.route_edit_receipts," ",s.route_repairs)
        return false
    var sent: int=s.ledger.links[0].sent_ml
    if not s.step() or s.ledger.links[0].sent_ml<=sent:
        return false
    # A genuine downstream wall invalidates the old route, but the unchanged
    # mouth still nominates a single targeted Scout.
    geo.revision=2
    if not s.terrain_edit(b,2,2):
        return false
    for i in 100:
        if s.edit_work():
            break
    for i in 500:
        s._route_repair_work()
        if s.route_repairs.is_empty() or s.route_repairs[key].state=="BLOCKED":
            break
    if not s.route_repairs.is_empty() or s.candidate()!=key or not s.ledger.edge_held(0) or s.plans(key).is_empty():
        print("targeted repair FAIL ",s.route_edit_receipts," ",s.route_repairs)
        return false
    var old_packets:=s.ledger.packets.duplicate(true)
    s.started(key)
    # Inject only the existing Scout/DOM acceptance boundary. The new
    # route discovery itself is covered by the existing scout focals.
    if not s.connect_receiver(key,2,PackedVector3Array([Vector3(0,2,0),Vector3(2,1.5,3),Vector3(16,.1,0)]),true,{"scout_method":"GEOMETRIC"}) or s.ledger.links.size()!=2 or s.ports[key].edge!=1 or not s.ledger.edge_held(0) or s.ledger.edge_held(1) or s.ledger.packets!=old_packets or not s.ledger.conserved():
        return false
    print("HYD AUTO EDIT ROUTE SESSION FOCAL PASS local_repair=true stable_edge=true resumed_flow=true targeted_port=true new_receiver=true no_redirect=true conserved=true")
    s.close()
    return true

func _run()->void:
    var t:=Node3D.new()
    root.add_child(t)
    if not _geometry() or not _ledger() or not _session(t):
        push_error("HYD AUTO EDIT ROUTE FOCAL FAIL")
        quit(1)
        return
    quit(0)
