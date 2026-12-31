extends RefCounted
# Independent observation of a frozen retired-route anchor. This is not a
# new source. Direct ownership retains the R5A path. Downstream-only
# ownership requires an exact-anchor affine descent receipt and a separate
# one-shot retired transport account; never a normal emitting mouth.
const SCOUT=preload("res://scripts/hydraulics/hydraulic_geometric_scout.gd")
const RIM=preload("res://scripts/hydraulics/hydraulic_lab_rim.gd")
const INVENTORY=preload("res://scripts/hydraulics/hydraulic_lab_mouth_inventory.gd")
const ROUTE=preload("res://scripts/hydraulics/hydraulic_auto_route_revision.gd")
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
var owner_at: Callable
var receiver:=-1
var trace:=PackedVector3Array()
var route_checker: RefCounted
var route_proof: Dictionary={}
var downstream:=false

func begin(g: RefCounted,point: Vector3,r: int,gen: int,lookup: Callable=Callable()) -> bool:
    if not point.is_finite() or phase!="IDLE":
        return false
    geo=g
    revision=r
    generation=gen
    anchor=point
    owner_at=lookup
    scout=SCOUT.new()
    if not scout.begin(geo,anchor,revision,generation):
        return false
    phase="SCOUT"
    return true

func _live() -> bool:
    return geo.revision==revision and geo._generation_matches(generation)

func _finish(reason: String) -> bool:
    result={"status":("OBSERVED_DOWNSTREAM_ROUTE" if downstream else "OBSERVED_ANCHOR_DOM") if reason.is_empty() else "INCONCLUSIVE","reason":reason,"anchor":anchor,"revision":revision,"generation":generation,"authorized":false,"certified":false}
    if reason.is_empty():
        result.merge({"rest":rest,"receiver":receiver,"route_proof":route_proof})
        if receiver<0:
            result.merge({"model":model,"mouths":inventory.result().mouths,"ceiling_ticks":ceiling,"shell":shell,"top":top})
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
            trace=r.trace
            if owner_at.is_valid():
                receiver=int(owner_at.call(rest))
                if receiver==-2:
                    return _finish("AMBIGUOUS_REST_OWNER")
                if receiver>=0:
                    downstream=true
                    return _begin_route()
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
            if rest.y>=float(ceiling)/16.0:
                return _finish("REST_ABOVE_NEW_DOM")
            var low: Vector2i=survey.surface_min
            var high: Vector2i=survey.surface_max
            var o:=Vector3i(floori(minf(float(low.x)/2.0,rest.x))-2,floori(rest.y)-2,floori(minf(float(low.y)/2.0,rest.z))-2)
            var end:=Vector3i(ceili(maxf(float(high.x)/2.0,rest.x))+2,ceili(float(ceiling)/16.0)+2,ceili(maxf(float(high.y)/2.0,rest.z))+2)
            var size:=end-o+Vector3i.ONE
            if size.x*size.y*size.z>MAX_SAMPLES:
                return _finish("LOCAL_DOM_BUDGET")
            var f: Dictionary=geo.capture_field(o,size)
            if not _live() or not f.get("available",false) or f.get("revision")!=revision or f.get("generation")!=generation or f.get("origin")!=o or f.get("size")!=size or f.get("bytes",PackedByteArray()).size()!=size.x*size.y*size.z*2:
                return _finish("UNKNOWN_DOM")
            if not ClassDB.class_exists("DomainSnapshotProbe"):
                return _finish("NATIVE_DOM_UNAVAILABLE")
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
            if not is_instance_valid(model) or not model.water_contains(revision,generation,rest):
                return _finish("REST_NOT_OWNED")
            if not model.water_contains(revision,generation,anchor):
                downstream=true
                return _begin_route()
            phase="GEOMETRY"
        "ROUTE":
            if not route_checker.work_exact_trace():
                return false
            route_proof=route_checker.result
            if route_proof.status!="OBSERVED" or route_proof.path[0]!=anchor or route_proof.path[-1]!=rest:
                return _finish("ROUTE_"+str(route_proof.reason))
            if receiver>=0:
                return _finish("")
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

func _begin_route() -> bool:
    if trace.size()<2 or trace[0]!=anchor or trace[-1].distance_to(rest)>0.000001:
        return _finish("EXACT_ANCHOR_DEPARTURE_MISSING")
    # The recorded PackedVector3Array endpoint can differ from the
    # scout's rest by float serialization only. Test ownership of the
    # actual terminal point, not a nearest-neighbor extension.
    rest=trace[-1]
    if receiver>=0 and int(owner_at.call(rest))!=receiver:
        return _finish("TRACE_END_NOT_OWNED")
    if is_instance_valid(model) and not model.water_contains(revision,generation,rest):
        return _finish("TRACE_END_NOT_OWNED")
    route_checker=ROUTE.new()
    if not route_checker.begin_exact_trace(geo,trace,revision,generation):
        return _finish("EXACT_DESCENT_REJECTED")
    phase="ROUTE"
    return false
