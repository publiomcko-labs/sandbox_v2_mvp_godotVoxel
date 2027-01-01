extends "res://tests/test_hydraulic_auto_wet_saddle.gd"
const MOUTH_JOB=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")

# The same analytic SDF fixtures as the independent native Core oracles.
# The native runner executes real DomainSnapshotProbe and never mocks it.
class FamilyGeo extends Geo:
    var grid:=false
    var external:=false
    var wall:=0.0
    func capture_field(o:Vector3i,s:Vector3i)->Dictionary:
        reads+=1
        if s.x>=17:
            full_reads+=1
        var bytes:=PackedByteArray()
        bytes.resize(s.x*s.y*s.z*2)
        var i:=0
        for z in range(o.z,o.z+s.z):
            for x in range(o.x,o.x+s.x):
                for y in range(o.y,o.y+s.y):
                    var h:=0.0
                    var deep:=0.0
                    var barrier:=0.0
                    if absi(x-40)<=4 or absi(x+40)<=4:
                        h=0.0 if absi(z)<=3 else 5.0
                    elif external:
                        h=-.5+float(mini((x+2)*(x+2),(x-2)*(x-2))+z*z)/4.0
                        deep=4.0*maxf(0.0,1.0-float(absi(x+2))/2.0)*maxf(0.0,1.0-float(absi(z))/3.0) if revision>=1 and y>=-4 and y<=2 else 0.0
                        barrier=wall if x==0 and absi(z)<=2 and y>=-4 and y<=2 else 0.0
                    else:
                        var dx:int=mini(absi(x+2),absi(x-2)) if grid else mini(mini(absi(x+4),absi(x)),absi(x-4))
                        var dz:int=mini(absi(z+2),absi(z-2)) if grid else absi(z)
                        h=-.5+float(dx*dx+dz*dz)/4.0
                        deep=8.0*maxf(0.0,1.0-float(dx)/2.0)*maxf(0.0,1.0-float(dz)/2.0) if revision>=1 and y>=-4 and y<=2 else 0.0
                        barrier=wall if y>=-4 and y<=2 and x==(0 if grid else -2) and absi(z+(2 if grid else 0))<=2 and (not grid or z<0) else 0.0
                    bytes.encode_s16(i,roundi(64.0*(float(y)-h+deep-barrier)))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

class CompressionGeo extends WetGeo:
    func capture_field(o:Vector3i,s:Vector3i)->Dictionary:
        var f:=super.capture_field(o,s)
        if revision>=1 and 2>=o.x and 2<o.x+s.x and 0>=o.z and 0<o.z+s.z:
            var bytes:PackedByteArray=f.bytes
            for y in range(maxi(o.y,-4),mini(o.y+s.y,3)):
                var at:=2*((-o.z*s.x+2-o.x)*s.y+y-o.y)
                bytes.encode_s16(at,bytes.decode_s16(at)-8)
            f.bytes=bytes
        return f

class FamilyMock extends Mock:
    var grid:=false
    var external:=false
    var bad:=false
    var wall:=0.0
    func factory(i:int,r:int)->FamilyMock:
        var m:=FamilyMock.new(i,r)
        m.grid=grid
        m.external=external
        m.bad=bad
        m.wall=wall
        return m
    func count()->int:
        return 2 if external else 4 if grid else 3
    func network_edit_copy(r:int,_g:int)->RefCounted:
        return factory(id,r) if r==rev else null
    func network_storage_patch(_bytes:PackedByteArray,_o:Vector3i,_size:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i,stock:int)->Dictionary:
        rev=r
        parts_ready=true
        part_stock=stock
        return {"status":"PARTITIONED","reason":"WET_SADDLE_CHILDREN","pool_count":count(),"split_sill":.5}
    func anchor()->Vector3:
        if id>=10:
            return Vector3(-40 if id==10 else 40,.125,0)
        if external:
            return Vector3(-2 if id<=1 else 2,-.25,0)
        if grid:
            return Vector3(-2 if id<=1 or id==3 else 2,-.25,-2 if id<=2 else 2)
        return Vector3(-4 if id<=1 else 0 if id==2 else 4,-.25,0)
    func water_contains(_r:int,_g:int,p:Vector3)->bool:
        if id>=10:
            return absf(p.x-anchor().x)<4.0
        if absf(p.x)>=7.0 or absf(p.z)>=7.0:
            return false
        if id==0:
            return true
        if external:
            return (p.x<0.0)==(id==1)
        if grid:
            return (p.x<0.0)==(id==1 or id==3) and (p.z<0.0)==(id<=2)
        return id==(1 if p.x< -2.0 else 2 if p.x<2.0 else 3)
    func water_overlaps(other:RefCounted)->bool:
        return rev!=other.rev or id==other.id or (id==0 and other.id<10) or (other.id==0 and id<10)
    func storage_profile(r:int,_g:int)->Dictionary:
        var low:=-8 if id==0 else -64 if id<10 else 0
        var c:=PackedInt64Array()
        for i in range(24-low+1):
            c.append(i*(2000 if id==0 else 1000))
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":r,"generation":1,"origin":Vector3i(-9,-5,-9) if id<10 else Vector3i(int(anchor().x)-6,-2,-5),"size":Vector3i(19,10,19) if id<10 else Vector3i(13,9,11),"floor_ticks":low,"ceiling_ticks":24,"capacity_samples_ml":c,"capacity_ml":c[-1],"partitioned_control":id<10 and (id!=0 or external),"hydraulic_anchor":anchor()}
    func wet_links()->Array:
        var defs:Array
        if external:
            defs=[[0,1,1,1]]
        elif grid:
            defs=[[0,1,0,0],[0,2,1,0],[1,3,1,0],[2,3,1,1]]
        else:
            defs=[[0,1,0,0],[1,2,1,0]]
        var ls:Array=[]
        for k in defs.size():
            var d:Array=defs[k]
            var closed:bool=k==0 and wall==2.0
            ls.append({"a":d[0],"b":d[1],"cut_a":d[2],"cut_b":d[3],"sill_m":1.5 if closed else .5+wall if k==0 else .5,"closed":closed})
        return ls
    func network_partition_models(r:int,_g:int)->Dictionary:
        var models:Array=[]
        var stocks:=PackedInt64Array()
        var used:=0
        for k in count():
            models.append(factory(k+1,r))
            var amount:=part_stock-used if k==count()-1 else int(float(part_stock)/count())
            stocks.append(amount)
            used+=amount
        return {"status":"OBSERVED_WET_CHILDREN","models":models,"stock_ml":stocks,"sill_m":.5,"wet_links":wet_links()}
    func network_wet_saddle_patch(models:Array,stocks:PackedInt64Array,_bytes:PackedByteArray,_o:Vector3i,_size:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i)->Dictionary:
        if models.size()!=count() or r!=rev+1:
            return {"status":"INCONCLUSIVE","reason":"WET_FAMILY_GUARD"}
        var results:Array=[]
        for k in count():
            var m:=factory(k+1,r)
            m.wall=[.25,2.0,-.25][r-2] if external else [2.0,-.25,0.0][(r-2)%3]
            results.append(m)
        return {"status":"WET_FAMILY_PATCHED","reason":"WET_FAMILY_APERTURES_PROVEN","models":results,"stock_ml":stocks,"wet_links":results[0].wet_links()}
    func network_cut_receipts(r:int,g:int)->Dictionary:
        var sections:Array=[]
        if external and (id==0 or id==2):
            sections.append({"cut_id":0,"anchor_xz":Vector2(4,0),"forward":Vector2.RIGHT,"left_m":3.0,"right_m":3.0,"bottom_m":.5,"area_m2":2.0,"faces":PackedFloat64Array([-1,.5,1,.5,1,1.5,.5,-1,.5,1,1.5,-1,1.5,.5]),"local_face":false})
        if id>0 and id<10:
            for link in wet_links():
                var k:=id-1
                if link.a!=k and link.b!=k:
                    continue
                var a:=factory(int(link.a)+1,r).anchor()
                var b:=factory(int(link.b)+1,r).anchor()
                var mid:Vector3=(a+b)*.5
                var forward:=Vector2(b.x-a.x,b.z-a.z).normalized()*(1.0 if link.a==k else -1.0)
                var sill:float=link.sill_m
                var faces:=PackedFloat64Array() if link.closed else PackedFloat64Array([-1,sill,1,sill,1,1.5,sill,-1,sill,1,1.5,-1,1.5,sill])
                var area:=2.0*(1.5-sill)
                if bad and k==int(link.b) and int(link.a)==0:
                    area*=.5
                sections.append({"cut_id":link.cut_a if link.a==k else link.cut_b,"anchor_xz":Vector2(mid.x,mid.z),"forward":forward,"left_m":3.0,"right_m":3.0,"bottom_m":sill,"area_m2":area,"faces":faces,"local_face":true})
        return {"status":"OBSERVED_NATIVE_CUTS","revision":r,"generation":g,"sections":sections}

func _native_family(g:FamilyGeo,kind:int=0)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(-8,-5,-8) if g.external else Vector3i(-9,-5,-9)
    var size:=Vector3i(17,10,17) if g.external else Vector3i(19,10,19)
    var seed:=Vector3(-2,-.25,0) if g.external else Vector3(-2,-.25,-2) if g.grid else Vector3(-4,-.25,0)
    if kind!=0:
        o=Vector3i(-46,-2,-5) if kind==1 else Vector3i(34,-2,-5)
        size=Vector3i(13,8,11)
        seed=Vector3(-40,.125,0) if kind==1 else Vector3(40,.125,0)
    var f:=g.capture_field(o,size)
    if g.external and kind==0:
        p.begin_implicit_sections(f.bytes,o,size,0,1,seed,24,PackedFloat64Array([4,0,1,0,3,3,.5]))
    else:
        p.begin_implicit(f.bytes,o,size,0,1,seed,24)
    for i in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_network_model(0,1) if g.external and kind==0 else p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            print("native family initial failure ",w)
            return null
    return null

# Isolate two ordinary transport loads on an already merged graph.
# Use existing ledger accounts and preaccepted packet identity; no new
# model/Scout is required for this ledger-only causal check.
func _quiet_transport(l:RefCounted,count:int)->bool:
    for incoming in [true,false]:
        var n:=NETWORK.new()
        n.streaming_forward=true
        n.profiles=l.profiles.duplicate(true)
        n.stocks=l.stocks.duplicate()
        n.links=l.links.duplicate(true)
        n.flow_cache=l.flow_cache.duplicate()
        n.input_ml=l.input_ml
        n.tick=l.tick
        var peer:=n.add_basin(n.profiles[0])
        var setup_rates:=PackedFloat64Array()
        setup_rates.resize(n.links.size())
        if peer<0 or (incoming and not n.step(peer,20.0,setup_rates)):
            return false
        var leaf:=count-1
        var j:=n.add_link(peer if incoming else leaf,leaf if incoming else peer,0,0.0,2)
        if j<0 or n.groups()!=2:
            return false
        var rates:=PackedFloat64Array()
        rates.resize(n.links.size())
        if incoming:
            n.stocks[peer]-=1000
            n.links[j].sent_ml=1000
            n.packets.append({"edge":j,"b":leaf,"ml":1000,"due":n.tick+1,"travel_start":n.tick,"travel_ticks":1,"start_fraction":0.0})
        else:
            rates[j]=10.0
        var before:=n.stocks.duplicate()
        if not n.step(0,0.0,rates) or n.groups()!=count+1 or not n.conserved():
            return false
        for id in count:
            if n.stocks[id]!=before[id]+((1000 if incoming else -1000) if id==leaf else 0):
                return false
        if (incoming and (n.links[j].delivered_ml!=1000 or n.transit_ml()!=0)) or (not incoming and (n.links[j].sent_ml!=1000 or n.transit_ml()!=1000)):
            return false
    return true

func _family_case(terrain:Node3D,use_native:bool,grid:bool,bad:bool=false)->bool:
    var g:=FamilyGeo.new()
    g.grid=grid
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var model:RefCounted
    if use_native:
        model=_native_family(g)
    else:
        model=FamilyMock.new(0)
        model.grid=grid
        model.bad=bad
    var empty:Array[Dictionary]=[]
    var seed:=Vector3(-2,-.25,-2) if grid else Vector3(-4,-.25,0)
    if not is_instance_valid(model) or s.admit(model,empty,seed)!=0:
        return false
    var stock:=CURVE.volume_at(l.profiles[0],.625)
    l.stocks[0]=stock
    l.input_ml=stock
    var reads:=g.full_reads
    var initial:=AABB(Vector3(-3,-4,-3),Vector3(6,6,6)) if grid else AABB(Vector3(-5,-4,-1),Vector3(10,6,2))
    if not _edit(s,g,1,initial):
        return false
    if bad:
        var ok:bool=l.basin_held(0) and l.stocks[0]==stock and l.links.is_empty() and s.nodes.size()==1 and l.conserved()
        if ok:
            print("HYD AUTO WET FAMILY GUARD PASS no_partial_commit=true")
        s.close()
        return ok
    var count:=4 if grid else 3
    var seams:=4 if grid else 2
    if s.nodes.size()!=count or l.links.size()!=seams or l.groups()!=count or not l.held_basins.is_empty() or not l.conserved() or not s.draw():
        print("family publication failure ",s.edit_receipts)
        return false
    var ids:Array=[]
    for link in l.links:
        ids.append([link.a,link.b,link.wet_cut_a,link.wet_cut_b])
    var saved:PackedInt64Array=l.stocks.duplicate()
    for k in 3:
        g.wall=[2.0,-.25,0.0][k]
        var box:=AABB(Vector3(0 if grid else -2,-4,-4 if grid else -2),Vector3(.01,6,4))
        if not _edit(s,g,k+2,box):
            return false
        if not l.held_basins.is_empty() or l.stocks!=saved or l.groups()!=count or l.links.size()!=seams or not l.conserved() or not s.draw():
            print("family edit failure ",s.edit_receipts)
            return false
        var closed:=0
        var lower:=0
        for j in seams:
            var link:Dictionary=l.links[j]
            if ids[j]!=[link.a,link.b,link.wet_cut_a,link.wet_cut_b]:
                return false
            closed+=int(l.edge_held(j))
            lower+=int(not l.edge_held(j) and float(link.sill)<.4999)
        if closed!=(1 if k==0 else 0) or lower!=(1 if k==1 else 0) or not s.step() or l.stocks!=saved:
            print("selective seam failure ",l.links)
            return false
    # Force one donor above a finite sill. The other links remain rated
    # independently and no multi-node instantaneous merge is authorized.
    var donor:=int(l.links[0].a)
    var added:int=CURVE.volume_at(l.profiles[donor],1.1)-l.stocks[donor]
    l.stocks[donor]+=added
    l.input_ml+=added
    for k in 100:
        if not s.step():
            return false
    if l.links[0].delivered_ml<=0 or l.groups()!=count or not l.conserved() or g.full_reads!=reads or s.prelaunches!=0:
        return false
    print("HYD AUTO WET FAMILY ","NATIVE" if use_native else "FOCAL"," PASS grid=",grid," children=",count," saddles=",seams," stock_ml=",stock," selective_close_reopen=true stable_ids=true rated_flow=true no_scout=true full_recaptures=0 conserved=true")
    # Establish a quiet, witnessed common head using only accepted
    # external doses. No stock is assigned by a merge until the whole
    # component's native aperture envelope is verified.
    var zero:=PackedFloat64Array()
    zero.resize(seams)
    for id in count:
        var target:=CURVE.volume_at(l.profiles[id],1.1)
        var extra:int=target-l.stocks[id]
        if extra<0 or not l.step(id,float(extra)/100.0+0.000001,zero) or l.stocks[id]!=target:
            return false
    if not l.step(0,0.0,zero) or l.groups()!=1 or not l.conserved():
        print("quiet common head failed ",l.stocks," links=",l.links)
        return false
    for link in l.links:
        if not link.internal:
            return false
    if not _quiet_transport(l,count):
        print("quiet ordinary transport forcing failure")
        return false
    var before_force:PackedInt64Array=l.stocks.duplicate()
    # A fresh local dose must release ALL internal edges, even a cycle,
    # before the dose. The other leaf accounts must not move.
    if not l.step(count-1,5.0,zero) or l.groups()!=count:
        return false
    for id in count:
        if l.stocks[id]!=before_force[id]+(500 if id==count-1 else 0):
            return false
    for link in l.links:
        if link.internal:
            return false
    for id in count:
        var target:=CURVE.volume_at(l.profiles[id],1.25)
        var extra:int=target-l.stocks[id]
        if extra<0 or not l.step(id,float(extra)/100.0+0.000001,zero):
            return false
    if not l.step(0,0.0,zero) or l.groups()!=1 or not l.conserved():
        return false
    var before_edit:PackedInt64Array=l.stocks.duplicate()
    var close_box:=AABB(Vector3(0 if grid else -2,-4,-4 if grid else -2),Vector3(.01,6,4))
    g.wall=2.0
    if not _edit(s,g,5,close_box) or l.groups()!=count or l.stocks!=before_edit or not l.held_basins.is_empty() or not l.conserved():
        print("merged edit failed ",s.edit_receipts," stocks=",l.stocks)
        return false
    var closed_edge:=-1
    for j in seams:
        var link:Dictionary=l.links[j]
        if link.internal or ids[j]!=[link.a,link.b,link.wet_cut_a,link.wet_cut_b]:
            return false
        if l.edge_held(j):
            if closed_edge>=0:
                return false
            closed_edge=j
    if closed_edge<0:
        return false
    # Restore equal sub-cap heads after changing the storage curves.
    # A chain has two quiet components; a square retains the alternate
    # physical connection but the sealed seam must stay non-internal.
    for id in count:
        var target:=CURVE.volume_at(l.profiles[id],1.45)
        var extra:int=target-l.stocks[id]
        if extra<0 or not l.step(id,float(extra)/100.0+0.000001,zero):
            return false
    if not l.step(0,0.0,zero) or l.groups()!=(1 if grid else 2) or l.links[closed_edge].internal or not l.conserved():
        print("closed quiet components failed grid=",grid," stocks=",l.stocks)
        return false
    # Reopening restores the proof, not a stale merge. Revisions release
    # all members while preserving exact per-leaf stock and IDs.
    var before_reopen:PackedInt64Array=l.stocks.duplicate()
    g.wall=-.25
    if not _edit(s,g,6,close_box) or l.groups()!=count or l.stocks!=before_reopen or not l.held_basins.is_empty() or not l.held_edges.is_empty() or not l.conserved() or g.full_reads!=reads or s.prelaunches!=0:
        return false
    for id in count:
        var target:=CURVE.volume_at(l.profiles[id],1.48)
        var extra:int=target-l.stocks[id]
        if extra<0 or not l.step(id,float(extra)/100.0+0.000001,zero):
            return false
    if not l.step(0,0.0,zero) or l.groups()!=1 or not l.conserved():
        return false
    for j in seams:
        var link:Dictionary=l.links[j]
        if not link.internal or ids[j]!=[link.a,link.b,link.wet_cut_a,link.wet_cut_b]:
            return false
    print("HYD AUTO WET FAMILY QUIET ","NATIVE" if use_native else "FOCAL"," PASS grid=",grid," whole_merge=true forcing_release=true transport_release=true edited_split=true closed_components=true reopen=true remerged=true stable_ids=true conserved=true")
    s.close()
    return true

# Active incoming and outgoing routes injected only at the already
# accepted-route boundary. The native fixture certifies the true old
# outlet cut, its new owner, endpoint ownership, and transport lineage.
func _external_case(terrain:Node3D,use_native:bool)->bool:
    var g:=FamilyGeo.new()
    g.external=true
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var parent:RefCounted
    var donor:RefCounted
    var sink:RefCounted
    if use_native:
        parent=_native_family(g)
        donor=_native_family(g,1)
        sink=_native_family(g,2)
    else:
        parent=FamilyMock.new(0)
        parent.external=true
        donor=FamilyMock.new(10)
        sink=FamilyMock.new(11)
    var empty:Array[Dictionary]=[]
    if not is_instance_valid(parent) or not is_instance_valid(donor) or not is_instance_valid(sink) or s.admit(parent,empty,Vector3(-2,-.25,0))!=0 or s.admit(donor,empty,Vector3(-40,.125,0))!=1 or s.admit(sink,empty,Vector3(40,.125,0))!=2:
        return false
    l.stocks[0]=CURVE.volume_at(l.profiles[0],.625)
    l.stocks[1]=CURVE.volume_at(l.profiles[1],1.1)
    l.input_ml=l.stocks[0]+l.stocks[1]
    var n:Dictionary=s.nodes[0]
    n.base=false
    n.control.model=parent
    n.control.profile=l.profiles[0].duplicate(true)
    n.control.status="READY"
    var cuts:Dictionary=parent.network_cut_receipts(0,1)
    if cuts.get("sections",[]).size()!=1:
        return false
    var cut:Dictionary=cuts.sections[0]
    var rating:=RATING.prepare(cut.faces,float(cut.area_m2))
    var launch:=Vector3(4,.5,0)
    if rating.is_empty() or not RATING.supports(cut.faces,0.0,launch.y,1.5):
        return false
    var section:Dictionary={"anchor":launch,"forward":Vector2.RIGHT,"normal":Vector2.DOWN,"native_faces":cut.faces,"native_rating":rating,"sill_m":.5,"control_m":.5,"level_m":1.5,"revision":0,"generation":1}
    var mouth:Dictionary={"position":launch,"approach":Vector3(3.5,.5,0),"downstream":Vector3(4.5,.5,0),"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"revision":0,"generation":1}
    var job:=MOUTH_JOB.new()
    if not job.open_anchor(g,mouth,0,1,false):
        return false
    var local:=PackedVector3Array([mouth.approach,launch,mouth.downstream])
    n.sections.append(section)
    n.control.sections.append(section.duplicate(true))
    n.mouths.append(mouth)
    n.control._mouths.append(mouth.duplicate(true))
    n.routes.append(local)
    n.control.routes.append(local)
    n.control.jobs.append(job)
    s.ports[Vector2i(0,0)]={"state":"SCOUT"}
    if not s.connect_receiver(Vector2i(0,0),2,PackedVector3Array([launch,Vector3(40,.125,0)]),true,{"scout_method":"FIXTURE_ACCEPTED"}):
        return false
    s._index_basin(0)
    var d:Dictionary=s.nodes[1]
    d.base=false
    d.control.model=donor
    d.control.profile=l.profiles[1].duplicate(true)
    d.control.status="READY"
    var incoming_path:=PackedVector3Array([Vector3(-38,.5,0),Vector3(-38,.5,12),Vector3(3.25,.5,12),Vector3(3.25,.5,0)])
    var donor_section:Dictionary={"anchor":incoming_path[0],"control_m":.1,"revision":0,"generation":1}
    d.sections.append(donor_section)
    d.control.sections.append(donor_section.duplicate(true))
    d.routes.append(PackedVector3Array([Vector3(-40,.5,0),incoming_path[0]]))
    d.control.routes.append(d.routes[0])
    s.ports[Vector2i(1,0)]={"state":"SCOUT"}
    if not s.connect_receiver(Vector2i(1,0),0,incoming_path,true,{"scout_method":"FIXTURE_ACCEPTED"}):
        return false
    s._index_basin(1)
    if not l.step(0,0.0,PackedFloat64Array([10.0,20.0])) or l.packets.size()!=2:
        return false
    # Include already-arrived waiting water, debited from its real donors.
    l.stocks[0]-=650
    l.links[0].sent_ml+=650
    l.links[0].waiting_ml=650
    l.stocks[1]-=350
    l.links[1].sent_ml+=350
    l.links[1].waiting_ml=350
    var before:PackedInt64Array=l.stocks.duplicate()
    var packets:Array=l.packets.duplicate(true)
    var transit:int=l.transit_ml()
    var reads:=g.full_reads
    if not l.conserved() or not _edit(s,g,1,DEEPEN):
        return false
    if s.nodes.size()!=4 or l.links.size()!=3 or not l.held_basins.is_empty() or l.links[0].a!=3 or l.links[1].b!=3 or l.stocks[0]+l.stocks[3]!=before[0] or l.stocks[1]!=before[1] or l.transit_ml()!=transit or not l.conserved():
        print("wet external split failure ",s.edit_receipts)
        return false
    if l.links[0].source_port_identity!=Vector2i(0,0) or not s.ports.has(Vector2i(3,0)) or s.ports[Vector2i(3,0)].edge!=0 or l.history[-1].incoming_attribution.size()!=1 or l.history[-1].outgoing_attribution.size()!=1:
        return false
    for i in packets.size():
        var old:Dictionary=packets[i]
        var now:Dictionary=l.packets[i]
        for field in ["edge","ml","due","travel_start","travel_ticks"]:
            if now[field]!=old[field]:
                return false
        if now.b!=(3 if old.edge==1 else old.b):
            return false
    var split:PackedInt64Array=l.stocks.duplicate()
    var in_flight:Array=l.packets.duplicate(true)
    for k in 3:
        g.wall=[.25,2.0,-.25][k]
        var sill:float=[.75,1.5,.25][k]
        if not _edit(s,g,k+2,SEAM) or not l.held_basins.is_empty() or l.stocks!=split or l.packets!=in_flight or l.transit_ml()!=transit or l.links[0].a!=3 or l.links[1].b!=3 or l.edge_held(0) or l.edge_held(1) or l.edge_held(2)!=(k==1) or absf(float(l.links[2].sill)-sill)>0.0001 or not l.conserved():
            print("wet external reedit failure ",s.edit_receipts," held=",l.held_edges)
            return false
    for i in 1500:
        if not l.step(0,0.0,PackedFloat64Array([0.0,0.0,0.0])):
            return false
    if l.links[0].delivered_ml!=1650 or l.links[1].delivered_ml!=2350 or l.transit_ml()!=0 or l.stocks[3]!=split[3]+2350 or l.stocks[2]!=1650 or l.stocks[0]!=split[0] or not l.conserved() or g.full_reads!=reads or s.prelaunches!=0:
        return false
    print("HYD AUTO WET FAMILY EXTERNAL ","NATIVE" if use_native else "FOCAL"," PASS incoming_ml=2350 outgoing_ml=1650 stable_endpoint=true stable_launch=true stable_due=true joint_reedit=true close_reopen=true no_scout=true full_recaptures=0 conserved=true")
    s.close()
    return true

# Real native geometry only: exact old-water allocation versus the
# smaller new pore volume, including finite overflow of displaced stock.
func _compression_case(terrain:Node3D)->bool:
    var g:=CompressionGeo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var model:=_native_wet(g)
    var empty:Array[Dictionary]=[]
    if not is_instance_valid(model) or s.admit(model,empty,Vector3(-2,-.25,0))!=0:
        return false
    var stock:=CURVE.volume_at(l.profiles[0],.625)
    l.stocks[0]=stock
    l.input_ml=stock
    var reads:=g.full_reads
    if not _edit(s,g,1,AABB(Vector3(-3,-4,-2),Vector3(6,6,4))) or s.nodes.size()!=2 or l.links.size()!=1 or not l.held_basins.is_empty() or not l.conserved():
        print("compression publication failure ",s.edit_receipts)
        return false
    var right:=s.receiver_at(Vector3(2,-.25,0))
    if right<0 or right>1 or absi(l.stocks[0]-l.stocks[1])>1 or l.stocks[0]+l.stocks[1]!=stock:
        return false
    var displaced:int=l.stocks[right]-CURVE.volume_at(l.profiles[right],.625)
    if displaced<=0 or l.level(right)<=.625 or l.level(1-right)>=.5 or not s.draw():
        return false
    var before:PackedInt64Array=l.stocks.duplicate()
    for k in 100:
        if not s.step():
            return false
    var delivered:int=l.links[0].delivered_ml
    if delivered<=0 or l.stocks[right]!=before[right]-delivered or l.stocks[1-right]!=before[1-right]+delivered or not l.conserved() or g.full_reads!=reads or s.prelaunches!=0:
        return false
    print("HYD AUTO WET INTERIOR DISPLACEMENT NATIVE PASS stock_ml=",stock," displaced_ml=",displaced," delivered_ml=",delivered," old_ownership=true rated_flow=true no_scout=true full_recaptures=0 conserved=true")
    s.close()
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    var ok:=_family_case(terrain,false,false,true)
    for grid in [false,true]:
        ok=ok and _family_case(terrain,false,grid)
        if ClassDB.class_exists("DomainSnapshotProbe"):
            ok=ok and _family_case(terrain,true,grid)
    ok=ok and _external_case(terrain,false)
    if ClassDB.class_exists("DomainSnapshotProbe"):
        ok=ok and _external_case(terrain,true)
        ok=ok and _compression_case(terrain)
    if not ok:
        push_error("HYD AUTO WET FAMILY FAIL")
        quit(1)
        return
    quit(0)
