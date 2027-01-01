extends "res://tests/test_hydraulic_auto_cap_partition.gd"
const INTERFACE=preload("res://scripts/hydraulics/hydraulic_auto_interface.gd")
const DEEPEN=AABB(Vector3(-3,-4,-2),Vector3(2,6,4))
const SEAM=AABB(Vector3(0,-4,-2),Vector3(0.01,6,4))
const DISJOINT=AABB(Vector3(31,0,31),Vector3.ONE)
class WetGeo extends Geo:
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
                    var h:=-.5+float(mini((x+2)*(x+2),(x-2)*(x-2))+z*z)/4.0
                    var deep:=4.0*maxf(0.0,1.0-float(absi(x+2))/2.0)*maxf(0.0,1.0-float(absi(z))/3.0) if revision>=1 and y>=-4 and y<=2 else 0.0
                    var barrier:float=wall if x==0 and absi(z)<=2 and y>=-4 and y<=2 else 0.0
                    bytes.encode_s16(i,roundi(64.0*(float(y)-h+deep-barrier)))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

class WetMock extends Mock:
    var bad:=false
    var sill:=.5
    var closed:=false
    func network_edit_copy(r:int,_g:int)->RefCounted:
        var next:=WetMock.new(id,r)
        next.bad=bad
        return next if r==rev else null
    func network_storage_patch(_bytes:PackedByteArray,_o:Vector3i,_size:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i,stock:int)->Dictionary:
        rev=r
        parts_ready=true
        part_stock=stock
        return {"status":"PARTITIONED","reason":"WET_SADDLE_CHILDREN","pool_count":2,"split_sill":.5}
    func network_partition_models(r:int,_g:int)->Dictionary:
        if not parts_ready or r!=rev:
            return {}
        var a:=WetMock.new(1,r)
        var b:=WetMock.new(2,r)
        b.bad=bad
        var ml:=int(part_stock/2.0)
        return {"status":"OBSERVED_WET_CHILDREN","models":[a,b],"stock_ml":PackedInt64Array([ml,part_stock-ml]),"sill_m":.5}
    func storage_profile(r:int,_g:int)->Dictionary:
        var low:=-32 if id==1 else -8
        var c:=PackedInt64Array()
        for i in range(24-low+1):
            c.append(i*(2000 if id==0 else 1000))
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":r,"generation":1,"origin":Vector3i(-8,-5,-8),"size":Vector3i(17,10,17),"floor_ticks":low,"ceiling_ticks":24,"capacity_samples_ml":c,"capacity_ml":c[-1],"partitioned_control":id!=0,"hydraulic_anchor":Vector3(-2,-.25,0) if id<=1 else Vector3(2,-.25,0)}
    func network_wet_saddle_patch(models:Array,stocks:PackedInt64Array,_bytes:PackedByteArray,_o:Vector3i,_size:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i)->Dictionary:
        if models[0]!=self or models[1].rev!=rev or r!=rev+1 or r>7:
            return {"status":"INCONCLUSIVE","reason":"WET_PAIR_GUARD"}
        var cut:float=[.75,1.5,.25,.5,.5][r-3]
        var a:=WetMock.new(1,r)
        var b:=WetMock.new(2,r)
        a.sill=cut
        b.sill=cut
        a.closed=r==4
        b.closed=r==4
        return {"status":"WET_PAIR_PATCHED","reason":"WET_SADDLE_CLOSED" if a.closed else "WET_SADDLE_OPEN","models":[a,b],"stock_ml":stocks,"split_sill":cut}
    func network_cut_receipts(r:int,g:int)->Dictionary:
        var d:=1.0 if id==1 else -1.0
        var faces:=PackedFloat64Array() if closed else PackedFloat64Array([-1,sill,1,sill,1,1.5,sill,-1,sill,1,1.5,-1,1.5,sill])
        if bad:
            faces=PackedFloat64Array([-.5,.5,.5,.5,.5,1.5,.5,-.5,.5,.5,1.5,-.5,1.5,.5])
        return {"status":"OBSERVED_NATIVE_CUTS","sections":[{"cut_id":0,"anchor_xz":Vector2.ZERO,"forward":Vector2(d,0),"bottom_m":sill,"local_face":true,"faces":faces,"area_m2":1.0 if bad else 2.0*(1.5-sill)}],"revision":r,"generation":g}

func _native_wet(g:WetGeo)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(-8,-5,-8)
    var size:=Vector3i(17,10,17)
    var f:=g.capture_field(o,size)
    p.begin_implicit(f.bytes,o,size,0,1,Vector3(-2,-.25,0),24)
    for i in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            print("native initial failure ",w)
            return null
    return null

func _wet_case(terrain:Node3D,use_native:bool,bad:bool=false)->bool:
    var g:=WetGeo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var model:RefCounted=_native_wet(g) if use_native else WetMock.new(0)
    if not is_instance_valid(model):
        return false
    if not use_native:
        model.bad=bad
    var empty:Array[Dictionary]=[]
    if s.admit(model,empty,Vector3(-2,-.25,0))!=0:
        return false
    var stock:=CURVE.volume_at(l.profiles[0],.625)
    l.stocks[0]=stock
    l.input_ml=stock
    var full:=g.full_reads
    if not _edit(s,g,1,DEEPEN):
        return false
    if bad:
        var ok:bool=l.stocks==PackedInt64Array([stock]) and l.links.is_empty() and l.basin_held(0) and s.nodes.size()==1 and l.conserved()
        if ok:
            print("HYD AUTO WET SADDLE APERTURE GUARD PASS no_partial_commit=true conserved=true")
        s.close()
        return ok
    if s.nodes.size()!=2 or l.links.size()!=1 or not l.links[0].get("wet_saddle",false) or not l.held_basins.is_empty() or l.stocks[0]+l.stocks[1]!=stock or l.groups()!=2 or l.level(0)>=.5 or l.level(1)<=.5 or not l.conserved() or not s.draw():
        print("wet child publication failure ",s.edit_receipts," stocks=",l.stocks)
        return false
    if s.receiver_at(Vector3(-2,-.25,0))!=0 or s.receiver_at(Vector3(2,-.25,0))!=1 or l.history[-1].kind!="EDIT_WET_PARTITION" or absf(l.links[0].sill-.5)>0.0001:
        return false
    var initial:PackedInt64Array=l.stocks.duplicate()
    var joint:Dictionary=l.links[0].receipt.shared_section
    if INTERFACE.local_rate(joint,.4,.3)!=0.0 or INTERFACE.local_rate(joint,l.level(0),l.level(1))>=0.0:
        return false
    # A forged request trying to pump from below the saddle is rejected.
    if not l.step(0,0.0,PackedFloat64Array([100000.0])) or l.stocks!=initial or l.links[0].sent_ml!=0:
        return false
    for i in 100:
        if not s.step():
            return false
    var delivered:int=l.links[0].delivered_ml
    if delivered<=0 or l.stocks[0]!=initial[0]+delivered or l.stocks[1]!=initial[1]-delivered or not l.packets.is_empty() or l.groups()!=2 or not l.conserved():
        print("overflow failure ",l.stocks," initial=",initial," sent=",delivered)
        return false
    # Disjoint edit retains current curves, interface and volume.
    var now:PackedInt64Array=l.stocks.duplicate()
    if not _edit(s,g,2,DISJOINT) or l.stocks!=now or l.edge_held(0) or l.links[0].receipt.shared_section.revision!=2:
        return false
    # One consolidated lifecycle: raise, seal, reopen lower, restore.
    # Stable leaf/edge identities, independent stocks, actual rated flow.
    for k in 4:
        g.wall=[.25,2.0,-.25,0.0][k]
        var expected:float=[.75,1.5,.25,.5][k]
        var closed:bool=k==1
        now=l.stocks.duplicate()
        var before_input:int=l.input_ml
        if not _edit(s,g,k+3,SEAM) or l.stocks!=now or l.input_ml!=before_input:
            return false
        if s.nodes.size()!=2 or l.links.size()!=1 or l.groups()!=2 or not l.held_basins.is_empty() or l.edge_held(0)!=closed or absf(float(l.links[0].sill)-expected)>0.0001 or not l.conserved() or not s.draw():
            print("wet lifecycle failure ",s.edit_receipts," wall=",g.wall," stocks=",l.stocks)
            return false
        if closed:
            if l.links[0].receipt.has("shared_section") or not s.step() or l.stocks!=now:
                return false
        elif not l.links[0].receipt.has("shared_section") or absf(float(l.links[0].receipt.shared_section.native_rating.floor_m)-expected)>0.0001:
            return false
    print("HYD AUTO WET SADDLE LIFECYCLE ","NATIVE" if use_native else "FOCAL"," PASS raise=true close=true reopen=true lower=true stable_ids=true stock_preserved=true full_recaptures=0")
    # Feed the deep child. Only native rated transfer wets the opposite
    # pocket; quiet equalization is allowed once both are above the sill.
    s.source_on=true
    s.source_lps=10000.0
    for i in 500:
        if not s.step():
            return false
        if l.level(0)>1.1 and l.level(1)>.85:
            break
    s.source_on=false
    for i in 2500:
        if not s.step():
            return false
        if l.groups()==1:
            break
    if l.groups()!=1 or minf(l.level(0),l.level(1))<=.5 or not l.conserved() or not s.draw() or l.transit_ml()!=0:
        print("equalization failure heads=",l.level(0),",",l.level(1)," amounts=",l.stocks," links=",l.links)
        return false
    # Renewed forcing must restore independent stocks BEFORE new dose;
    # otherwise a common-pool balance would bypass finite saddle rate.
    now=l.stocks.duplicate()
    if not l.step(0,1.0,PackedFloat64Array([0.0])) or l.groups()!=2 or l.stocks[0]!=now[0]+100 or l.stocks[1]!=now[1] or not l.conserved():
        print("forced quiet-pair release failure ",l.stocks," before=",now)
        return false
    for i in 2500:
        if not s.step():
            return false
        if l.groups()==1:
            break
    if l.groups()!=1:
        return false
    now=l.stocks.duplicate()
    var merged_input:int=l.input_ml
    # Even a quiet merged pair is isolated before joint proof. A valid
    # no-change receipt leaves both current stocks intact and can remerge.
    if not _edit(s,g,7,SEAM) or l.stocks!=now or l.groups()!=2 or not l.held_basins.is_empty() or l.edge_held(0) or not l.conserved():
        print("joint merged revision failure ",s.edit_receipts)
        return false
    for i in 2500:
        if not s.step():
            return false
        if l.groups()==1:
            break
    if l.groups()!=1:
        return false
    now=l.stocks.duplicate()
    # Unsupported joint topology edit must not leave a stale aperture
    # active even if it was previously in an internal common group.
    if not _edit(s,g,8,AABB(Vector3(-8,-5,-8),Vector3(16,9,16))) or not l.basin_held(0) or not l.basin_held(1) or not l.edge_held(0) or l.groups()!=2 or l.stocks!=now or l.input_ml!=merged_input or not s.step() or l.stocks!=now or not l.conserved() or g.full_reads!=full or s.prelaunches!=0:
        print("joint edit guard failure ",s.edit_receipts)
        return false
    print("HYD AUTO WET SADDLE ","NATIVE" if use_native else "FOCAL"," PASS stock_ml=",stock," split=",initial," sill_m=.5 first_spill_ml=",delivered," independent=true rated_overflow=true quiet_merge=true forced_release=true joint_edit_guard=true full_recaptures=0 no_scout=true conserved=true")
    s.close()
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _wet_case(terrain,false,true) or not _wet_case(terrain,false) or (ClassDB.class_exists("DomainSnapshotProbe") and not _wet_case(terrain,true)):
        push_error("HYD AUTO WET SADDLE FAIL")
        quit(1)
        return
    quit(0)
