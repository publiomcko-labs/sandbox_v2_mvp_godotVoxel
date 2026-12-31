extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
const NETWORK=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const CURVE=preload("res://scripts/hydraulics/hydraulic_backwater_control.gd")
const WALL=AABB(Vector3(-.1,-1,-1.1),Vector3(.2,5,2.2))
const MOUND=AABB(Vector3(-3.1,-.1,-.1),Vector3(.2,.2,.2))
class Geo extends RefCounted:
    var revision:=0
    var full_reads:=0
    var reads:=0
    func _generation_matches(g:int)->bool:
        return g==1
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
                    if absi(x)>=1 and absi(x)<=5 and absi(z)<=2:
                        h=0.0
                    if x==0 and absi(z)<=1:
                        h=3.0 if revision>=1 and y>=-1 and y<=4 else 1.0
                    if revision>=2 and x==-3 and z==0 and y==0:
                        h+=.25
                    if absi(x-40)<=3 and absi(z)<=3:
                        h=0.0
                    bytes.encode_s16(i,roundi((float(y)-h)*64.0))
                    i+=2
        return {"available":true,"origin":o,"size":s,"revision":revision,"generation":1,"bytes":bytes}

# Synthetic receipt boundary for stock Godot. The custom runner must
# additionally execute the native geometry, native models and native edit.
class Mock extends RefCounted:
    # 0 is unsplit, 1 left child, 2 right child, 3 unrelated.
    var id:int
    var rev:int
    var parts_ready:=false
    var part_stock:=0
    func _init(i:int,r:int=0)->void:
        id=i
        rev=r
    func water_contains(_r:int,_g:int,p:Vector3)->bool:
        if id==3:
            return p.x>30.0
        if id==0:
            return absf(p.x)<7
        return p.x<0 if id==1 else p.x>0 and p.x<7
    func water_overlaps(other:RefCounted)->bool:
        return rev!=other.rev or id==other.id or (id==0 and other.id!=3) or (other.id==0 and id!=3)
    func network_rebase_disjoint(_lo:Vector3i,_hi:Vector3i,r:int,_g:int)->bool:
        rev=r
        return true
    func network_edit_copy(r:int,_g:int)->RefCounted:
        return Mock.new(id,r) if r==rev else null
    func network_sync_water(r:int,_g:int)->bool:
        return rev==r and not parts_ready
    func storage_patch(_bytes:PackedByteArray,_o:Vector3i,_size:Vector3i,r:int,_g:int,_lo:Vector3i,_hi:Vector3i,stock:int,_resolve:bool,_cuts:bool=false,_banks:bool=false,_outlets:bool=false,network_partition:bool=false)->Dictionary:
        rev=r
        if id==0 and network_partition:
            parts_ready=true
            part_stock=stock
            return {"status":"PARTITIONED","reason":"CAP_DISCONNECTED_CHILDREN","pool_count":2}
        return {"status":"PATCHED","reason":"LOCAL_EQUIVALENT_BOUNDARY"}
    func network_storage_patch(bytes:PackedByteArray,o:Vector3i,size:Vector3i,r:int,g:int,lo:Vector3i,hi:Vector3i,stock:int)->Dictionary:
        return storage_patch(bytes,o,size,r,g,lo,hi,stock,true,false,false,false,true)
    func network_partition_models(r:int,_g:int)->Dictionary:
        if not parts_ready or r!=rev:
            return {}
        var left:=part_stock/2
        return {"status":"OBSERVED_CAP_CHILDREN","models":[Mock.new(1,r),Mock.new(2,r)],"stock_ml":PackedInt64Array([left,part_stock-left])}
    func storage_profile(r:int,_g:int)->Dictionary:
        var c:=PackedInt64Array()
        for i in 37:
            c.append(i*(2000 if id==0 else 1000))
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":r,"generation":1,"origin":Vector3i(-8,-2,-5) if id!=3 else Vector3i(34,-2,-5),"size":Vector3i(17,9,11) if id!=3 else Vector3i(13,9,11),"floor_ticks":0,"ceiling_ticks":36,"capacity_samples_ml":c,"capacity_ml":c[-1],"hydraulic_anchor":Vector3(-3,.125,.125) if id<=1 else Vector3(3,.125,.125) if id==2 else Vector3(40,.125,.125)}
    func storage_section(_r:int,_g:int,h:float)->Dictionary:
        var x:float=-3 if id<=1 else 3 if id==2 else 40
        return {"status":"OBSERVED_STORAGE_SECTION","vertices":PackedVector3Array([Vector3(x,h,0),Vector3(x+1,h,0),Vector3(x,h,1)])}

func _initialize()->void:
    call_deferred("_run")

func _native(g:Geo,other:bool)->RefCounted:
    var p:RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var o:=Vector3i(34,-2,-5) if other else Vector3i(-8,-2,-5)
    var size:=Vector3i(13,9,11) if other else Vector3i(17,9,11)
    var f:=g.capture_field(o,size)
    p.begin_implicit(f.bytes,o,size,0,1,Vector3(40,.125,.125) if other else Vector3(-3,.125,.125),36)
    for i in 5000:
        var w:Dictionary=p.step_implicit(0,1,512,2000)
        if w.get("status")=="READY":
            return p.implicit_editable_model(0,1)
        if w.get("status")!="PENDING":
            print("native initial build ",w)
            return null
    return null

func _edit(s:RefCounted,g:Geo,r:int,box:AABB)->bool:
    g.revision=r
    if not s.terrain_edit(box,r,r):
        return false
    for i in 100:
        if s.edit_work():
            return true
    return false

func _case(terrain:Node3D,use_native:bool)->bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var empty:Array[Dictionary]=[]
    var a:RefCounted=_native(g,false) if use_native else Mock.new(0)
    var other:RefCounted=_native(g,true) if use_native else Mock.new(3)
    if not is_instance_valid(a) or not is_instance_valid(other) or s.admit(a,empty,Vector3(-3,.125,.125))!=0 or s.admit(other,empty,Vector3(40,.125,.125))!=1:
        return false
    var l:RefCounted=s.ledger
    var stock:=CURVE.volume_at(l.profiles[0],25.0/16.0)
    l.stocks[0]=stock
    l.input_ml=stock
    var reads:=g.full_reads
    if not _edit(s,g,1,WALL) or not l.held_basins.is_empty() or s.nodes.size()!=3 or l.stocks[0]+l.stocks[2]!=stock or l.stocks[0]<=0 or l.stocks[2]<=0 or l.stocks[1]!=0 or s.nodes[1].model!=other or not l.conserved():
        print("partition fail ",s.edit_receipts)
        return false
    if s.receiver_at(Vector3(-3,.125,.125))!=0 or s.receiver_at(Vector3(3,.125,.125))!=2 or l.history[-1].kind!="EDIT_CAP_PARTITION" or l.history[-1].stock_ml!=stock or not s.draw():
        return false
    var split_stocks:PackedInt64Array=l.stocks.duplicate()
    # Real independent ledger dose into one child and unrelated account.
    if not l.step(2,1.0,PackedFloat64Array()) or l.stocks[2]!=split_stocks[2]+100 or l.stocks[0]!=split_stocks[0] or not l.step(1,1.0,PackedFloat64Array()) or l.stocks[1]!=100:
        return false
    if not s.step() or not s.draw():
        return false
    var independent_stocks:PackedInt64Array=l.stocks.duplicate()
    if not _edit(s,g,2,MOUND) or not l.held_basins.is_empty() or l.stocks!=independent_stocks or l.profiles[0].revision!=2 or l.profiles[2].revision!=2 or not s.draw():
        print("re-edit failed ",s.edit_receipts)
        return false
    if s.nodes[0].partition_family!=s.nodes[2].partition_family or s.nodes[1].model!=other or s.nodes.size()!=3 or l.links.size()!=0 or s.prelaunches!=0 or g.full_reads!=reads or not l.conserved():
        return false
    print("HYD AUTO CAP PARTITION ","NATIVE" if use_native else "FOCAL"," PASS stock_ml=",stock," split=",split_stocks," final=",l.stocks," independent_dose=true reedit=true stable_ids=true full_recaptures=0 no_scout=true conserved=true")
    s.close()
    return true

func _ledger_guards()->bool:
    var l:=NETWORK.new()
    var p:=Mock.new(0).storage_profile(0,1)
    l.add_basin(p,10000)
    l.add_basin(Mock.new(3).storage_profile(0,1))
    l.held_basins[0]=true
    var children:Array[Dictionary]=[Mock.new(1,1).storage_profile(1,1),Mock.new(2,1).storage_profile(1,1)]
    var orig:=l.stocks.duplicate()
    if not l.partition_leaf(0,children,PackedInt64Array([5000,4999]),1).is_empty() or l.stocks!=orig:
        return false
    l.add_link(0,1,0,1.0,1)
    if not l.partition_leaf(0,children,PackedInt64Array([5000,5000]),1).is_empty() or l.stocks!=orig or not l.conserved():
        return false
    print("HYD AUTO CAP PARTITION LEDGER GUARDS PASS conservation=true existing_link_rejected=true")
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    if not _ledger_guards() or not _case(terrain,false) or (ClassDB.class_exists("DomainSnapshotProbe") and not _case(terrain,true)):
        push_error("HYD AUTO CAP PARTITION FAIL")
        quit(1)
        return
    quit(0)
