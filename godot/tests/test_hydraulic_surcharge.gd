extends SceneTree
const SURCHARGE := preload("res://scripts/hydraulics/hydraulic_surcharge.gd")
const FIXTURE := preload("res://scripts/hydraulics/hydraulic_network_merge_fixture.gd")

class Field:
    extends RefCounted
    var revision:=1
    var generation:=7
    var overhang:=false
    var missing:=false
    var fixture:=false
    func _generation_matches(g: int) -> bool:
        return g==generation
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        if missing:
            return {}
        var data:=PackedByteArray()
        data.resize(2*size.x*size.y*size.z)
        for z in range(size.z):
            for x in range(size.x):
                for y in range(size.y):
                    var value: int=-100+100*y if not overhang else 100-100*y
                    if fixture:
                        value=clampi(roundi(64.0*(origin.y+y-FIXTURE.height(origin.x+x,origin.z+z))),-32767,32767)
                    data.encode_s16(2*((z*size.x+x)*size.y+y),value)
        return {"available":true,"origin":origin,"size":size,"revision":revision,"generation":generation,"bytes":data}

# Simulates the public retained native receipt contract without a custom DLL.
# Drawing scratch is destroyed separately; profile/section remain available.
class RetainedModel extends RefCounted:
    var vertices:=PackedVector3Array()
    var generation:=7
    var revision:=1
    var capacity:=1000000
    var ceiling:=15
    var section_valid:=true
    func water_profile(r: int,g: int) -> Dictionary:
        if r!=revision or g!=generation:
            return {"status":"STALE"}
        return {"status":"OBSERVED_PROFILE","implicit_sdf":true,"revision":r,"generation":g,"authorized":false,"certified":false,"capacity_ml":capacity,"ceiling_ticks":ceiling}
    func water_section(r: int,g: int,h: float) -> Dictionary:
        if r!=revision or g!=generation or h!=float(ceiling)/16.0 or not section_valid:
            return {"status":"STALE"}
        return {"status":"OBSERVED_WATER_SECTION","revision":r,"generation":g,"authorized":false,"certified":false,"height_m":h,"vertices":vertices}

func _base(stock: int,cap: float) -> Dictionary:
    return {"status":"EXPERIMENTAL","source_only":true,"full":true,"conserved":true,"authorized":false,"certified":false,"transfer_authorized":false,"source_ml":stock,"source_capacity_ml":stock,"total_ml":stock,"input_ml":stock,"source_height_m":cap,"link_count":0,"pending_ml":0,"transit_ml":0,"basins":[{"stock_ml":stock,"capacity_ml":stock,"height_m":cap}]}

func _retired_regression(field: Field,top: PackedVector3Array) -> bool:
    var model:=RetainedModel.new()
    model.vertices=top.duplicate()
    var scratch:=top.duplicate()
    scratch.clear()
    var base:=_base(1000000,0.9375)
    var empty:=SURCHARGE.capture_planform(field,scratch,0.9375,1.25,1,7)
    var proof:=SURCHARGE.capture_full_source(field,model,base,1.25,1,7)
    if empty.get("reason")!="SOURCE_SECTION_EMPTY_OR_MALFORMED" or proof.get("status")!="OBSERVED_FIXED_PLANFORM" or proof.vertices!=top or proof.area_m2!=16.0:
        return false
    var bad:=base.duplicate(true)
    bad.source_ml=999999
    if SURCHARGE.capture_full_source(field,model,bad,1.25,1,7).get("reason")!="SOURCE_LEDGER_NOT_FULL":
        return false
    bad=base.duplicate(true)
    bad.source_height_m=0.875
    if SURCHARGE.capture_full_source(field,model,bad,1.25,1,7).get("reason")!="SOURCE_LEVEL_MISMATCH":
        return false
    model.capacity=1000001
    if SURCHARGE.capture_full_source(field,model,base,1.25,1,7).get("reason")!="SOURCE_PROFILE_MISMATCH":
        return false
    model.capacity=1000000
    model.section_valid=false
    if SURCHARGE.capture_full_source(field,model,base,1.25,1,7).get("reason")!="SOURCE_SECTION_MISMATCH":
        return false
    model.section_valid=true
    if SURCHARGE.capture_full_source(field,model,base,1.25,1,8).get("reason")!="SOURCE_PROFILE_MISMATCH":
        return false
    print("HYD SURCHARGE RETIRED CONTRACT PASS transient_vertices=",scratch.size()," retained_vertices=",proof.vertices.size()," stale=true mismatch=true")
    return true

# Owner focal uses the actual existing DLL, independently of the runtime's
# draw lifecycle. Retire the search, clear its scratch pages, fill the
# native source ledger, extract its retained section and check surcharge.
func _native_retired() -> bool:
    var field:=Field.new()
    field.fixture=true
    var origin:=Vector3i(-40,-3,-35)
    var size:=Vector3i(81,24,76)
    var capture:=field.capture_field(origin,size)
    var producer: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    var result: Dictionary=producer.begin_implicit(capture.bytes,origin,size,1,7,FIXTURE.center(0),231)
    if result.get("status")!="PENDING":
        return false
    for i in range(30000):
        result=producer.step_implicit(1,7,256,2000)
        if result.get("status")!="PENDING":
            break
    if result.get("status")!="READY":
        print("HYD SURCHARGE NATIVE DISCOVERY ",result)
        return false
    var model: RefCounted=producer.implicit_water_model(1,7)
    if not is_instance_valid(model):
        return false
    var scratch:=PackedVector3Array()
    var cursor:=0
    while cursor<int(result.admitted):
        var page: Dictionary=producer.implicit_geometry_page(1,7,cursor,512)
        if page.get("status")!="OBSERVED_GEOMETRY" or int(page.get("cursor",0))<=cursor:
            return false
        scratch.append_array(page.top)
        cursor=int(page.cursor)
    var previous_count:=scratch.size()
    if previous_count<=0:
        return false
    producer.cancel_session()
    producer=null
    scratch.clear()
    var profile: Dictionary=model.water_profile(1,7)
    var flow: RefCounted=ClassDB.instantiate("HydraulicLinkPreview")
    if not flow.configure_implicit_cascade(model,2) or flow.input(1,int(profile.capacity_ml))!=0:
        return false
    for i in range(500):
        if flow.state().full:
            break
        if not flow.step():
            return false
    var base: Dictionary=flow.state()
    var proof:=SURCHARGE.capture_full_source(field,model,base,14.75,1,7)
    if proof.get("status")!="OBSERVED_FIXED_PLANFORM" or proof.vertices.is_empty() or absf(float(proof.cap_m)-14.4375)>0.00001:
        var diagnostic:=proof.duplicate()
        diagnostic.erase("vertices")
        print("HYD SURCHARGE NATIVE RETIRED DIAGNOSTIC ",diagnostic)
        return false
    var sections: Array[Dictionary]=[]
    for x in [-5.0,5.0]:
        var heights:=PackedFloat64Array([14.5,14.75,15.0])
        sections.append({"status":"OBSERVED_SECTION","revision":1,"generation":7,"crest":Vector3(x,14.5,-8),"step_m":0.5,"max_head_m":0.5,"left":heights,"right":heights,"authorized":false,"certified":false})
    var core:=SURCHARGE.new()
    if not core.begin(proof,proof.vertices,int(base.source_ml),sections,1,7) or not core.step(20000,1,7) or not core.state().conserved or flow.state()!=base:
        return false
    print("HYD SURCHARGE RETIRED NATIVE PASS transient_vertices=",scratch.size()," discovery_vertices=",previous_count," retained_vertices=",proof.vertices.size()," area_m2=",proof.area_m2," base_ml=",base.source_ml," conserved=true")
    return true

func fail(msg: String) -> void:
    printerr("HYD SURCHARGE FOCAL FAIL ",msg)
    quit(1)

func section(x: float,wide: bool=false) -> Dictionary:
    var heights:=PackedFloat64Array([1.0,1.5,2.0] if not wide else [1.0,1.25,1.5,2.0])
    return {"status":"OBSERVED_SECTION","revision":1,"generation":7,"crest":Vector3(x,1,0),"step_m":0.5,"max_head_m":0.5,"left":heights,"right":heights,"authorized":false,"certified":false}

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var top:=PackedVector3Array([Vector3(0,0.9375,0),Vector3(0,0.9375,4),Vector3(4,0.9375,0),Vector3(4,0.9375,0),Vector3(0,0.9375,4),Vector3(4,0.9375,4)])
    var field:=Field.new()
    var p:=SURCHARGE.capture_planform(field,top,0.9375,1.25,1,7)
    if p.get("status")!="OBSERVED_FIXED_PLANFORM" or p.area_m2!=16.0:
        fail("area"); return
    field.overhang=true
    if SURCHARGE.capture_planform(field,top,0.9375,1.25,1,7).get("reason")!="SDF_NONMONOTONE_Y":
        fail("overhang"); return
    field.overhang=false
    field.missing=true
    if SURCHARGE.capture_planform(field,top,0.9375,1.25,1,7).get("reason")!="SDF_CAPTURE_UNAVAILABLE":
        fail("unknown"); return
    field.missing=false
    if SURCHARGE.capture_planform(field,top,0.9375,1.25,1,8).get("reason")!="SDF_CAPTURE_MISMATCH":
        fail("stale"); return
    # Same fixture SDF equation as the alpha source, narrow sub-crest
    # diamond witness (not a substitute for native exact footprint).
    field.fixture=true
    var fixture_top:=PackedVector3Array([Vector3(-4.875,14.4375,-8),Vector3(0,14.4375,-12.875),Vector3(4.875,14.4375,-8),Vector3(-4.875,14.4375,-8),Vector3(4.875,14.4375,-8),Vector3(0,14.4375,-3.125)])
    var fixture_proof:=SURCHARGE.capture_planform(field,fixture_top,14.4375,14.75,1,7)
    if fixture_proof.get("status")!="OBSERVED_FIXED_PLANFORM" or absf(float(fixture_proof.area_m2)-47.53125)>0.0001:
        fail("fixture envelope"); return
    field.fixture=false
    if not _retired_regression(field,top):
        fail("retired receipt"); return
    if "--require-retired-native" in OS.get_cmdline_user_args():
        if not ClassDB.class_exists("DomainSnapshotProbe") or not ClassDB.class_exists("HydraulicLinkPreview") or not _native_retired():
            fail("retired native"); return
    var sections: Array[Dictionary]=[section(-1),section(1)]
    var core:=SURCHARGE.new()
    if not core.begin(p,top,1000000,sections,1,7):
        fail("begin"); return
    if not core.step(1000000,1,7) or core.state().exported_ml!=0 or core.state().head_m!=0.0:
        fail("precrest"); return
    var before:=core.state()
    if core.step(20000,1,8) or core.step(-1,1,7) or core.state()!=before:
        fail("stale or invalid transaction mutation"); return
    for i in range(4000):
        if not core.step(20000,1,7):
            fail("rise"); return
        if core.state().head_m>=0.18:
            break
    var peak:=core.state()
    if peak.head_m<0.18 or peak.port_lps[0]<=0.0 or absi(peak.port_ml[0]-peak.port_ml[1])>1 or peak.rejected_ml!=0:
        fail("symmetric discharge"); return
    for i in range(10000):
        if not core.step(0,1,7):
            fail("drain"); return
        if core.state().head_m<=0.12:
            break
    var drained:=core.state()
    if drained.head_m>0.12 or drained.input_ml!=peak.input_ml or drained.stock_ml>=peak.stock_ml or drained.exported_ml<=peak.exported_ml or not drained.conserved or drained.stock_ml+drained.exported_ml!=drained.input_ml:
        fail("drain invariant"); return
    var unequal:=SURCHARGE.new()
    var ports: Array[Dictionary]=[section(-1),section(1,true)]
    if not unequal.begin(p,top,1000000,ports,1,7) or not unequal.step(10000000,1,7):
        fail("unequal"); return
    var capped:=unequal.state()
    if capped.rejected_ml<=0 or capped.head_m>0.25 or capped.port_lps[1]<=capped.port_lps[0] or not capped.conserved:
        fail("bound/unequal"); return
    var vertices:=core.water()
    if vertices.size()!=top.size() or absf(vertices[0].y-float(drained.level_m))>0.0002:
        fail("render section"); return
    print("HYD SURCHARGE FOCAL PASS area_m2=",p.area_m2," peak_head_m=",peak.head_m," final_head_m=",drained.head_m," export_ml=",drained.exported_ml," ports_ml=",drained.port_ml," input_ml=",drained.input_ml," fixture_sdf=true stale=true overhang=true unknown=true conserved=true")
    quit()
