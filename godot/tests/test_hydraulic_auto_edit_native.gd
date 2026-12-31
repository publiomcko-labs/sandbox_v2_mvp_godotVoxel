extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
class Geo extends RefCounted:
    var revision:=0
    var reads:=0
    var samples:=0
    var full_reads:=0
    func _generation_matches(g: int) -> bool:
        return g==1
    func capture_field(o: Vector3i,s: Vector3i) -> Dictionary:
        reads+=1
        samples+=s.x*s.y*s.z
        if s.x>=13:
            full_reads+=1
        var bytes:=PackedByteArray()
        bytes.resize(s.x*s.y*s.z*2)
        var i:=0
        for z in range(o.z,o.z+s.z):
            for x in range(o.x,o.x+s.x):
                for y in range(o.y,o.y+s.y):
                    var h:=0.0 if mini(absi(x),absi(x-30))<=4 and absi(z)<=4 else 5.0
                    if revision%2==1 and x==-2 and z==1 and y==0:
                        h+=0.25
                    bytes.encode_s16(i,roundi((float(y)-h)*64.0))
                    i+=2
        return {"available":true,"revision":revision,"generation":1,"origin":o,"size":s,"bytes":bytes}

func _initialize() -> void:
    call_deferred("_run")

func _model(g: Geo,center: int) -> RefCounted:
    var o:=Vector3i(center-6,-2,-6)
    var size:=Vector3i(13,8,13)
    var f:=g.capture_field(o,size)
    var p: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    if not is_instance_valid(p):
        return null
    p.begin_implicit(f.bytes,o,size,g.revision,1,Vector3(center+0.125,0.125,0.125),32)
    for i in 1000:
        var w: Dictionary=p.step_implicit(g.revision,1,512,2000)
        if w.get("status")=="READY":
            break
    return p.implicit_editable_model(g.revision,1)

func _case(terrain: Node3D) -> bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var empty: Array[Dictionary]=[]
    var a:=_model(g,0)
    var b:=_model(g,30)
    if not is_instance_valid(a) or not is_instance_valid(b):
        return false
    if s.admit(a,empty,Vector3(.125,.125,.125))!=0 or s.admit(b,empty,Vector3(30.125,.125,.125))!=1:
        return false
    var old_stock:=s.ledger.stocks.duplicate()
    var old_cap: int=s.ledger.profiles[0].capacity_ml
    var reads:=g.full_reads
    var first:=g.samples
    for r in range(1,4):
        g.revision=r
        if not s.terrain_edit(AABB(Vector3(-2.1,-0.1,0.9),Vector3(0.2,0.2,0.2)),r,r):
            return false
        for i in 100:
            if s.edit_work():
                break
        if not s.edit_event.is_empty() or not s.ledger.held_basins.is_empty() or s.ledger.stocks!=old_stock or not s.ledger.conserved() or not s.draw():
            print("edit failed ",s.edit_receipts)
            return false
        if (int(s.ledger.profiles[0].capacity_ml)==old_cap)!=(r%2==0) or s.ledger.profiles[1].revision!=r:
            return false
        for id in range(2):
            if s.nodes[id].get("edit_rebound_revision",-1)!=r or s.nodes[id].control.revision!=r or s.nodes[id].control.model_revision!=r:
                return false
    if g.full_reads!=reads or s.edit_receipts.size()!=3 or s.prelaunches!=0:
        return false
    var local_samples:=g.samples-first
    g.revision=4
    var calls:=g.reads
    if not s.terrain_edit(AABB(Vector3(100,0,100),Vector3.ONE),4,4) or not s.edit_work() or g.reads!=calls or s.ledger.stocks!=old_stock:
        return false
    for id in range(2):
        if s.nodes[id].get("edit_rebound_revision",-1)!=4 or s.nodes[id].control.revision!=4 or s.nodes[id].control.model_revision!=4:
            return false
    print("HYD AUTO EDIT NATIVE SESSION PASS revisions=3 patch_samples=",local_samples," full_recaptures=0 disjoint_reads=0 conserved=true no_scout=true rebind_complete=true")
    s.close()
    return true

func _run() -> void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _case(terrain):
        push_error("HYD AUTO EDIT NATIVE SESSION FAIL")
        quit(1)
        return
    quit(0)
