extends SceneTree
const DRIVER=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const PARTITION=preload("res://scripts/hydraulics/hydraulic_variable_partition.gd")
const NATIVE_RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const ROUTE=preload("res://scripts/hydraulics/hydraulic_variable_route.gd")

class FakeGeo extends RefCounted:
    var revision:=3
    var generation:=7
    func _generation_matches(value: int) -> bool:
        return value==generation

class FakeModel extends RefCounted:
    func storage_section(revision: int,generation: int,h: float) -> Dictionary:
        if revision!=3 or generation!=7:
            return {"status":"STALE"}
        return {"status":"OBSERVED_STORAGE_SECTION","vertices":PackedVector3Array([Vector3(0,h,0),Vector3(1,h,0),Vector3(0,h,1)])}

class Bed extends RefCounted:
    var kind: String
    func _init(mode: String) -> void:
        kind=mode
    func _height(p: Vector2) -> float:
        var r:=absf(p.x)
        if kind=="unknown":
            return NAN
        if kind=="ridge":
            return 0.35
        if kind=="curved":
            # A fan direction (+/- 30 degrees) is open; the axial ray hits
            # the shoulder. The two sides descend from the same cut.
            if absf(p.y-0.57735*p.x)>0.12:
                return 0.4
            return -0.05*r
        # Lowest transverse point is an isolated local depression, not the
        # aligned saddle. A long plateau on the calibrated centre has
        # genuine descent on both sides only beyond 2.5 m.
        if absf(p.y)<0.12:
            return 0.1 if r<=2.5 else 0.02
        if absf(p.y+0.5)<0.10:
            return 0.2
        return 0.4

func _initialize() -> void:
    call_deferred("_run")

func check(ok: bool,label: String) -> bool:
    if not ok:
        printerr("HYD VARIABLE RECOVERY FAIL ",label)
    return ok

func section() -> Dictionary:
    return {"status":"OBSERVED_ADAPTIVE_SECTION","level_m":0.5,"sill_m":0.0,"anchor":Vector3(0,0.1,0),"forward":Vector2(1,0),"normal":Vector2(0,1),"step_m":0.25,"left":PackedFloat64Array([0.1,0.1,0.0,0.3,0.6]),"right":PackedFloat64Array([0.1,0.2,0.4,0.6])}

func observe(s: Dictionary,mode: String) -> Dictionary:
    var r:=ROUTE.new()
    if not r.begin(Bed.new(mode),s,{"approach":Vector3(-4,0,0),"downstream":Vector3(4,0,0)}):
        return r.result
    for i in 1000:
        if r.work(7,2000):
            break
    return r.result

func _run() -> void:
    var s:=section()
    var result:=observe(s,"long")
    var ok:=check(result.get("status")=="OBSERVED" and absf(float(result.get("control_m",-1))-0.1)<0.000001 and result.get("offset_m",INF)==0.0,"long centre witness "+str(result))
    if result.get("status")=="OBSERVED":
        var path: PackedVector3Array=result.path
        ok=check(path[0].x<=-2.5 and path[-1].x>=2.5 and result.outlet_index>2,"long path endpoints") and ok
        s.control_m=result.control_m
        var below:=DRIVER.port_rate(s,0.09)
        var above:=DRIVER.port_rate(s,0.3)
        ok=check(below.free_lps==0.0 and above.free_lps>0.0,"effective sill gating") and ok
    var ridge:=observe(s,"ridge")
    var unknown:=observe(s,"unknown")
    ok=check(ridge.status=="INCONCLUSIVE" and ridge.ridges>0 and unknown.status=="INCONCLUSIVE" and unknown.unknown>0,"ridge/unknown rejected") and ok
    var c:=section()
    c.left=PackedFloat64Array([0.0,0.2,0.4,0.6])
    c.right=c.left.duplicate()
    var curved:=observe(c,"curved")
    ok=check(curved.status=="OBSERVED" and absf(float(curved.control_m))<0.000001,"nonaxial descent "+str(curved)) and ok
    c.level_m=-0.1
    ok=check(observe(c,"ridge").status=="CLOSED","closed port") and ok
    print("HYD VARIABLE ROUTE FOCAL ","PASS" if ok else "FAIL"," long_control_m=",result.get("control_m")," long_samples=",result.get("samples")," curved=",curved.get("status")," ridge=",ridge.status," unknown=",unknown.status," closed=true")
    var v:=DRIVER.new()
    v.geo=FakeGeo.new()
    v.revision=3
    v.generation=7
    v.base_model=FakeModel.new()
    v._base={"revision":3,"generation":7,"floor_ticks":0,"ceiling_ticks":3,"capacity_ml":30000,"capacity_samples_ml":PackedInt64Array([0,10000,20000,30000])}
    v.stock_ml=10000
    v.input_ml=10000
    v.initial_ml=10000
    v.port_ml.resize(2)
    v.actual_lps.resize(2)
    v._remainder.resize(2)
    v.status="PORTS"
    v.source_lps=75.0
    var base_ok:=check(v.can_toggle_source(),"P allowed while measuring")
    v.source_on=true
    base_ok=check(v.base_tick() and v.stock_ml==17500 and v.water_vertices().size()==3,"fill during scan") and base_ok
    v._fail("PORT_LONGITUDINAL_WITNESS_1")
    base_ok=check(v.status=="BASE_ONLY" and v.source_on and v.can_toggle_source(),"failed port independent source") and base_ok
    for i in 10:
        base_ok=v.base_tick() and base_ok
    base_ok=check(v.stock_ml==30000 and v.input_ml==30000 and v.export_ml==0 and v.blocked_input_ml==2500 and v.conserved() and v.base_full(),"bounded fill and exact ledger") and base_ok
    v.geo.revision=4
    base_ok=check(not v.can_toggle_source() and not v.base_tick() and v.water_vertices().is_empty(),"stale base denied") and base_ok
    v._fail("SOURCE_EPOCH")
    base_ok=check(v.status=="INCONCLUSIVE" and not v.source_on and v.stock_ml==30000,"stale stock preserved") and base_ok
    print("HYD VARIABLE BASE RECOVERY FOCAL ","PASS" if base_ok else "FAIL"," stock_ml=",v.stock_ml," input_ml=",v.input_ml," export_ml=",v.export_ml," rejected_ml=",v.blocked_input_ml," stale_guard=true conserved=",v.conserved())
    var partition_ok:=_partition_and_rating()
    quit(0 if ok and base_ok and partition_ok else 1)

func _make_section(x: float,z: float) -> Dictionary:
    return {"status":"OBSERVED_ADAPTIVE_SECTION","level_m":0.5,"sill_m":0.0,"control_m":0.0,"anchor":Vector3(x,0,z),"forward":Vector2(1,0),"normal":Vector2(0,1),"step_m":0.5,"left":PackedFloat64Array([0,0.25,0.5]),"right":PackedFloat64Array([0,0.25,0.5])}

func _partition_and_rating() -> bool:
    # Two longitudinal nominations of the same shallow opening, plus a
    # separate parallel channel. Pure proximity would lose the third.
    var a:=_make_section(0,0)
    var b:=_make_section(0.5,0)
    var c:=_make_section(0,1.5)
    var sections: Array[Dictionary]=[a,b,c]
    var p:=PackedVector3Array([Vector3(-1,0,0),Vector3(0,0,0),Vector3(0.5,0,0),Vector3(2,0,0)])
    var other:=PackedVector3Array([Vector3(-1,0,1.5),Vector3(0,0,1.5),Vector3(2,0,1.5)])
    var paths: Array[PackedVector3Array]=[p,p,other]
    var groups:=PARTITION.groups(sections,paths)
    var ok:=check(groups==[[0,1],[2]],"mutual route aliases, parallel channel retained "+str(groups))
    b.control_m=0.3
    ok=check(PARTITION.groups(sections,paths).size()==3,"different control not merged") and ok
    # True rectangular native wetted face (width 1m, height 0.5m).
    # Its independent transverse survey can have any area; it cannot
    # inflate the source-connected native rating.
    var faces:=PackedFloat64Array([-0.5,0,0.5,0,0.5,0.5,0,-0.5,0,0.5,0.5,-0.5,0.5,0])
    var r:=NATIVE_RATING.prepare(faces,0.5)
    var low:=NATIVE_RATING.rate(r,0.25,0.0,0.5)
    var high:=NATIVE_RATING.rate(r,0.5,0.0,0.5)
    var expected:=1000.0*sqrt(9.81)*pow(2.0/3.0,1.5)*pow(0.5,1.5)
    ok=check(absf(high.free_lps-expected)<0.00001 and absf(high.area_m2-0.5)<0.00001 and high.free_lps>low.free_lps and NATIVE_RATING.rate(r,0.0,0.0,0.5).free_lps==0.0,"native critical integral "+str(high)) and ok
    ok=check(NATIVE_RATING.supports(faces,0.0,0.0,0.5) and not NATIVE_RATING.supports(faces,2.0,0.0,0.5) and NATIVE_RATING.prepare(faces,5.175).is_empty(),"native witness and receipt guards") and ok
    var gated:=faces.duplicate()
    gated[6]=0.4
    gated[13]=0.4
    var g:=NATIVE_RATING.prepare(gated,0.5)
    ok=check(NATIVE_RATING.rate(g,0.3,0.4,0.5).free_lps==0.0 and NATIVE_RATING.rate(g,0.45,0.4,0.5).free_lps>0.0,"connected activation gate") and ok
    var alias:=a.duplicate(true)
    alias.alias_of=0
    ok=check(DRIVER.port_rate(alias,0.5).free_lps==0.0,"alias cannot debit stock") and ok
    print("HYD VARIABLE CUT RECONCILIATION FOCAL ","PASS" if ok else "FAIL"," groups=",groups," area_m2=",high.area_m2," low_lps=",low.free_lps," high_lps=",high.free_lps," no_double_count=true")
    return ok
