extends RefCounted
# Bounded two-mouth source control volume. No artificial SDF walls.
# Only observed opposite cardinal mouth planes may export from the capture.
const EPS:=0.0001

static func area(vertices: PackedVector3Array) -> float:
    if vertices.is_empty() or vertices.size()%3!=0:
        return 0.0
    var result:=0.0
    for i in range(0,vertices.size(),3):
        result+=absf((vertices[i+1]-vertices[i]).cross(vertices[i+2]-vertices[i]).y)*0.5
    return result

static func capture(geo: RefCounted,old: RefCounted,proof: Dictionary,sections: Array[Dictionary],seed: Vector3,revision: int,generation: int) -> Dictionary:
    if sections.size()!=2 or proof.get("status")!="OBSERVED_FIXED_PLANFORM" or not seed.is_finite() or not ClassDB.class_exists("DomainSnapshotProbe"):
        return {"reason":"EXPANSION_INPUT"}
    var p: Dictionary=old.water_profile(revision,generation)
    var cap_tick:=int(p.get("ceiling_ticks",0))
    var limit_tick:=roundi(float(proof.limit_m)*16.0)
    if absf(float(limit_tick)/16.0-float(proof.limit_m))>EPS:
        return {"reason":"EXPANSION_LIMIT_NOT_QUANTIZED"}
    var a: Vector3=sections[0].crest
    var b: Vector3=sections[1].crest
    var xmin:=roundi(minf(a.x,b.x))
    var xmax:=roundi(maxf(a.x,b.x))
    if not a.is_finite() or not b.is_finite() or absf(a.x-roundf(a.x))>EPS or absf(b.x-roundf(b.x))>EPS or absf(a.z-b.z)>EPS or absf(a.y-b.y)>EPS or xmin>=xmax or seed.x<=xmin or seed.x>=xmax or limit_tick<=cap_tick:
        return {"reason":"EXPANSION_OPPOSED_PLANE_GUARD"}
    # Both calibrated cross-sections must cover the same native-root bank
    # interval. No broad capture face is implicitly treated as an outlet.
    var banks: Array[Vector2i]=[]
    for section in sections:
        var crest: Vector3=section.crest
        var points: PackedVector3Array=section.get("points",PackedVector3Array())
        if points.size()<3:
            return {"reason":"EXPANSION_MOUTH_SECTION"}
        var lo:=crest.z
        var hi:=crest.z
        for v in points:
            if not v.is_finite() or absf(v.x-crest.x)>EPS:
                return {"reason":"EXPANSION_MOUTH_PLANE"}
            lo=minf(lo,v.z)
            hi=maxf(hi,v.z)
        banks.append(Vector2i(floori(lo),ceili(hi)))
    if banks[0]!=banks[1]:
        return {"reason":"EXPANSION_ASYMMETRIC_BANKS"}
    var top: PackedVector3Array=proof.vertices
    var zlo:=seed.z
    var zhi:=seed.z
    for v in top:
        zlo=minf(zlo,v.z)
        zhi=maxf(zhi,v.z)
    var origin:=Vector3i(xmin,floori(float(p.floor_ticks)/16.0)-1,floori(zlo)-2)
    var upper:=Vector3i(xmax,ceili(float(proof.limit_m))+1,ceili(zhi)+2)
    var size:=upper-origin+Vector3i.ONE
    if size.x<2 or size.y<2 or size.z<2 or size.x*size.y*size.z>262144:
        return {"reason":"EXPANSION_CAPTURE_LIMIT"}
    var field: Dictionary=geo.capture_field(origin,size)
    if not field.get("available",false) or field.get("origin")!=origin or field.get("size")!=size or field.get("revision")!=revision or field.get("generation")!=generation:
        return {"reason":"EXPANSION_CAPTURE_UNKNOWN","origin":origin,"size":size}
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    if not is_instance_valid(native) or not native.has_method("begin_implicit_cut"):
        return {"reason":"EXPANSION_NATIVE_UNAVAILABLE"}
    # Use an actual rest inside the already retained source, not a fixture seed.
    if not old.water_contains(revision,generation,seed):
        return {"reason":"EXPANSION_REST_OUTSIDE_SOURCE"}
    var result: Dictionary=native.begin_implicit_cut(field.bytes,origin,size,revision,generation,seed,limit_tick,banks[0],cap_tick)
    for i in range(128):
        if result.get("status")!="PENDING":
            break
        result=native.step_implicit(revision,generation,256,2000)
    if result.get("status")!="READY" or int(result.get("cut_left",0))<=0 or int(result.get("cut_right",0))<=0:
        return {"reason":"EXPANSION_BOUNDARY_UNRESOLVED","work":result}
    var model: RefCounted=native.implicit_water_model(revision,generation)
    if not is_instance_valid(model) or geo.revision!=revision or not geo._generation_matches(generation):
        return {"reason":"EXPANSION_MODEL_OR_EPOCH"}
    var expanded: Dictionary=model.water_profile(revision,generation)
    var old_curve: PackedInt64Array=p.capacity_samples_ml
    var curve: PackedInt64Array=expanded.get("capacity_samples_ml",PackedInt64Array())
    if expanded.get("status")!="OBSERVED_PROFILE" or not expanded.get("partitioned_control",false) or expanded.get("authorized",true) or expanded.get("certified",true) or expanded.get("floor_ticks")!=p.floor_ticks or expanded.get("ceiling_ticks")!=limit_tick or curve.size()!=limit_tick-int(p.floor_ticks)+1 or curve.size()<=old_curve.size() or curve.slice(0,old_curve.size())!=old_curve:
        return {"reason":"EXPANSION_BASE_CURVE_MISMATCH","base_ml":p.capacity_ml,"expanded_at_cap_ml":curve[old_curve.size()-1] if curve.size()>=old_curve.size() else -1}
    var low: Dictionary=model.water_section(revision,generation,float(proof.cap_m))
    var high: Dictionary=model.water_section(revision,generation,float(proof.limit_m))
    var low_area:=area(low.get("vertices",PackedVector3Array()))
    var high_area:=area(high.get("vertices",PackedVector3Array()))
    if low.get("status")!="OBSERVED_WATER_SECTION" or high.get("status")!="OBSERVED_WATER_SECTION" or absf(low_area-float(proof.area_m2))>EPS or high_area<=low_area or float(curve[-1]-int(p.capacity_ml))<=low_area*(float(proof.limit_m)-float(proof.cap_m))*1000000.0:
        return {"reason":"EXPANSION_SECTION_MISMATCH","base_area":proof.area_m2,"low_area":low_area,"high_area":high_area}
    # Native capacity samples at 1/16m; between ticks the lab uses a monotone
    # piecewise-linear V(H). All rendered cross-sections are true SDF cuts.
    var extra:=curve.slice(old_curve.size()-1)
    for i in range(extra.size()):
        extra[i]-=int(p.capacity_ml)
        if i>0 and extra[i]<=extra[i-1]:
            return {"reason":"EXPANSION_NONMONOTONE_CURVE"}
    return {"status":"OBSERVED_EXPANDED_SHORELINE","model":model,"extra_curve_ml":extra,"cap_tick":cap_tick,"revision":revision,"generation":generation,"base_ml":p.capacity_ml,"base_area":low_area,"limit_area":high_area,"cut_left":result.cut_left,"cut_right":result.cut_right,"samples":size.x*size.y*size.z}
