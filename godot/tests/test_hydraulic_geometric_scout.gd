extends SceneTree
const SCOUT=preload("res://scripts/hydraulics/hydraulic_geometric_scout.gd")
const OVERFLOW=preload("res://scripts/hydraulics/hydraulic_overflow_launch.gd")

class Field extends RefCounted:
    var revision:=0
    var variant:="VALLEY"
    var epoch:=17
    var captures:=0
    var modified:=false
    var small_only:=false
    func _generation_matches(g: int) -> bool:
        return g==epoch
    func raw(p: Vector3i) -> int:
        var surface:=0.25*absf(p.x-4)+0.5*absf(p.z-2)
        if variant=="RIDGE":
            # A lower but unreachable valley lies behind a raised ridge.
            surface=absf(p.x)*0.5 if p.x<=1 else 4.0 if p.x==2 else -2.0+0.25*absf(p.x-5)
        elif variant=="CAVE":
            # Below the first solid roof there is air again.
            if p.y<=-2:
                return 1000 if p.y>=-5 else -1000
        elif variant=="NEGATIVE":
            surface=0.25*absf(p.x+4)+0.5*absf(p.z+2)
        return roundi((float(p.y)-surface)*1000.0)+(1 if modified else 0)
    func capture_field(origin: Vector3i,size: Vector3i) -> Dictionary:
        captures+=1
        if variant=="UNKNOWN" or (small_only and size!=Vector3i(2,2,2)):
            return {"available":false}
        var bytes:=PackedByteArray()
        bytes.resize(size.x*size.y*size.z*2)
        for z in size.z:
            for x in size.x:
                for y in size.y:
                    bytes.encode_s16(2*((z*size.x+x)*size.y+y),raw(origin+Vector3i(x,y,z)))
        return {"available":true,"revision":revision,"generation":epoch,"origin":origin,"size":size,"bytes":bytes}

func _run(job: RefCounted,ops: int=4) -> Dictionary:
    for i in 10000:
        var r: Dictionary=job.work(ops,20000)
        if r.status!="PENDING":
            return r
    return {"status":"TIMEOUT"}

func _require(ok: bool,message: String) -> bool:
    if not ok:
        printerr("HYD GEOMETRIC SCOUT FAIL ",message)
        quit(1)
    return ok

func _initialize() -> void:
    var geo:=Field.new()
    var a:=SCOUT.new()
    var start:=Vector3(0,2.12,0)
    if not _require(a.begin(geo,start,0,17),"begin"):return
    var r:=_run(a)
    if not _require(r.status=="OBSERVED_GEOMETRIC_DESCENT" and r.rest.distance_to(Vector3(4,0.12,2))<0.14 and not r.minimum_proven and not r.physical_route and not r.authorized and not r.certified,"valley "+str(r)):return
    var trace: PackedVector3Array=r.trace
    if not _require(trace[0]==start and trace[-1]==r.rest and r.captures==geo.captures and r.captures<r.samples,"trace/cache"):return
    for i in range(1,trace.size()):
        var delta:=trace[i]-trace[i-1]
        var axes:=int(absf(delta.x)>0.00001)+int(absf(delta.y)>0.00001)+int(absf(delta.z)>0.00001)
        if not _require(axes<=1 and delta.y<=0.00001,"non-axis/upward segment"):return
    print("HYD GEOMETRIC SCOUT VALLEY PASS rest=",r.rest," moves=",r.moves," samples=",r.samples," captures=",r.captures," peak_us=",r.peak_work_us," physical_route=false")
    var b:=SCOUT.new()
    b.begin(geo,start,0,17)
    var serial:=_run(b,1)
    if not _require(serial.status==r.status and serial.trace==r.trace,"budget-dependent route"):return
    geo=Field.new()
    geo.variant="RIDGE"
    b=SCOUT.new()
    b.begin(geo,Vector3(-1,0.62,0),0,17)
    var ridge:=_run(b)
    if not _require(ridge.status=="OBSERVED_GEOMETRIC_DESCENT" and absf(ridge.rest.x)<0.15 and ridge.rest.y>0.0,"ridge crossed "+str(ridge)):return
    geo=Field.new()
    geo.variant="CAVE"
    b=SCOUT.new()
    b.begin(geo,start,0,17)
    var cave:=_run(b)
    if not _require(cave.status==r.status and cave.trace==r.trace and cave.rest.y>=0.0,"cavity crossed"):return
    geo=Field.new()
    geo.variant="NEGATIVE"
    geo.small_only=true
    b=SCOUT.new()
    b.begin(geo,start,0,17)
    var negative:=_run(b)
    if not _require(negative.status=="OBSERVED_GEOMETRIC_DESCENT" and negative.rest.distance_to(Vector3(-4,0.12,-2))<0.14,"signed/small tile "+str(negative)):return
    geo=Field.new()
    geo.variant="UNKNOWN"
    b=SCOUT.new()
    b.begin(geo,start,0,17)
    if not _require(_run(b).status=="INCONCLUSIVE","unknown"):return
    geo=Field.new()
    b=SCOUT.new()
    b.begin(geo,start,0,17)
    b.work(1,20000)
    geo.revision=1
    if not _require(_run(b).reason=="STALE","revision"):return
    geo=Field.new()
    b=SCOUT.new()
    b.begin(geo,start,0,17)
    b.work(1,20000)
    geo.epoch=18
    if not _require(_run(b).reason=="STALE","generation"):return
    geo=Field.new()
    b=SCOUT.new()
    b.begin(geo,start,0,17)
    for i in 10000:
        var progress: Dictionary=b.work(1,20000)
        if progress.get("phase")=="VERIFY":
            geo.modified=true
            break
        if progress.status!="PENDING":
            break
    if not _require(_run(b).reason=="SDF_REVALIDATION_CHANGED","changed field"):return
    print("HYD GEOMETRIC SCOUT GUARDS PASS ridge=true cavity=true signed=true small_tiles=true unknown=true stale=true revalidation=true deterministic=true")
    quit()
