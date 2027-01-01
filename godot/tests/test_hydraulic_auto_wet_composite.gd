extends "res://tests/test_hydraulic_auto_wet_family.gd"

# Exact affine staircase and enclosing-contour fixtures from the Core
# oracle. The terrain edit is the sole authority for sample changes.
class CompositeGeo extends Geo:
    var ring:=false
    var wall:=0.0
    var grow:=false
    var squeeze:=false
    func capture_field(o:Vector3i,s:Vector3i)->Dictionary:
        reads+=1
        if s.x>=15 and s.z>=15:
            full_reads+=1
        var bytes:=PackedByteArray()
        bytes.resize(s.x*s.y*s.z*2)
        var i:=0
        for z in range(o.z,o.z+s.z):
            for x in range(o.x,o.x+s.x):
                for y in range(o.y,o.y+s.y):
                    var radius:=maxi(absi(x),absi(z))
                    var h:=maxf(-.5,2.0*(radius-4)-.5)
                    var ridge:bool=radius==2 if ring else (z<=0 and x==0) or (z==0 and x>=0 and x<=2) or (z>=0 and x==2)
                    if ridge:
                        h=maxf(h,.5)
                    var deep:=0.0
                    if revision>=1:
                        if ring and radius<2 and y>=-9 and y<=2:
                            deep=8.0
                        elif not ring and x<0 and y>=-5 and y<=2:
                            deep=4.0*maxf(0.0,1.0-float(absi(x+2))/3.0)*maxf(0.0,1.0-float(absi(z))/4.0)
                    var change:=0.0
                    if y>=-4 and y<=2 and ((ring and x==2 and absi(z)<=1) or (not ring and x==0 and z>=-3 and z<=-2)):
                        change=wall
                    var extra:=1.25 if grow and x==-5 and z==-2 and y>=-4 and y<=2 else 0.0
                    var bump:=.125 if squeeze and revision>=1 and x==3 and z==-2 and y>=-4 and y<=2 else 0.0
                    bytes.encode_s16(i,roundi(64.0*(float(y)-h+deep-change+extra-bump)))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

# The mock checks the adapter and ledger only. The Windows fixture below
# uses actual DomainSnapshotProbe receipts for the identical geometry.
class CompositeMock extends FamilyMock:
    var ring:=false
    var grow:=false
    func factory(i:int,r:int)->FamilyMock:
        var m:=CompositeMock.new(i,r)
        m.ring=ring
        m.grow=grow
        m.wall=wall
        return m
    func count()->int:
        return 2
    func anchor()->Vector3:
        return Vector3(0 if ring else -2,-.25,0) if id<=1 else Vector3(3,-.25,0)
    func water_contains(_r:int,_g:int,p:Vector3)->bool:
        if p.x< -5.0:
            return grow and id==1 and p.x> -5.4 and absf(p.z+2.0)<.5
        if absf(p.x)>=5.0 or absf(p.z)>=5.0:
            return false
        var inside:bool=maxf(absf(p.x),absf(p.z))<2.0 if ring else p.x<(2.0 if p.z>=0.0 else 0.0)
        return id==0 or inside==(id==1)
    func storage_profile(r:int,_g:int)->Dictionary:
        var low:=-8 if id!=1 else -96 if ring else -64
        var c:=PackedInt64Array()
        for i in range(24-low+1):
            c.append(i*(2000 if id==0 else 1050 if id==1 and grow else 1000))
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":r,"generation":1,"origin":Vector3i(-7,-11 if ring else -7,-7),"size":Vector3i(15,16 if ring else 12,15),"floor_ticks":low,"ceiling_ticks":24,"capacity_samples_ml":c,"capacity_ml":c[-1],"partitioned_control":id!=0,"hydraulic_anchor":anchor()}
    func definitions()->Array:
        if ring:
            return [[Vector2(2,0),Vector2.RIGHT],[Vector2(-2,0),Vector2.LEFT],[Vector2(0,2),Vector2.DOWN],[Vector2(0,-2),Vector2.UP]]
        return [[Vector2(0,-2.5),Vector2.RIGHT],[Vector2(2,2.5),Vector2.RIGHT],[Vector2(1,0),Vector2.UP]]
    func wet_links()->Array:
        var result:Array=[]
        for j in definitions().size():
            var sill:=.25 if not ring and j==0 and wall<0.0 else .5
            result.append({"a":0,"b":1,"cut_a":j,"cut_b":j,"sill_m":sill,"closed":false})
        return result
    func network_cut_receipts(r:int,g:int)->Dictionary:
        var sections:Array=[]
        if id!=0:
            var defs:=definitions()
            for link in wet_links():
                var j:int=link.cut_a
                var sill:float=link.sill_m
                var width:=.5 if j==0 and wall>0.0 else 1.0
                var faces:=PackedFloat64Array([-width,sill,width,sill,width,1.5,sill,-width,sill,width,1.5,-width,1.5,sill])
                sections.append({"cut_id":j,"anchor_xz":defs[j][0],"forward":defs[j][1]*(1.0 if id==1 else -1.0),"left_m":1.0,"right_m":1.0,"bottom_m":sill,"area_m2":2.0*width*(1.5-sill),"faces":faces,"local_face":true})
        return {"status":"OBSERVED_NATIVE_CUTS","revision":r,"generation":g,"sections":sections}
    func network_wet_saddle_patch(models:Array,stocks:PackedInt64Array,_bytes:PackedByteArray,_o:Vector3i,_size:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i)->Dictionary:
        if models.size()!=2 or r!=rev+1:
            return {"status":"INCONCLUSIVE","reason":"COMPOSITE_GUARD"}
        var results:Array=[]
        for k in 2:
            var m:CompositeMock=factory(k+1,r)
            m.wall=.25 if ring else [2.0,-.25,0.0,0.0,0.0][r-2]
            m.grow=not ring and r==5
            results.append(m)
        return {"status":"WET_FAMILY_PATCHED","reason":"WET_FAMILY_APERTURES_PROVEN","models":results,"stock_ml":stocks,"wet_links":results[0].wet_links()}

func _native_composite(g:CompositeGeo)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(-7,-11 if g.ring else -7,-7)
    var size:=Vector3i(15,16 if g.ring else 12,15)
    var seed:=Vector3(0 if g.ring else -2,-.25,0)
    var f:=g.capture_field(o,size)
    p.begin_implicit(f.bytes,o,size,0,1,seed,24)
    for k in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            print("composite native initial failure ",w)
            return null
    return null

func _composite_case(terrain:Node3D,use_native:bool,ring:bool,squeeze:bool=false)->bool:
    var g:=CompositeGeo.new()
    g.ring=ring
    g.squeeze=squeeze
    var s:=SESSION.new(g,terrain,0,1)
    var l:RefCounted=s.ledger
    l.streaming_forward=true
    var model:RefCounted
    if use_native:
        model=_native_composite(g)
    else:
        model=CompositeMock.new(0)
        model.ring=ring
    var seed:=Vector3(0 if ring else -2,-.25,0)
    var empty:Array[Dictionary]=[]
    if not is_instance_valid(model) or s.admit(model,empty,seed)!=0:
        return false
    var stock:=CURVE.volume_at(l.profiles[0],.5625 if ring else .625)
    l.stocks[0]=stock
    l.input_ml=stock
    var reads:=g.full_reads
    var box:=AABB(Vector3(-2,-9,-2),Vector3(4,11,4)) if ring else AABB(Vector3(-5,-5,-4),Vector3(8 if squeeze else 4,7,8))
    if not _edit(s,g,1,box) or s.nodes.size()!=2 or l.links.size()!=(4 if ring else 3) or not l.held_basins.is_empty() or not l.conserved() or not s.draw():
        print("composite publication failure ring=",ring," ",s.edit_receipts)
        return false
    var ids:Array=[]
    var areas:Array[float]=[]
    var changed:=-1
    for j in l.links.size():
        var link:Dictionary=l.links[j]
        if not link.get("wet_graph_family",false) or not link.reciprocal or link.internal:
            return false
        ids.append([link.a,link.b,link.wet_cut_a,link.wet_cut_b])
        var section:Dictionary=link.receipt.section
        areas.append(float(link.receipt.shared_section.native_rating.area_m2))
        if absf(section.anchor.x-(2.0 if ring else 0.0))<.0001 and absf(section.forward.x)>0.99 and (ring or section.anchor.z<0.0):
            changed=j
    if changed<0 or s.receiver_at(seed)!=0 or s.receiver_at(Vector3(3,-.25,0))!=1:
        return false
    if ring:
        for at in [Vector3(-3,0,0),Vector3(3,0,0),Vector3(0,0,-3),Vector3(0,0,3)]:
            if s.receiver_at(at)!=1:
                return false
    if squeeze:
        var displaced:int=l.stocks[1]-CURVE.volume_at(l.profiles[1],.625)
        if displaced<=0 or absi(displaced-125000)>2 or l.level(1)<=.625:
            print("composite compression failure ml=",displaced)
            return false
        print("HYD AUTO WET COMPOSITE COMPRESSION NATIVE PASS stock_ml=",stock," displaced_ml=",displaced," conserved=true")
        s.close()
        return true
    var initial:PackedInt64Array=l.stocks.duplicate()
    for k in (1 if ring else 3):
        g.wall=.25 if ring else [2.0,-.25,0.0][k]
        var edit_box:=AABB(Vector3(2,-4,-1),Vector3(.01,6,2)) if ring else AABB(Vector3(0,-4,-3),Vector3(.01,6,1))
        if not _edit(s,g,k+2,edit_box) or l.stocks!=initial or not l.held_basins.is_empty() or not l.held_edges.is_empty() or not l.conserved() or not s.draw():
            print("composite joint reedit failure ring=",ring," ",s.edit_receipts)
            return false
        for j in l.links.size():
            var link:Dictionary=l.links[j]
            var area:float=link.receipt.shared_section.native_rating.area_m2
            if ids[j]!=[link.a,link.b,link.wet_cut_a,link.wet_cut_b] or (j!=changed and absf(area-areas[j])>0.0001):
                return false
            if j==changed and ((k==0 and area>=areas[j]) or (k==1 and area<=areas[j]) or (k==2 and absf(area-areas[j])>0.0001)):
                print("composite local segment mismatch ",area," baseline=",areas[j])
                return false
    if not ring:
        var point:=Vector3(-5.1,1.4,-2)
        if s.receiver_at(point)!=-1:
            return false
        var capacity:=int(l.profiles[0].capacity_ml)
        for k in 2:
            g.grow=k==0
            if not _edit(s,g,k+5,AABB(Vector3(-5,-4,-2),Vector3(.01,6,.01))) or l.stocks!=initial or not l.held_basins.is_empty() or not l.conserved() or s.receiver_at(point)!=(0 if k==0 else -1):
                print("composite growth failure ",s.edit_receipts)
                return false
            if (k==0 and l.profiles[0].capacity_ml<=capacity) or (k==1 and l.profiles[0].capacity_ml!=capacity):
                return false
    for k in 100:
        if not s.step():
            return false
    var moved:=0
    var flowing:=0
    for link in l.links:
        moved+=int(link.delivered_ml)
        flowing+=int(link.delivered_ml>0)
    if moved<=0 or (use_native and flowing<2) or l.stocks[0]!=initial[0]+moved or l.stocks[1]!=initial[1]-moved or not l.conserved():
        print("composite finite flow failure ring=",ring," moved=",moved," stocks=",l.stocks)
        return false
    var zero:=PackedFloat64Array()
    zero.resize(l.links.size())
    for id in 2:
        var target:=CURVE.volume_at(l.profiles[id],1.25)
        var extra:int=target-l.stocks[id]
        if extra<0 or not l.step(id,float(extra)/100.0+0.000001,zero):
            return false
    if not l.step(0,0.0,zero) or l.groups()!=1 or not l.conserved() or not _quiet_transport(l,2):
        return false
    for link in l.links:
        if not link.internal:
            return false
    var before:PackedInt64Array=l.stocks.duplicate()
    if not l.step(0,5.0,zero) or l.groups()!=2 or l.stocks[0]!=before[0]+500 or l.stocks[1]!=before[1] or not l.conserved() or g.full_reads!=reads or s.prelaunches!=0:
        return false
    for link in l.links:
        if link.internal:
            return false
    print("HYD AUTO WET COMPOSITE ","NATIVE" if use_native else "FOCAL"," PASS ring=",ring," links=",l.links.size()," stock_ml=",stock," selective_edit=true unique_ownership=true growth=",not ring," rated_flow=true quiet_merge=true atomic_release=true no_scout=true full_recaptures=0 conserved=true")
    s.close()
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    var ok:=true
    for ring in [false,true]:
        ok=ok and _composite_case(terrain,false,ring)
        if ClassDB.class_exists("DomainSnapshotProbe"):
            ok=ok and _composite_case(terrain,true,ring)
    if ClassDB.class_exists("DomainSnapshotProbe"):
        ok=ok and _composite_case(terrain,true,false,true)
    if not ok:
        push_error("HYD AUTO WET COMPOSITE FAIL")
        quit(1)
        return
    quit(0)
