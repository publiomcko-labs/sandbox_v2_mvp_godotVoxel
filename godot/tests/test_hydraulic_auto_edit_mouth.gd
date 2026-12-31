extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
class Geo extends RefCounted:
    var revision:=0
    var bank_mode:=false
    var new_outlet_mode:=false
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
                    if new_outlet_mode and z<=-4 and z>=-8 and absi(x)<=1:
                        h=0.0
                    if new_outlet_mode and revision==1 and z==-3 and absi(x)<=1 and y>=0 and y<=4:
                        h=1.5
                    if not new_outlet_mode and not bank_mode and x==5 and z==0 and y==2:
                        h+=-0.25 if revision==1 else 0.25 if revision==3 else 0.0
                    if bank_mode and revision==1 and x>=4 and x<=6 and z>=2 and z<=3 and y>=0 and y<=4:
                        h=minf(h,2.0)
                    bytes.encode_s16(i,roundi((float(y)-h)*64.0))
                    i+=2
        return {"available":true,"revision":revision,"generation":1,"origin":o,"size":s,"bytes":bytes}

func _initialize() -> void:
    call_deferred("_run")

func _model(g: Geo,cut: bool) -> RefCounted:
    var p: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    if not is_instance_valid(p):
        return null
    var o:=Vector3i(-10,-2,-10) if cut else Vector3i(34,-2,-6)
    var size:=Vector3i(30,10,30) if cut else Vector3i(13,8,13)
    var f:=g.capture_field(o,size)
    if cut:
        p.begin_implicit_sections(f.bytes,o,size,g.revision,1,Vector3(.125,.125,.125),36,PackedFloat64Array([5,0,1,0,2.5,2.5,2]))
    else:
        p.begin_implicit(f.bytes,o,size,g.revision,1,Vector3(40.125,.125,.125),32)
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
    var a:=_model(g,true)
    var b:=_model(g,false)
    var empty: Array[Dictionary]=[]
    if not is_instance_valid(a) or not is_instance_valid(b) or s.admit(a,empty,Vector3(.125,.125,.125))!=0 or s.admit(b,empty,Vector3(40.125,.125,.125))!=1:
        return false
    # Admit the already observed cut control (no synthetic triangle or
    # fake rating); the real network's publish pipeline uses the same fields.
    var native: Dictionary=a.network_cut_receipts(0,1)
    if native.get("status")!="OBSERVED_NATIVE_CUTS" or native.sections.size()!=1:
        return false
    var cut: Dictionary=native.sections[0]
    var section: Dictionary={"anchor":Vector3(5,2,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"sill_m":2.0,"control_m":2.0,"level_m":2.25,"revision":0,"generation":1,"native_faces":cut.faces,"native_rating":RATING.prepare(cut.faces,cut.area_m2)}
    if section.native_rating.is_empty():
        return false
    var n: Dictionary=s.nodes[0]
    n.base=false
    n.sections=[section]
    n.routes=[PackedVector3Array([Vector3(5,2,0),Vector3(6,1.5,0),Vector3(40,.125,.125)])]
    n.control.model=a
    n.control.profile=s.ledger.profiles[0].duplicate(true)
    n.control.sections.assign([section.duplicate(true)])
    n.control.status="READY"
    s._index_basin(0)
    s._mouth_visuals(0)
    if s.ledger.add_link(0,1,0,2.0,30)!=0:
        return false
    s.ports[Vector2i(0,0)]={"state":"LINKED","edge":0}
    # Raise with actual ledger input to a wet mouth, send a real packet,
    # then isolate the edit from all simulated input/output.
    for i in 1000:
        if s.ledger.level(0)>=2.07:
            break
        if not s.ledger.step(0,1000.0,PackedFloat64Array([0.0])):
            return false
    if s.ledger.level(0)<2.0 or not s.ledger.step(0,0.0,PackedFloat64Array([10.0])) or s.ledger.transit_ml()<=0:
        return false
    var stock:=s.ledger.stocks.duplicate()
    var packets:=s.ledger.packets.duplicate(true)
    var before_reads:=g.full_reads
    var first:=g.samples
    var initial_area:=float(cut.area_m2)
    var previous_area:=initial_area
    var rates:=PackedFloat64Array()
    var initial_q:=float(RATING.rate(section.native_rating,2.25,section.native_rating.floor_m,2.25).free_lps)
    for r in range(1,4):
        g.revision=r
        if not s.terrain_edit(AABB(Vector3(4.9,1.9,-0.1),Vector3(.2,.2,.2)),r,r):
            return false
        for i in 100:
            if s.edit_work():
                break
        if not s.edit_event.is_empty() or not s.ledger.held_basins.is_empty() or not s.ledger.edge_held(0) or s.ledger.stocks!=stock or s.ledger.packets!=packets or not s.ledger.conserved() or not s.draw():
            print("mouth edit failed ",s.edit_receipts)
            return false
        var updated: Dictionary=s.nodes[0].sections[0]
        var area:=float(updated.native_rating.area_m2)
        if updated.anchor!=section.anchor or updated.revision!=r or not updated.edit_route_pending or s.ports[Vector2i(0,0)].state!="EDIT_ROUTE_PENDING" or s.candidate()!=Vector2i(-1,-1) or s.nodes[1].edit_rebound_revision!=r:
            return false
        if (r==1 and area<=initial_area) or (r==2 and absf(area-initial_area)>0.00005) or (r==3 and area>=previous_area):
            return false
        previous_area=area
        var rating: Dictionary=updated.native_rating
        var high:=float(RATING.rate(rating,2.25,rating.floor_m,2.25).free_lps)
        var low:=float(RATING.rate(rating,2.125,rating.floor_m,2.25).free_lps)
        if high<=low or (r==1 and high<=initial_q) or (r==2 and absf(high-initial_q)>0.02) or (r==3 and high>=initial_q):
            return false
        rates.append(high)
    if g.full_reads!=before_reads or s.edit_receipts.size()!=3 or s.prelaunches!=0 or s.ledger.links.size()!=1:
        return false
    if not s.step() or s.ledger.links[0].delivered_ml!=0 or s.ledger.stocks!=stock or not s.ledger.conserved():
        return false
    print("HYD AUTO EDIT MOUTH NATIVE PASS revisions=3 initial_area_m2=",initial_area," final_area_m2=",previous_area," local_free_q_lps=",rates," patch_samples=",g.samples-first," full_recaptures=0 stable_port=true route_held=true transit_preserved=true no_scout=true conserved=true")
    s.close()
    return true

func _bank_case(terrain: Node3D) -> bool:
    var g:=Geo.new()
    g.bank_mode=true
    var s:=SESSION.new(g,terrain,0,1)
    var a:=_model(g,true)
    var empty: Array[Dictionary]=[]
    if not is_instance_valid(a) or s.admit(a,empty,Vector3(.125,.125,.125))!=0:
        return false
    var native: Dictionary=a.network_cut_receipts(0,1)
    var cut: Dictionary=native.sections[0]
    var section: Dictionary={"anchor":Vector3(5,2,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"sill_m":2.0,"control_m":2.0,"level_m":2.25,"revision":0,"generation":1,"native_faces":cut.faces,"native_rating":RATING.prepare(cut.faces,cut.area_m2)}
    var n: Dictionary=s.nodes[0]
    n.base=false
    n.sections=[section]
    n.routes=[PackedVector3Array([Vector3(5,2,0),Vector3(6,1.5,0)])]
    n.control.model=a
    n.control.profile=s.ledger.profiles[0].duplicate(true)
    n.control.sections.assign([section.duplicate(true)])
    n.control.status="READY"
    s._index_basin(0)
    var stock:=s.ledger.stocks.duplicate()
    var reads:=g.full_reads
    g.revision=1
    # A real committed local event, with an extra unchanged halo on each
    # side. The previous bank is crossed; the new dry boundary is observed.
    if not s.terrain_edit(AABB(Vector3(3.0,0.0,1.0),Vector3(4.0,4.0,3.0)),1,1):
        return false
    for i in 100:
        if s.edit_work():
            break
    if not s.edit_event.is_empty() or not s.ledger.held_basins.is_empty() or s.ledger.stocks!=stock or not s.ledger.conserved():
        print("BANK edit failed ",s.edit_receipts)
        return false
    var updated: Dictionary=s.nodes[0].sections[0]
    if not updated.get("bank_widened",false) or updated.native_right_m<=cut.right_m or updated.anchor!=section.anchor or updated.native_rating.area_m2<=cut.area_m2 or g.full_reads!=reads or s.prelaunches!=0:
        print("BANK receipt failed ",updated)
        return false
    print("HYD AUTO EDIT BANK NATIVE PASS right_before=",cut.right_m," right_after=",updated.native_right_m," stock_ml=",stock[0]," conserved=true stable_anchor=true no_full_recapture=true")
    s.close()
    return true

func _new_outlet_case(terrain: Node3D) -> bool:
    var g:=Geo.new()
    g.new_outlet_mode=true
    var s:=SESSION.new(g,terrain,0,1)
    var a:=_model(g,true)
    var mouths: Array[Dictionary]=[{"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"position":Vector3(5,2,0),"approach":Vector3(4,1,0),"downstream":Vector3(6,1.5,0),"revision":0,"generation":1}]
    if not is_instance_valid(a) or s.admit(a,mouths,Vector3(.125,.125,.125))!=0:
        return false
    var native: Dictionary=a.network_cut_receipts(0,1)
    var cut: Dictionary=native.sections[0]
    var section: Dictionary={"status":"OBSERVED_ADAPTIVE_SECTION","anchor":Vector3(5,2,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"sill_m":2.0,"control_m":2.0,"level_m":2.25,"revision":0,"generation":1,"native_faces":cut.faces,"native_rating":RATING.prepare(cut.faces,cut.area_m2)}
    var n: Dictionary=s.nodes[0]
    n.base=false
    n.sections=[section]
    n.routes=[PackedVector3Array([Vector3(5,2,0),Vector3(6,1.5,0)])]
    n.control.model=a
    n.control.profile=s.ledger.profiles[0].duplicate(true)
    n.control.sections.assign([section.duplicate(true)])
    n.control.routes.assign(n.routes)
    n.control.status="READY"
    s._index_basin(0)
    var stock:=s.ledger.stocks.duplicate()
    var reads:=g.full_reads
    g.revision=1
    if not s.terrain_edit(AABB(Vector3(-2,-1,-4),Vector3(4,6,2)),1,1):
        return false
    for i in 100:
        if s.edit_work():
            break
    if not s.edit_event.is_empty() or not s.ledger.held_basins.is_empty() or s.ledger.stocks!=stock or not s.ledger.conserved() or n.sections.size()!=2 or n.control.jobs.size()!=2 or n.routes.size()!=2:
        print("NEW OUTLET edit failed ",s.edit_receipts)
        return false
    var key:=Vector2i(0,1)
    var fresh: Dictionary=n.sections[1]
    var measured: Dictionary=n.model.network_cut_receipts(1,1)
    if not fresh.get("new_local_outlet",false) or fresh.forward!=Vector2(0,-1) or fresh.native_rating.area_m2<=0 or measured.sections[0].faces!=cut.faces or s.ports[key].state!="EDIT_ROUTE_PENDING" or not s.ledger.links.is_empty() or g.full_reads!=reads or s.prelaunches!=0:
        print("NEW OUTLET native receipt failed ",fresh)
        return false
    # The actual downward SDF path must be proved by the production route
    # job before any targeted Scout may run. No synthetic pipe or discharge.
    for i in 6000:
        s._route_repair_work()
        if not s.route_repairs.has(key) or s.route_repairs[key].state=="BLOCKED":
            break
    if s.route_repairs.has(key) or s.ports[key].state!="UNSEEN" or s.plans(key).is_empty() or s.ledger.stocks!=stock or not s.ledger.links.is_empty() or not s.ledger.conserved() or g.full_reads!=reads:
        print("NEW OUTLET route failed ",s.route_edit_receipts)
        return false
    var q: Dictionary=RATING.rate(n.sections[1].native_rating,2.25,n.sections[1].control_m,2.25)
    if q.free_lps<=0:
        return false
    print("HYD AUTO EDIT NEW OUTLET NATIVE PASS port=2 stock_ml=",stock[0]," q_lps=",q.free_lps," prior_cut_unchanged=true local_route=true targeted_scout=true no_early_transfer=true no_full_recapture=true conserved=true")
    s.close()
    return true

func _run() -> void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _case(terrain) or not _bank_case(terrain) or not _new_outlet_case(terrain):
        push_error("HYD AUTO EDIT MOUTH NATIVE FAIL")
        quit(1)
        return
    quit(0)
