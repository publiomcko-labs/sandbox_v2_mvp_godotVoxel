extends SceneTree
const VIEW=preload("res://scripts/hydraulics/hydraulic_implicit_view.gd")
const SECTION=preload("res://scripts/hydraulics/hydraulic_local_mouth.gd")
class Field extends RefCounted:
    var revision:=4
    var generation:=7
    var edit:=0
    var calls:=0
    var unknown:=false
    var small_only:=false
    var refused_large:=0
    var cavity:=false
    var bankless:=false
    func _generation_matches(g: int) -> bool:
        return g==generation
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        calls+=1
        if unknown:
            return {"available":false}
        if small_only and size!=Vector3i(2,2,2):
            refused_large+=1
            return {"available":false}
        var bytes:=PackedByteArray()
        bytes.resize(2*size.x*size.y*size.z)
        for z in range(size.z):
            for x in range(size.x):
                var t:=absf(float(origin.z+z))
                var h:=10.0 if bankless else 10.0+0.5*t
                # Edits change the central column only; outside the cut
                # impact zone the original SDF lattice is identical.
                if t<=1.0 and absi(origin.x+x)<=1:
                    if edit==1: h-=0.5
                    if edit==2: h+=2.0
                    if edit==3 and t==0.0: h+=2.0
                    if edit==4 and origin.z+z==0: h+=2.0
                    if edit==4 and origin.z+z==1: h-=0.25
                for y in range(size.y):
                    var sdf:=float(origin.y+y)-h
                    if cavity and origin.y+y==9:
                        sdf=0.5
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),clampi(roundi(sdf*64.0),-32767,32767))
        return {"available":true,"origin":origin,"size":size,"revision":revision,"generation":generation,"bytes":bytes}

func observe(s: RefCounted,level: float=NAN) -> Dictionary:
    if is_finite(level):
        s.request_absolute(level)
    for i in range(4096):
        if s.work(16,100000):
            break
    return s.wet_estimate()

func _initialize() -> void:
    call_deferred("_run")

func _run() -> void:
    var geo:=Field.new()
    var job:=SECTION.new()
    var mouth: Dictionary={"status":"OBSERVED_LOCAL_RIM","position":Vector3(0,10,0),"approach":Vector3(-1,9.5,0),"downstream":Vector3(1,9.5,0),"authorized":false,"certified":false}
    var ok:=job.open_anchor(geo,mouth,4,7)
    var q1:=observe(job,10.25)
    var q2:=observe(job,10.75)
    var q0:=observe(job,9.75)
    ok=ok and q1.get("free_lps",0)>0 and q2.get("free_lps",0)>q1.get("free_lps",0) and q0.get("free_lps",-1)==0
    var old:=observe(job,10.75)
    var before: int=geo.calls
    var anchor: Vector3=job.result().anchor
    geo.revision+=1
    var far: String=job.apply_epoch(5,7,[{"revision":5,"bounds":AABB(Vector3(100,8,100),Vector3(3,3,3))}])
    ok=ok and far=="DISJOINT_REUSED" and geo.calls==before and job.wet_estimate()==old
    var dirty:=AABB(Vector3(-1,8,-1),Vector3(3,5,3))
    geo.revision+=1
    geo.edit=1
    ok=ok and job.wet_estimate().status=="INCONCLUSIVE"
    var patch: String=job.apply_epoch(6,7,[{"revision":6,"bounds":dirty}])
    var carve:=observe(job)
    var cut: Dictionary=job.result()
    ok=ok and patch=="LOCAL_PATCH" and carve.get("free_lps",0)>old.get("free_lps",0) and cut.anchor==anchor and cut.level_m==10.75 and absf(cut.sill_m-9.5)<0.0001 and geo.calls>before
    geo.revision+=1
    geo.edit=2
    job.apply_epoch(7,7,[{"revision":7,"bounds":dirty}])
    var shut:=observe(job)
    ok=ok and shut.get("free_lps",-1)==0 and job.result().sill_m>=10.75
    geo.revision+=1
    geo.edit=3
    job.apply_epoch(8,7,[{"revision":8,"bounds":dirty}])
    var split:=observe(job)
    ok=ok and split.status=="INCONCLUSIVE" and job.result().reason=="SECTION_SPLIT_NEEDS_TOPOLOGY"
    geo.revision+=1
    geo.edit=4
    # Asymmetric one-side opening: right shoulder stays open while the
    # original anchor is blocked. The opposite shoulder also wets at
    # 10.75, so lower the controlled level to isolate the right interval.
    job.apply_epoch(9,7,[{"revision":9,"bounds":dirty}])
    var shoulder:=observe(job,10.4)
    ok=ok and shoulder.get("free_lps",0)>0 and job.result().crest.y>10.4 and job.result().anchor==anchor
    geo.generation+=1
    geo.unknown=true
    var reset: String=job.apply_epoch(9,8,[])
    var unavailable:=observe(job)
    ok=ok and reset=="LOCAL_RECAPTURE" and unavailable.status=="INCONCLUSIVE"
    geo.unknown=false
    geo.revision+=2
    var gap: String=job.apply_epoch(11,8,[{"revision":11,"bounds":dirty}])
    ok=ok and gap=="LOCAL_RECAPTURE" and observe(job).status=="OBSERVED_LOCAL_ESTIMATE"
    # Recovery: the exact near-sill unit cells are available even if
    # large SDF tile/page captures are rejected by the streaming gate.
    var short:=Field.new()
    short.small_only=true
    var sj:=SECTION.new()
    ok=ok and sj.open_anchor(short,mouth,4,7)
    var narrow:=observe(sj,10.25)
    var raised:=observe(sj,10.75)
    ok=ok and short.refused_large>0 and absf(narrow.get("free_lps",0)-q1.get("free_lps",0))<0.001 and absf(raised.get("free_lps",0)-q2.get("free_lps",0))<0.001 and sj.result().anchor==anchor
    # Do not pass a real cavity/overhang as a bank or replace an unknown
    # cell with a zero rate. Open transverse section is not an outlet.
    var cavity_field:=Field.new()
    cavity_field.cavity=true
    var cj:=SECTION.new()
    ok=ok and cj.open_anchor(cavity_field,mouth,4,7)
    var cavity_q:=observe(cj,10.25)
    var cavity_reason: String=cj.result().reason
    ok=ok and cavity_q.status=="INCONCLUSIVE" and cavity_reason=="OVERHANG_OR_CAVITY_IN_LOCAL_BAND"
    var unknown_field:=Field.new()
    unknown_field.unknown=true
    var uj:=SECTION.new()
    ok=ok and uj.open_anchor(unknown_field,mouth,4,7)
    var missing:=observe(uj,10.25)
    var unknown_reason: String=uj.result().reason
    ok=ok and missing.status=="INCONCLUSIVE" and unknown_reason=="SDF_CELL_UNAVAILABLE" and uj.result().capture_size==Vector3i(2,2,2)
    var flat:=Field.new()
    flat.bankless=true
    var fj:=SECTION.new()
    ok=ok and fj.open_anchor(flat,mouth,4,7)
    var open:=observe(fj,10.25)
    var bankless_reason: String=fj.result().reason
    ok=ok and open.status=="INCONCLUSIVE" and bankless_reason=="NO_DRY_BANK_WITHIN_LOCAL_32M"
    # Head preview uses only a horizontal cap. The old DOM shell and cap
    # are separately hideable; no vertical blue faces are generated.
    var top:=PackedVector3Array([Vector3(0,10,0),Vector3(1,10,0),Vector3(0,10,1)])
    var plane:=SECTION.flat_preview(top,10.75)
    var presented:=plane.size()==top.size()
    for i in range(plane.size()):
        presented=presented and plane[i]==Vector3(top[i].x,10.75,top[i].z)
    var view:=VIEW.new()
    root.add_child(view)
    var shell:=PackedVector3Array([Vector3(0,9,0),Vector3(1,10,0),Vector3(0,10,0)])
    presented=presented and view.append_shell(shell) and view.append_top(top,160)
    view.set_search_visible(false)
    for node in view.get_children():
        presented=presented and not node.visible
    view.queue_free()
    ok=ok and presented
    print("HYD LOCAL RECOVERY FOCAL ","PASS" if ok else "FAIL"," minimal_cells=",short.refused_large," q_high=",raised.get("free_lps")," cavity=",cavity_reason," unknown=",unknown_reason," bankless=",bankless_reason," single_flat_plane=",presented)
    print("HYD LOCAL MOUTH FOCAL ","PASS" if ok else "FAIL"," q_low=",q1," q_high=",q2," carved=",carve," closed=",shut," split=",split," shoulder=",shoulder," disjoint=",far," reset=",reset," gap=",gap," anchor=",anchor," reads=",geo.calls)
    quit(0 if ok else 1)
