extends RefCounted
# Candidate cuts are not port identities. Two nearby nominations are aliases
# only when their *observed* routes traverse one another's wet sections
# in the same direction at approximately the same controlling elevation.
const MAX_CONTROL_DELTA:=0.125
const MAX_ANCHOR_DISTANCE:=4.0
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const MAX_RECOVERY_HYPOTHESES:=8

static func crossings(s: Dictionary,path: PackedVector3Array,observed_head: float=NAN) -> Array[Dictionary]:
    var out: Array[Dictionary]=[]
    for point in path:
        if not point.is_finite():
            return out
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
        var ceiling:=float(s.control_m)+MAX_CONTROL_DELTA if not is_finite(observed_head) else minf(observed_head,float(s.level_m))
        if bed<=float(s.level_m) and y<=ceiling+0.000001 and absf(y-bed)<=MAX_CONTROL_DELTA:
            out.append({"u":u,"bed":bed,"y":y,"segment":k})
    return out

static func crossing(s: Dictionary,path: PackedVector3Array) -> Dictionary:
    var found:=crossings(s,path)
    return found[0] if not found.is_empty() else {}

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

# A published native cut is an identity, not a fresh nomination. In the
# same terrain epoch old aliases must not become competing clipping planes.
# New nominations may be grouped, but cannot replace a committed owner.
static func committed_groups(previous: Array[Dictionary], measured: Array[Dictionary], paths: Array[PackedVector3Array]) -> Array:
    if previous.is_empty() or measured.size()<previous.size() or paths.size()!=measured.size():
        return []
    var out: Array=[]
    var owners: Dictionary={}
    for i in previous.size():
        if not previous[i].has("alias_of"):
            owners[i]=out.size()
            out.append([i])
    for i in previous.size():
        if previous[i].has("alias_of"):
            var owner:=int(previous[i].alias_of)
            if not owners.has(owner):
                return []
            out[owners[owner]].append(i)
    var fresh: Array[Dictionary]=[]
    var fresh_paths: Array[PackedVector3Array]=[]
    for i in range(previous.size(),measured.size()):
        fresh.append(measured[i])
        fresh_paths.append(paths[i])
    for group: Array in groups(fresh,fresh_paths):
        var shifted: Array=[]
        for i: int in group:
            shifted.append(i+previous.size())
        out.append(shifted)
    return out

# Recovery candidates are hypotheses, NOT hydraulic identities. A
# representative can cover another nomination only if a current measured
# route connects opposite sides of the representative at compatible
# elevation and orientation. Publication additionally requires a retained
# native face for every nomination and exact bounded storage closure.
static func compatible(a: Dictionary,b: Dictionary) -> bool:
    var da: Vector3=a.anchor
    var db: Vector3=b.anchor
    var fa: Vector2=a.forward
    var fb: Vector2=b.forward
    return absf(float(a.control_m)-float(b.control_m))<=MAX_CONTROL_DELTA and Vector2(da.x-db.x,da.z-db.z).length()<=MAX_ANCHOR_DISTANCE and fa.dot(fb)>=0.7071

static func route_crossings(s: Dictionary,route: Dictionary) -> Array[Dictionary]:
    var path: PackedVector3Array=route.get("path",PackedVector3Array())
    var control:=float(route.get("control_m",INF))
    if path.size()<3 or not is_finite(control) or control>=float(s.level_m) or absf(control-float(s.control_m))>MAX_CONTROL_DELTA:
        return []
    var a: Vector3=s.anchor
    var f: Vector2=s.forward
    var start:=Vector2(path[0].x-a.x,path[0].z-a.z).dot(f)
    var end:=Vector2(path[-1].x-a.x,path[-1].z-a.z).dot(f)
    if start>=-0.00001 or end<=0.00001:
        return []
    return crossings(s,path)

static func _covers(rep: int,member: int,sections: Array[Dictionary],options: Array) -> bool:
    if not compatible(sections[rep],sections[member]):
        return false
    for route: Dictionary in options[member]:
        if not route_crossings(sections[rep],route).is_empty():
            return true
    return false

static func _append_unique(out: Array,plan: Array) -> void:
    if out.size()<MAX_RECOVERY_HYPOTHESES and not out.has(plan):
        out.append(plan)

static func recovery_hypotheses(sections: Array[Dictionary],options: Array,original: Array) -> Array:
    var out: Array=[]
    # First try all original separate cuts with alternative route witnesses.
    _append_unique(out,original.duplicate(true))
    # Candidate regrouping is directional. Never infer identity by
    # proximity, matching sill alone, or transitive A-B-C similarity.
    for rep in sections.size():
        if out.size()>=MAX_RECOVERY_HYPOTHESES:
            break
        var merged: Array[int]=[rep]
        var remaining: Array=[]
        for group: Array in original:
            var covered:=true
            for member: int in group:
                if not _covers(rep,member,sections,options):
                    covered=false
                    break
            if covered:
                for member: int in group:
                    if member!=rep:
                        merged.append(member)
            else:
                remaining.append(group.duplicate())
        var own_group_found:=false
        for group: Array in remaining:
            own_group_found=own_group_found or group.has(rep)
        if own_group_found or remaining.size()+1>=original.size():
            continue
        remaining.append(merged)
        remaining.sort_custom(func(a: Array,b: Array)->bool: return int(a.min())<int(b.min()))
        _append_unique(out,remaining)
    # Alternate representatives of the already proven candidate groups.
    for i in original.size():
        for j in range(1,original[i].size()):
            var plan:=original.duplicate(true)
            var group: Array=plan[i]
            var rep: int=group.pop_at(j)
            group.push_front(rep)
            _append_unique(out,plan)
    return out

static func _witness(target: Dictionary,faces: PackedFloat64Array,options: Array) -> Dictionary:
    for route: Dictionary in options:
        for w in route_crossings(target,route):
            if RATING.supports(faces,w.u,w.bed,float(target.level_m)):
                return {"route":route,"crossing":w}
    return {}

# Reconcile all nominal ports against the actual retained faces. Return
# a full atomic publication candidate, not a mutation of prior sections.
# Every wet nomination must be assigned once to a real positive cut; a
# genuinely closed section stays zero. Ambiguity fails closed.
static func reconcile(sections: Array[Dictionary],options: Array,groups: Array,active: Array[int],areas: PackedFloat64Array,faces: Array) -> Dictionary:
    var accepted: Array[Dictionary]=sections.duplicate(true)
    var routes: Array[PackedVector3Array]=[]
    routes.resize(sections.size())
    var owned: Dictionary={}
    var empty_groups: Array[int]=[]
    for i in active.size():
        var rep:=active[i]
        var s: Dictionary=accepted[rep]
        var rating:=RATING.prepare(faces[i],areas[i])
        if rating.is_empty():
            return {"ok":false,"reason":"PORT_NATIVE_CUT_INCONSISTENT_"+str(rep+1)}
        s.native_rating=rating
        s.native_faces=faces[i].duplicate()
        if areas[i]<=0.000001 and float(s.sill_m)<float(s.level_m):
            empty_groups.append(i)
            continue
        for member: int in groups[i]:
            if owned.has(member):
                return {"ok":false,"reason":"DUPLICATE_NOMINATION"}
            if areas[i]<=0.000001:
                if member!=rep or float(accepted[member].sill_m)<float(s.level_m):
                    return {"ok":false,"reason":"CLOSED_ALIAS"}
                routes[member]=PackedVector3Array()
            else:
                var witness:=_witness(sections[rep],faces[i],options[member]) if compatible(sections[rep],sections[member]) else {}
                if witness.is_empty():
                    return {"ok":false,"reason":"PORT_NATIVE_CUT_WITNESS_"+str(member+1),"representative":rep+1}
                routes[member]=witness.route.path
                if member==rep:
                    s.control_m=maxf(float(witness.route.control_m),float(rating.floor_m))
                    s.route_outlet_index=int(witness.route.outlet_index)
                else:
                    accepted[member].alias_of=rep
            owned[member]=rep
    for i in empty_groups:
        var owner:=-1
        var saved: Dictionary={}
        for j in active.size():
            if j==i or areas[j]<=0.000001:
                continue
            var rep:=active[j]
            var target: Dictionary=accepted[rep]
            var matches: Dictionary={}
            for member: int in groups[i]:
                if not compatible(target,accepted[member]):
                    break
                var witness:=_witness(target,faces[j],options[member])
                if witness.is_empty():
                    break
                matches[member]=witness.route.path
            if matches.size()!=groups[i].size():
                continue
            if owner>=0:
                return {"ok":false,"reason":"AMBIGUOUS_OCCLUDED_CUT"}
            owner=rep
            saved=matches
        if owner<0:
            return {"ok":false,"reason":"PORT_NATIVE_CUT_OCCLUDED_"+str(active[i]+1)}
        for member: int in groups[i]:
            if owned.has(member):
                return {"ok":false,"reason":"DUPLICATE_NOMINATION"}
            accepted[member].alias_of=owner
            routes[member]=saved[member]
            owned[member]=owner
    if owned.size()!=sections.size():
        return {"ok":false,"reason":"UNASSIGNED_NOMINATION"}
    return {"ok":true,"sections":accepted,"routes":routes,"owners":owned}
