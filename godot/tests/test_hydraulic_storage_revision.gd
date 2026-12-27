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
    return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":revision,"generation":3,"floor_ticks":0,"ceiling_ticks":32,"capacity_samples_ml":samples,"capacity_ml":samples[-1]}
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
    # Test actual MeshInstance3D state, not a simulated HUD boolean.
    var surface:=MeshInstance3D.new()
    surface.mesh=PlaneMesh.new()
    surface.material_override=StandardMaterial3D.new()
    var original:=surface.mesh
    var material:=surface.material_override as StandardMaterial3D
    var ref_ok:=CONTROL.surface_reference(surface,true) and surface.visible and surface.mesh==original and material.albedo_color==CONTROL.REFERENCE_COLOR and not material.no_depth_test
    var restored:=CONTROL.surface_reference(surface,false) and surface.mesh==original and material.albedo_color==CONTROL.CURRENT_COLOR
    surface.visible=false
    var dry_ok:=not CONTROL.surface_reference(surface,true) and not surface.visible
    surface.free()
    if not check(ref_ok and restored and dry_ok,"reference retained/restored/dry guard"):
        return
    print("HYD STORAGE VISUAL REFERENCE FOCAL PASS retained=true restored=true dry_guard=true")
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
    if "--native" in OS.get_cmdline_user_args() and not native_focal():
        return
    quit(0)
