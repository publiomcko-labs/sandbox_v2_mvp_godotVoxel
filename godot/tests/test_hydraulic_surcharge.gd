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

func fail(msg: String) -> void:
    printerr("HYD SURCHARGE FOCAL FAIL ",msg)
    quit(1)

func section(x: float,wide: bool=false) -> Dictionary:
    var heights:=PackedFloat64Array([1.0,1.5,2.0] if not wide else [1.0,1.25,1.5,2.0])
    return {"status":"OBSERVED_SECTION","revision":1,"generation":7,"crest":Vector3(x,1,0),"step_m":0.5,"max_head_m":0.5,"left":heights,"right":heights,"authorized":false,"certified":false}

func _initialize() -> void:
    var top:=PackedVector3Array([Vector3(0,0.9375,0),Vector3(0,0.9375,4),Vector3(4,0.9375,0),Vector3(4,0.9375,0),Vector3(0,0.9375,4),Vector3(4,0.9375,4)])
    var field:=Field.new()
    var p:=SURCHARGE.capture_planform(field,top,0.9375,1.25,1,7)
    if p.is_empty() or p.area_m2!=16.0:
        fail("area"); return
    field.overhang=true
    if not SURCHARGE.capture_planform(field,top,0.9375,1.25,1,7).is_empty():
        fail("overhang"); return
    field.overhang=false
    field.missing=true
    if not SURCHARGE.capture_planform(field,top,0.9375,1.25,1,7).is_empty():
        fail("unknown"); return
    field.missing=false
    if not SURCHARGE.capture_planform(field,top,0.9375,1.25,1,8).is_empty():
        fail("stale"); return
    # Same fixture SDF equation as the alpha source, narrow sub-crest
    # diamond witness (not a substitute for native exact footprint).
    field.fixture=true
    var fixture_top:=PackedVector3Array([Vector3(-4.875,14.4375,-8),Vector3(0,14.4375,-12.875),Vector3(4.875,14.4375,-8),Vector3(-4.875,14.4375,-8),Vector3(4.875,14.4375,-8),Vector3(0,14.4375,-3.125)])
    var fixture_proof:=SURCHARGE.capture_planform(field,fixture_top,14.4375,14.75,1,7)
    if fixture_proof.is_empty() or absf(float(fixture_proof.area_m2)-47.53125)>0.0001:
        fail("fixture envelope"); return
    field.fixture=false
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
