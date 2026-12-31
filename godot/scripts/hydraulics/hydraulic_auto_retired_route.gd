extends RefCounted
# The existing transport model uses a 1 m/s polyline clock, not physical
# parcel positions. Reconcile integer dose cohorts at that modeled progress.
# Only an untouched suffix or a point on a current unique route is reusable.
const EPS:=0.0001
static func lengths(path: PackedVector3Array) -> PackedFloat64Array:
    var out:=PackedFloat64Array([0.0])
    for k in range(1,path.size()):
        out.append(out[-1]+path[k-1].distance_to(path[k]))
    return out

static func point_at(path: PackedVector3Array,arc: PackedFloat64Array,fraction: float) -> Dictionary:
    if path.size()<2 or arc[-1]<=EPS or not is_finite(fraction):
        return {}
    var d:=clampf(fraction,0.0,1.0)*arc[-1]
    for i in range(1,path.size()):
        if arc[i]+EPS>=d and arc[i]-arc[i-1]>EPS:
            return {"point":path[i-1].lerp(path[i],clampf((d-arc[i-1])/(arc[i]-arc[i-1]),0.0,1.0)),"segment":i,"distance":d}
    return {"point":path[-1],"segment":path.size()-1,"distance":arc[-1]}

static func dirty_box(box: AABB) -> AABB:
    return AABB(box.position.floor(),box.end.ceil()-box.position.floor()).grow(1.001)

static func hits(a: Vector3,b: Vector3,dirty: Array) -> bool:
    var span:=AABB(a.min(b),a.max(b)-a.min(b)).grow(EPS)
    for box: AABB in dirty:
        if span.intersects(dirty_box(box)):
            return true
    return false

static func suffix_clear(path: PackedVector3Array,at: Dictionary,dirty: Array) -> bool:
    if at.is_empty():
        return false
    var a: Vector3=at.point
    for i in range(int(at.segment),path.size()):
        if hits(a,path[i],dirty):
            return false
        a=path[i]
    return true

# Do not snap to a close but disconnected parallel path. Reject an
# ambiguous crossing at different arclengths, even if both are nearby.
static func exact_distance(path: PackedVector3Array,arc: PackedFloat64Array,p: Vector3) -> float:
    var found:=-1.0
    for i in range(1,path.size()):
        var a:=path[i-1]
        var v:=path[i]-a
        if v.length_squared()<=EPS*EPS:
            continue
        var t:=clampf((p-a).dot(v)/v.length_squared(),0.0,1.0)
        if p.distance_to(a+v*t)>EPS:
            continue
        var d:=lerpf(arc[i-1],arc[i],t)
        if found>=0.0 and absf(d-found)>EPS:
            return -1.0
        found=d
    return found
