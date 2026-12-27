extends SceneTree
const DRIVER=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const NATIVE_RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const BACKEND=preload("res://scripts/scout_native_backend.gd")

func _initialize() -> void:
    call_deferred("_run")

func check(ok: bool,label: String) -> bool:
    if not ok:
        printerr("HYD VARIABLE FOCAL FAIL ",label)
    return ok

func _section(sill: float,width: float) -> Dictionary:
    return {"status":"OBSERVED_ADAPTIVE_SECTION","level_m":15.0,"sill_m":sill,"left":PackedFloat64Array([sill,15.0]),"right":PackedFloat64Array([sill,15.0]),"step_m":width}

func _run() -> void:
    var c:=DRIVER.new()
    var curve:=PackedInt64Array()
    for i in 81:
        curve.append(i*1000000)
    c.profile={"floor_ticks":160,"ceiling_ticks":240,"capacity_samples_ml":curve,"capacity_ml":curve[-1]}
    c.stock_ml=70000000
    c.input_ml=c.stock_ml
    c.port_ml.resize(2)
    c.actual_lps.resize(2)
    c._remainder.resize(2)
    var a:=_section(14.5,1.0)
    var b:=_section(14.5,2.0)
    var low:=STORAGE.rate(a,14.25)
    var rise:=STORAGE.rate(a,14.75)
    var high:=STORAGE.rate(a,14.95)
    var carved:=STORAGE.rate(_section(14.25,1.0),14.75)
    var closed:=STORAGE.rate(_section(14.9,1.0),14.75)
    var ok:=check(low.free_lps==0.0 and closed.free_lps==0.0 and high.free_lps>rise.free_lps and carved.free_lps>rise.free_lps,"rating")
    var sills:=PackedFloat64Array([14.5,14.5])
    var rates:=PackedFloat64Array([0.0,0.0])
    ok=check(c.balance_tick(rates,sills,500.0) and c.export_ml==0 and c.conserved(),"below sill") and ok
    var stable:=false
    for i in 15000:
        var h:=c.level()
        rates[0]=STORAGE.rate(a,h).free_lps
        rates[1]=STORAGE.rate(b,h).free_lps
        ok=c.balance_tick(rates,sills,300.0) and ok
        if absf(c.actual_lps[0]+c.actual_lps[1]-300.0)<0.1:
            stable=true
            break
    ok=check(stable and c.port_ml[0]>0 and c.port_ml[1]>c.port_ml[0] and c.conserved() and c.blocked_input_ml==0,"equilibrium") and ok
    var stable_h:=c.level()
    for i in 200:
        rates[0]=STORAGE.rate(a,c.level()).free_lps
        rates[1]=STORAGE.rate(b,c.level()).free_lps
        ok=c.balance_tick(rates,sills,0.0) and ok
    ok=check(c.level()<stable_h and c.conserved(),"drawdown") and ok
    var drain_h:=c.level()
    c.stock_ml=curve[-1]
    c.input_ml=c.stock_ml+c.export_ml
    ok=check(c.balance_tick(PackedFloat64Array([0.0,0.0]),sills,100.0) and c.blocked_input_ml==10000 and c.conserved(),"bounded input") and ok
    var v:=Vector3(12,-0.4,0)
    var demo:=BACKEND.lab_contact_velocity(v,Vector3.UP,false,1.0/120.0,0.7)
    var normal:=BACKEND.lab_contact_velocity(v,Vector3.UP,false,1.0/120.0,0.7,false)
    ok=check(demo.length()<=3.50001 and normal.length()>demo.length() and normal.length()<v.length(),"pacing preserves damping") and ok
    print("HYD VARIABLE BALANCE FOCAL ","PASS" if ok else "FAIL"," low_q=",low.free_lps," high_q=",high.free_lps," equilibrium_m=",stable_h," drawdown_m=",drain_h," ports_ml=",c.port_ml," conserved=",c.conserved()," uncapped_mps=",normal.length()," demo_mps=",demo.length())
    if "--native" in OS.get_cmdline_user_args():
        ok=_native() and ok
    quit(0 if ok else 1)

func _field(carve: bool=false) -> PackedByteArray:
    var bytes:=PackedByteArray()
    for z in range(-17,2):
        for x in range(-7,8):
            for y in range(10,17):
                var ax:=absf(x)
                var h:=12.0+0.5*(ax if ax<=5.0 else 10.0-ax)+0.5*absf(z+8)-(0.5 if carve and x==5 and z==-8 else 0.0)
                var raw:=int(64.0*(y-h))
                bytes.append(raw&255)
                bytes.append((raw>>8)&255)
    return bytes

func _native() -> bool:
    if not ClassDB.class_exists("DomainSnapshotProbe"):
        return check(false,"native class")
    var o:=Vector3i(-7,10,-17)
    var s:=Vector3i(15,7,19)
    var seed:=Vector3(0.03125,12.125,-7.96875)
    var cuts:=PackedFloat64Array([-5,-8,-1,0,2,2,14.5,5,-8,1,0,2,2,14.5])
    var p: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var begin: Dictionary=p.begin_implicit_sections(_field(),o,s,7,3,seed,240,cuts)
    if not check(begin.status=="PENDING","native begin"):
        return false
    var w: Dictionary={}
    for i in 10000:
        w=p.step_implicit(7,3,256,2000)
        if w.status!="PENDING":
            break
    if not check(w.status=="READY","native search "+str(w)):
        return false
    var profile: Dictionary=p.implicit_profile(7,3)
    var m: RefCounted=p.implicit_water_model(7,3)
    var ok:=check(profile.partitioned_control and profile.capacity_ml==71666667 and not profile.authorized and w.section_cut_areas.size()==2 and absf(w.section_cut_areas[0]-0.5)<0.000001 and is_instance_valid(m),"native volume and cuts")
    if not ok:
        return false
    var faces: Array=w.get("section_cut_faces",[])
    if not check(faces.size()==2,"native cut face receipt"):
        return false
    var native:=NATIVE_RATING.prepare(faces[0],w.section_cut_areas[0])
    if not check(not native.is_empty(),"native cut area reconstructed"):
        return false
    var rated:=NATIVE_RATING.rate(native,14.95,14.5,15.0)
    var survey:=STORAGE.rate(_section(14.5,1.0),14.95)
    ok=check(absf(rated.free_lps-survey.free_lps)<0.001 and NATIVE_RATING.supports(faces[0],0.0,14.5,15.0),"native critical rate equals analytic V outlet "+str(rated)) and ok
    var overlap:=cuts.duplicate()
    overlap.append_array(PackedFloat64Array([4.9,-8,1,0,2,2,14.4]))
    var clipped: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    begin=clipped.begin_implicit_sections(_field(),o,s,7,3,seed,240,overlap)
    if not check(begin.status=="PENDING","occluded cut begin"):
        return false
    var cw: Dictionary={}
    for i in 10000:
        cw=clipped.step_implicit(7,3,256,2000)
        if cw.status!="PENDING":
            break
    ok=check(cw.status=="READY" and cw.section_cut_areas[1]<0.000001 and cw.section_cut_faces[1].is_empty() and cw.section_cut_areas[2]>0.5,"occluded cut native binding") and ok
    print("HYD VARIABLE NATIVE CUT RATING ","PASS" if ok else "FAIL"," area_m2=",native.area_m2," q_lps=",rated.free_lps," occluded_rejected=true")
    var water: Dictionary=m.water_section(7,3,14.75)
    ok=check(water.status=="OBSERVED_WATER_SECTION" and water.vertices.size()>0 and not m.water_contains(7,3,Vector3(5.25,14.6,-8)),"native render") and ok
    var q: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    cuts[13]=14.0
    begin=q.begin_implicit_sections(_field(true),o,s,8,3,seed,240,cuts)
    if not check(begin.status=="PENDING","native edit begin"):
        return false
    for i in 10000:
        w=q.step_implicit(8,3,256,2000)
        if w.status!="PENDING":
            break
    if not check(w.status=="READY","native edit search"):
        return false
    var edited: Dictionary=q.implicit_profile(8,3)
    var next: RefCounted=q.implicit_water_model(8,3)
    ok=check(edited.capacity_ml>profile.capacity_ml and is_instance_valid(next) and next.water_retains_wet_connection(m,14.75,14.7),"native edited wet connection") and ok
    print("HYD VARIABLE NATIVE ","PASS" if ok else "FAIL"," capacity_ml=",profile.capacity_ml," carved_ml=",edited.capacity_ml," cut_areas=",w.section_cut_areas)
    return ok
