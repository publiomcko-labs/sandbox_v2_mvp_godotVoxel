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

# Automatic network only: a transverse sample is not necessarily the
# longitudinal crest. Seed on the observed descending side, beyond the
# last highest sample and the source footprint. Never extrapolate a ray
# or increase energy to cross an unobserved ridge.
static func plans_after_crest(section: Dictionary,path: PackedVector3Array,model: RefCounted,revision: int,generation: int) -> Array[Dictionary]:
    var out: Array[Dictionary]=[]
    var cut_index:=int(section.get("route_outlet_index",-1))
    if cut_index<1 or cut_index>=path.size()-1 or not is_instance_valid(model):
        return out
    var f: Vector2=section.get("forward",Vector2.ZERO)
    if f.length_squared()<0.9:
        return out
    var crest_index:=0
    for i in path.size():
        if not path[i].is_finite():
            return []
        if path[i].y>=path[crest_index].y-0.00001:
            crest_index=i
    var crest:=path[crest_index]
    var cut:=path[cut_index]
    if crest.y>float(section.get("control_m",-INF))+0.0001:
        return out
    var forward:=Vector3(f.x,0.0,f.y).normalized()
    var last_seed:=Vector3.INF
    for i in range(maxi(cut_index,crest_index)+1,path.size()):
        var bed:=path[i]
        var offset:=horizontal(bed-crest)
        var dir:=horizontal(bed-path[i-1]).normalized()
        if crest.y-bed.y<0.025 or offset.dot(forward)<0.125 or dir.dot(forward)<0.5 or bed.y>path[i-1].y+0.00001:
            continue
        if model.water_covers(revision,generation,bed) or (last_seed.is_finite() and horizontal(bed-last_seed).length()<0.20):
            continue
        # Keep the sampled cut-to-seed prefix separate from the actual
        # collision trace. It is only a local route witness, not motion.
        var prefix:=path.slice(cut_index,i+1)
        if prefix.size()<2:
            continue
        out.append({"start":bed+Vector3.UP*LIFT,"direction":dir,"speed":SPEEDS[out.size()],"crest":crest,"forward":forward,"min_advance":minf(0.5,offset.dot(forward)),"cut":cut,"seed_bed":bed,"prefix":prefix})
        last_seed=bed
        if out.size()>=SPEEDS.size():
            break
    # If only a short descending segment was observed, retain the existing
    # bounded alternative speeds at the last verified seed, not across an
    # unsampled slope. Prefer distinct downstream positions first.
    while not out.is_empty() and out.size()<SPEEDS.size():
        var retry:=out[-1].duplicate(true)
        retry.speed=SPEEDS[out.size()]
        out.append(retry)
    return out

static func transport_path(plan: Dictionary,trace: PackedVector3Array) -> PackedVector3Array:
    # The ledger's provisional advective length includes the measured
    # local approach from the cut. Never insert these samples into proof.
    if not plan.has("prefix"):
        return trace
    if trace.size()<2 or not trace[0].is_equal_approx(plan.start):
        return PackedVector3Array()
    var path: PackedVector3Array=plan.prefix.duplicate()
    path.append_array(trace)
    return path

static func departure(plan: Dictionary, trace: PackedVector3Array, rest: Vector3, model: RefCounted, revision: int, generation: int) -> Dictionary:
    if plan.is_empty() or trace.size()<2 or not is_instance_valid(model) or not rest.is_finite() or not trace[0].is_equal_approx(plan.start) or not trace[-1].is_equal_approx(rest):
        return {"ok":false,"reason":"INCOMPLETE_TRACE"}
    if plan.has("seed_bed") and model.water_covers(revision,generation,plan.seed_bed):
        return {"ok":false,"reason":"DOWNSTREAM_SEED_IN_SOURCE"}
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

# Continue a massless geometric trace through a DOM's independently
# observed sublevel descent. No physical trajectory is fabricated.
# A high geometric local stop cannot serve as a wet receiver endpoint.
static func geometric_dom_tail(trace: PackedVector3Array,rest: Vector3,survey: Dictionary,seed: Vector3,model: RefCounted,upstream: RefCounted,revision: int,generation: int) -> PackedVector3Array:
    if trace.size()<2 or not trace[-1].is_equal_approx(rest) or survey.get("status")!="RIM_CANDIDATE" or not survey.get("relocated",false) or survey.get("revision")!=revision or survey.get("generation")!=generation or survey.get("authorized",true) or not seed.is_finite() or not is_instance_valid(model) or not is_instance_valid(upstream):
        return PackedVector3Array()
    var tail: PackedVector3Array=survey.get("descent_path",PackedVector3Array())
    if tail.size()<2 or horizontal(tail[0]-rest).length()>0.36 or absf(tail[0].y-rest.y)>0.75 or tail[-1].distance_to(Vector3(survey.get("source_surface",Vector3.INF)))>0.001 or horizontal(seed-tail[-1]).length()>0.15 or absf(seed.y-tail[-1].y)>0.2 or not model.water_contains(revision,generation,seed):
        return PackedVector3Array()
    for i in tail.size():
        if not tail[i].is_finite() or upstream.water_covers(revision,generation,tail[i]) or tail[i].y>tail[0].y+0.0626:
            return PackedVector3Array()
        if i>0 and absf(horizontal(tail[i]-tail[i-1]).length()-0.5)>0.001:
            return PackedVector3Array()
    var joined:=trace.duplicate()
    joined.append_array(tail)
    joined.append(seed)
    return joined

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
