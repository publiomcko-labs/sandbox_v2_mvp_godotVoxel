extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const INTERFACE=preload("res://scripts/hydraulics/hydraulic_auto_interface.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const CURVE=preload("res://scripts/hydraulics/hydraulic_backwater_control.gd")
const BOUNDS=AABB(Vector3(-.1,-1,-1.1),Vector3(.2,5.0,2.2))
class Geo extends RefCounted:
    var revision:=0
    var reads:=0
    var full_reads:=0
    var unknown:=false
    func _generation_matches(g: int)->bool:
        return g==1
    func capture_field(o: Vector3i,s: Vector3i)->Dictionary:
        reads+=1
        if s.x>=13:
            full_reads+=1
        if unknown:
            return {}
        var bytes:=PackedByteArray()
        bytes.resize(s.x*s.y*s.z*2)
        var i:=0
        for z in range(o.z,o.z+s.z):
            for x in range(o.x,o.x+s.x):
                for y in range(o.y,o.y+s.y):
                    var h:=5.0
                    if absi(x)>=1 and absi(x)<=5 and absi(z)<=2:
                        h=0.0
                    if x==0 and absi(z)<=1:
                        h=3.0 if revision==1 and y>=-1 and y<=4 else 1.0
                    if absi(x-40)<=3 and absi(z)<=3:
                        h=0.0
                    bytes.encode_s16(i,roundi((float(y)-h)*64.0))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

# Only for script-layer testing on stock Godot: paired geometry receipts
# are synthetic; the custom-engine case below uses actual native models.
class Mock extends RefCounted:
    var id:int
    var rev:=0
    var reject:=false
    func _init(i:int,r:int=0)->void:
        id=i
        rev=r
    func water_contains(_r:int,_g:int,p:Vector3)->bool:
        return p.x<0.0 if id==0 else p.x>0.0 and p.x<10.0 if id==1 else p.x>30.0
    func water_overlaps(other:RefCounted)->bool:
        return other.id==id or other.rev!=rev
    func network_rebase_disjoint(_lo:Vector3i,_hi:Vector3i,r:int,_g:int)->bool:
        rev=r
        return true
    func network_edit_copy(r:int,_g:int)->RefCounted:
        if rev!=r:
            return null
        var copy:=Mock.new(id,r)
        copy.reject=reject
        return copy
    func network_sync_water(r:int,_g:int)->bool:
        return rev==r
    func storage_patch(_bytes:PackedByteArray,_o:Vector3i,_s:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i,_stock:int,_split:bool,_cuts:bool,_banks:bool,_outlets:bool)->Dictionary:
        if reject:
            return {"status":"INCONCLUSIVE","reason":"MOCK_UNPROVEN_COMPONENT"}
        rev=r
        return {"status":"PATCHED","reason":"LOCAL_CUT_EQUIVALENT_BOUNDARY"}
    func storage_profile(r:int,_g:int)->Dictionary:
        var c:=PackedInt64Array()
        for i in 37:
            c.append(i*(900 if r==1 else 1000))
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"origin":Vector3i(-8,-2,-5) if id<2 else Vector3i(34,-2,-5),"size":Vector3i(17,9,11) if id<2 else Vector3i(13,9,11),"floor_ticks":0,"ceiling_ticks":36,"capacity_samples_ml":c,"capacity_ml":c[-1],"revision":r,"generation":1}
    func network_cut_receipts(r:int,_g:int)->Dictionary:
        var f:=PackedFloat64Array()
        if r!=1:
            var side:=1.0 if id==0 else -1.0
            f=PackedFloat64Array([0,1,side,1,side,2.25,1,0,1,side,2.25,0,2.25,1])
        return {"status":"OBSERVED_NATIVE_CUTS","sections":[{"anchor_xz":Vector2.ZERO,"forward":Vector2.RIGHT if id==0 else Vector2.LEFT,"left_m":2.5,"right_m":2.5,"area_m2":0.0 if f.is_empty() else 1.25,"faces":f}]}

func _initialize()->void:
    call_deferred("_run")

func _native(g:Geo,id:int)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(-8,-2,-5) if id<2 else Vector3i(34,-2,-5)
    var size:=Vector3i(17,9,11) if id<2 else Vector3i(13,9,11)
    var f:=g.capture_field(o,size)
    if id<2:
        p.begin_implicit_sections(f.bytes,o,size,0,1,Vector3(-3,.125,.125) if id==0 else Vector3(3,.125,.125),36,PackedFloat64Array([0,0,1 if id==0 else -1,0,2.5,2.5,1]))
    else:
        p.begin_implicit(f.bytes,o,size,0,1,Vector3(40,.125,.125),32)
    for i in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_network_model(0,1) if id<2 else p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            print("fixture native build: ",w)
            break
    return null

func _setup(s:RefCounted,g:Geo,use_native:bool)->bool:
    var empty:Array[Dictionary]=[]
    for id in 3:
        var model:RefCounted=_native(g,id) if use_native else Mock.new(id)
        if not is_instance_valid(model) or s.admit(model,empty,Vector3(-3,.125,.125) if id==0 else Vector3(3,.125,.125) if id==1 else Vector3(40,.125,.125))!=id:
            return false
        if id>=2:
            continue
        var native:Dictionary=model.network_cut_receipts(0,1)
        var cut:Dictionary=native.sections[0]
        var f:Vector2=cut.forward
        var section:Dictionary={"anchor":Vector3(0,1,0),"forward":f,"normal":Vector2(-f.y,f.x),"sill_m":1.0,"control_m":1.0,"level_m":2.25,"revision":0,"generation":1,"native_faces":cut.faces,"native_rating":RATING.prepare(cut.faces,cut.area_m2)}
        if section.native_rating.is_empty():
            return false
        var n:Dictionary=s.nodes[id]
        n.base=false
        n.sections=[section]
        n.routes=[PackedVector3Array([Vector3(0,1,0),Vector3(0,1,0)])]
        n.control.model=model
        n.control.profile=s.ledger.profiles[id].duplicate(true)
        n.control.sections.assign([section.duplicate(true)])
        n.control.status="READY"
        s._index_basin(id)
    var a:Dictionary=s.nodes[0].sections[0]
    var b:Dictionary=s.nodes[1].sections[0]
    var joint:=INTERFACE.shared(a,b)
    if joint.is_empty():
        print("fixture common aperture missing ",a.native_rating," ",b.native_rating)
        return false
    var edge:int=s.ledger.add_link(0,1,0,1.0,1,false,{"section":a.duplicate(true),"revision":0,"generation":1})
    if edge!=0 or not s.ledger.reconcile_links(edge,-1,joint,0,b):
        return false
    s.ports[Vector2i(0,0)]={"state":"LINKED","edge":0}
    s.ports[Vector2i(1,0)]={"state":"LINKED","edge":0}
    # Explicit initial fixture waterline; all mL are accounted in the
    # ledger input. Subsequent transfers use the actual balance methods.
    for i in 2:
        s.ledger.stocks[i]=CURVE.volume_at(s.ledger.profiles[i],1.55)
    s.ledger.input_ml=s.ledger.stocks[0]+s.ledger.stocks[1]
    return s.ledger.try_merge(0) and s.ledger.conserved() and s.ledger.members(0).size()==2

func _edit(s:RefCounted,g:Geo,r:int)->bool:
    g.revision=r
    if not s.terrain_edit(BOUNDS,r,r):
        return false
    for i in 100:
        if s.edit_work():
            return true
    return false

func _case(terrain:Node3D,use_native:bool)->bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,terrain,0,1)
    if not _setup(s,g,use_native):
        print("setup failed native=",use_native)
        return false
    var l:RefCounted=s.ledger
    var before:PackedInt64Array=l.stocks.duplicate()
    var reads:=g.full_reads
    var independent_model:RefCounted=s.nodes[2].model
    if not _edit(s,g,1) or not l.held_basins.is_empty() or l.members(0).size()!=1 or l.members(1).size()!=1 or not l.edge_held(0) or l.stocks!=before or l.links[0].receipt.get("interface_edit_status")!="CLOSED":
        print("closure failed ",s.edit_receipts," ",l.links[0].receipt.get("interface_edit_status"))
        return false
    if l.history[-1].kind!="EDIT_SPLIT" or l.history[-1].leaves[0].stock_ml!=before[0] or l.history[-1].leaves[1].stock_ml!=before[1]:
        return false
    # Independent balances while a positive old rate is offered: closed
    # edge must not carry a single mL. Unrelated source can still tick.
    if not l.step(0,1.0,PackedFloat64Array([100.0])) or l.stocks[0]!=before[0]+100 or l.stocks[1]!=before[1] or not l.step(2,1.0,PackedFloat64Array([100.0])) or l.stocks[2]!=100:
        return false
    before=l.stocks.duplicate()
    if not _edit(s,g,2) or not l.held_basins.is_empty() or l.edge_held(0) or l.stocks!=before or l.links[0].receipt.get("interface_edit_status")!="OPEN" or l.links.size()!=1 or s.nodes[2].model!=independent_model or g.full_reads!=reads:
        print("reopen failed ",s.edit_receipts," ",l.links[0].receipt.get("interface_edit_status"))
        return false
    if s.ports[Vector2i(0,0)].edge!=0 or s.ports[Vector2i(1,0)].edge!=0 or s.prelaunches!=0:
        return false
    # After reopening use actual local rating, not a forced group.
    for i in 600:
        var rate:=INTERFACE.local_rate(l.links[0].receipt.shared_section,l.level(0),l.level(1))
        if not l.step(0,0.0,PackedFloat64Array([rate])):
            return false
        if l.members(0).size()==2:
            break
    if l.members(0).size()!=2 or l.history[-1].kind!="MERGE" or not l.conserved() or l.stocks[2]!=100:
        print("remerge failed head=",l.level(0)," ",l.level(1)," stocks=",l.stocks)
        return false
    print("HYD AUTO EDIT INTERFACE ", "NATIVE" if use_native else "FOCAL"," PASS split_stock_ml=",before," remerge_stock_ml=",l.stocks," independent_tick=true stable_port=true full_recaptures=0 no_scout=true conserved=true")
    s.close()
    return true

func _guards(terrain:Node3D)->bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,terrain,0,1)
    if not _setup(s,g,false):
        return false
    var l:RefCounted=s.ledger
    var before:PackedInt64Array=l.stocks.duplicate()
    var a:Dictionary=s.nodes[0].sections[0].duplicate(true)
    var b:Dictionary=s.nodes[1].sections[0].duplicate(true)
    var old_a:=a.duplicate(true)
    var old_b:=b.duplicate(true)
    a.revision=1
    b.revision=1
    b.native_faces=PackedFloat64Array()
    b.native_rating=RATING.prepare(b.native_faces,0.0)
    if not INTERFACE.edited(a,b,old_a,old_b,1.0,1,1).is_empty():
        return false
    a.generation=2
    if not INTERFACE.edited(a,b,old_a,old_b,1.0,1,1).is_empty():
        return false
    # Staged candidate A cannot authorize overlap with uncaught stale B.
    s.nodes[1].model.reject=true
    if not _edit(s,g,1) or not l.basin_held(0) or not l.basin_held(1) or not l.edge_held(0) or l.stocks!=before or l.profiles[0].revision!=0 or l.profiles[1].revision!=0 or not l.conserved():
        return false
    print("HYD AUTO EDIT INTERFACE GUARDS PASS stale=true asymmetric=true staged_pair_rejected=true conserved=true")
    s.close()
    return true

func _legacy_guard()->bool:
    var l:=SESSION.NETWORK.new()
    l.streaming_forward=true
    var p:=Mock.new(0).storage_profile(0,1)
    var q:=Mock.new(1).storage_profile(0,1)
    l.add_basin(p,30000)
    l.add_basin(q)
    l.add_basin(Mock.new(2).storage_profile(0,1))
    var a:Dictionary={"anchor":Vector3(0,1,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"control_m":1.0,"sill_m":1.0,"level_m":2.25,"revision":0,"generation":1}
    var b:=a.duplicate(true)
    b.forward=-a.forward
    b.normal=-a.normal
    a.native_faces=Mock.new(0).network_cut_receipts(0,1).sections[0].faces
    b.native_faces=Mock.new(1).network_cut_receipts(0,1).sections[0].faces
    a.native_rating=RATING.prepare(a.native_faces,1.25)
    b.native_rating=RATING.prepare(b.native_faces,1.25)
    var edge:=l.add_link(0,1,0,1.0,6,false,{"section":a.duplicate(true),"revision":0,"generation":1})
    if edge!=0 or not l.step(0,0.0,PackedFloat64Array([10.0])) or l.transit_ml()!=1000:
        return false
    if not l.reconcile_links(edge,-1,INTERFACE.shared(a,b),0,b):
        return false
    var packets:=l.packets.duplicate(true)
    var stocks:=l.stocks.duplicate()
    var old_a:=a.duplicate(true)
    var old_b:=b.duplicate(true)
    if not l.begin_interface_edit(edge,1):
        return false
    p.revision=1
    q.revision=1
    if not l.replace_profile(0,p) or not l.replace_profile(1,q):
        return false
    a.revision=1
    b.revision=1
    var proof:=INTERFACE.edited(a,b,old_a,old_b,1.0,1,1)
    if proof.get("status")!="OPEN" or l.commit_interface_edit(edge,1,proof,a,b) or not l.edge_held(edge) or l.packets!=packets or l.stocks!=stocks:
        return false
    for i in 10:
        if not l.step(2,1.0,PackedFloat64Array([100.0])):
            return false
    if l.transit_ml()!=1000 or l.stocks[1]!=0 or l.stocks[2]!=1000 or not l.conserved():
        return false
    print("HYD AUTO EDIT INTERFACE LEGACY PASS held_ml=1000 independent_dose_ml=1000 no_duplicate=true conserved=true")
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _case(terrain,false) or not _guards(terrain) or not _legacy_guard() or (ClassDB.class_exists("DomainSnapshotProbe") and not _case(terrain,true)):
        push_error("HYD AUTO EDIT INTERFACE FAIL")
        quit(1)
        return
    quit(0)
