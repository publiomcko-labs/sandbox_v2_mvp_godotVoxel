extends "res://tests/test_hydraulic_auto_cap_partition.gd"

class FamilyGeo extends Geo:
    var walls:=0
    var deep:=false
    var slab_reads:=0
    func capture_field(o:Vector3i,s:Vector3i)->Dictionary:
        reads+=1
        if s.x>=23 and s.z>=11:
            if s.y>=9:
                full_reads+=1
            else:
                slab_reads+=1
        var bytes:=PackedByteArray()
        bytes.resize(s.x*s.y*s.z*2)
        var i:=0
        for z in range(o.z,o.z+s.z):
            for x in range(o.x,o.x+s.x):
                for y in range(o.y,o.y+s.y):
                    var h:=5.0
                    if absi(x)<=8 and absi(z)<=2:
                        h=0.0
                    for k in 3:
                        if x==4*(k-1) and absi(z)<=2:
                            h=3.0 if (walls&(1<<k))!=0 and y>=-1 and y<=4 else .5
                    if deep and x==-6 and z==0 and y>=-4 and y<=1:
                        h-=2.5
                    if absi(x-40)<=3 and absi(z)<=3:
                        h=0.0
                    bytes.encode_s16(i,roundi(64.0*(float(y)-h)))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

# The stock-Godot mock represents the same ownership transitions. Core
# and runner fixture use actual affine geometry for all native receipts.
class FamilyMock extends Mock:
    var mask:int
    var bottom:int
    var donor:bool
    func _init(m:int,r:int=0,b:int=-2,d:bool=false)->void:
        super(m,r)
        mask=m
        bottom=b
        donor=d
    func count()->int:
        var n:=0
        for k in 4:
            n+=int((mask&(1<<k))!=0)
        return n
    func first()->int:
        for i in 4:
            if mask&(1<<i):
                return i
        return 0
    func anchor()->Vector3:
        return Vector3(40,.125,0) if donor else Vector3(-6+4*first(),.125,0)
    func water_contains(_r:int,_g:int,p:Vector3)->bool:
        if donor:
            return absf(p.x-40.0)<4.0
        if absf(p.x)>=8.5 or absf(p.z)>=2.5:
            return false
        var k:=clampi(floori((p.x+8.0)/4.0),0,3)
        return (mask&(1<<k))!=0 and p.y>=(-2.2 if bottom< -2 and k==0 else 0.0)
    func water_overlaps(other:RefCounted)->bool:
        return rev!=other.rev or (donor and other.donor) or (not donor and not other.donor and (mask&other.mask)!=0)
    func storage_profile(r:int,_g:int)->Dictionary:
        var c:=PackedInt64Array()
        var floor_ticks:=-32 if bottom< -2 and mask&1 else 0
        for k in range(floor_ticks,37):
            c.append((k-floor_ticks)*(1000 if donor else count()*1000))
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":r,"generation":1,"origin":Vector3i(34,-2,-5) if donor else Vector3i(-11,bottom,-5),"size":Vector3i(13,9,11) if donor else Vector3i(23,7-bottom,11),"floor_ticks":floor_ticks,"ceiling_ticks":36,"capacity_samples_ml":c,"capacity_ml":c[-1],"hydraulic_anchor":anchor()}
    func storage_section(_r:int,_g:int,h:float)->Dictionary:
        var at:=anchor()
        return {"status":"OBSERVED_STORAGE_SECTION","vertices":PackedVector3Array([Vector3(at.x,h,0),Vector3(at.x+1,h,0),Vector3(at.x,h,1)])}
    func water_section(r:int,g:int,h:float)->Dictionary:
        var section:=storage_section(r,g,h)
        section.status="OBSERVED_WATER_SECTION"
        return section
    func network_edit_copy(r:int,_g:int)->RefCounted:
        return FamilyMock.new(mask,r,bottom,donor) if r==rev else null
    func network_partition_models(r:int,_g:int)->Dictionary:
        if not parts_ready or r!=rev:
            return {}
        var half:=part_stock/2
        var quarter:=part_stock/4
        return {"status":"OBSERVED_CAP_CHILDREN","models":[FamilyMock.new(3,r),FamilyMock.new(4,r),FamilyMock.new(8,r)],"stock_ml":PackedInt64Array([half,quarter,part_stock-half-quarter])}
    func network_storage_patch(_bytes:PackedByteArray,_o:Vector3i,_s:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i,stock:int)->Dictionary:
        if mask==15 and r==1:
            rev=r
            part_stock=stock
            parts_ready=true
            return {"status":"PARTITIONED","reason":"CAP_DISCONNECTED_CHILDREN","pool_count":3}
        return {"status":"INCONCLUSIVE","reason":"MOCK_EXPECTED_FAMILY"}
    func network_rejoin_models(_children:Array,_stocks:PackedInt64Array,_bytes:PackedByteArray,_o:Vector3i,_s:Vector3i,_r:int,_g:int,_lo:Vector3i,_hi:Vector3i)->Dictionary:
        return {"status":"INCONCLUSIVE"}
    func network_cap_family_patch(children:Array,stocks:PackedInt64Array,_bytes:PackedByteArray,o:Vector3i,_s:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i,slab:PackedByteArray,_so:Vector3i,_ss:Vector3i)->Dictionary:
        if r==3 and o.y>=-2:
            return {"status":"INCONCLUSIVE","reason":"NEW_OUTLET_OR_UNOBSERVED_ENVELOPE","frontier_known":true,"frontier":Vector3i(-6,-3,0)}
        if r==3 and slab.is_empty():
            return {"status":"INCONCLUSIVE","reason":"LOWER_ENVELOPE_SLAB_REQUIRED","slab_origin":Vector3i(-11,o.y,-5),"slab_size":Vector3i(23,-1-o.y,11)}
        var output:Array=[]
        var parents:Array=[]
        var amounts:=PackedInt64Array()
        var merged_mask:=12 if r==4 else 3 if r==5 else 15 if r==6 else 0
        var group:=PackedInt32Array()
        for i in children.size():
            if (int(children[i].mask)&merged_mask)!=0:
                group.append(i)
        for i in children.size():
            var m:int=children[i].mask
            var low:=o.y if r==3 else int(children[i].bottom)
            if r==2 and m==3:
                output.append(FamilyMock.new(1,r,low))
                output.append(FamilyMock.new(2,r,low))
                parents.append(PackedInt32Array([i]))
                parents.append(PackedInt32Array([i]))
                var part:=stocks[i]/2
                amounts.append(part)
                amounts.append(stocks[i]-part)
            elif group.has(i):
                if i==group[0]:
                    var total:=0
                    for k in group:
                        total+=stocks[k]
                    output.append(FamilyMock.new(merged_mask,r,low))
                    parents.append(group)
                    amounts.append(total)
            else:
                output.append(FamilyMock.new(m,r,low))
                parents.append(PackedInt32Array([i]))
                amounts.append(stocks[i])
        return {"status":"CAP_FAMILY_RECONCILED","reason":"CAP_FAMILY_CURRENT_OWNERSHIP_PROVEN","pool_count":output.size(),"models":output,"parents":parents,"stock_ml":amounts}

func _family_model(g:FamilyGeo,donor:bool)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(34,-2,-5) if donor else Vector3i(-11,-2,-5)
    var size:=Vector3i(13,9,11) if donor else Vector3i(23,9,11)
    var seed:=Vector3(40,.125,0) if donor else Vector3(-6,.25,0)
    var f:=g.capture_field(o,size)
    p.begin_implicit(f.bytes,o,size,0,1,seed,36)
    for i in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            print("cap family native initialization ",w)
            return null
    return null

func _family_case(terrain:Node3D,use_native:bool)->bool:
    var g:=FamilyGeo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var a:RefCounted=_family_model(g,false) if use_native else FamilyMock.new(15)
    var donor:RefCounted=_family_model(g,true) if use_native else FamilyMock.new(0,0,-2,true)
    var empty:Array[Dictionary]=[]
    if not is_instance_valid(a) or not is_instance_valid(donor) or s.admit(a,empty,Vector3(-6,.25,0))!=0 or s.admit(donor,empty,Vector3(40,.125,0))!=1:
        return false
    l.stocks[0]=CURVE.volume_at(l.profiles[0],1.5)
    l.stocks[1]=CURVE.volume_at(l.profiles[1],1.25)
    l.input_ml=l.stocks[0]+l.stocks[1]
    # Accepted ordinary route only at the established adapter boundary;
    # endpoint in the rightmost owner, far from any changed seam.
    var dn:Dictionary=s.nodes[1]
    dn.base=false
    dn.control.model=donor
    dn.control.profile=l.profiles[1].duplicate(true)
    dn.control.status="READY"
    var path:=PackedVector3Array([Vector3(38,1.0,0),Vector3(30,.75,8),Vector3(8,.5,8),Vector3(7.25,.125,0)])
    var section:Dictionary={"anchor":path[0],"control_m":.1,"revision":0,"generation":1}
    dn.sections.append(section)
    dn.control.sections.append(section.duplicate(true))
    dn.routes.append(PackedVector3Array([Vector3(40,1.2,0),path[0]]))
    dn.control.routes.append(dn.routes[0])
    s.ports[Vector2i(1,0)]={"state":"SCOUT"}
    if not s.connect_receiver(Vector2i(1,0),0,path,true,{"scout_method":"FIXTURE_ACCEPTED"}):
        return false
    s._index_basin(1)
    if not l.step(1,0.0,PackedFloat64Array([12.5])) or l.packets.size()!=1 or not l.conserved():
        return false
    var cohort:Dictionary=l.packets[0].duplicate(true)
    var reads:=g.full_reads
    var points:=[Vector3(-6,.125,0),Vector3(-2,.125,0),Vector3(2,.125,0),Vector3(7.25,.125,0)]
    var total:int=l.stocks[0]
    g.walls=6
    if not _edit(s,g,1,AABB(Vector3(0,-1,-2),Vector3(4,5,4))) or not l.held_basins.is_empty() or l.groups()!=4:
        print("family initial split failed ",s.edit_receipts)
        return false
    var first:Array=[]
    for point in points:
        first.append(s.receiver_at(point))
    if first[0]!=first[1] or first[0]==first[2] or first[2]==first[3] or first[0]==first[3] or l.links[0].b!=first[3]:
        return false
    if not l.step(first[0],2.5,PackedFloat64Array([0.0])):
        return false
    # Also hold a currently arrived but unaccommodated ordinary cohort
    # on the same route; no additional hydraulic ticks until reunion.
    l.stocks[1]-=750
    l.links[0].waiting_ml=750
    l.links[0].sent_ml+=750
    total+=250
    var old:PackedInt64Array=l.stocks.duplicate()
    g.walls=7
    if not _edit(s,g,2,AABB(Vector3(-4.01,-1,-2),Vector3(.02,5,4))) or l.groups()!=5 or not l.held_basins.is_empty() or l.stocks[first[2]]!=old[first[2]] or l.stocks[first[3]]!=old[first[3]]:
        print("family nested division failed ",s.edit_receipts)
        return false
    var split:Array=[]
    for point in points:
        split.append(s.receiver_at(point))
    if split[0]==split[1] or not split.has(first[0]) or split[2]!=first[2] or split[3]!=first[3] or l.stocks[split[0]]+l.stocks[split[1]]!=old[first[0]]:
        return false
    var before_growth:PackedInt64Array=l.stocks.duplicate()
    var cap_before:int=l.profiles[split[0]].capacity_ml
    g.deep=true
    if not _edit(s,g,3,AABB(Vector3(-6.01,-4,-.01),Vector3(.02,5,.02))) or l.stocks!=before_growth or not l.held_basins.is_empty() or l.profiles[split[0]].origin.y>=-2 or int(l.profiles[split[0]].capacity_ml)<=cap_before or g.slab_reads<1:
        print("family lower extension failed ",s.edit_receipts)
        return false
    for id in split:
        if l.profiles[id].origin.y!=l.profiles[split[0]].origin.y:
            return false
    g.walls=3
    if not _edit(s,g,4,AABB(Vector3(3.99,-1,-2),Vector3(.02,5,4))) or l.groups()!=4 or not l.held_basins.is_empty():
        print("family partial union failed ",s.edit_receipts)
        return false
    var right:=s.receiver_at(points[3])
    if right!=s.receiver_at(points[2]) or right!=mini(split[2],split[3]) or l.links[0].b!=right or l.stocks[right]!=before_growth[split[2]]+before_growth[split[3]] or not l.retired_basins.has(maxi(split[2],split[3])) or l.stocks[split[0]]!=before_growth[split[0]] or l.stocks[split[1]]!=before_growth[split[1]]:
        return false
    g.walls=2
    if not _edit(s,g,5,AABB(Vector3(-4.01,-1,-2),Vector3(.02,5,4))) or l.groups()!=3 or not l.held_basins.is_empty() or s.receiver_at(points[0])!=s.receiver_at(points[1]) or s.receiver_at(points[3])!=right:
        print("family second partial union failed ",s.edit_receipts)
        return false
    g.walls=0
    if not _edit(s,g,6,AABB(Vector3(-.01,-1,-2),Vector3(.02,5,4))) or l.groups()!=2 or not l.held_basins.is_empty() or l.links[0].b!=0 or l.stocks[0]!=total or not l.conserved() or l.packets.size()!=1:
        print("family final reunion failed ",s.edit_receipts," stocks=",l.stocks," total=",total)
        return false
    for pos in points:
        if s.receiver_at(pos)!=0:
            return false
    for id in split:
        if id!=0 and (l.canonical_basin(id)!=0 or l.stocks[id]!=0 or l.room(id)!=0):
            return false
    var packet:Dictionary=l.packets[0]
    for key in ["edge","ml","due","travel_start","travel_ticks"]:
        if packet[key]!=cohort[key]:
            return false
    if packet.b!=0 or l.links[0].waiting_ml!=750 or l.links[0].receipt.route!=path or not s.draw() or s.prelaunches!=0 or g.full_reads!=reads:
        return false
    for i in 1500:
        if not l.step(0,0.0,PackedFloat64Array([0.0])):
            return false
    if l.stocks[0]!=total+2000 or l.links[0].delivered_ml!=2000 or l.transit_ml()!=0 or not l.conserved():
        print("family packet delivery failure ",l.stocks," received=",l.links[0].delivered_ml)
        return false
    print("HYD AUTO CAP FAMILY ","NATIVE" if use_native else "FOCAL"," PASS stock_ml=",total," nested_split=true lower_extension=true partial_rejoin=true independent_rejoins=true full_rejoin=true retired_aliases=true delivered_ml=2000 stable_due=true full_recaptures=0 no_scout=true conserved=true")
    s.close()
    return true

func _family_guards()->bool:
    var l:=NETWORK.new()
    var old:Dictionary=FamilyMock.new(1,1).storage_profile(1,1)
    l.add_basin(old,10000)
    l.add_basin(old,10000)
    l.held_basins[0]=true
    l.held_basins[1]=true
    var p:Array[Dictionary]=[FamilyMock.new(3,2).storage_profile(2,1)]
    var before:=l.stocks.duplicate()
    if not l.reconcile_cap_family(PackedInt32Array([0,1]),p,PackedInt64Array([19999]),[PackedInt32Array([0,1])],{},2).is_empty() or not l.reconcile_cap_family(PackedInt32Array([0,1]),p,PackedInt64Array([20000]),[PackedInt32Array([0,0])],{},2).is_empty() or l.stocks!=before or not l.retired_basins.is_empty() or not l.conserved():
        return false
    var retired:=l.add_basin(old,0)
    l.retired_basins[retired]=0
    if not l.reconcile_cap_family(PackedInt32Array([0,retired]),p,PackedInt64Array([10000]),[PackedInt32Array([0,1])],{},2).is_empty() or l.retired_basins.get(retired)!=0 or not l.conserved():
        return false
    print("HYD AUTO CAP FAMILY LEDGER GUARDS PASS duplicate_lineage=true stock_mismatch=true no_partial_commit=true")
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _family_guards() or not _family_case(terrain,false) or (ClassDB.class_exists("DomainSnapshotProbe") and not _family_case(terrain,true)):
        push_error("HYD AUTO CAP FAMILY FAIL")
        quit(1)
        return
    quit(0)
