extends "res://tests/test_hydraulic_auto_cap_outlets.gd"
const REOPEN_WIDE=AABB(Vector3(-.1,-1,-1.1),Vector3(.2,5,4.2))
class RejoinGeo extends OutletGeo:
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
                        h=3.0 if revision%2==1 and y>=-1 and y<=4 else 1.0
                    if (absi(absi(x)-40)<=3 or absi(x-80)<=3) and absi(z)<=3:
                        h=0.0
                    bytes.encode_s16(i,roundi((float(y)-h)*64.0))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

class RejoinMock extends CutMock:
    func network_edit_copy(r:int,_g:int)->RefCounted:
        return RejoinMock.new(id,r,ambiguous) if r==rev else null
    func network_partition_models(r:int,_g:int)->Dictionary:
        if not parts_ready or r!=rev:
            return {}
        var left:=int(part_stock/2.0)
        return {"status":"OBSERVED_CAP_CHILDREN","models":[RejoinMock.new(1,r),RejoinMock.new(2,r)],"stock_ml":PackedInt64Array([left,part_stock-left])}
    func network_rejoin_models(children:Array,stocks:PackedInt64Array,_bytes:PackedByteArray,_o:Vector3i,_s:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i)->Dictionary:
        if id!=1 or children.size()!=2 or children[1].id!=2 or rev!=r-1 or children[1].rev!=rev:
            return {"status":"INCONCLUSIVE","reason":"REJOIN_FAMILY_UNPROVEN"}
        if stocks[0]+stocks[1]<32000:
            return {"status":"INCONCLUSIVE","reason":"REJOIN_WET_SADDLE_PENDING"}
        return {"status":"REJOINED","reason":"CAP_FAMILY_REJOIN","model":RejoinMock.new(0,r),"stock_total_ml":stocks[0]+stocks[1],"split_sill":1.0}
    func water_contains(r:int,g:int,p:Vector3)->bool:
        if id==5:
            return p.x>70.0
        if id==4:
            return p.x>30.0 and p.x<50.0
        return super(r,g,p)
    func storage_profile(r:int,g:int)->Dictionary:
        var p:Dictionary=super(r,g)
        if id==5:
            p.origin=Vector3i(74,-2,-5)
            p.hydraulic_anchor=Vector3(80,.125,.125)
        if id==0 or id==1 or id==2:
            p.origin=Vector3i(-10,-2,-5)
            p.size=Vector3i(21,9,11)
        return p

func _donor_native(g:RejoinGeo)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(74,-2,-5)
    var size:=Vector3i(13,9,11)
    var f:=g.capture_field(o,size)
    p.begin_implicit(f.bytes,o,size,0,1,Vector3(80,.125,.125),36)
    for i in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            return null
    return null

func _rejoin_case(terrain:Node3D,use_native:bool,mode:String)->bool:
    var g:=RejoinGeo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var empty:Array[Dictionary]=[]
    var a:RefCounted=_native_cut(g,0) if use_native else RejoinMock.new(0)
    var left:RefCounted=_native_cut(g,1) if use_native else RejoinMock.new(3)
    var right:RefCounted=_native_cut(g,2) if use_native else RejoinMock.new(4)
    if not is_instance_valid(a) or not is_instance_valid(left) or not is_instance_valid(right) or s.admit(a,empty,Vector3(-3,.125,.125))!=0 or s.admit(left,empty,Vector3(-40,.125,.125))!=1 or s.admit(right,empty,Vector3(40,.125,.125))!=2:
        return false
    var donor:RefCounted=_donor_native(g) if use_native else RejoinMock.new(5)
    if not is_instance_valid(donor) or s.admit(donor,empty,Vector3(80,.125,.125))!=3:
        return false
    var stock:=CURVE.volume_at(l.profiles[0],25.0/16.0)
    l.stocks[0]=stock
    l.stocks[3]=CURVE.volume_at(l.profiles[3],1.75)
    l.input_ml=stock+l.stocks[3]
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
            path=PackedVector3Array([anchor,mouth.downstream,Vector3(6,.5,4.5),Vector3(0,.5,4.5),Vector3(38,.5,4.5),Vector3(40,.125,.125)])
        var key:=Vector2i(0,j)
        s.ports[key]={"state":"SCOUT"}
        if not s.connect_receiver(key,j+1,path,true,{"scout_method":"FIXTURE_ACCEPTED"}):
            return false
    s._index_basin(0)
    # Already accepted incoming route at the donor boundary (R6B2).
    var dn:Dictionary=s.nodes[3]
    dn.base=false
    dn.control.model=donor
    dn.control.profile=l.profiles[3].duplicate(true)
    dn.control.status="READY"
    var incoming:=PackedVector3Array([Vector3(78,.5,0),Vector3(65,.4,12),Vector3(3.125,.3,12),Vector3(3.125,.125,.125)])
    var ds:Dictionary={"anchor":incoming[0],"control_m":.1,"revision":0,"generation":1}
    dn.sections.append(ds)
    dn.control.sections.append(ds.duplicate(true))
    dn.routes.append(PackedVector3Array([Vector3(80,.6,0),incoming[0]]))
    dn.control.routes.append(dn.routes[0])
    s.ports[Vector2i(3,0)]={"state":"SCOUT"}
    if not s.connect_receiver(Vector2i(3,0),0,incoming,true,{"scout_method":"FIXTURE_ACCEPTED"}):
        return false
    s._index_basin(3)
    if not l.step(0,0.0,PackedFloat64Array([10.0,20.0,15.0])) or l.packets.size()!=3:
        return false
    var reads:=g.full_reads
    if not l.conserved() or not _edit(s,g,1,WALL) or s.nodes.size()!=5 or l.links[1].a!=4 or l.links[2].b!=4 or l.basin_held(0) or l.basin_held(4):
        print("initial partition failure ",s.edit_receipts)
        return false
    # Change both independent balances through actual ledger operations.
    if not l.step(4,1.25,PackedFloat64Array([0.0,0.0,0.0])) or not l.step(0,.5,PackedFloat64Array([5.0,7.0,0.0])):
        return false
    l.stocks[4]-=650
    l.links[1].sent_ml+=650
    l.links[1].waiting_ml=650
    l.stocks[3]-=250
    l.links[2].sent_ml+=250
    l.links[2].waiting_ml=250
    if mode=="LOW":
        # Synthetic already-independent low-water state. Keep the other
        # volume in unrelated ledger accounts, never discard it.
        var delta:int=l.stocks[0]+l.stocks[4]-12
        l.stocks[0]=5
        l.stocks[4]=7
        var share:=int(delta/2.0)
        l.stocks[1]+=share
        l.stocks[2]+=delta-share
    var prior:PackedInt64Array=l.stocks.duplicate()
    var total:int=prior[0]+prior[4]
    var packets:Array=l.packets.duplicate(true)
    var sent:Array=[l.links[0].sent_ml,l.links[1].sent_ml,l.links[2].sent_ml]
    var transit:int=l.transit_ml()
    var paths:Array=[l.links[0].receipt.route,l.links[1].receipt.route,l.links[2].receipt.route]
    if transit!=6600 or not _edit(s,g,2,REOPEN_WIDE if mode=="DIRTY" else WALL):
        print("reopen failed before publish transit=",transit," ",s.edit_receipts)
        return false
    if mode=="LOW":
        var ok:bool=l.basin_held(0) and l.basin_held(4) and l.retired_basins.is_empty() and l.stocks==prior and l.packets==packets and l.links[1].a==4 and l.links[2].b==4 and l.transit_ml()==transit and l.conserved()
        if ok:
            print("HYD AUTO CAP REJOIN ","NATIVE" if use_native else "FOCAL"," GUARDS PASS wet_saddle=true no_partial_commit=true conserved=true")
        s.close()
        return ok
    if l.basin_held(0) or not l.retired_basins.has(4) or l.canonical_basin(4)!=0 or l.stocks[0]!=total or l.stocks[4]!=0 or l.room(4)!=0 or l.groups()!=4 or s.nodes.size()!=5 or l.links.size()!=3 or l.links[1].a!=0 or l.links[1].port!=1 or l.links[2].b!=0 or l.links[1].source_port_identity!=Vector2i(0,1) or l.transit_ml()!=transit or not l.conserved():
        print("rejoin ownership failure ",s.edit_receipts)
        return false
    if s.receiver_at(Vector3(3,.125,.125))!=0 or s.receiver_at(Vector3(-3,.125,.125))!=0 or s.ports.has(Vector2i(4,0)) or s.ports[Vector2i(0,1)].edge!=1 or s.nodes[0].sections.size()!=2 or s.nodes[4].surface.visible or l.history[-1].kind!="EDIT_CAP_REJOIN" or l.history[-1].stock_ml!=total or l.history[-1].attribution.size()!=3:
        return false
    for i in packets.size():
        var now:Dictionary=l.packets[i]
        var old:Dictionary=packets[i]
        if now.edge!=old.edge or now.ml!=old.ml or now.due!=old.due or now.travel_start!=old.travel_start or now.travel_ticks!=old.travel_ticks or now.b!=(0 if old.edge==2 else old.b):
            return false
    if l.links[1].waiting_ml!=650 or l.links[2].waiting_ml!=250 or l.edge_held(0) or l.edge_held(2) or l.edge_held(1)!=(mode=="DIRTY"):
        return false
    for i in 3:
        if l.links[i].receipt.route!=paths[i] or l.links[i].sent_ml!=sent[i]:
            return false
    if mode=="DIRTY" and (not s.route_repairs.has(Vector2i(0,1)) or s.route_repairs.has(Vector2i(4,0))):
        return false
    if not s.draw() or l.step(4,1.0,PackedFloat64Array([0.0,0.0,0.0])) or l.add_link(4,1,0,1.0,1)>=0 or l.replace_profile(4,l.profiles[0]):
        return false
    for i in 1800:
        if not l.step(0,0.0,PackedFloat64Array([0.0,0.0,0.0])):
            return false
    var right_ml:=0 if mode=="DIRTY" else 3350
    if l.stocks[1]!=1500 or l.stocks[2]!=right_ml or l.stocks[0]!=total+1750 or l.stocks[3]!=prior[3] or l.transit_ml()!=3350-right_ml or not l.conserved():
        print("delivery mismatch ",l.stocks," transit=",l.transit_ml()," history=",l.history)
        return false
    if mode=="DISJOINT":
        # Truly new emission is debited from the reunited account, not
        # from the retired alias or historical parent.
        var before_new:int=l.stocks[0]
        if not l.step(0,0.0,PackedFloat64Array([5.0,7.0,0.0])) or l.stocks[0]!=before_new-1200 or l.stocks[4]!=0:
            return false
        for i in 1800:
            if not l.step(0,0.0,PackedFloat64Array([0.0,0.0,0.0])):
                return false
        if l.stocks[1]!=2000 or l.stocks[2]!=4050 or l.transit_ml()!=0:
            return false
        # Re-split after rejoin: old ID 4 never reacquires ownership.
        var live:int=l.stocks[0]
        if not _edit(s,g,3,WALL) or s.nodes.size()!=6 or l.canonical_basin(4)!=0 or l.stocks[4]!=0 or l.stocks[0]+l.stocks[5]!=live or l.links[1].a!=5 or l.links[2].b!=5 or l.links[1].source_port_identity!=Vector2i(0,1) or s.receiver_at(Vector3(3,.125,.125))!=5 or not l.conserved():
            print("re-split failed ",s.edit_receipts)
            return false
    if g.full_reads!=reads or s.prelaunches!=0 or not s.draw():
        return false
    print("HYD AUTO CAP REJOIN ","NATIVE" if use_native else "FOCAL"," PASS mode=",mode," stock_ml=",total," incoming_ml=1750 outgoing_ml=",1500+right_ml," held_ml=",l.transit_ml()," stable_alias=true stable_port=true stable_due=true no_scout=true full_recaptures=0 conserved=true")
    s.close()
    return true

func _ledger_rejoin_guards()->bool:
    var l:=NETWORK.new()
    l.add_basin(RejoinMock.new(1,1).storage_profile(1,1),5000)
    l.add_basin(RejoinMock.new(2,1).storage_profile(1,1))
    l.add_basin(RejoinMock.new(5,2).storage_profile(2,1))
    l.stocks[1]=5000
    l.input_ml+=5000
    l.held_basins[0]=true
    l.held_basins[1]=true
    var path:=PackedVector3Array([Vector3(78,.5,0),Vector3(3,.125,.125)])
    l.add_link(2,1,0,.1,30,false,{"route":path,"revision":1,"generation":1})
    var p:=RejoinMock.new(0,2).storage_profile(2,1)
    var ids:=PackedInt32Array([0,1])
    var before:=l.stocks.duplicate()
    var proof:Dictionary={0:{"old_a":2,"old_b":1,"old_port":0,"a":2,"b":0,"port":0,"identity":Vector2i(2,0),"route":path,"held":false,"revision":2,"generation":1,"section":{"revision":2,"generation":1}}}
    if l.rejoin_family(ids,p,10000,2,{}) or l.rejoin_family(ids,p,9999,2,proof):
        return false
    l.packets.append({"edge":0,"b":1,"ml":70000,"due":30})
    l.input_ml+=70000
    if l.rejoin_family(ids,p,10000,2,proof) or l.stocks!=before or l.links[0].b!=1 or not l.retired_basins.is_empty() or not l.conserved():
        return false
    print("HYD AUTO CAP REJOIN LEDGER GUARDS PASS missing_map=true wrong_stock=true reserved_capacity=true no_partial_commit=true")
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    var ok:=_ledger_rejoin_guards()
    for mode in ["DISJOINT","DIRTY","LOW"]:
        ok=ok and _rejoin_case(terrain,false,mode)
        if ClassDB.class_exists("DomainSnapshotProbe"):
            ok=ok and _rejoin_case(terrain,true,mode)
    if not ok:
        push_error("HYD AUTO CAP REJOIN FAIL")
        quit(1)
        return
    quit(0)
