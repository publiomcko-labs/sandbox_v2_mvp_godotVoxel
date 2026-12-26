extends SceneTree
const SECTION=preload("res://scripts/hydraulics/hydraulic_adaptive_mouth.gd")

# SDF16 field, independently defined at the integer lattice. The tests
# exercise the same byte indexing and bilinear XZ/vertical root as real terrain.
class Field extends RefCounted:
    var revision:=4
    var generation:=7
    var changed:=false
    var unknown:=false
    var overhang:=false
    var high_overhang:=false
    var wide:=false
    var diagonal:=false
    var disjoint:=false
    var calls:=0
    func _generation_matches(g: int) -> bool:
        return g==generation
    func height(x: int,z: int) -> float:
        var s:=float(z-x) if diagonal else float(z)
        if disjoint:
            return 10.0+0.5*absf(s) if absf(s)<=2.0 else 10.25 if absf(s)<=4.0 else 13.0
        var scale:=0.125 if wide else 0.5 if s<0.0 else 0.25 if changed else 0.75
        return 10.0+scale*absf(s)
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        calls+=1
        if unknown and origin.z+size.z>6:
            return {"available":false}
        var bytes:=PackedByteArray()
        bytes.resize(2*size.x*size.y*size.z)
        for z in range(size.z):
            for x in range(size.x):
                var h:=height(origin.x+x,origin.z+z)
                for y in range(size.y):
                    var wy:=float(origin.y+y)
                    var d:=wy-h
                    if overhang:
                        d=minf(d,absf(wy-14.0)-0.9)
                    if high_overhang:
                        d=minf(d,absf(wy-18.0)-0.9)
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),clampi(roundi(d*64.0),-32767,32767))
        return {"available":true,"origin":origin,"size":size,"revision":revision,"generation":generation,"bytes":bytes}

func mouth(f: Field,diag: bool=false) -> Dictionary:
    var dir:=Vector3(1,0,1) if diag else Vector3.RIGHT
    return {"status":"OBSERVED_LOCAL_RIM","revision":f.revision,"generation":f.generation,"authorized":false,"certified":false,"position":Vector3(0,10,0),"approach":Vector3(0,9.5,0)-dir,"downstream":Vector3(0,9.5,0)+dir,"launch_direction":dir}

func observe(s: RefCounted,h: float) -> Dictionary:
    if not s.request(10.0+h):
        return {}
    for i in range(4096):
        if s.work(16,100000):
            break
    return s.result()

func close_to(a: float,b: float,e: float=0.0001) -> bool:
    return absf(a-b)<e

func _initialize() -> void:
    var f:=Field.new()
    var s:=SECTION.new()
    var ok:=s.begin(f,mouth(f),4,7)
    var first:=observe(s,0.25)
    var a: Dictionary=s.evaluate(10.25,10.0)
    var calls_before:int=f.calls
    var second:=observe(s,1.25)
    var b: Dictionary=s.evaluate(11.25,10.0)
    var sub: Dictionary=s.evaluate(11.25,11.1)
    var reverse: Dictionary=s.evaluate(11.1,11.25)
    var equal: Dictionary=s.evaluate(11.25,11.25)
    var beyond: Dictionary=s.evaluate(11.26,10.0)
    # analytic asymmetric V for the cardinal cut
    var width:=1.25*(1.0/0.5+1.0/0.75)
    var q:=1000.0*sqrt(9.81)*pow(2.0/3.0,1.5)*0.4*pow(1.25,2.5)*(1.0/0.5+1.0/0.75)
    ok=ok and first.get("status")=="OBSERVED_ADAPTIVE_SECTION" and second.get("status")=="OBSERVED_ADAPTIVE_SECTION" and b.get("status")=="OBSERVED_LOCAL_ESTIMATE" and close_to(b.get("width_m",0),width) and close_to(b.get("area_m2",0),width*1.25*0.5) and close_to(b.get("free_lps",0),q,0.001) and b.width_m>a.width_m and b.free_lps>a.free_lps and sub.q_lps>0 and sub.q_lps<b.free_lps and close_to(reverse.q_lps,-sub.q_lps) and equal.q_lps==0 and beyond.get("status")=="INCONCLUSIVE" and f.calls>=calls_before
    var prior: int=f.calls
    observe(s,0.5)
    ok=ok and f.calls==prior
    print("HYD ADAPTIVE CARDINAL ", "PASS" if ok else "FAIL"," first=",a," high=",b," submerged=",sub.q_lps," reads=",f.calls)
    # Edit invalidates all cached geometry and rate immediately; rebuild.
    f.revision+=1
    f.generation+=1
    f.changed=true
    ok=ok and s.result().status=="INCONCLUSIVE" and s.evaluate(10.5,10.0).status=="INCONCLUSIVE"
    var n:=SECTION.new()
    ok=n.begin(f,mouth(f),5,8) and ok
    observe(n,1.25)
    var after: Dictionary=n.evaluate(11.25,10.0)
    ok=ok and after.get("width_m",0)>b.width_m and after.get("free_lps",0)>b.free_lps
    print("HYD ADAPTIVE EDIT ", "PASS" if ok else "FAIL"," before_width=",b.width_m," after_width=",after.get("width_m")," stale=true")
    # Diagonal and irregular transverse profile, extension far above 50 cm.
    var d:=Field.new()
    d.diagonal=true
    var ds:=SECTION.new()
    ok=ds.begin(d,mouth(d,true),4,7) and ok
    var diag:=observe(ds,2.0)
    var dr: Dictionary=ds.evaluate(12.0,10.0)
    ok=ok and diag.get("status")=="OBSERVED_ADAPTIVE_SECTION" and absf(diag.normal.x)>0.6 and absf(diag.normal.y)>0.6 and dr.get("width_m",0)>0 and dr.get("free_lps",0)>0
    print("HYD ADAPTIVE DIAGONAL ", "PASS" if ok else "FAIL"," normal=",diag.get("normal")," width=",dr.get("width_m")," head=2.0")
    # Wider profile forces incremental SDF capture; an unloaded bank cannot
    # be fabricated, and a second air/solid crossing cannot pass.
    var w:=Field.new()
    w.wide=true
    var ws:=SECTION.new()
    ok=ws.begin(w,mouth(w),4,7) and ok
    observe(ws,0.25)
    calls_before=w.calls
    var ext:=observe(ws,1.5)
    ok=ok and ext.status=="OBSERVED_ADAPTIVE_SECTION" and w.calls>calls_before
    var u:=Field.new()
    u.wide=true
    u.unknown=true
    var us:=SECTION.new()
    ok=us.begin(u,mouth(u),4,7) and ok
    var missing:=observe(us,1.5)
    ok=ok and missing.get("status")=="INCONCLUSIVE" and us.evaluate(11.5,10.0).status=="INCONCLUSIVE"
    var o:=Field.new()
    o.overhang=true
    var os:=SECTION.new()
    ok=not os.begin(o,mouth(o),4,7) and ok
    var tall:=Field.new()
    tall.high_overhang=true
    var ts:=SECTION.new()
    ok=ts.begin(tall,mouth(tall),4,7) and ok
    var shallow:=observe(ts,0.25)
    ok=ok and shallow.get("status")=="OBSERVED_ADAPTIVE_SECTION"
    ok=not ts.request(18.0) and ok
    ok=ok and ts.result().status=="INCONCLUSIVE"
    var epoch:=Field.new()
    var es:=SECTION.new()
    ok=es.begin(epoch,mouth(epoch),4,7) and ok
    observe(es,0.25)
    epoch.generation+=1
    ok=ok and es.result().status=="INCONCLUSIVE" and es.evaluate(10.25,10.0).status=="INCONCLUSIVE"
    var island:=Field.new()
    island.disjoint=true
    var ins:=SECTION.new()
    ok=ins.begin(island,mouth(island),4,7) and ok
    observe(ins,0.75)
    var disconnected: Dictionary=ins.evaluate(10.75,10.0)
    ok=ok and close_to(disconnected.get("width_m",0),3.0)
    print("HYD ADAPTIVE FOCAL ", "PASS" if ok else "FAIL"," extension=",ext.get("new_reads")," unknown=",missing.get("reason")," stale=true epoch=true overhang=true vertical_extension_guard=true disconnected_width=",disconnected.get("width_m")," no_authority=true")
    quit(0 if ok else 1)
