extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
class Geo extends RefCounted:
    var revision:=0
    var samples:=0
    var full_reads:=0
    var reads:=0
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
                    var h:=5.0
                    if x>=-4 and x<=4 and z>=-2 and z<=9:
                        h=0.0
                    if x>=3 and x<=9 and z>=6 and z<=9:
                        h=0.0
                    if x>=4 and x<=12 and absi(z)<=1:
                        h=minf(h,float(x-3) if x<=5 else maxf(0.0,2.0-float(x-5)*0.5))
                    if absi(x-40)<=4 and absi(z)<=4:
                        h=0.0
                    if x==5 and z==0 and y==2:
                        h+=-0.25 if revision==1 else 0.25 if revision==3 else 0.0
                    bytes.encode_s16(i,roundi((float(y)-h)*64.0))
                    i+=2
        return {"available":true,"revision":revision,"generation":1,"origin":o,"size":s,"bytes":bytes}

func _initialize() -> void:
    call_deferred("_run")

func _model(g: Geo,cut: bool) -> RefCounted:
    var p: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    if not is_instance_valid(p):
        return null
    var o:=Vector3i(-10,-2,-10) if cut else Vector3i(7,-2,-4)
    var size:=Vector3i(30,10,30) if cut else Vector3i(9,6,9)
    var f:=g.capture_field(o,size)
    if cut:
        p.begin_implicit_sections(f.bytes,o,size,g.revision,1,Vector3(.125,.125,.125),36,PackedFloat64Array([5,0,1,0,2.5,2.5,2]))
    else:
        p.begin_implicit(f.bytes,o,size,g.revision,1,Vector3(10.125,.125,.125),7)
    for i in 5000:
        var w: Dictionary=p.step_implicit(g.revision,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_network_model(g.revision,1) if cut else p.implicit_editable_model(g.revision,1)
        if w.get("status")!="PENDING":
            print("mouth fixture build rejected ",w)
            return null
    return null


func _case(terrain: Node3D) -> bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,terrain,0,1)
    s.ledger.streaming_forward=true
    var a:=_model(g,true)
    var b:=_model(g,false)
    var empty: Array[Dictionary]=[]
    var rest:=Vector3(10.125,.125,.125)
    if not is_instance_valid(a) or not is_instance_valid(b) or s.admit(a,empty,Vector3(.125,.125,.125))!=0 or s.admit(b,empty,rest)!=1:
        print("native receiving fixture admission failed")
        return false
    var native: Dictionary=a.network_cut_receipts(0,1)
    if native.get("status")!="OBSERVED_NATIVE_CUTS" or native.sections.size()!=1:
        return false
    var cut: Dictionary=native.sections[0]
    var section: Dictionary={"anchor":Vector3(5,2,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"sill_m":2.0,"control_m":2.0,"level_m":2.25,"revision":0,"generation":1,"native_faces":cut.faces,"native_rating":RATING.prepare(cut.faces,cut.area_m2),"route_outlet_index":1}
    if section.native_rating.is_empty():
        return false
    var n:=s.nodes[0]
    var local:=PackedVector3Array([Vector3(4,0,0),Vector3(5,2,0),Vector3(6,1.5,0),Vector3(7,1,0),Vector3(8,.5,0)])
    var route:=PackedVector3Array([Vector3(5,2,0),Vector3(6,1.5,0),Vector3(7,1,0),Vector3(8,.5,0),Vector3(9,0,0),Vector3(10,0,0),rest])
    n.base=false
    n.sections=[section]
    n.routes=[local]
    n.control.model=a
    n.control.profile=s.ledger.profiles[0].duplicate(true)
    n.control.sections.assign([section.duplicate(true)])
    n.control.routes.assign([local])
    n.control.status="READY"
    s._index_basin(0)
    var key:=Vector2i(0,0)
    s.ports[key]={"state":"SCOUT"}
    if not s.connect_receiver(key,1,route,true,{"scout_method":"GEOMETRIC"}):
        return false
    for i in 1000:
        if s.ledger.level(0)>=2.12:
            break
        if not s.ledger.step(0,1000.0,PackedFloat64Array([0.0])):
            return false
    if s.ledger.level(0)<2.1 or not s.ledger.step(0,0.0,PackedFloat64Array([10.0])) or s.ledger.transit_ml()<=0:
        return false
    var packets:=s.ledger.packets.duplicate(true)
    var stock:=s.ledger.stocks.duplicate()
    var reads:=g.full_reads
    var initial_q:=float(RATING.rate(section.native_rating,2.12,section.control_m,2.25).free_lps)
    var q:=PackedFloat64Array()
    for r in range(1,3):
        g.revision=r
        if not s.terrain_edit(AABB(Vector3(4.9,1.9,-0.1),Vector3(.2,.2,.2)),r,r):
            return false
        for i in 100:
            if s.edit_work():
                break
        if not s.edit_event.is_empty() or not s.ledger.held_basins.is_empty() or not s.ledger.edge_held(0):
            print("native storage edit pending ",s.edit_receipts)
            return false
        for i in 1000:
            s._route_repair_work()
            if s.route_repairs.is_empty() or s.route_repairs[key].state=="BLOCKED":
                break
        if not s.route_repairs.is_empty() or s.ledger.edge_held(0) or s.ports[key].state!="LINKED" or s.ledger.links.size()!=1 or s.ledger.packets!=packets or s.ledger.stocks!=stock or s.ledger.links[0].receipt.revision!=r or not s.ledger.conserved():
            print("native route repair pending ",s.route_edit_receipts," ",s.route_repairs)
            return false
        var updated: Dictionary=n.sections[0]
        if updated.anchor!=section.anchor or updated.has("edit_route_pending") or s.ledger.links[0].sill!=updated.control_m:
            return false
        q.append(float(RATING.rate(updated.native_rating,2.12,updated.control_m,2.25).free_lps))
        if (r==1 and q[-1]<=initial_q) or (r==2 and absf(q[-1]-initial_q)>0.02):
            print("native route rating FAIL ",q," initial=",initial_q," control=",updated.control_m)
            return false
    if g.full_reads!=reads or s.prelaunches!=0 or s.ledger.links[0].route_history.size()!=2 or not s.draw():
        return false
    var before_sent: int=s.ledger.links[0].sent_ml
    if not s.step() or s.ledger.links[0].sent_ml<=before_sent:
        return false
    # Drain the original route packets without new source or discharge.
    for i in 100:
        if not s.ledger.step(0,0.0,PackedFloat64Array([0.0])):
            return false
    if s.ledger.links[0].delivered_ml<=0 or s.ledger.stocks[1]<=0 or not s.ledger.conserved():
        return false
    print("HYD AUTO EDIT ROUTE NATIVE PASS revisions=2 stable_edge=true actual_native_cut=true no_scout=true full_recaptures=0 initial_q_lps=",initial_q," revised_q_lps=",q," delivered_ml=",s.ledger.links[0].delivered_ml," conserved=true")
    s.close()
    return true

func _run() -> void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _case(terrain):
        push_error("HYD AUTO EDIT ROUTE NATIVE FAIL")
        quit(1)
        return
    quit(0)
