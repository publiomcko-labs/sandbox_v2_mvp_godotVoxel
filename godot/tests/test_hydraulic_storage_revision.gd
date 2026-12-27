extends SceneTree
const CONTROL:=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const ORIGIN:=Vector3i(-16,-4,-16)
const SIZE:=Vector3i(33,9,33)
const LO:=Vector3i(3,-2,-1)
const HI:=Vector3i(5,1,1)
const PATCH_ORIGIN:=Vector3i(2,-3,-2)
const PATCH_SIZE:=Vector3i(5,6,5)
const SEED:=Vector3(0,-1.875,0)
func _initialize() -> void:
    call_deferred("_run")
func check(condition: bool,reason: String) -> bool:
    if not condition:
        print("HYD STORAGE FOCAL FAIL ",reason)
        quit(1)
    return condition
func profile(revision: int,area_m2: float) -> Dictionary:
    var samples:=PackedInt64Array()
    for t in range(33):
        samples.append(roundi(float(t)/16.0*area_m2*1000000.0))
    return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":revision,"generation":3,"floor_ticks":0,"ceiling_ticks":32,"capacity_samples_ml":samples,"capacity_ml":samples[-1],"origin":Vector3i(0,-1,0),"size":Vector3i(3,5,3)}
func section() -> Dictionary:
    return {"status":"OBSERVED_ADAPTIVE_SECTION","level_m":2.0,"left":PackedFloat64Array([1.0,1.5,2.5]),"right":PackedFloat64Array([1.0,1.5,2.5]),"step_m":0.5}
func equilibrate(c: RefCounted,source: float,cut: Dictionary) -> bool:
    for i in range(50000):
        var q: Dictionary=CONTROL.rate(cut,c.level())
        if q.status!="OBSERVED_LOCAL_ESTIMATE" or not c.step(source,q.free_lps) or c.excess_ml()!=0:
            return false
        if absf(float(q.free_lps)-source)<0.05:
            return true
    return false
func data(o: Vector3i,s: Vector3i,dose: int,hi: Vector3i=HI) -> PackedByteArray:
    var bytes:=PackedByteArray()
    bytes.resize(s.x*s.y*s.z*2)
    var i:=0
    for z in range(o.z,o.z+s.z):
        for x in range(o.x,o.x+s.x):
            for y in range(o.y,o.y+s.y):
                var raw:=roundi(64.0*(float(y)+2.0-float(x*x+z*z)/32.0))
                if x>=LO.x and x<=hi.x and y>=LO.y and y<=hi.y and z>=LO.z and z<=hi.z:
                    raw+=dose
                bytes.encode_s16(i,raw)
                i+=2
    return bytes
func discover(dose: int,revision: int,hi: Vector3i=HI) -> RefCounted:
    var b: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var r: Dictionary=b.begin_implicit(data(ORIGIN,SIZE,dose,hi),ORIGIN,SIZE,revision,3,SEED,24)
    for i in range(10000):
        if r.status!="PENDING":
            break
        r=b.step_implicit(revision,3,512,2000)
    return b if r.status=="READY" else null
# Test the real incremental driver, including keeping the initial dirty
# bounds and preserving the expansion across frames.
class CaptureFixture extends RefCounted:
    var reader: Callable
    var reads:=0
    func capture_field(o: Vector3i,s: Vector3i) -> Dictionary:
        reads+=1
        return {"available":true,"revision":1,"generation":3,"origin":o,"size":s,"bytes":reader.call(o,s)}

class ExpandFixture extends RefCounted:
    var calls:=0
    var same_dirty:=true
    func storage_patch(_bytes: PackedByteArray,_o: Vector3i,_s: Vector3i,_rev: int,_gen: int,lo: Vector3i,hi: Vector3i,_stock: int=-1,_resolve: bool=false) -> Dictionary:
        calls+=1
        same_dirty=same_dirty and lo==Vector3i.ZERO and hi==Vector3i.ZERO
        if calls==1:
            return {"status":"INCONCLUSIVE","reason":"RECONCILE_EXPAND","frontier_known":true,"frontier":Vector3i(1,0,0)}
        return {"status":"PATCHED","reason":"LOCAL_ROOTED_RECONCILE"}

func expansion_focal() -> bool:
    var geo:=CaptureFixture.new()
    geo.reader=func(_o: Vector3i,_s: Vector3i): return PackedByteArray()
    var model:=ExpandFixture.new()
    var previous:={"revision":0,"generation":3,"origin":Vector3i(-8,-3,-3),"size":Vector3i(17,7,7)}
    var event:={"revision":1,"bounds":AABB(Vector3.ZERO,Vector3.ZERO)}
    var a:=CONTROL.patch_model(model,geo,previous,event,3)
    if not check(a.status=="PENDING" and a.reason=="RECONCILE_EXPAND" and a.next_size.x==6 and geo.reads==1 and model.calls==1,"one expansion per frame"):
        return false
    var b:=CONTROL.patch_model(model,geo,previous,event,3)
    if not check(b.status=="PATCHED" and b.expansions==1 and geo.reads==2 and model.same_dirty,"expansion retains exact dirty bounds"):
        return false
    print("HYD STORAGE EXPANSION DRIVER FOCAL PASS captures=",geo.reads," unchanged_dirty_bounds=true frame_bounded=true")
    return true

# The driver must not capture a full envelope or change dirty bounds.
class LowerFixture extends RefCounted:
    var calls:=0
    var same_dirty:=true
    var slab_ok:=false
    var stock_ok:=true
    func storage_patch(_bytes: PackedByteArray,_o: Vector3i,_s: Vector3i,_rev: int,_gen: int,lo: Vector3i,hi: Vector3i,_stock: int=-1,_resolve: bool=false) -> Dictionary:
        calls+=1
        same_dirty=same_dirty and lo==Vector3i(1,-2,-1) and hi==Vector3i(3,0,1)
        stock_ok=stock_ok and _stock==1234567
        if calls==1:
            return {"status":"INCONCLUSIVE","reason":"NEW_OUTLET_OR_UNOBSERVED_ENVELOPE","frontier_known":true,"frontier":Vector3i(2,-2,0)}
        return {"status":"INCONCLUSIVE","reason":"LOWER_ENVELOPE_SLAB_REQUIRED","slab_origin":Vector3i(-9,-4,-9),"slab_size":Vector3i(19,4,19)}
    func storage_patch_extended(_bytes: PackedByteArray,o: Vector3i,s: Vector3i,_rev: int,_gen: int,lo: Vector3i,hi: Vector3i,_slab: PackedByteArray,so: Vector3i,ss: Vector3i,_stock: int=-1,_resolve: bool=false) -> Dictionary:
        calls+=1
        same_dirty=same_dirty and lo==Vector3i(1,-2,-1) and hi==Vector3i(3,0,1)
        stock_ok=stock_ok and _stock==1234567
        slab_ok=o==Vector3i(0,-4,-2) and s==Vector3i(5,6,5) and so==Vector3i(-9,-4,-9) and ss==Vector3i(19,4,19)
        return {"status":"PATCHED","reason":"LOCAL_LOWER_ENVELOPE_EXTENDED"}

func lower_driver_focal() -> bool:
    var geo:=CaptureFixture.new()
    geo.reader=func(_o: Vector3i,_s: Vector3i): return PackedByteArray()
    var model:=LowerFixture.new()
    var previous:={"revision":0,"generation":3,"origin":Vector3i(-9,-1,-9),"size":Vector3i(19,6,19)}
    var event:={"revision":1,"bounds":AABB(Vector3(1,-2,-1),Vector3(2,2,2))}
    var a:=CONTROL.patch_model(model,geo,previous,event,3,1234567)
    if not check(a.status=="PENDING" and a.lower_growth and a.next_origin.y==-4 and geo.reads==1,"lower frontier bounded"):
        return false
    var b:=CONTROL.patch_model(model,geo,previous,event,3,1234567)
    if not check(b.status=="PENDING" and b.reason=="LOWER_ENVELOPE_SLAB_REQUIRED" and geo.reads==2,"slab request deferred"):
        return false
    var c:=CONTROL.patch_model(model,geo,previous,event,3,1234567)
    if not check(c.status=="PATCHED" and c.expansions==1 and geo.reads==3 and model.calls==3 and model.same_dirty and model.slab_ok and model.stock_ok,"lower slab transaction"):
        return false
    print("HYD STORAGE LOWER DRIVER FOCAL PASS captures=",geo.reads," unchanged_dirty_bounds=true slab_only=true frame_bounded=true fixed_stock=true")
    return true

func field_bytes(o: Vector3i,s: Vector3i,sample: Callable) -> PackedByteArray:
    var bytes:=PackedByteArray()
    bytes.resize(s.x*s.y*s.z*2)
    var i:=0
    for z in range(o.z,o.z+s.z):
        for x in range(o.x,o.x+s.x):
            for y in range(o.y,o.y+s.y):
                bytes.encode_s16(i,int(sample.call(x,y,z)))
                i+=2
    return bytes

func discover_field(o: Vector3i,s: Vector3i,seed: Vector3,revision: int,sample: Callable,ceiling: int=16) -> RefCounted:
    var b: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var r: Dictionary=b.begin_implicit(field_bytes(o,s,sample),o,s,revision,3,seed,ceiling)
    for i in range(10000):
        if r.status!="PENDING":
            break
        r=b.step_implicit(revision,3,512,2000)
    return b if r.status=="READY" else null

func ring_sample(x: int,y: int,z: int,closed: bool) -> int:
    if y!=0 or absi(x)>5:
        return -64
    if z==0:
        return -64 if closed and x==0 else 64
    return 16 if z==3 or (absi(x)==4 and z>0 and z<3) else -64

func tunnel_sample(x: int,y: int,z: int,blocked: bool) -> int:
    return 64 if absi(x)<=5 and y==0 and z==0 and (not blocked or x!=0) else -64

func reconcile_native() -> bool:
    var o:=Vector3i(-8,-3,-4)
    var s:=Vector3i(17,7,11)
    var seed:=Vector3(-4.0,-0.125,0.0)
    var src:=discover_field(o,s,seed,0,ring_sample.bind(false))
    if not check(is_instance_valid(src),"ring producer"):
        return false
    var model: RefCounted=src.implicit_editable_model(0,3)
    if not check(is_instance_valid(model),"ring editable"):
        return false
    var c:=CONTROL.new()
    var initial: Dictionary=model.storage_profile(0,3)
    var stock:=roundi(float(initial.capacity_ml)*0.3)
    if not check(c.open(initial,stock),"ring stock"):
        return false
    var rp:=Vector3i(-2,-2,-2)
    var rs:=Vector3i(5,5,5)
    var relabelled:=0
    for rev in range(1,5):
        var sample:=ring_sample.bind(rev%2==1)
        var r: Dictionary=model.storage_patch(field_bytes(rp,rs,sample),rp,rs,rev,3,Vector3i.ZERO,Vector3i.ZERO)
        var oracle:=discover_field(o,s,seed,rev,sample)
        if not check(r.get("reason")=="LOCAL_ROOTED_RECONCILE" and r.exterior_checked>0 and r.reused>0 and is_instance_valid(oracle),"rooted reconcile"):
            return false
        var updated: Dictionary=model.storage_profile(rev,3)
        if not check(updated.capacity_samples_ml==oracle.implicit_profile(rev,3).capacity_samples_ml and c.rebind(updated) and c.stock_ml==stock and c.conserved(),"exact curve and stock per revision"):
            return false
        if not check(model.storage_section(rev,3,c.level()).get("status")=="OBSERVED_STORAGE_SECTION","current render"):
            return false
        relabelled+=int(r.exterior_relabelled)
    if not check(relabelled>0 and c.profile.capacity_samples_ml==initial.capacity_samples_ml,"four revisions and restored profile"):
        return false
    var to:=Vector3i(-8,-3,-3)
    var ts:=Vector3i(17,7,7)
    var tseed:=Vector3(-4.0,0.0,0.0)
    var divided:=discover_field(to,ts,tseed,0,tunnel_sample.bind(true))
    var joined:=discover_field(to,ts,tseed,1,tunnel_sample.bind(false))
    if not check(is_instance_valid(divided) and is_instance_valid(joined),"frontier producers"):
        return false
    var dm: RefCounted=divided.implicit_editable_model(0,3)
    if not check(is_instance_valid(dm),"frontier editable"):
        return false
    var prior: Dictionary=dm.storage_profile(0,3)
    var event:={"bounds":AABB(Vector3.ZERO,Vector3.ZERO),"revision":1}
    var geo:=CaptureFixture.new()
    geo.reader=func(a: Vector3i,b: Vector3i): return field_bytes(a,b,tunnel_sample.bind(false))
    var result: Dictionary={}
    for attempt in range(5):
        result=CONTROL.patch_model(dm,geo,prior,event,3)
        if result.status!="PENDING":
            break
        if not check(dm.storage_profile(0,3).capacity_samples_ml==prior.capacity_samples_ml,"pending transaction is atomic"):
            return false
    if not check(result.status=="PATCHED" and result.expansions>0 and result.newly_connected>0 and dm.storage_profile(1,3).capacity_samples_ml==joined.implicit_profile(1,3).capacity_samples_ml,"real expanded native frontier exact oracle"):
        return false
    var split: Dictionary=dm.storage_patch(field_bytes(rp,rs,tunnel_sample.bind(true)),rp,rs,2,3,Vector3i.ZERO,Vector3i.ZERO)
    if not check(split.get("reason")=="SPLIT_REQUIRES_STOCK_PARTITION" and dm.storage_profile(1,3).capacity_samples_ml==joined.implicit_profile(1,3).capacity_samples_ml,"split guard atomic"):
        return false
    print("HYD STORAGE RECONCILE NATIVE PASS revisions=4 exterior_relabelled=",relabelled," expansions=",result.expansions," new_connected=",result.newly_connected," exact_oracle=true conserved=true split_guard=true")
    return true

func lower_sample(x: int,y: int,z: int,dose: int) -> int:
    var raw:=roundi(64.0*(float(y)+0.5-float(x*x+z*z)/16.0))
    if dose>0 and x>=1 and x<=3 and z>=-1 and z<=1 and y>=-2 and y<=0:
        return maxi(raw,dose)
    return raw

func lower_native() -> bool:
    var o:=Vector3i(-9,-1,-9)
    var s:=Vector3i(19,6,19)
    var seed:=Vector3(0,-0.25,0)
    var src:=discover_field(o,s,seed,0,lower_sample.bind(0))
    if not check(is_instance_valid(src),"lower producer"):
        return false
    var model: RefCounted=src.implicit_editable_model(0,3)
    if not check(is_instance_valid(model),"lower editable"):
        return false
    var prior: Dictionary=model.storage_profile(0,3)
    var c:=CONTROL.new()
    var stock:=roundi(float(prior.capacity_ml)*0.8)
    if not check(c.open(prior,stock),"lower stock"):
        return false
    var geo:=CaptureFixture.new()
    geo.reader=func(a: Vector3i,b: Vector3i): return field_bytes(a,b,lower_sample.bind(64))
    var event:={"revision":1,"bounds":AABB(Vector3(1,-2,-1),Vector3(2,2,2))}
    var result: Dictionary={}
    for attempt in range(6):
        result=CONTROL.patch_model(model,geo,prior,event,3,stock)
        if result.status!="PENDING":
            break
        if not check(model.storage_profile(0,3).capacity_samples_ml==prior.capacity_samples_ml,"lower transaction pending atomic"):
            return false
    if not check(result.get("reason")=="LOCAL_LOWER_ENVELOPE_EXTENDED" and result.lower_added_m>0 and result.added_samples>0 and result.reused>0 and result.anchor_changed and result.new_floor_ticks<result.old_floor_ticks and geo.reads>=3,"native lower extension"):
        return false
    var updated: Dictionary=model.storage_profile(1,3)
    var oracle:=discover_field(updated.origin,updated.size,updated.hydraulic_anchor,1,lower_sample.bind(64))
    if not check(is_instance_valid(oracle) and updated.capacity_ml>prior.capacity_ml and updated.capacity_samples_ml==oracle.implicit_profile(1,3).capacity_samples_ml and c.rebind(updated) and c.stock_ml==stock and c.conserved(),"native lower exact curve and stock"):
        return false
    if not check(model.storage_section(1,3,c.level()).get("status")=="OBSERVED_STORAGE_SECTION","lower surface"):
        return false
    print("HYD STORAGE LOWER ENVELOPE NATIVE PASS depth=",result.lower_added_m," samples=",result.added_samples," captures=",geo.reads," exact_oracle=true conserved=true")
    return true

func deep_sample(x: int,y: int,z: int,depth: int) -> int:
    var h:=-0.25+float(x*x+z*z)/8.0
    var extra:=float(depth)*maxf(0.0,1.0-float(maxi(absi(x),absi(z)))/3.0) if y>=-4 and y<=2 else 0.0
    return roundi(64.0*(float(y)-h+extra))

func twin_sample(x: int,y: int,z: int,depth: int) -> int:
    var h:=-0.5+float(mini((x+2)*(x+2),(x-2)*(x-2))+z*z)/4.0
    var extra:=float(depth)*maxf(0.0,1.0-float(absi(x+2))/2.0)*maxf(0.0,1.0-float(absi(z))/3.0) if y>=-4 and y<=2 else 0.0
    return roundi(64.0*(float(y)-h+extra))

func shaft_sample(x: int,y: int,z: int,depth: int) -> int:
    return 64 if absi(x)<=1 and absi(z)<=1 and y>=-depth else -64

func deep_profile_native() -> bool:
    var src:=discover_field(Vector3i(-3,-2,-3),Vector3i(7,6,7),Vector3(0,-0.25,0),0,shaft_sample.bind(0))
    if not check(is_instance_valid(src),"deep shaft producer"):
        return false
    var model: RefCounted=src.implicit_editable_model(0,3)
    if not check(is_instance_valid(model),"deep shaft editable"):
        return false
    var c:=CONTROL.new()
    var stock:=1000000
    if not check(c.open(model.storage_profile(0,3),stock),"deep shaft stock"):
        return false
    var added:=0
    for rev in range(1,37):
        var depth:=2*rev
        var a:=Vector3i(-3,-depth-2,-3)
        var size:=Vector3i(7,7,7)
        var lo:=Vector3i(-1,-depth,-1)
        var hi:=Vector3i(1,-depth+1,1)
        var edited:=field_bytes(a,size,shaft_sample.bind(depth))
        var ask: Dictionary=model.storage_patch(edited,a,size,rev,3,lo,hi,stock,true)
        if not check(ask.reason=="LOWER_ENVELOPE_SLAB_REQUIRED" and model.storage_profile(rev-1,3).capacity_samples_ml==c.profile.capacity_samples_ml,"deep valid pending"):
            return false
        var slab_o: Vector3i=ask.slab_origin
        var slab_s: Vector3i=ask.slab_size
        var slab:=field_bytes(slab_o,slab_s,shaft_sample.bind(depth))
        var r: Dictionary=model.storage_patch_extended(edited,a,size,rev,3,lo,hi,slab,slab_o,slab_s,stock,true)
        var updated: Dictionary=model.storage_profile(rev,3)
        if not check(r.status=="PATCHED" and r.lower_added_m==2 and r.anchor_changed and not updated.get("partitioned_water",true),"deep valid commit"):
            return false
        var last_samples: PackedInt64Array=c.profile.capacity_samples_ml
        var samples: PackedInt64Array=updated.capacity_samples_ml
        if rev==1:
            added=int(r.new_ml-r.old_ml)
        var old_head:=c.level()
        if not check(int(r.new_ml-r.old_ml)==added and samples.size()==last_samples.size()+32 and samples.slice(0,last_samples.size())==last_samples and c.rebind(updated) and c.level()<old_head-1.99 and c.stock_ml==stock and c.conserved(),"deep exact shifted profile"):
            return false
        var section_result: Dictionary=model.storage_section(rev,3,c.level())
        if not check(section_result.status=="OBSERVED_STORAGE_SECTION" and section_result.vertices.size()>0,"deep surface"):
            return false
    if not check(c.profile.capacity_samples_ml.size()>1024 and c.profile.floor_ticks< -64*16,"deep former height cap crossed"):
        return false
    print("HYD STORAGE DEEP PROFILE NATIVE PASS revisions=36 samples=",c.profile.capacity_samples_ml.size()," depth_m=",float(c.profile.ceiling_ticks-c.profile.floor_ticks)/16.0," quantum_m=0.0625 stock_ml=",stock," continued=true conserved=true")
    return true

func anchor_native() -> bool:
    var o:=Vector3i(-8,-5,-8)
    var s:=Vector3i(17,10,17)
    var seed:=Vector3(0,-0.125,0)
    var src:=discover_field(o,s,seed,0,deep_sample.bind(0),24)
    if not check(is_instance_valid(src),"anchor producer"):
        return false
    var model: RefCounted=src.implicit_editable_model(0,3)
    if not check(is_instance_valid(model),"anchor model"):
        return false
    var c:=CONTROL.new()
    var stock:=1000000
    if not check(c.open(model.storage_profile(0,3),stock),"anchor stock"):
        return false
    var original_floor: int=c.profile.floor_ticks
    var old_head:=c.level()
    var po:=Vector3i(-3,-5,-3)
    var ps:=Vector3i(7,9,7)
    for depth in range(1,4):
        var sample:=deep_sample.bind(depth)
        var r: Dictionary=model.storage_patch(field_bytes(po,ps,sample),po,ps,depth,3,Vector3i(-2,-4,-2),Vector3i(2,2,2),stock)
        if not check(r.status=="PATCHED" and r.anchor_changed and r.new_floor_ticks<r.old_floor_ticks and r.reused>0,"anchor revision"):
            return false
        var updated: Dictionary=model.storage_profile(depth,3)
        var oracle:=discover_field(o,s,updated.hydraulic_anchor,depth,sample,24)
        if not check(is_instance_valid(oracle) and oracle.implicit_profile(depth,3).capacity_samples_ml==updated.capacity_samples_ml and c.rebind(updated) and c.conserved() and c.stock_ml==stock and c.level()<old_head and absf(c.level()-r.new_head)<0.000001,"anchor curve and stock"):
            return false
        if not check(model.storage_section(depth,3,c.level()).vertices.size()>0,"new level surface"):
            return false
        old_head=c.level()
    if not check(c.level()<float(original_floor)/16.0,"below original Scout floor"):
        return false
    var twin:=discover_field(o,s,Vector3(-2,-0.25,0),0,twin_sample.bind(0),24)
    if not check(is_instance_valid(twin),"twin producer"):
        return false
    var tm: RefCounted=twin.implicit_editable_model(0,3)
    if not check(is_instance_valid(tm),"twin model"):
        return false
    var before: Dictionary=tm.storage_profile(0,3)
    var wet_stock: int=before.capacity_samples_ml[10-int(before.floor_ticks)]
    var to:=Vector3i(-4,-5,-3)
    var ts:=Vector3i(5,9,7)
    var trap: Dictionary=tm.storage_patch(field_bytes(to,ts,twin_sample.bind(4)),to,ts,1,3,Vector3i(-3,-4,-2),Vector3i(-1,2,2),wet_stock)
    if not check(trap.reason=="WET_SPLIT_REQUIRES_STOCK_PARTITION" and tm.storage_profile(0,3).capacity_samples_ml==before.capacity_samples_ml and tm.storage_profile(1,3).status=="STALE","wet split transaction atomic"):
        return false
    var wc:=CONTROL.new()
    if not check(wc.open(before,wet_stock),"partition stock open"):
        return false
    var resolved: Dictionary=tm.storage_patch(field_bytes(to,ts,twin_sample.bind(4)),to,ts,1,3,Vector3i(-3,-4,-2),Vector3i(-1,2,2),wet_stock,true)
    var split_profile: Dictionary=tm.storage_profile(1,3)
    if not check(resolved.status=="PATCHED" and wc.rebind(split_profile) and wc.partitioned() and wc.conserved() and split_profile.pool_stock_ml.size()>=2 and not wc.step(100.0,0.0),"wet partition and frozen balance"):
        return false
    var lower:=wc.level()
    var upper: float=split_profile.pool_levels_m[0]
    for h in split_profile.pool_levels_m:
        upper=maxf(upper,h)
    var vertices: PackedVector3Array=tm.storage_section(1,3,lower).vertices
    var has_low:=false
    var has_high:=false
    for v in vertices:
        has_low=has_low or absf(v.y-lower)<0.00001
        has_high=has_high or absf(v.y-upper)<0.00001
    if not check(upper>lower+0.1 and has_low and has_high,"independent native surfaces"):
        return false
    var deeper: Dictionary=tm.storage_patch(field_bytes(to,ts,twin_sample.bind(5)),to,ts,2,3,Vector3i(-3,-4,-2),Vector3i(-1,2,2),wet_stock,true)
    if not check(deeper.status=="PATCHED" and wc.rebind(tm.storage_profile(2,3)) and wc.stock_ml==wet_stock and wc.conserved() and wc.level()<lower and tm.storage_section(2,3,wc.level()).vertices.size()>0,"continued edit after division"):
        return false
    print("HYD STORAGE WET PARTITION NATIVE PASS pools=",split_profile.pool_stock_ml.size()," stock_ml=",wet_stock," levels=",split_profile.pool_levels_m," after=",wc.level()," continued=true conserved=true")
    print("HYD STORAGE LOWEST ANCHOR NATIVE PASS revisions=3 floor_below_original=true exact_oracle=true wet_split_guard=true conserved=true")
    return true

func native_focal() -> bool:
    var producer:=discover(0,0)
    if not check(is_instance_valid(producer),"native initial"):
        return false
    var model: RefCounted=producer.implicit_editable_model(0,3)
    if not check(is_instance_valid(model),"editable model"):
        return false
    var old: Dictionary=model.storage_profile(0,3)
    var c:=CONTROL.new()
    var v:=roundi(float(old.capacity_ml)*0.85)
    if not check(c.open(old,v),"open native stock"):
        return false
    var initial_level:=c.level()
    producer.cancel_session()
    producer=null
    var r: Dictionary=model.storage_patch(data(PATCH_ORIGIN,PATCH_SIZE,32),PATCH_ORIGIN,PATCH_SIZE,1,3,LO,HI)
    var p: Dictionary=model.storage_profile(1,3)
    var fresh:=discover(32,1)
    if not check(r.status=="PATCHED" and r.reused>r.removed and p.capacity_ml>old.capacity_ml and is_instance_valid(fresh),"actual localized patch"):
        return false
    var oracle: Dictionary=fresh.implicit_profile(1,3)
    if not check(p.capacity_samples_ml==oracle.capacity_samples_ml and c.rebind(p) and c.stock_ml==v and c.level()<initial_level and c.conserved(),"native curve oracle and same stock"):
        return false
    var surf: Dictionary=model.storage_section(1,3,c.level())
    if not check(surf.status=="OBSERVED_STORAGE_SECTION" and surf.vertices.size()>0 and model.storage_profile(0,3).status=="STALE" and model.water_profile(1,3).status=="STALE","current surface / old model guard"):
        return false
    var rev2: Dictionary=model.storage_patch(data(PATCH_ORIGIN,PATCH_SIZE,-20),PATCH_ORIGIN,PATCH_SIZE,2,3,LO,HI)
    var p2: Dictionary=model.storage_profile(2,3)
    var fresh2:=discover(-20,2)
    if not check(rev2.status=="PATCHED" and p2.capacity_ml<old.capacity_ml and is_instance_valid(fresh2),"native deposition"):
        return false
    if not check(p2.capacity_samples_ml==fresh2.implicit_profile(2,3).capacity_samples_ml and c.rebind(p2) and c.stock_ml==v and c.level()>initial_level and c.conserved(),"native deposition oracle and stock"):
        return false
    # Fresh initial fixture for an edit whose upper bound exceeds the
    # retained capture. Full native rediscovery is the test oracle only.
    var clipped:=discover(0,0)
    if not check(is_instance_valid(clipped),"clipped producer"):
        return false
    var cm: RefCounted=clipped.implicit_editable_model(0,3)
    if not check(is_instance_valid(cm),"clipped model"):
        return false
    var clip_hi:=Vector3i(5,6,1)
    var clip_size:=Vector3i(5,8,5)
    var cp: Dictionary=cm.storage_patch(data(PATCH_ORIGIN,clip_size,32,clip_hi),PATCH_ORIGIN,clip_size,1,3,LO,clip_hi)
    var fresh_clip:=discover(32,1,clip_hi)
    if not check(cp.status=="PATCHED" and cp.retained_boundary_samples>0 and cp.reused>0 and is_instance_valid(fresh_clip),"clipped native patch"):
        return false
    var current: Dictionary=cm.storage_profile(1,3)
    if not check(current.capacity_samples_ml==fresh_clip.implicit_profile(1,3).capacity_samples_ml and cm.storage_section(1,3,1.25).vertices.size()>0,"clipped profile and section"):
        return false
    print("HYD STORAGE CLIPPED BOUNDARY NATIVE PASS boundary=",cp.retained_boundary_samples," reused=",cp.reused," exact_oracle=true")
    print("HYD STORAGE NATIVE PASS base_ml=",old.capacity_ml," carved_ml=",p.capacity_ml," deposited_ml=",p2.capacity_ml," stock_ml=",v," initial_level=",initial_level," final_level=",c.level()," dirty_roots=",r.roots," reused=",r.reused," exact_oracle=true conserved=true")
    return true
func _run() -> void:
    # Exercise production presentation helpers across a pending interval.
    # The old object remains visible, dark blue, and unchanged until swap.
    var surface:=MeshInstance3D.new()
    surface.mesh=PlaneMesh.new()
    surface.material_override=StandardMaterial3D.new()
    var original:=surface.mesh
    var material:=surface.material_override as StandardMaterial3D
    material.albedo_color=CONTROL.CURRENT_COLOR
    var retained:=CONTROL.surface_reference(surface,true) and surface.visible and surface.mesh==original and material.albedo_color==CONTROL.CURRENT_COLOR and not material.no_depth_test
    var missing:=not CONTROL.commit_surface(surface,PackedVector3Array(),500000) and surface.visible and surface.mesh==original and material.albedo_color==CONTROL.CURRENT_COLOR
    var vertices:=PackedVector3Array([Vector3.ZERO,Vector3.RIGHT,Vector3.FORWARD])
    var restored:=CONTROL.commit_surface(surface,vertices,500000) and surface.visible and surface.mesh!=original and material.albedo_color==CONTROL.CURRENT_COLOR
    var replacement:=surface.mesh
    var next_pending:=CONTROL.surface_reference(surface,true) and surface.visible and surface.mesh==replacement and material.albedo_color==CONTROL.CURRENT_COLOR
    var dry_ok:=CONTROL.commit_surface(surface,PackedVector3Array(),0) and not surface.visible and not CONTROL.surface_reference(surface,true) and not surface.visible
    surface.free()
    if not check(retained and missing and restored and next_pending and dry_ok,"stable black-blue surface, atomic replacement, positive empty and dry guards"):
        return
    print("HYD STORAGE VISUAL ATOMIC FOCAL PASS retained=true same_color=true swap=true empty_stock_guard=true dry_guard=true")
    var c:=CONTROL.new()
    if not check(c.open(profile(0,10.0),9000000),"open"):
        return
    var cut:=section()
    if not check(equilibrate(c,100.0,cut),"constant 100 L/s"):
        return
    var h1:=c.level()
    if not check(equilibrate(c,300.0,cut),"step 300 L/s"):
        return
    var h2:=c.level()
    var v:=c.stock_ml
    if not check(h2>h1 and c.rebind(profile(1,12.0)) and c.stock_ml==v and c.level()<h2 and c.conserved(),"same stock after excavation"):
        return
    var h3:=c.level()
    if not check(equilibrate(c,300.0,cut) and absf(c.level()-h2)<0.002 and c.stock_ml>v,"re-equilibrium"):
        return
    var final_h:=c.level()
    if not check(c.rebind(profile(2,1.0)) and c.excess_ml()>0 and not c.step(0.0,300.0) and c.conserved(),"excess retained"):
        return
    if not check(CONTROL.rate(cut,2.1).status=="INCONCLUSIVE" and not c.rebind(profile(4,12.0)),"no extrapolation or revision gap"):
        return
    print("HYD STORAGE BALANCE FOCAL PASS head_100_m=",h1," head_300_m=",h2," after_edit_m=",h3," restored_m=",final_h," excess_ml=",c.excess_ml()," conserved=true")
    var pc:=CONTROL.new()
    if not check(pc.open(profile(0,10.0),9000000),"partition controller initial"):
        return
    var pp:=profile(1,12.0)
    pp.merge({"partitioned_water":true,"pool_levels_m":PackedFloat64Array([0.2,0.8]),"pool_stock_ml":PackedInt64Array([3000000,6000000]),"partition_stock_ml":9000000,"primary_level_m":0.2})
    var invalid:=pp.duplicate(true)
    invalid.partition_stock_ml=8999999
    if not check(not pc.rebind(invalid) and pc.rebind(pp) and pc.partitioned() and pc.level()==0.2 and pc.conserved() and not pc.step(300.0,100.0) and pc.stock_ml==9000000,"independent stocks checked, no unowned discharge"):
        return
    var later:=pp.duplicate(true)
    later.revision=2
    later.pool_levels_m=PackedFloat64Array([0.1,0.8])
    later.primary_level_m=0.1
    if not check(pc.rebind(later) and pc.level()==0.1 and pc.conserved(),"partition controller subsequent revision"):
        return
    print("HYD STORAGE PARTITION CONTROL FOCAL PASS bad_sum_rejected=true frozen_balance=true subsequent=true")
    # Native-shaped tall curve, tested even with stock Godot (no DLL).
    var long_curve:=profile(0,1.0)
    long_curve.origin=Vector3i(0,-80,0)
    long_curve.size=Vector3i(3,83,3)
    long_curve.floor_ticks=-16*72
    var deep_samples:=PackedInt64Array()
    for i in range(int(long_curve.ceiling_ticks-long_curve.floor_ticks+1)):
        deep_samples.append(62500*i)
    long_curve.capacity_samples_ml=deep_samples
    long_curve.capacity_ml=deep_samples[-1]
    var deep_control:=CONTROL.new()
    if not check(deep_control.open(long_curve,1000000) and deep_control.level()==-71.0 and deep_control.conserved(),"long controller exact quantum"):
        return
    var invalid_height:=long_curve.duplicate(true)
    invalid_height.size=Vector3i(3,32,3)
    var invalid_budget:=long_curve.duplicate(true)
    invalid_budget.size=Vector3i(64,83,64)
    if not check(not CONTROL.valid(invalid_height) and not CONTROL.valid(invalid_budget),"height and resource envelope guard"):
        return
    var deep_next:=long_curve.duplicate(true)
    deep_next.revision=1
    deep_next.floor_ticks-=32
    var deeper_samples:=deep_samples.duplicate()
    for i in range(1,33):
        deeper_samples.append(deep_samples[-1]+62500*i)
    deep_next.capacity_samples_ml=deeper_samples
    deep_next.capacity_ml=deeper_samples[-1]
    if not check(deep_control.rebind(deep_next) and deep_control.level()==-73.0 and deep_control.stock_ml==1000000 and deep_control.conserved(),"continued long controller"):
        return
    print("HYD STORAGE DEEP PROFILE CONTROL FOCAL PASS samples=",deeper_samples.size()," envelope_guard=true quantum_m=0.0625 conserved=true")
    if not expansion_focal() or not lower_driver_focal():
        return
    if "--native" in OS.get_cmdline_user_args() and (not native_focal() or not reconcile_native() or not lower_native() or not anchor_native() or not deep_profile_native()):
        return
    quit(0)
