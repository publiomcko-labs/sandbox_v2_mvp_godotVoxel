extends RefCounted
# Candidate cuts are not port identities. Two nearby nominations are aliases
# only when their *observed* routes traverse one another's wet sections
# in the same direction at approximately the same controlling elevation.
const MAX_CONTROL_DELTA:=0.125
const MAX_ANCHOR_DISTANCE:=4.0
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")

static func crossing(s: Dictionary,path: PackedVector3Array) -> Dictionary:
    var a: Vector3=s.anchor
    var f: Vector2=s.forward
    var n: Vector2=s.normal
    var center:=Vector2(a.x,a.z)
    for k in range(path.size()-1):
        var p:=Vector2(path[k].x,path[k].z)-center
        var q:=Vector2(path[k+1].x,path[k+1].z)-center
        var d:=p.dot(f)
        var e:=q.dot(f)
        if d>0.00001 or e<=0.00001 or e-d<=0.00001:
            continue
        var t:=clampf(-d/(e-d),0.0,1.0)
        var u:=p.lerp(q,t).dot(n)
        var side: PackedFloat64Array=s.left if u<=0.0 else s.right
        var v:=absf(u)/float(s.step_m)
        var j:=floori(v)
        if j>=side.size()-1:
            continue
        var bed:=lerpf(side[j],side[j+1],v-j)
        var y:=lerpf(path[k].y,path[k+1].y,t)
        if bed<=float(s.level_m) and y<=float(s.control_m)+MAX_CONTROL_DELTA and absf(y-bed)<=MAX_CONTROL_DELTA:
            return {"u":u,"bed":bed,"y":y}
    return {}

static func aliases(a: Dictionary,b: Dictionary,pa: PackedVector3Array,pb: PackedVector3Array) -> bool:
    if pa.is_empty() or pb.is_empty() or absf(float(a.control_m)-float(b.control_m))>MAX_CONTROL_DELTA:
        return false
    var da: Vector3=a.anchor
    var db: Vector3=b.anchor
    var fa: Vector2=a.forward
    var fb: Vector2=b.forward
    if Vector2(da.x-db.x,da.z-db.z).length()>MAX_ANCHOR_DISTANCE or fa.dot(fb)<0.7071:
        return false
    return not crossing(a,pb).is_empty() and not crossing(b,pa).is_empty()

# Complete-link groups (not transitive proximity). Prefer the best
# longitudinal control, then stable candidate ID. No separate port is lost.
static func groups(sections: Array[Dictionary],paths: Array[PackedVector3Array]) -> Array:
    var out: Array=[]
    for i in sections.size():
        var found:=false
        for group in out:
            var all_match:=true
            for j in group:
                if not aliases(sections[i],sections[j],paths[i],paths[j]):
                    all_match=false
                    break
            if all_match:
                group.append(i)
                found=true
                break
        if not found:
            out.append([i])
    for g in out:
        g.sort_custom(func(a: int,b: int)->bool: return float(sections[a].control_m)<float(sections[b].control_m) if sections[a].control_m!=sections[b].control_m else a<b)
    return out
