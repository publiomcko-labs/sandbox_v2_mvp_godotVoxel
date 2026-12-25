extends RefCounted
# Experimental outlet launch only. The observed path supplies a direction,
# never a forced position or a substitute for the actual collision trace.
const SPEEDS := [2.4,3.2,3.5]
const LIFT := 0.12

static func horizontal(v: Vector3) -> Vector3:
    return Vector3(v.x,0.0,v.z)

static func plans(mouth: Dictionary) -> Array[Dictionary]:
    var out: Array[Dictionary]=[]
    var crest: Vector3=mouth.get("position",Vector3.INF)
    var downstream: Vector3=mouth.get("downstream",Vector3.INF)
    var approach: Vector3=mouth.get("approach",Vector3.INF)
    if not crest.is_finite() or not downstream.is_finite() or not approach.is_finite() or mouth.get("upstream_contact",false) or downstream.y>=crest.y:
        return out
    var chord:=horizontal(downstream-crest)
    if chord.length()<0.25:
        return out
    var forward:=chord.normalized()
    # Use the actual sampled path on a curved mouth, but not a single
    # grid step along the rim. The first trial aims at witnessed descent.
    var suffix: PackedVector3Array=mouth.get("launch_path",PackedVector3Array())
    var target:=downstream
    for p in suffix:
        var offset:=horizontal(p-crest)
        if p.is_finite() and offset.length()>=1.0 and offset.dot(forward)>=0.5 and p.y<crest.y-0.03:
            target=p
            break
    var short_dir:=horizontal(target-crest).normalized()
    var advance:=minf(0.5,chord.length()*0.5)
    for i in range(SPEEDS.size()):
        var dir:=forward if i!=1 else short_dir
        # Do not convert the downstream height drop into a launch boost;
        # gravity acts through the existing 120 Hz collision integrator.
        out.append({"start":crest+Vector3.UP*LIFT,"direction":dir,"speed":SPEEDS[i],"crest":crest,"forward":forward,"min_advance":advance})
    return out

static func departure(plan: Dictionary, trace: PackedVector3Array, rest: Vector3, model: RefCounted, revision: int, generation: int) -> Dictionary:
    if plan.is_empty() or trace.size()<2 or not is_instance_valid(model) or not rest.is_finite() or not trace[0].is_equal_approx(plan.start) or not trace[-1].is_equal_approx(rest):
        return {"ok":false,"reason":"INCOMPLETE_TRACE"}
    var crest: Vector3=plan.crest
    var forward: Vector3=plan.forward
    var peak:=0.0
    var crossed:=false
    for p in trace:
        if not p.is_finite():
            return {"ok":false,"reason":"INVALID_TRACE"}
        var advance:=horizontal(p-crest).dot(forward)
        peak=maxf(peak,advance)
        # Coverage is a projected footprint, not a 3D collision proof.
        if not crossed and advance>=float(plan.min_advance) and not model.water_covers(revision,generation,p):
            crossed=true
    var outside: bool=not model.water_covers(revision,generation,rest)
    var separated:=horizontal(rest-crest).length()>=float(plan.min_advance)
    var ok:=crossed and outside and separated
    return {"ok":ok,"reason":"OUTWARD_DEPARTURE" if ok else "RETURNED_TO_SOURCE" if not outside else "RIM_NOT_CROSSED","peak_m":peak,"crossed":crossed,"outside":outside}

# A retry never edits the full ledger, even after returning from candidate DOM.
static func same_full_stock(before: Dictionary, after: Dictionary) -> bool:
    return same_idle_stock(before,after) and after.get("full",false)

static func same_idle_stock(before: Dictionary, after: Dictionary) -> bool:
    if before.is_empty() or after.get("status")!="EXPERIMENTAL" or not after.get("conserved",false) or after.get("authorized",true) or after.get("certified",true) or after.get("transfer_authorized",true) or after.get("pending_ml",-1)!=0 or after.get("transit_ml",-1)!=0:
        return false
    for key in ["tick","total_ml","input_ml","link_count","source_identity","source_group","merge_count","basins"]:
        if not before.has(key) or not after.has(key) or before[key]!=after[key]:
            return false
    return true
