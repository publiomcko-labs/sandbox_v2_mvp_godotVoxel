extends SceneTree
const MOUTH=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")
const CONTROL=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")

class Geo extends RefCounted:
    var revision:=0
    var unknown:=false
    var bankless:=false
    var captures:=0
    func _generation_matches(g: int) -> bool:
        return g==1
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        captures+=1
        if unknown and origin.z+size.z-1>34:
            return {}
        var bytes:=PackedByteArray()
        bytes.resize(2*size.x*size.y*size.z)
        for z in size.z:
            for x in size.x:
                var lateral:=absf(float(origin.z+z))
                var bed:=minf(lateral*0.012,0.25 if bankless else 1.0)-minf(absf(float(origin.x+x))*0.08,1.0)
                for y in size.y:
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),clampi(roundi((float(origin.y+y)-bed)*1024.0),-32767,32767))
        return {"available":true,"origin":origin,"size":size,"revision":revision,"generation":1,"bytes":bytes}

# Analytic bed for the orientation policy. The two trials are observed
# near-sill saddles at the same centre. Along the original normal the wet
# band never closes at H=0.5, while the rotated cut meets two actual banks.
class RotatedMouth extends MOUTH:
    func _height(p: Vector2) -> float:
        var normal:=Vector2(-0.5,0.8660254)
        var forward:=Vector2(0.8660254,0.5)
        var u:=absf(p.dot(normal))
        var v:=absf(p.dot(forward))
        return minf(u*0.12,0.2)+maxf(0.0,u-v*2.0-1.0)*0.2-minf(v*0.12,0.15)

class Model extends RefCounted:
    pass

class Trial extends CONTROL:
    var requests: Array[int]=[]
    func _request(wanted: int) -> bool:
        requests.append(wanted)
        _requested=wanted
        status="PORTS"
        return true

func nomination() -> Dictionary:
    return {"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"position":Vector3.ZERO,"approach":Vector3(-1,-0.08,0),"downstream":Vector3(2,-0.16,0)}

func finish(job: RefCounted) -> Dictionary:
    for i in 2000:
        if job.work(24,2000):
            return job.result()
    return {}

func make_job(geo: RefCounted,network: bool,extent: int) -> RefCounted:
    var j:=MOUTH.new()
    j.open_anchor(geo,nomination(),0,1,false)
    if network:
        j.configure_bank_search(Vector3i(-4,-4,-extent),Vector3i(4,4,extent),false)
    j.request_absolute(0.5)
    return j

func curve(cap: int) -> Dictionary:
    var samples:=PackedInt64Array()
    for i in cap+1:
        samples.append(i*1000)
    return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":0,"generation":1,"floor_ticks":0,"ceiling_ticks":cap,"capacity_samples_ml":samples,"capacity_ml":samples[-1],"origin":Vector3i(-3,0,-3),"size":Vector3i(7,3,7)}

func check(ok: bool,why: String) -> bool:
    if not ok:
        push_error("HYD AUTO BANK FAIL "+why)
        quit(1)
    return ok

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var g:=Geo.new()
    var old:=finish(make_job(g,false,50))
    var wide_job:=make_job(g,true,50)
    var wide:=finish(wide_job)
    if not check(old.get("reason")=="NO_DRY_BANK_WITHIN_LOCAL_32M" and wide.get("status")=="OBSERVED_ADAPTIVE_SECTION" and wide.left_span_m>32 and wide.right_span_m>32 and wide.left_end.y>=0.5 and wide.right_end.y>=0.5 and wide.anchor==Vector3.ZERO,"measured wide actual banks"):
        return
    var q:=STORAGE.rate(wide,0.5)
    if not check(q.status=="OBSERVED_LOCAL_ESTIMATE" and q.width_m>64.0 and q.free_lps>0.0,"wide rating"):
        return
    var limited:=finish(make_job(g,true,36))
    if not check(limited.get("reason")=="NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE" and limited.get("left_span_m",0.0)<=36.0 and STORAGE.rate(limited,0.5).status=="INCONCLUSIVE","observed envelope"):
        return
    var unknown:=Geo.new()
    unknown.unknown=true
    var missing:=finish(make_job(unknown,true,50))
    if not check(missing.get("reason")=="SDF_CELL_UNAVAILABLE" and STORAGE.rate(missing,0.5).status=="INCONCLUSIVE","missing SDF"):
        return
    var flat:=Geo.new()
    flat.bankless=true
    var no_bank:=finish(make_job(flat,true,50))
    if not check(no_bank.get("reason")=="NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE","no invented bank"):
        return
    var stale:=make_job(g,true,50)
    stale.work(24,2000)
    g.revision=1
    if not check(finish(stale).get("reason")=="STALE_EPOCH","epoch guard"):
        return
    g.revision=0
    var rotation:=RotatedMouth.new()
    rotation.open_anchor(g,nomination(),0,1,false)
    rotation._level=0.5
    # Explicitly record two independently measured calibration trials.
    var a:=rotation._test_cut(Vector2.ZERO,0.0,0.0)
    var b:=rotation._test_cut(Vector2.ZERO,0.0,30.0)
    if not check(not a.is_empty() and not b.is_empty(),"two witnessed orientations"):
        return
    rotation._bank_choices.assign([a,b])
    rotation.configure_bank_search(Vector3i(-4,-4,-4),Vector3i(4,4,4),true)
    rotation.request_absolute(0.5)
    var rotated:=finish(rotation)
    if not check(rotated.get("status")=="OBSERVED_ADAPTIVE_SECTION" and rotated.bank_trial==2 and rotated.anchor==Vector3.ZERO and rotated.forward==b.forward,"alternative cut"):
        return
    var locked:=RotatedMouth.new()
    locked.open_anchor(g,nomination(),0,1,false)
    locked._bank_choices.assign([a,b])
    locked._select_bank_cut(a)
    locked.configure_bank_search(Vector3i(-4,-4,-4),Vector3i(4,4,4),false)
    locked.request_absolute(0.5)
    if not check(finish(locked).get("reason")=="NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE" and locked._forward==a.forward,"committed cut cannot move"):
        return
    print("HYD AUTO BANK SECTION FOCAL PASS width_m=",q.width_m," banks=[",wide.left_span_m,",",wide.right_span_m,"] bounded=true unknown=true stale=true reorient=true locked=true")
    var t:=Trial.new()
    t.geo=g
    t.revision=0
    t.generation=1
    t.bank_recovery_enabled=true
    t._base=curve(40)
    t.base_model=Model.new()
    t.stock_ml=30000
    t.input_ml=30000
    t._requested=43
    t._bank_min_ticks=41
    t.initial_wide_limit=49
    var reason:="PORT_1_NO_DRY_BANK_WITHIN_OBSERVED_ENVELOPE"
    if not check(t._bank_retry(reason) and t.requests==[42] and not t.can_retry_wide() and t.conserved(),"lower cap above prefix"):
        return
    if not check(t._bank_retry(reason) and t.requests==[42,41],"adjacent cap retry"):
        return
    if not check(not t._bank_retry(reason) and t.status=="BASE_ONLY" and t.stock_ml==30000 and t.conserved(),"minimum retained without export"):
        return
    t.model=Model.new()
    t.profile=curve(86)
    t.limit_ticks=86
    t._requested=94
    t._bank_failed_ticks=2147483647
    t.status="READY"
    if not check(t._bank_retry(reason) and t.requests[-1]==90 and t.profile.ceiling_ticks==86 and t.stock_ml==30000,"smaller extension, no rollback"):
        return
    t.status="READY"
    t.limit_ticks=90
    t.profile=curve(90)
    if not check(t.expand() and t.requests[-1]==93,"do not repeat known rejected cap"):
        return
    t.status="READY"
    t.limit_ticks=93
    t.profile=curve(93)
    if not check(not t.expand() and t.reason=="OBSERVED_BANK_CAP_LIMIT" and t.conserved(),"no oscillation at bound"):
        return
    var count:=t.requests.size()
    if not check(not t._bank_retry("PORT_1_SDF_CELL_UNAVAILABLE") and t.requests.size()==count and t.conserved(),"unknown not bank recovery"):
        return
    print("HYD AUTO BANK CAP FOCAL PASS requests=",t.requests," preserved_stock_ml=",t.stock_ml," no_rollback=true no_retry_loop=true unknown_guard=true conserved=true")
    quit(0)
