extends "res://tests/test_hydraulic_auto_cap_family.gd"
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const MOUTH_JOB=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")

class ExternalGeo extends FamilyGeo:
    func capture_field(o:Vector3i,s:Vector3i)->Dictionary:
        reads+=1
        if (s.x>=27 and s.z>=11) or (absi(o.x)>20 and s.x>=13):
            full_reads+=1
        var bytes:=PackedByteArray()
        bytes.resize(s.x*s.y*s.z*2)
        var i:=0
        for z in range(o.z,o.z+s.z):
            for x in range(o.x,o.x+s.x):
                for y in range(o.y,o.y+s.y):
                    var h:=5.0
                    if absi(x)<=8 and absi(z)<=2:
                        h=0.0
                    if absi(x)>=9 and absi(x)<=11 and absi(z)<=1:
                        h=1.0 if absi(x)==9 else 0.0
                    for k in 3:
                        if x==4*(k-1) and absi(z)<=2:
                            h=3.0 if (walls&(1<<k))!=0 and y>=-1 and y<=4 else .5
                    if (absi(absi(x)-40)<=3 or absi(x-80)<=3) and absi(z)<=3:
                        h=0.0
                    bytes.encode_s16(i,roundi(64.0*(float(y)-h)))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

class ExternalMock extends FamilyMock:
    var remote:int
    func _init(m:int,r:int=0,other:int=0)->void:
        super(m,r,-2,other!=0)
        remote=other
    func anchor()->Vector3:
        return Vector3(remote,.125,0) if remote!=0 else super()
    func water_contains(r:int,g:int,p:Vector3)->bool:
        return absf(p.x-remote)<4.0 if remote!=0 else super(r,g,p)
    func water_overlaps(other:RefCounted)->bool:
        return rev!=other.rev or (remote==other.remote and (remote!=0 or (mask&other.mask)!=0))
    func storage_profile(r:int,g:int)->Dictionary:
        var p:=super(r,g)
        if remote!=0:
            p.origin=Vector3i(remote-6,-2,-5)
        else:
            p.origin=Vector3i(-13,-2,-5)
            p.size=Vector3i(27,9,11)
            p.partitioned_control=true
        return p
    func network_cut_receipts(r:int,_g:int)->Dictionary:
        var cuts:Array=[]
        if remote==0:
            for j in 2:
                if not mask&(1 if j==0 else 8):
                    continue
                var x:float=-9.0 if j==0 else 9.0
                var faces:=PackedFloat64Array([-1,1,1,1,1,2.25,.5,-1,1,1,2.25,-1,2.25,.5])
                cuts.append({"cut_id":j,"anchor_xz":Vector2(x,0),"forward":Vector2(signf(x),0),"left_m":2.5,"right_m":2.5,"area_m2":2.5,"faces":faces})
        return {"status":"OBSERVED_NATIVE_CUTS","sections":cuts,"revision":r,"generation":1}
    func network_edit_copy(r:int,_g:int)->RefCounted:
        return ExternalMock.new(mask,r,remote) if r==rev else null
    func network_partition_models(r:int,g:int)->Dictionary:
        var p:=super(r,g)
        if p.is_empty():
            return p
        for k in p.models.size():
            p.models[k]=ExternalMock.new(p.models[k].mask,r)
        return p
    func network_cap_family_patch(children:Array,stocks:PackedInt64Array,bytes:PackedByteArray,o:Vector3i,size:Vector3i,r:int,g:int,lo:Vector3i,hi:Vector3i,slab:PackedByteArray,so:Vector3i,ss:Vector3i)->Dictionary:
        if r==3 and lo.x<=-4 and hi.x>=4:
            var left_parts:=PackedInt32Array()
            var right_parts:=PackedInt32Array()
            var left_stock:=0
            var right_stock:=0
            for i in children.size():
                if children[i].mask&3:
                    left_parts.append(i)
                    left_stock+=stocks[i]
                else:
                    right_parts.append(i)
                    right_stock+=stocks[i]
            return {"status":"CAP_FAMILY_RECONCILED","reason":"CAP_FAMILY_CURRENT_OWNERSHIP_PROVEN","pool_count":2,"models":[ExternalMock.new(3,r),ExternalMock.new(12,r)],"parents":[left_parts,right_parts],"stock_ml":PackedInt64Array([left_stock,right_stock])}
        var p:=super(children,stocks,bytes,o,size,r if r==2 else r+1,g,lo,hi,slab,so,ss)
        if p.get("status")=="CAP_FAMILY_RECONCILED":
            for k in p.models.size():
                p.models[k]=ExternalMock.new(p.models[k].mask,r)
        return p
    func network_rejoin_models(children:Array,stocks:PackedInt64Array,_bytes:PackedByteArray,_o:Vector3i,_s:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i)->Dictionary:
        if r not in [4,5] or children.size()!=2 or (children[0].mask|children[1].mask)!=15:
            return {"status":"INCONCLUSIVE"}
        return {"status":"REJOINED","reason":"CAP_FAMILY_REJOIN","model":ExternalMock.new(15,r),"stock_total_ml":stocks[0]+stocks[1],"split_sill":.5}

func _native_external(g:ExternalGeo,remote:int)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(-13,-2,-5) if remote==0 else Vector3i(remote-6,-2,-5)
    var size:=Vector3i(27,9,11) if remote==0 else Vector3i(13,9,11)
    var seed:=Vector3(-6,.25,0) if remote==0 else Vector3(remote,.125,0)
    var f:=g.capture_field(o,size)
    if remote==0:
        p.begin_implicit_sections(f.bytes,o,size,0,1,seed,36,PackedFloat64Array([-9,0,-1,0,2.5,2.5,.5,9,0,1,0,2.5,2.5,.5]))
    else:
        p.begin_implicit(f.bytes,o,size,0,1,seed,36)
    for i in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_network_model(0,1) if remote==0 else p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            print("cap family external initialization ",w)
            return null
    return null

func _external_case(terrain:Node3D,use_native:bool,mode:String)->bool:
    var dirty:=mode=="DIRTY"
    var parallel:=mode=="PARALLEL"
    var g:=ExternalGeo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var empty:Array[Dictionary]=[]
    for i in 4:
        var remote:int=[0,-40,40,80][i]
        var m:RefCounted=_native_external(g,remote) if use_native else ExternalMock.new(15 if i==0 else 0,0,remote)
        if not is_instance_valid(m) or s.admit(m,empty,Vector3(-6,.25,0) if i==0 else Vector3(remote,.125,0))!=i:
            return false
    var stock:=CURVE.volume_at(l.profiles[0],25.0/16.0)
    l.stocks[0]=stock
    l.stocks[3]=CURVE.volume_at(l.profiles[3],1.75)
    l.input_ml=stock+l.stocks[3]
    var n:Dictionary=s.nodes[0]
    n.base=false
    n.control.model=n.model
    n.control.profile=l.profiles[0].duplicate(true)
    n.control.status="READY"
    n.ready_count=1
    n.control.ready_count=1
    var cuts:Dictionary=n.model.network_cut_receipts(0,1)
    if cuts.get("status")!="OBSERVED_NATIVE_CUTS" or cuts.sections.size()!=2:
        return false
    for j in 2:
        var cut:Dictionary=cuts.sections[j]
        var sign_x:float=-1.0 if j==0 else 1.0
        var anchor:=Vector3(cut.anchor_xz.x,1.0,0.0)
        var forward:Vector2=cut.forward
        var rating:=RATING.prepare(cut.faces,cut.area_m2)
        if rating.is_empty() or not RATING.supports(cut.faces,0.0,anchor.y,2.25):
            print("external family invalid launch ",cut)
            return false
        var section:Dictionary={"anchor":anchor,"forward":forward,"normal":Vector2(-forward.y,forward.x),"native_faces":cut.faces,"native_rating":rating,"sill_m":1.0,"control_m":1.0,"level_m":2.25,"revision":0,"generation":1}
        var mouth:Dictionary={"position":anchor,"approach":Vector3(sign_x*8,.5,0),"downstream":Vector3(sign_x*10,.5,0),"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"revision":0,"generation":1}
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
        var path:=PackedVector3Array([anchor,mouth.downstream,Vector3(sign_x*40,.125,0)])
        if dirty and j==1:
            path=PackedVector3Array([anchor,mouth.downstream,Vector3(10,.5,4.5),Vector3(4,.5,4.5),Vector3(40,.125,4.5),Vector3(40,.125,0)])
        var key:=Vector2i(0,j)
        s.ports[key]={"state":"SCOUT"}
        if not s.connect_receiver(key,j+1,path,true,{"scout_method":"FIXTURE_ACCEPTED"}):
            return false
    s._index_basin(0)
    var dn:Dictionary=s.nodes[3]
    dn.base=false
    dn.control.model=dn.model
    dn.control.profile=l.profiles[3].duplicate(true)
    dn.control.status="READY"
    var incoming:=PackedVector3Array([Vector3(78,.5,0),Vector3(65,.4,12),Vector3(7.25,.3,12),Vector3(7.25,.125,0)])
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
    g.walls=6
    if not _edit(s,g,1,AABB(Vector3(0,-1,-2),Vector3(4,5,4))) or not l.held_basins.is_empty() or l.groups()!=6:
        print("external family initial ",s.edit_receipts)
        return false
    var right0:int=l.links[1].a
    if right0!=l.links[2].b or l.links[0].a==right0 or l.links[0].source_port_identity!=Vector2i(0,0) or l.links[1].source_port_identity!=Vector2i(0,1):
        return false
    # Independent current balances and ordinary waiting cohorts.
    if not l.step(right0,2.5,PackedFloat64Array([5.0,7.0,0.0])):
        return false
    l.stocks[right0]-=650
    l.links[1].waiting_ml=650
    l.links[1].sent_ml+=650
    l.stocks[3]-=250
    l.links[2].waiting_ml=250
    l.links[2].sent_ml+=250
    var packets:Array=l.packets.duplicate(true)
    var amounts:PackedInt64Array=l.stocks.duplicate()
    var total:int=amounts[0]+amounts[4]+amounts[5]
    var transit:int=l.transit_ml()
    g.walls=7
    if not _edit(s,g,2,AABB(Vector3(-4.01,-1,-2),Vector3(.02,5,4))) or l.groups()!=7 or not l.held_basins.is_empty():
        print("external family nested ",s.edit_receipts)
        return false
    var left:int=s.receiver_at(Vector3(-6,.125,0))
    var inner_left:int=s.receiver_at(Vector3(-2,.125,0))
    var inner_right:int=s.receiver_at(Vector3(2,.125,0))
    if left==inner_left or l.links[0].a!=left or l.links[1].a!=right0 or l.stocks[left]+l.stocks[inner_left]!=amounts[0]:
        return false
    var before_right:int=l.stocks[inner_right]+l.stocks[right0]
    g.walls=2 if parallel else 3
    var width:=4.0 if not dirty else 4.6
    var edit_bounds:=AABB(Vector3(-4.01,-1,-2),Vector3(8.02,5,4)) if parallel else AABB(Vector3(3.99,-1,-2),Vector3(.02,5,width))
    if not _edit(s,g,3,edit_bounds) or l.groups()!=(5 if parallel else 6) or not l.held_basins.is_empty():
        print("external family partial union ",s.edit_receipts)
        return false
    var right:=s.receiver_at(Vector3(7.25,.125,0))
    if right!=s.receiver_at(Vector3(2,.125,0)) or right!=mini(inner_right,right0) or l.links[1].a!=right or l.links[2].b!=right or l.stocks[right]!=before_right or l.stocks[right0 if right!=right0 else inner_right]!=0 or l.history[-1].outgoing_attribution.size()!=2:
        print("external family attribution ",l.stocks," ",l.history[-1])
        return false
    if l.edge_held(1)!=dirty or (dirty and not s.route_repairs.has(Vector2i(right,0))):
        return false
    if parallel and (s.receiver_at(Vector3(-6,.125,0))!=s.receiver_at(Vector3(-2,.125,0)) or s.receiver_at(Vector3(-6,.125,0))==right or l.links[0].a!=mini(left,inner_left)):
        return false
    if not dirty:
        if not parallel:
            g.walls=2
            if not _edit(s,g,4,AABB(Vector3(-4.01,-1,-2),Vector3(.02,5,4))) or l.groups()!=5 or not l.held_basins.is_empty():
                print("external family second union ",s.edit_receipts)
                return false
        g.walls=0
        if not _edit(s,g,4 if parallel else 5,AABB(Vector3(-.01,-1,-2),Vector3(.02,5,4))) or l.groups()!=4 or not l.held_basins.is_empty() or l.stocks[0]!=total or l.links[1].a!=0 or l.links[2].b!=0:
            print("external family final union ",s.edit_receipts)
            return false
        right=0
    if l.transit_ml()!=transit or l.links[0].source_port_identity!=Vector2i(0,0) or l.links[1].source_port_identity!=Vector2i(0,1):
        return false
    for i in packets.size():
        var now:Dictionary=l.packets[i]
        var old:Dictionary=packets[i]
        for key in ["edge","ml","due","travel_start","travel_ticks"]:
            if now[key]!=old[key]:
                return false
        if now.b!=(right if old.edge==2 else old.b):
            return false
    var before_in:int=l.stocks[right]
    var right_ml:=0 if dirty else 3350
    for i in 1800:
        if not l.step(0,0.0,PackedFloat64Array([0.0,0.0,0.0])):
            return false
    if l.stocks[1]!=1500 or l.stocks[2]!=right_ml or l.stocks[right]!=before_in+1750 or l.transit_ml()!=3350-right_ml or not l.conserved() or not s.draw() or s.prelaunches!=0 or g.full_reads!=reads:
        print("external family delivery ",l.stocks," transit=",l.transit_ml()," reads=",g.full_reads,"/",reads)
        return false
    # A subsequent ordinary debit must come from the current control;
    # an invalidated route may not emit again while held.
    var before_debit:int=l.stocks[right]
    var before_sent:int=l.links[1].sent_ml
    if not l.step(0,0.0,PackedFloat64Array([0.0,4.0,0.0])) or l.stocks[right]!=before_debit-(0 if dirty else 400) or l.links[1].sent_ml!=before_sent+(0 if dirty else 400) or not l.conserved():
        return false
    if not dirty:
        for i in 1000:
            if not l.step(0,0.0,PackedFloat64Array([0.0,0.0,0.0])):
                return false
        if l.stocks[2]!=right_ml+400 or l.transit_ml()!=0:
            return false
    print("HYD AUTO CAP FAMILY EXTERNAL ","NATIVE" if use_native else "FOCAL"," PASS mode=",mode," dirty=",dirty," stock_ml=",total," nested_split=true partial_rejoin=true full_rejoin=",not dirty," incoming_ml=1750 outgoing_ml=",1500+right_ml," held_ml=",3350-right_ml," stable_port=true stable_due=true current_debit=true no_scout=true full_recaptures=0 conserved=true")
    s.close()
    return true

func _outgoing_guards()->bool:
    var l:=NETWORK.new()
    var p0:Dictionary=ExternalMock.new(1,1).storage_profile(1,1)
    var p1:Dictionary=ExternalMock.new(2,1).storage_profile(1,1)
    if l.add_basin(p0,10000)!=0 or l.add_basin(p1)!=1 or l.add_basin(ExternalMock.new(0,2,40).storage_profile(2,1))!=2 or not l.step(1,10.0,PackedFloat64Array()):
        return false
    var path:=PackedVector3Array([Vector3(-9,1,0),Vector3(40,.125,0)])
    var section:Dictionary={"port_identity":Vector2i(0,0),"revision":1,"generation":1}
    if l.add_link(0,2,0,1.0,20,false,{"route":path,"section":section,"revision":1,"generation":1})!=0:
        return false
    l.held_basins[0]=true
    l.held_basins[1]=true
    var children:Array[Dictionary]=[ExternalMock.new(1,2).storage_profile(2,1),ExternalMock.new(2,2).storage_profile(2,1)]
    var amounts:PackedInt64Array=l.stocks.slice(0,2)
    var parents:Array=[PackedInt32Array([0]),PackedInt32Array([1])]
    var proof:Dictionary={"child":0,"port":0,"old_port":0,"identity":Vector2i(0,0),"launch":path[0],"revision":2,"generation":1,"held":false,"section":{"port_identity":Vector2i(0,0),"revision":2,"generation":1}}
    var stocks:=l.stocks.duplicate()
    var edges:=l.links.duplicate(true)
    var prior:=l.profiles.duplicate(true)
    var wrong:=proof.duplicate(true)
    wrong.child=1
    if not l.reconcile_cap_family(PackedInt32Array([0,1]),children,amounts,parents,{},2).is_empty() or not l.reconcile_cap_family(PackedInt32Array([0,1]),children,amounts,parents,{},2,{0:wrong}).is_empty():
        return false
    wrong=proof.duplicate(true)
    wrong.launch=Vector3.ZERO
    if not l.reconcile_cap_family(PackedInt32Array([0,1]),children,amounts,parents,{},2,{0:wrong}).is_empty() or l.stocks!=stocks or l.links!=edges or l.profiles!=prior or not l.retired_basins.is_empty() or not l.conserved():
        return false
    print("HYD AUTO CAP FAMILY EXTERNAL LEDGER GUARDS PASS missing_map=true foreign_parent=true changed_launch=true no_partial_commit=true")
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _outgoing_guards():
        push_error("HYD AUTO CAP FAMILY EXTERNAL LEDGER GUARDS FAIL")
        quit(1)
        return
    for mode in ["DISJOINT","DIRTY","PARALLEL"]:
        if not _external_case(terrain,false,mode) or (ClassDB.class_exists("DomainSnapshotProbe") and not _external_case(terrain,true,mode)):
            push_error("HYD AUTO CAP FAMILY EXTERNAL FAIL")
            quit(1)
            return
    quit(0)
