extends RefCounted
# Independent observation of a frozen retired-route anchor. This is not a
# new source or link. Only a new native DOM containing that very point may
# admit its stock. A downstream-only result needs a separately routed
# recovery receipt and remains pending in this delivery.
const SCOUT=preload("res://scripts/hydraulics/hydraulic_geometric_scout.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const INVENTORY=preload("res://scripts/hydraulics/hydraulic_lab_mouth_inventory.gd")
const MAX_SAMPLES:=65536
var geo: RefCounted
var revision: int
var generation: int
var anchor: Vector3
var rest: Vector3
var scout: RefCounted
var rim: RefCounted
var probe: RefCounted
var model: RefCounted
var inventory: RefCounted
var survey: Dictionary={}
var phase:="IDLE"
var result: Dictionary={}
var shell:=PackedVector3Array()
var top:=PackedVector3Array()
var cursor:=0
var ceiling:=0

func begin(g: RefCounted,point: Vector3,r: int,gen: int) -> bool:
    if not point.is_finite() or phase!="IDLE" or not ClassDB.class_exists("DomainSnapshotProbe"):
        return false
    geo=g
    revision=r
    generation=gen
    anchor=point
    scout=SCOUT.new()
    if not scout.begin(geo,anchor,revision,generation):
        return false
    phase="SCOUT"
    return true

func _live() -> bool:
    return geo.revision==revision and geo._generation_matches(generation)

func _finish(reason: String) -> bool:
    result={"status":"OBSERVED_ANCHOR_DOM" if reason.is_empty() else "INCONCLUSIVE","reason":reason,"anchor":anchor,"revision":revision,"generation":generation,"authorized":false,"certified":false}
    if reason.is_empty():
        result.merge({"model":model,"rest":rest,"mouths":inventory.result().mouths,"ceiling_ticks":ceiling,"shell":shell,"top":top})
    phase="DONE"
    return true

func work() -> bool:
    if phase=="DONE":
        return true
    if not _live():
        return _finish("STALE")
    match phase:
        "SCOUT":
            var r: Dictionary=scout.work(4,2000)
            if r.status=="PENDING":
                return false
            # A stationary anchor may already be the low point. The
            # native containment gate below, not this nomination, owns it.
            if r.status!="OBSERVED_GEOMETRIC_DESCENT" and r.reason!="NO_OBSERVED_DESCENT":
                return _finish("SCOUT_"+str(r.reason))
            rest=r.rest
            rim=RIM.new()
            if not rim.begin(geo,rest,revision,generation):
                return _finish("RIM_BEGIN")
            phase="RIM"
        "RIM":
            var p: Dictionary=rim.progress()
            if int(p.popped)>4096 or int(p.radius)>32:
                return _finish("LOCAL_RIM_BUDGET")
            survey=rim.work(64,2000)
            if survey.status=="PENDING":
                return false
            if survey.status!="RIM_CANDIDATE" or survey.get("relocated",false) or not rim.current():
                return _finish("RIM_"+str(survey.reason))
            ceiling=int(survey.ceiling_ticks)
            if anchor.y>=float(ceiling)/16.0 or rest.y>=float(ceiling)/16.0:
                return _finish("ANCHOR_ABOVE_NEW_DOM")
            var low: Vector2i=survey.surface_min
            var high: Vector2i=survey.surface_max
            var o:=Vector3i(floori(minf(float(low.x)/2.0,minf(anchor.x,rest.x)))-2,floori(minf(anchor.y,rest.y))-2,floori(minf(float(low.y)/2.0,minf(anchor.z,rest.z)))-2)
            var end:=Vector3i(ceili(maxf(float(high.x)/2.0,maxf(anchor.x,rest.x)))+2,ceili(float(ceiling)/16.0)+2,ceili(maxf(float(high.y)/2.0,maxf(anchor.z,rest.z)))+2)
            var size:=end-o+Vector3i.ONE
            if size.x*size.y*size.z>MAX_SAMPLES:
                return _finish("LOCAL_DOM_BUDGET")
            var f: Dictionary=geo.capture_field(o,size)
            if not _live() or not f.get("available",false) or f.get("revision")!=revision or f.get("generation")!=generation or f.get("origin")!=o or f.get("size")!=size or f.get("bytes",PackedByteArray()).size()!=size.x*size.y*size.z*2:
                return _finish("UNKNOWN_DOM")
            probe=ClassDB.instantiate("DomainSnapshotProbe")
            var started: Dictionary=probe.begin_implicit(f.bytes,o,size,revision,generation,rest,ceiling)
            if started.get("status") not in ["PENDING","READY"]:
                return _finish("DOM_BEGIN_"+str(started.get("status")))
            phase="DOM"
        "DOM":
            var r: Dictionary=probe.step_implicit(revision,generation,128,2000)
            if r.status=="PENDING":
                return false
            if r.status!="READY":
                return _finish("DOM_"+str(r.status))
            model=probe.implicit_editable_model(revision,generation)
            if not is_instance_valid(model) or not model.water_contains(revision,generation,anchor) or not model.water_contains(revision,generation,rest):
                return _finish("ANCHOR_NOT_OWNED")
            phase="GEOMETRY"
        "GEOMETRY":
            var page: Dictionary=probe.implicit_geometry_page(revision,generation,cursor,128)
            if page.get("status")!="OBSERVED_GEOMETRY":
                return _finish("DOM_GEOMETRY")
            shell.append_array(page.shell)
            top.append_array(page.top)
            cursor=int(page.cursor)
            if cursor<int(page.total):
                return false
            if top.is_empty() or not model.water_covers(revision,generation,survey.approach) or model.water_covers(revision,generation,survey.downstream):
                return _finish("RIM_DOM_JOIN")
            var path: PackedVector3Array=survey.path
            var k:=path.find(survey.crest)
            if k<=0 or k>=path.size()-1:
                return _finish("RIM_PATH")
            var primary: Dictionary={"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"minimum_proven":false,"position":survey.crest,"approach":survey.approach,"downstream":survey.downstream,"launch_direction":path[k+1]-path[k],"launch_path":path.slice(k),"activation_ticks":ceiling,"revision":revision,"generation":generation,"upstream_contact":false}
            inventory=INVENTORY.new()
            inventory.begin(rim,model,top,primary,revision,generation,ceiling,false)
            phase="MOUTHS"
        "MOUTHS":
            if not inventory.work(64,1500):
                return false
            if not rim.current() or inventory.result().mouths.is_empty():
                return _finish("MOUTH_INVENTORY")
            return _finish("")
    return false
