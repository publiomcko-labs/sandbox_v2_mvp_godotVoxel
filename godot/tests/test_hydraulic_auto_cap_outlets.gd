extends "res://tests/test_hydraulic_auto_cap_partition.gd"
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const MOUTH_JOB=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")

class OutletGeo extends Geo:
    func capture_field(o:Vector3i,s:Vector3i)->Dictionary:
        reads+=1
        if s.x>=13:
            full_reads+=1
        var bytes:=PackedByteArray()
        bytes.resize(s.x*s.y*s.z*2)
        var i:=0
        for z in range(o.z,o.z+s.z):
            for x in range(o.x,o.x+s.x):
                for y in range(o.y,o.y+s.y):
                    var h:=5.0
                    if absi(x)>=1 and absi(x)<=4 and absi(z)<=2:
                        h=0.0
                    if absi(x)>=5 and absi(x)<=7 and absi(z)<=1:
                        h=1.0 if absi(x)==5 else 0.0
                    if x==0 and absi(z)<=1:
                        h=3.0 if revision>=1 and y>=-1 and y<=4 else 1.0
                    if absi(absi(x)-40)<=3 and absi(z)<=3:
                        h=0.0
                    bytes.encode_s16(i,roundi((float(y)-h)*64.0))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

class CutMock extends Mock:
    var ambiguous:=false
    func _init(i:int,r:int=0,bad:bool=false)->void:
        super(i,r)
        ambiguous=bad
    func water_contains(_r:int,_g:int,p:Vector3)->bool:
        if id==3:
            return p.x< -30.0
        if id==4:
            return p.x>30.0
        return absf(p.x)<8 if id==0 else p.x<0 and p.x> -8 if id==1 else p.x>0 and p.x<8
    func water_overlaps(other:RefCounted)->bool:
        return rev!=other.rev or id==other.id or (id==0 and other.id<=2) or (other.id==0 and id<=2)
    func network_edit_copy(r:int,_g:int)->RefCounted:
        return CutMock.new(id,r,ambiguous) if r==rev else null
    func network_partition_models(r:int,_g:int)->Dictionary:
        if not parts_ready or r!=rev:
            return {}
        var left:=int(part_stock/2.0)
        return {"status":"OBSERVED_CAP_CHILDREN","models":[CutMock.new(1,r,ambiguous),CutMock.new(2,r,ambiguous)],"stock_ml":PackedInt64Array([left,part_stock-left])}
    func storage_profile(r:int,g:int)->Dictionary:
        var p:Dictionary=super(r,g)
        if id>=3:
            p.origin=Vector3i(-46,-2,-5) if id==3 else Vector3i(34,-2,-5)
            p.size=Vector3i(13,9,11)
            p.hydraulic_anchor=Vector3(-40,.125,.125) if id==3 else Vector3(40,.125,.125)
        return p
    func network_cut_receipts(_r:int,_g:int)->Dictionary:
        var cuts:Array=[]
        for j in 2:
            if id!=0 and id!=j+1 and not (ambiguous and id==2 and j==0):
                continue
            var x:float=-5.0 if j==0 else 5.0
            var faces:=PackedFloat64Array([-1,1,1,1,1,2.25,.5,-1,1,1,2.25,-1,2.25,.5])
            cuts.append({"cut_id":j,"anchor_xz":Vector2(x,0),"forward":Vector2(signf(x),0),"left_m":2.5,"right_m":2.5,"area_m2":2.5,"faces":faces})
        return {"status":"OBSERVED_NATIVE_CUTS","sections":cuts}
    func water_section(r:int,g:int,h:float)->Dictionary:
        var receipt:Dictionary=storage_section(r,g,h)
        receipt.status="OBSERVED_WATER_SECTION"
        return receipt

func _native_cut(g:OutletGeo,kind:int)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(-10,-2,-5) if kind==0 else Vector3i(-46,-2,-5) if kind==1 else Vector3i(34,-2,-5)
    var size:=Vector3i(21,9,11) if kind==0 else Vector3i(13,9,11)
    var seed:=Vector3(-3,.125,.125) if kind==0 else Vector3(-40,.125,.125) if kind==1 else Vector3(40,.125,.125)
    var f:=g.capture_field(o,size)
    if kind==0:
        p.begin_implicit_sections(f.bytes,o,size,0,1,seed,36,PackedFloat64Array([-5,0,-1,0,2.5,2.5,.5,5,0,1,0,2.5,2.5,.5]))
    else:
        p.begin_implicit(f.bytes,o,size,0,1,seed,36)
    for i in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_network_model(0,1) if kind==0 else p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            print("native initial build ",w)
            return null
    return null

# The two routes are injected at the normal accepted-route boundary.
# The native case uses real cut faces, child ownership and storage
# geometry; DIRTY is an intentionally intersecting historical route.
func _outlet_case(terrain:Node3D,use_native:bool,mode:String)->bool:
    var g:=OutletGeo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var empty:Array[Dictionary]=[]
    var a:RefCounted=_native_cut(g,0) if use_native else CutMock.new(0,0,mode=="AMBIGUOUS")
    var left:RefCounted=_native_cut(g,1) if use_native else CutMock.new(3)
    var right:RefCounted=_native_cut(g,2) if use_native else CutMock.new(4)
    if not is_instance_valid(a) or not is_instance_valid(left) or not is_instance_valid(right) or s.admit(a,empty,Vector3(-3,.125,.125))!=0 or s.admit(left,empty,Vector3(-40,.125,.125))!=1 or s.admit(right,empty,Vector3(40,.125,.125))!=2:
        return false
    var stock:=CURVE.volume_at(l.profiles[0],25.0/16.0)
    l.stocks[0]=stock
    l.input_ml=stock
    var n:Dictionary=s.nodes[0]
    n.base=false
    n.control.model=a
    n.control.profile=l.profiles[0].duplicate(true)
    n.control.status="READY"
    n.ready_count=1
    n.control.ready_count=1
    var cuts:Dictionary=a.network_cut_receipts(0,1)
    if cuts.get("status")!="OBSERVED_NATIVE_CUTS" or cuts.sections.size()!=2:
        return false
    for j in 2:
        var cut:Dictionary=cuts.sections[j]
        var sign_x:float=-1.0 if j==0 else 1.0
        var anchor:=Vector3(cut.anchor_xz.x,1.0,0.0)
        var forward:Vector2=cut.forward
        var normal:=Vector2(-forward.y,forward.x)
        var rating:=RATING.prepare(cut.faces,cut.area_m2)
        if rating.is_empty() or not RATING.supports(cut.faces,0.0,anchor.y,2.25):
            print("invalid fixture launch ",cut)
            return false
        var section:Dictionary={"anchor":anchor,"forward":forward,"normal":normal,"native_faces":cut.faces,"native_rating":rating,"sill_m":1.0,"control_m":1.0,"level_m":2.25,"revision":0,"generation":1}
        var mouth:Dictionary={"position":anchor,"approach":Vector3(sign_x*4,.5,0),"downstream":Vector3(sign_x*6,.5,0),"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"revision":0,"generation":1}
        var local:=PackedVector3Array([mouth.approach,anchor,mouth.downstream])
        var job:=MOUTH_JOB.new()
        if not job.open_anchor(g,mouth,0,1,false):
            return false
        n.sections.append(section)
        n.control.sections.append(section.duplicate(true))
        n.mouths.append(mouth)
        n.control._mouths.append(mouth.duplicate(true))
        n.control.jobs.append(job)
        n.routes.append(local)
        n.control.routes.append(local)
        var path:=PackedVector3Array([anchor,mouth.downstream,Vector3(sign_x*40,.125,.125)])
        if mode=="DIRTY" and j==1:
            path=PackedVector3Array([anchor,mouth.downstream,Vector3(0,.5,0),Vector3(40,.125,.125)])
        var key:=Vector2i(0,j)
        s.ports[key]={"state":"SCOUT"}
        if not s.connect_receiver(key,j+1,path,true,{"scout_method":"FIXTURE_ACCEPTED"}):
            return false
    s._index_basin(0)
    if not l.step(0,0.0,PackedFloat64Array([10.0,20.0])) or l.packets.size()!=2:
        return false
    l.stocks[0]-=650
    l.links[1].sent_ml+=650
    l.links[1].waiting_ml=650
    var before:PackedInt64Array=l.stocks.duplicate()
    var packets:Array=l.packets.duplicate(true)
    var paths:Array=[l.links[0].receipt.route,l.links[1].receipt.route]
    var reads:=g.full_reads
    if not l.conserved() or not _edit(s,g,1,WALL):
        return false
    if mode=="AMBIGUOUS":
        var ok:bool=l.basin_held(0) and s.nodes.size()==3 and l.stocks==before and l.packets==packets and l.links[1].a==0 and l.conserved()
        if ok:
            print("HYD AUTO CAP OUTLET GUARDS PASS duplicate_cut=true no_partial_commit=true")
        s.close()
        return ok
    if l.basin_held(0) or s.nodes.size()!=4 or l.stocks[0]+l.stocks[3]!=before[0] or l.links.size()!=2 or l.links[0].a!=0 or l.links[1].a!=3 or l.links[1].port!=0 or l.links[1].source_port_identity!=Vector2i(0,1) or l.links[1].waiting_ml!=650 or l.transit_ml()!=3650 or not l.conserved():
        print("outlet partition failed ",s.edit_receipts)
        return false
    if s.ports.has(Vector2i(0,1)) or s.ports[Vector2i(3,0)].edge!=1 or s.nodes[0].sections.size()!=1 or s.nodes[3].sections.size()!=1 or l.history[-1].outgoing_attribution.size()!=2 or s.nodes[3].sections[0].port_identity!=Vector2i(0,1):
        return false
    for i in packets.size():
        var now:Dictionary=l.packets[i]
        var old:Dictionary=packets[i]
        if now.edge!=old.edge or now.ml!=old.ml or now.due!=old.due or now.travel_start!=old.travel_start or now.travel_ticks!=old.travel_ticks or now.b!=old.b or now.source_lineage[-1].identity!=Vector2i(0,int(old.edge)):
            return false
    if l.edge_held(0) or l.edge_held(1)!=(mode=="DIRTY") or l.links[0].receipt.route!=paths[0] or l.links[1].receipt.route!=paths[1] or l.links[0].sent_ml!=1000 or l.links[1].sent_ml!=2650:
        return false
    if mode=="DIRTY" and (not s.route_repairs.has(Vector2i(3,0)) or s.route_repairs.has(Vector2i(0,1))):
        return false
    if not s.draw():
        return false
    var split:PackedInt64Array=l.stocks.duplicate()
    for i in 1500:
        if not l.step(0,0.0,PackedFloat64Array([0.0,0.0])):
            return false
    var delivered:=0 if mode=="DIRTY" else 2650
    if l.stocks[1]!=1000 or l.stocks[2]!=delivered or l.stocks[0]!=split[0] or l.stocks[3]!=split[3] or l.transit_ml()!=2650-delivered or not l.conserved():
        return false
    if mode=="DISJOINT":
        if not l.step(0,0.0,PackedFloat64Array([0.0,10.0])) or l.stocks[3]!=split[3]-1000 or l.stocks[0]!=split[0] or not l.conserved():
            return false
        for i in 1500:
            if not l.step(0,0.0,PackedFloat64Array([0.0,0.0])):
                return false
        if l.stocks[2]!=3650 or l.transit_ml()!=0:
            return false
    if g.full_reads!=reads or s.prelaunches!=0 or not l.conserved() or not s.draw():
        return false
    print("HYD AUTO CAP OUTLET ","NATIVE" if use_native else "FOCAL"," PASS mode=",mode," stock_ml=",before[0]," delivered_ml=",l.delivered_ml," held_ml=",l.transit_ml()," stable_port=true stable_edge=true stable_due=true no_scout=true full_recaptures=0 conserved=true")
    s.close()
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    var ok:=true
    for mode in ["DISJOINT","DIRTY","AMBIGUOUS"]:
        ok=ok and _outlet_case(terrain,false,mode)
        if ClassDB.class_exists("DomainSnapshotProbe") and mode!="AMBIGUOUS":
            ok=ok and _outlet_case(terrain,true,mode)
    if not ok:
        push_error("HYD AUTO CAP OUTLET FAIL")
        quit(1)
        return
    quit(0)
