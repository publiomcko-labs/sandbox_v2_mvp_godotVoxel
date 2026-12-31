extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const JOB=preload("res://scripts/hydraulics/hydraulic_auto_stranded_dom.gd")
const ROUTE=preload("res://scripts/hydraulics/hydraulic_auto_route_revision.gd")
const BASE=preload("res://tests/test_hydraulic_auto_edit_route.gd")
const ANCHOR:=Vector3(-6.25,3.5,.25)

class Geo extends RefCounted:
    var revision:=1
    var mode:="NORMAL"
    func _generation_matches(g: int) -> bool:
        return g==1
    func capture_field(o: Vector3i,size: Vector3i) -> Dictionary:
        if mode=="UNKNOWN":
            return {}
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        var k:=0
        for z in range(o.z,o.z+size.z):
            for x in range(o.x,o.x+size.x):
                for y in range(o.y,o.y+size.y):
                    var h:=5.0
                    if absi(x)<=2 and absi(z)<=2 or absi(x+30)<=2 and absi(z)<=2 or absi(x-30)<=2 and absi(z)<=2:
                        h=0.0
                    if x>=-7 and x<=-3 and absi(z)<=1:
                        h=float(-x-2)*.75
                    if x>=3 and x<=7 and absi(z)<=1:
                        h=maxf(0.0,2.0-(x-3)*.5)
                    if mode=="SOLID":
                        h=10.0
                    if mode=="ESCAPE":
                        h=-100.0
                    bytes.encode_s16(k,clampi(roundi((y-h)*64.0),-32767,32767))
                    k+=2
        return {"available":true,"revision":revision,"generation":1,"origin":o,"size":size,"bytes":bytes}

# Mock only the ownership boundary for the local Stock Godot gate;
# Windows exercises the actual native models and independent DOM below.
class Owner extends RefCounted:
    var x: int
    func _init(c: int)->void:
        x=c
    func water_overlaps(other: RefCounted)->bool:
        return other.x==x
    func water_contains(_r: int,_g: int,p: Vector3)->bool:
        return absf(p.x-x)<=2.5 and absf(p.z)<=2.0 and p.y>=0.0 and p.y<1.0
    func water_covers(r: int,g: int,p: Vector3)->bool:
        return water_contains(r,g,p)
    func storage_profile(r: int,_g: int)->Dictionary:
        var p:=BASE.Model.curve(r)
        p.origin=Vector3i(x-3,-2,-3)
        p.size=Vector3i(7,7,7)
        return p

func _initialize()->void:
    call_deferred("_run")

func _native(g: Geo,x: int)->RefCounted:
    var p: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(x-5,-2,-5)
    var size:=Vector3i(11,9,11)
    var f:=g.capture_field(o,size)
    p.begin_implicit(f.bytes,o,size,g.revision,1,Vector3(x+.125,.125,.125),16)
    for i in 5000:
        var r: Dictionary=p.step_implicit(g.revision,1,128,2000)
        if r.status=="READY":
            return p.implicit_editable_model(g.revision,1)
        if r.status!="PENDING":
            return null
    return null

func _owner(g: Geo,x: int,native: bool)->RefCounted:
    return _native(g,x) if native else Owner.new(x)

func _observe(g: Geo,lookup: Callable)->Dictionary:
    var j:=JOB.new()
    if not j.begin(g,ANCHOR,g.revision,1,lookup):
        return {}
    for i in 15000:
        if j.work():
            return j.result
    return {}

func _negative()->bool:
    var g:=Geo.new()
    var lookup:=func(_p: Vector3)->int:return 2
    for mode in ["UNKNOWN","SOLID","ESCAPE"]:
        g.mode=mode
        var r:=_observe(g,lookup)
        if r.get("status")!="INCONCLUSIVE":
            print("negative failed ",mode," ",r)
            return false
    g.mode="NORMAL"
    var j:=JOB.new()
    if not j.begin(g,ANCHOR,1,1,lookup):
        return false
    g.revision=2
    if not j.work() or j.result.reason!="STALE":
        return false
    var blocked:=ROUTE.new()
    var chord:=PackedVector3Array([ANCHOR,Vector3(-6.25,1.0,.25)])
    if not blocked.begin_exact_trace(g,chord,2,1) or not blocked.work_exact_trace() or blocked.result.status!="INCONCLUSIVE":
        return false
    print("HYD AUTO EDIT STRANDED ROUTE GUARDS PASS unknown=true solid=true escape=true stale=true affine_chord=true")
    return true

func _case(t: Node3D,native: bool,new_receiver: bool,reedit: bool=false)->bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,t,1,1)
    var l:=s.ledger
    l.streaming_forward=true
    var mouths: Array[Dictionary]=[]
    for x in [-30,30]:
        var model:=_owner(g,x,native)
        if not is_instance_valid(model) or s.admit(model,mouths,Vector3(x+.125,.125,.125))<0:
            return false
    if not new_receiver:
        var m:=_owner(g,0,native)
        if not is_instance_valid(m) or s.admit(m,mouths,Vector3(.125,.125,.125))!=2:
            return false
    # Old destination no longer owns its endpoint after the edit.
    # One frozen cohort + already-arrived waiting volume share the anchor.
    var old_path:=PackedVector3Array([Vector3(-30,.5,.25),ANCHOR])
    if l.add_link(0,1,0,3.5,100,false,{"route":old_path,"revision":1,"generation":1})!=0:
        return false
    l.stocks[0]-=2000
    l.links[0].sent_ml=2000
    l.links[0].waiting_ml=650
    l.packets.append({"edge":0,"b":1,"ml":1350,"due":100,"travel_start":0,"travel_ticks":100,"start_fraction":0.0,"anchor_fraction":1.0})
    l.note_route_dirty(0,AABB(ANCHOR-Vector3.ONE*.1,Vector3.ONE*.2))
    s._retire_blocked_route(0)
    for i in 100:
        s._retired_work()
        if s.retired_jobs.is_empty():
            break
    if s.stranded_queue.size()!=1 or l.quarantined_route_ml()!=2000 or not l.conserved():
        return false
    var old_stock:=l.stocks[0]
    var input:=l.input_ml
    for i in 15000:
        s._stranded_work()
        if s.stranded_active.is_empty() and s.stranded_queue.is_empty():
            break
    if s.stranded_receipts.is_empty() or s.stranded_receipts[-1].receiver!=2 or s.stranded_receipts[-1].routed_ml!=2000 or s.nodes.size()!=3 or l.stocks[2]!=0 or l.links.size()!=2:
        print("STRANDED_ROUTE rejected native=",native," new=",new_receiver," receipts=",s.stranded_receipts)
        return false
    var e: Dictionary=l.links[1]
    if not e.recovery_only or e.sent_ml!=0 or e.receipt.route[0]!=ANCHOR or s._retired_owner_at(e.receipt.route[-1])!=2 or l.links[0].waiting_ml!=0 or l.links[0].rerouted_out_ml!=2000 or l.quarantined_route_ml()!=0 or l.stranded_ml(0,ANCHOR)!=0 or l.stocks[0]!=old_stock or not l.conserved():
        return false
    if reedit:
        var at: Vector3=e.receipt.route[e.receipt.route.size()/2]
        var dirty:=AABB(at-Vector3.ONE*.1,Vector3.ONE*.2)
        var before:=l.tick
        if not s.terrain_edit(dirty,2,7) or not e.has("route_dirty") or e.retired_arrival_open or not s.retired_jobs.has(1) or s.route_repairs.has(Vector2i(0,-1)):
            return false
        for p in l.packets:
            if p.edge!=1 or p.get("retired_suffix",false) or not p.has("anchor_fraction") or p.anchor_fraction!=0.0:
                return false
        for i in e.delay+2:
            if not l.step(0,0.0,PackedFloat64Array([0.0,1000.0])):
                return false
        if l.tick<=before or l.stocks[2]!=0 or l.quarantined_route_ml()!=2000 or not l.conserved() or l.input_ml!=input:
            return false
        print("HYD AUTO EDIT STRANDED ROUTE REEDIT PASS frozen_ml=2000 no_mouth_repair=true indexed_dirty=true conserved=true")
        s.close()
        return true
    # No new dose even if somebody requests a positive rate on recovery.
    for i in e.delay-1:
        if not l.step(0,0.0,PackedFloat64Array([0.0,1000.0])):
            return false
    if l.stocks[2]!=0 or e.sent_ml!=0 or l.transit_ml()!=2000:
        return false
    if not l.step(0,0.0,PackedFloat64Array([0.0,1000.0])) or l.stocks[2]!=2000 or l.delivered_ml!=2000 or l.transit_ml()!=0 or l.input_ml!=input or l.stocks[0]!=old_stock or l.stocks[1]!=0 or not l.conserved():
        return false
    if l.recover_stranded_route(0,2,ANCHOR,{"status":"OBSERVED","exact_trace":true,"path":e.receipt.route,"revision":1,"generation":1,"cells":10})>=0:
        return false
    # Exercise normal periodic telemetry with a recovery-only edge lacking
    # any mouth or rating, not just the low-level ledger.
    s.nodes[0].sections=[{"alias_of":0,"level_m":3.5}]
    while l.tick<100:
        if not s.step():
            return false
    if l.stocks[2]!=2000 or l.links[1].sent_ml!=0 or not l.conserved():
        return false
    print("HYD AUTO EDIT STRANDED ROUTE ","NATIVE" if native else "FOCAL"," PASS new_receiver=",new_receiver," moved_ml=2000 delay_ticks=",e.delay," route_cells=",e.receipt.route_cells," conserved=true no_new_emission=true exact_departure=true")
    s.close()
    return true

func _run()->void:
    var t:=Node3D.new()
    root.add_child(t)
    if not _negative() or not _case(t,false,false) or not _case(t,false,false,true):
        push_error("HYD AUTO EDIT STRANDED ROUTE FAIL")
        quit(1)
        return
    if not ClassDB.class_exists("DomainSnapshotProbe"):
        var r:=_observe(Geo.new(),func(_p: Vector3)->int:return -1)
        if r.get("reason")!="NATIVE_DOM_UNAVAILABLE":
            print("Downstream rim nomination failed ",r)
            quit(1)
            return
        print("HYD AUTO EDIT STRANDED ROUTE RIM FOCAL PASS native_pending=true")
    if ClassDB.class_exists("DomainSnapshotProbe"):
        if not _case(t,true,false) or not _case(t,true,true):
            push_error("HYD AUTO EDIT STRANDED ROUTE NATIVE FAIL")
            quit(1)
            return
    quit(0)
