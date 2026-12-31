extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const BASE=preload("res://tests/test_hydraulic_auto_edit_route.gd")
const ALT=preload("res://scripts/hydraulics/hydraulic_auto_route_recovery.gd")
const RETIRED=preload("res://scripts/hydraulics/hydraulic_auto_retired_route.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
class Geo extends RefCounted:
    var revision:=1
    var mode:="ALTERNATE"
    var reads:=0
    func _generation_matches(g: int)->bool:
        return g==1
    func capture_field(o: Vector3i,size: Vector3i)->Dictionary:
        reads+=1
        if mode=="UNKNOWN":
            return {}
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        var k:=0
        for z in range(o.z,o.z+size.z):
            for x in range(o.x,o.x+size.x):
                for y in range(o.y,o.y+size.y):
                    var h:=2.0-absf(float(x))*.25
                    if x==1 and (mode=="WALL" or z==0):
                        h+=1.5
                    bytes.encode_s16(k,roundi((y-h)*64.0))
                    k+=2
        return {"available":true,"origin":o,"size":size,"revision":revision,"generation":1,"bytes":bytes}

class Pocket extends RefCounted:
    var id:=3
    func water_overlaps(_other: RefCounted)->bool:
        return false
    func water_contains(_r: int,_g: int,p: Vector3)->bool:
        return p.x>=3.0 and p.x<=5.0 and absf(p.z)<0.1 and p.y>=0.0 and p.y<=2.0
    func water_covers(r: int,g: int,p: Vector3)->bool:
        return water_contains(r,g,p)
    func storage_profile(r: int,_g: int)->Dictionary:
        var p:=BASE.Model.curve(r)
        p.origin=Vector3i(3,-1,-1)
        p.size=Vector3i(3,5,3)
        return p

func _initialize()->void:
    call_deferred("_run")

func _section()->Dictionary:
    var faces:=PackedFloat64Array([-2,2,2,2,2,3,2,-2,2,2,3,-2,3,2])
    return {"anchor":Vector3(0,2,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"sill_m":2.0,"control_m":2.0,"level_m":3.0,"revision":1,"generation":1,"native_faces":faces,"native_rating":RATING.prepare(faces,4.0),"route_outlet_index":2}

func _alternate(g: Geo)->Dictionary:
    var job:=ALT.new()
    if not job.begin(g,_section(),g.revision,1,BASE.Model.new(0)):
        return {}
    for i in 1500:
        if job.work(32,3000):
            return job.result
    return {}

func _local_alternate()->bool:
    var g:=Geo.new()
    var proof:=_alternate(g)
    if proof.get("status")!="OBSERVED" or proof.cells<=0 or absf(proof.path[proof.outlet_index].x)>0.0001 or not RATING.supports(_section().native_faces,proof.path[proof.outlet_index].z,proof.path[proof.outlet_index].y,3.0):
        print("alternate FAIL ",proof)
        return false
    var cells:=int(proof.cells)
    g.mode="WALL"
    if _alternate(g).get("status")!="INCONCLUSIVE":
        return false
    g.mode="UNKNOWN"
    if _alternate(g).get("status")!="INCONCLUSIVE":
        return false
    g.mode="ALTERNATE"
    var stale:=ALT.new()
    if not stale.begin(g,_section(),1,1):
        return false
    g.revision=2
    if not stale.work() or stale.result.reason!="STALE":
        return false
    print("HYD AUTO EDIT ALTERNATE FOCAL PASS cells=",cells," same_cut=true wall_rejected=true unknown_rejected=true stale_rejected=true")
    return true

func _adapter_alternate(t: Node3D)->bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,t,1,1)
    var empty: Array[Dictionary]=[]
    if s.admit(BASE.Model.new(0),empty,Vector3(-2,1.5,0))!=0 or s.admit(BASE.Model.new(1),empty,Vector3(8,.1,0))!=1:
        return false
    var n:=s.nodes[0]
    var section:=_section()
    var local:=PackedVector3Array([Vector3(-2,1.5,0),Vector3(-1,1.75,0),Vector3(0,2,0),Vector3(1,1.75,0),Vector3(2,1.5,0)])
    n.base=false
    n.sections=[section]
    n.routes=[local]
    n.control.sections.assign([section])
    n.control.routes.assign([local])
    var key:=Vector2i(0,0)
    s.ports[key]={"state":"SCOUT"}
    var route:=PackedVector3Array([Vector3(0,2,0),Vector3(1,1.75,0),Vector3(8,0,0)])
    if not s.connect_receiver(key,1,route,true,{"scout_method":"GEOMETRIC"}):
        return false
    s._pending_port(0,0)
    s._queue_route_repair(key,AABB(Vector3(.9,1.6,-.1),Vector3(.2,.2,.2)))
    for i in 2000:
        s._route_repair_work()
        if s.route_repairs.is_empty() or s.route_repairs[key].state=="BLOCKED":
            break
    if not s.route_edit_receipts.any(func(r: Dictionary)->bool:return r.state=="ALTERNATE_LOCAL_PASS") or not s.route_repairs.is_empty() or s.candidate()!=key or s.plans(key).is_empty() or n.sections[0].anchor!=section.anchor or not s.ledger.links[0].get("route_retired",false):
        print("adapter alternate FAIL ",s.route_edit_receipts)
        return false
    print("HYD AUTO EDIT ALTERNATE ADAPTER FOCAL PASS targeted_port=true same_anchor=true no_new_basin=true old_emission_closed=true")
    s.close()
    return true

func _legacy(t: Node3D)->bool:
    var g:=BASE.Geo.new()
    g.revision=1
    var s:=SESSION.new(g,t,1,1)
    s.ledger.streaming_forward=true
    var empty: Array[Dictionary]=[]
    for i in 3:
        if s.admit(BASE.Model.new(i),empty,Vector3(-2,1.5,0) if i==0 else Vector3(8+(i-1)*8,.1,0))!=i:
            return false
    var n:=s.nodes[0]
    var section:=_section()
    n.base=false
    n.sections=[section]
    n.routes=[PackedVector3Array([Vector3(-2,1.5,0),Vector3(-1,1.75,0),Vector3(0,2,0),Vector3(1,1.75,0),Vector3(2,1.5,0)])]
    n.control.sections.assign([section])
    n.control.routes.assign(n.routes)
    var key:=Vector2i(0,0)
    s.ports[key]={"state":"SCOUT"}
    var path:=PackedVector3Array()
    for x in range(9):
        path.append(Vector3(x,2.0-float(x)*.25,0))
    if not s.connect_receiver(key,1,path,true,{"scout_method":"GEOMETRIC"}):
        return false
    var l:=s.ledger
    # Actual integer doses with distinct progress. A separately seeded
    # arrival queue represents water that reached B but could not enter.
    for i in 78:
        if not l.step(0,0.0,PackedFloat64Array([1.0])):
            return false
    l.stocks[0]-=500
    l.links[0].waiting_ml=500
    var input:=l.input_ml
    var hold_tick:=l.tick
    var dirty:=AABB(Vector3(3.9,.9,-.1),Vector3(.2,.2,.2))
    l.note_route_dirty(0,dirty)
    # Time passes while Scout resolves. Held cohorts cannot cross the wall.
    for i in 120:
        if not l.step(0,0.0,PackedFloat64Array([0.0])):
            return false
    s._retire_blocked_route(0)
    for i in 100:
        s._retired_work()
        if s.retired_jobs.is_empty():
            break
    var pre: Dictionary=s.retired_receipts[-1]
    if pre.old_ml<=0 or pre.rerouted_ml!=0 or not pre.waiting_endpoint_valid:
        return false
    for i in 30:
        if not l.step(0,0.0,PackedFloat64Array([0.0])):
            return false
    if l.stocks[1]!=int(pre.old_ml)+500:
        return false
    s.ports[key]={"state":"SCOUT","repair_edge":0}
    var new_path:=PackedVector3Array([path[0],path[1],path[2],Vector3(2,1.4,3),Vector3(16,.1,0)])
    if not s.connect_receiver(key,2,new_path,true,{"scout_method":"GEOMETRIC"}) or l.links.size()!=2 or l.quarantined_route_ml()<=0 or l.stocks[1]!=int(pre.old_ml)+500:
        return false
    for i in 100:
        s._retired_work()
        if s.retired_jobs.is_empty():
            break
    if s.retired_receipts.is_empty():
        return false
    var r: Dictionary=s.retired_receipts[-1]
    if r.old_ml!=0 or r.rerouted_ml<=0 or r.pending_ml<=0 or not r.waiting_endpoint_valid or l.input_ml!=input or not l.conserved() or l.links[0].route_hold_tick!=hold_tick:
        print("legacy FAIL ",r)
        return false
    var retained:=l.quarantined_route_ml()
    var counts:=l.packets.size()
    # Idempotent retry cannot reroute or settle the same dose twice.
    s.retired_jobs[0]={}
    for i in 100:
        s._retired_work()
        if s.retired_jobs.is_empty():
            break
    if l.quarantined_route_ml()!=retained or l.packets.size()!=counts:
        return false
    # The original receiver gets its independently proved suffix and
    # arrival queue; new route gets only exact shared-point cohorts.
    for i in 300:
        if not l.step(0,0.0,PackedFloat64Array([0.0,0.0])):
            return false
    if l.stocks[1]!=int(pre.old_ml)+500 or l.stocks[2]!=int(r.rerouted_ml) or l.quarantined_route_ml()!=retained or not l.conserved():
        print("legacy delivery FAIL ",l.stocks," ",r)
        return false
    # A crossing at two different distances is not an ownership proof.
    var crossing:=PackedVector3Array([Vector3.ZERO,Vector3.RIGHT,Vector3.ZERO,Vector3.FORWARD])
    if RETIRED.exact_distance(crossing,RETIRED.lengths(crossing),Vector3.ZERO)>=0.0:
        return false
    print("HYD AUTO EDIT RETIRED FOCAL PASS old_ml=",pre.old_ml," rerouted_ml=",r.rerouted_ml," pending_ml=",retained," waiting_ml=500 before_replacement=true frozen_tick=true exact_join=true duplicate_guard=true conserved=true")
    # A later independently admitted control claims only the cohorts
    # whose frozen anchors it actually contains, not its nearest link.
    if s.admit(Pocket.new(),empty,Vector3(4,1,0))!=3 or not s.retired_jobs.has(0):
        return false
    for i in 100:
        s._retired_work()
        if s.retired_jobs.is_empty():
            break
    var settled:=int(s.retired_receipts[-1].settled_ml)
    if settled<=0 or l.stocks[3]!=settled or l.quarantined_route_ml()!=retained-settled or not l.conserved():
        return false
    print("HYD AUTO EDIT STRANDED OWNER FOCAL PASS settled_ml=",settled," remaining_ml=",l.quarantined_route_ml()," unique_native_owner_boundary=true conserved=true")
    s.close()
    return true

func _reedit()->bool:
    var l:=preload("res://scripts/hydraulics/hydraulic_auto_network.gd").new()
    l.streaming_forward=true
    for i in 2:
        l.add_basin(BASE.Model.curve(1),40000 if i==0 else 0)
    var path:=PackedVector3Array([Vector3.ZERO,Vector3(10,0,0)])
    var receipt: Dictionary={"revision":1,"generation":1,"route":path}
    l.add_link(0,1,0,0.0,100,false,receipt)
    l.step(0,0.0,PackedFloat64Array([1.0]))
    for k in 80:
        l.step(0,0.0,PackedFloat64Array([0.0]))
    var p: Dictionary=l.packets[0]
    l.note_route_dirty(0,AABB(Vector3(1,0,0),Vector3.ONE))
    l.links[0].route_retired=true
    l.links[0].retired_arrival_open=true
    var f:=l.packet_fraction(p,l.tick)
    if not l.recover_retired_packet(p,0,f,Vector3(10*f,0,0),"OLD_SUFFIX"):
        return false
    for k in 5:
        l.step(0,0.0,PackedFloat64Array([0.0]))
    var second:=l.packet_fraction(p,l.tick)
    l.note_route_dirty(0,AABB(Vector3(9,0,0),Vector3.ONE))
    if l.packet_receivable(p) or not is_equal_approx(p.anchor_fraction,second) or p.retired_suffix:
        return false
    for k in 50:
        l.step(0,0.0,PackedFloat64Array([0.0]))
    if l.stocks[1]!=0 or l.quarantined_route_ml()!=100 or not l.conserved() or not is_equal_approx(p.anchor_fraction,second):
        return false
    var at:=RETIRED.point_at(path,RETIRED.lengths(path),second)
    if RETIRED.suffix_clear(path,at,l.links[0].route_dirty):
        return false
    # A rediscovered route to the SAME receiver is a new transport version,
    # so its newly emitted flow cannot silently absorb the held old cohort.
    if l.repair_forward_link(0,1,0.0,100,receipt,true)!=1 or l.links[1].previous_route_edge!=0 or l.quarantined_route_ml()!=100 or not l.conserved():
        return false
    print("HYD AUTO EDIT RETIRED REEDIT FOCAL PASS revoked_suffix=true frozen_anchor=true same_receiver_new_version=true conserved=true")
    return true

func _run()->void:
    var t:=Node3D.new()
    root.add_child(t)
    if not _local_alternate() or not _adapter_alternate(t) or not _legacy(t) or not _reedit():
        push_error("HYD AUTO EDIT RECOVERY FOCAL FAIL")
        quit(1)
        return
    quit(0)
