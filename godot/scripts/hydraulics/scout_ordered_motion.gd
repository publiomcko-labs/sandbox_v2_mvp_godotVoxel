extends RefCounted
# Independent consumer of the scoped real GodotPhysics producer receipt.
# A chronological solver witness is NOT a hydraulic or supported-path proof.
const EPS := 0.00001

static func valid(r: Dictionary, rid: RID, frame: int, mode: bool, start: Vector3, motion: Vector3) -> bool:
    if r.get("status") != "OBSERVED" or r.get("authorized",true) or r.get("certified",true) or r.get("body") != rid or r.get("physics_frame") != frame or r.get("test_only") != mode:
        return false
    for key in ["start","motion","solver_safe_end","solver_unsafe_end","raw_travel","adjusted_travel","actual_end","contact","normal"]:
        if not r.has(key) or not (r[key] is Vector3) or not r[key].is_finite():
            return false
    if r.start.distance_to(start)>EPS or r.motion.distance_to(motion)>EPS or r.actual_end.distance_to(start if mode else start+r.adjusted_travel)>EPS:
        return false
    var points: PackedVector3Array = r.get("recovery_points",PackedVector3Array())
    var corrections: Array = r.get("corrections",[])
    if points.is_empty() or points.size()>5 or corrections.size()>128 or points[0].distance_to(start)>EPS:
        return false
    for p in points:
        if not p.is_finite():
            return false
    var accum := Vector3.ZERO
    var index := 0
    var seen := false
    for c in corrections:
        if not (c is Array) or c.size()!=7:
            return false
        if not (c[0] is int) or c[0]<0 or c[0]>=points.size()-1 or not (c[1] is RID) or not c[1].is_valid() or int(c[2])<0:
            return false
        if c[0] != index:
            if not seen or c[0]!=index+1 or (points[index]+accum).distance_to(points[index+1])>EPS:
                return false
            index += 1
            accum = Vector3.ZERO
            seen = false
        for j in range(3,7):
            if not (c[j] is Vector3) or not c[j].is_finite():
                return false
        accum += c[5]
        if accum.distance_to(c[6])>EPS:
            return false
        # The producer stores the actual accumulator, avoiding cumulative
        # round-off when reconstructing the following correction.
        accum = c[6]
        seen = true
    if points.size()>1 and (not seen or index!=points.size()-2 or (points[index]+accum).distance_to(points[index+1])>EPS):
        return false
    if points.size()==1 and not corrections.is_empty():
        return false
    var safe: float = r.get("solver_safe",-1.0)
    var unsafe: float = r.get("solver_unsafe",-1.0)
    var returned_safe: float = r.get("returned_safe",-1.0)
    var returned_unsafe: float = r.get("returned_unsafe",-1.0)
    if not is_finite(safe) or not is_finite(unsafe) or not is_finite(returned_safe) or not is_finite(returned_unsafe) or safe<0.0 or unsafe<safe or unsafe>1.0 or returned_safe<0.0 or returned_unsafe<returned_safe or returned_unsafe>1.0:
        return false
    var last: Vector3 = points[points.size()-1]
    if r.solver_safe_end.distance_to(last+motion*safe)>EPS or r.solver_unsafe_end.distance_to(last+motion*unsafe)>EPS or (start+r.raw_travel).distance_to(last+motion*returned_safe)>EPS:
        return false
    if r.get("hit",false):
        if not (r.get("collider_rid") is RID) or not r.collider_rid.is_valid() or int(r.get("collider_shape",-1))<0 or int(r.get("collider_id",0))==0 or absf(safe-returned_safe)>EPS or absf(unsafe-returned_unsafe)>EPS:
            return false
    elif returned_safe!=1.0 or returned_unsafe!=1.0:
        return false
    return true

static func same(preview: Dictionary, actual: Dictionary) -> bool:
    for key in ["body","physics_frame","hit","collider_rid","collider_shape","collider_id"]:
        if preview.get(key)!=actual.get(key):
            return false
    for key in ["start","motion","solver_safe_end","solver_unsafe_end","raw_travel","adjusted_travel","contact","normal"]:
        if preview[key].distance_to(actual[key])>EPS:
            return false
    for key in ["solver_safe","solver_unsafe","returned_safe","returned_unsafe"]:
        if absf(float(preview[key])-float(actual[key]))>EPS:
            return false
    var a: PackedVector3Array = preview.recovery_points
    var b: PackedVector3Array = actual.recovery_points
    if a.size()!=b.size() or preview.corrections.size()!=actual.corrections.size():
        return false
    for i in range(a.size()):
        if a[i].distance_to(b[i])>EPS:
            return false
    for i in range(preview.corrections.size()):
        var x: Array = preview.corrections[i]
        var y: Array = actual.corrections[i]
        for j in range(3):
            if x[j]!=y[j]:
                return false
        for j in range(3,7):
            if x[j].distance_to(y[j])>EPS:
                return false
    return true

static func shape_owned(rid: RID, shape_index: int, records: Array) -> bool:
    if not rid.is_valid() or shape_index<0:
        return false
    for rec in records:
        if rec[5]=="SHAPE" and rec[3]==rid:
            return shape_index<PhysicsServer3D.body_get_shape_count(rid) and PhysicsServer3D.body_get_shape(rid,shape_index)==rec[4]
    return false

static func owned(r: Dictionary, records: Array) -> bool:
    if r.get("hit",false) and not shape_owned(r.collider_rid,r.collider_shape,records):
        return false
    for c in r.corrections:
        if not shape_owned(c[1],c[2],records):
            return false
    return true

# Every solver recovery transform, attempted cast probe, contact-pair point
# and the single applied node displacement participates in pre-motion coverage.
# The cast's unsafe point is a query, not a committed motion segment.
static func enclosure_points(r: Dictionary) -> PackedVector3Array:
    var points: PackedVector3Array = r.recovery_points.duplicate()
    var centers: PackedVector3Array = r.recovery_points
    for c in r.corrections:
        points.append(c[3])
        points.append(c[4])
        points.append(centers[c[0]]+c[6])
    points.append(r.solver_safe_end)
    points.append(r.solver_unsafe_end)
    points.append(r.start+r.raw_travel)
    points.append(r.start+r.adjusted_travel)
    if r.hit:
        points.append(r.contact)
    return points
