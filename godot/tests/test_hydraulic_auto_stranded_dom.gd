extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const JOB=preload("res://scripts/hydraulics/hydraulic_auto_stranded_dom.gd")

class Geo extends RefCounted:
    var revision:=1
    var unknown:=false
    var reads:=0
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
                    var h:=5.0
                    if absi(x)<=2 and absi(z)<=2:
                        h=0.0
                    if x>=3 and x<=7 and absi(z)<=1:
                        h=maxf(0.0,2.0-(x-3)*0.5)
                    if absi(x+20)<=2 and absi(z)<=2 or absi(x-20)<=2 and absi(z)<=2:
                        h=0.0
                    bytes.encode_s16(k,roundi((y-h)*64.0))
                    k+=2
        return {"available":true,"revision":revision,"generation":1,"origin":o,"size":size,"bytes":bytes}

func _initialize() -> void:
    call_deferred("_run")

func _model(g: Geo,x: int) -> RefCounted:
    var p: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(x-5,-2,-5)
    var size:=Vector3i(11,9,11)
    var f:=g.capture_field(o,size)
    p.begin_implicit(f.bytes,o,size,g.revision,1,Vector3(x+.125,.125,.125),32)
    for i in 5000:
        var r: Dictionary=p.step_implicit(g.revision,1,128,2000)
        if r.status=="READY":
            return p.implicit_editable_model(g.revision,1)
        if r.status!="PENDING":
            return null
    return null

func _case(t: Node3D) -> bool:
    if not ClassDB.class_exists("DomainSnapshotProbe"):
        return false
    var g:=Geo.new()
    var s:=SESSION.new(g,t,1,1)
    var empty: Array[Dictionary]=[]
    var a:=_model(g,-20)
    var b:=_model(g,20)
    if not is_instance_valid(a) or not is_instance_valid(b) or s.admit(a,empty,Vector3(-19.875,.125,.125))!=0 or s.admit(b,empty,Vector3(20.125,.125,.125))!=1:
        return false
    var path:=PackedVector3Array([Vector3(-20,.5,.25),Vector3(20.5,.5,.25)])
    var anchor:=Vector3(.25,.5,.25)
    var l:=s.ledger
    if l.add_link(0,1,0,0.5,100,false,{"route":path,"revision":1,"generation":1})!=0:
        return false
    l.stocks[0]-=1000
    l.links[0].sent_ml=1000
    l.packets.append({"edge":0,"b":1,"ml":1000,"due":100,"travel_start":0,"travel_ticks":100,"start_fraction":0.0,"anchor_fraction":.5})
    l.note_route_dirty(0,AABB(anchor-Vector3.ONE*.1,Vector3.ONE*.2))
    s._retire_blocked_route(0)
    for i in 100:
        s._retired_work()
        if s.retired_jobs.is_empty():
            break
    if s.stranded_queue.size()!=1 or l.quarantined_route_ml()!=1000 or not l.conserved():
        return false
    # Unknown or blocked anchors must not duplicate or fabricate water.
    var unknown:=JOB.new()
    if not unknown.begin(g,anchor,1,1):
        return false
    g.unknown=true
    for i in 100:
        if unknown.work():
            break
    g.unknown=false
    if unknown.result.get("status")!="INCONCLUSIVE":
        return false
    var old:=l.stocks.duplicate()
    for i in 10000:
        s._stranded_work()
        if s.stranded_active.is_empty() and s.stranded_queue.is_empty():
            break
    if s.stranded_receipts.is_empty() or s.stranded_receipts[-1].receiver!=2 or s.nodes.size()!=3 or l.stocks[2]!=0 or not l.conserved():
        print("STRANDED candidate rejected ",s.stranded_receipts)
        return false
    for i in 100:
        s._retired_work()
        if s.retired_jobs.is_empty():
            break
    if l.stocks[0]!=old[0] or l.stocks[1]!=old[1] or l.stocks[2]!=1000 or not l.conserved() or l.quarantined_route_ml()!=0 or not is_instance_valid(s.nodes[2].preview):
        return false
    s._queue_stranded(0,anchor)
    if not s.stranded_queue.is_empty():
        return false
    print("HYD AUTO EDIT STRANDED DOM NATIVE PASS receiver=3 stock_ml=1000 conserved=true no_teleport=true source_unchanged=true duplicate_guard=true unknown_rejected=true")
    s.close()
    return true

func _run() -> void:
    var t:=Node3D.new()
    root.add_child(t)
    if not _case(t):
        push_error("HYD AUTO EDIT STRANDED DOM NATIVE FAIL")
        quit(1)
        return
    quit(0)
