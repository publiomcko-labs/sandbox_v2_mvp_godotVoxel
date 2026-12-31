extends RefCounted
const VARIABLE=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const EPS:=0.0001
# Strict matching of native cut-face receipts in world space. A mismatch
# is not evidence of a shared hydraulic plane; it must not trigger a merge.
static func _key(s: Dictionary) -> Array[String]:
    var out: Array[String]=[]
    var faces: PackedFloat64Array=s.get("native_faces",PackedFloat64Array())
    if faces.is_empty() or faces.size()%7!=0:
        return out
    var center: Vector3=s.anchor
    var normal: Vector2=s.normal
    for k in range(0,faces.size(),7):
        var pts: Array[String]=[]
        for j in 3:
            var u:=faces[k+2*j]
            var h:=faces[k+2*j+1]
            pts.append("%d,%d,%d"%[roundi((center.x+normal.x*u)*10000.0),roundi(h*10000.0),roundi((center.z+normal.y*u)*10000.0)])
        pts.sort()
        out.append(":".join(pts)+"/"+str(roundi(faces[k+6]*10000.0)))
    out.sort()
    return out

# Compare the actual planar aperture, not triangle ordering or the
# minimax activation of only one side. Convex triangle intersections
# produce a common section with the stricter activation on every piece.
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const MAX_PAIR_TESTS:=65536

static func _area(p: PackedVector2Array) -> float:
    var a:=0.0
    for i in p.size():
        a+=p[i].cross(p[(i+1)%p.size()])
    return a*0.5

static func _clip(p: PackedVector2Array,a: Vector2,b: Vector2) -> PackedVector2Array:
    var out:=PackedVector2Array()
    if p.is_empty():
        return out
    var d:=b-a
    var last:=p[-1]
    var prev:=d.cross(last-a)
    for v in p:
        var now:=d.cross(v-a)
        if (prev>=0.0)!=(now>=0.0):
            out.append(last.lerp(v,clampf(prev/(prev-now),0.0,1.0)))
        if now>=0.0:
            out.append(v)
        last=v
        prev=now
    return out

static func _triangles(s: Dictionary,ref: Dictionary,cap: float) -> Dictionary:
    var faces: PackedFloat64Array=s.get("native_faces",PackedFloat64Array())
    if faces.is_empty() or faces.size()%7!=0:
        return {}
    var offset:=Vector2(s.anchor.x-ref.anchor.x,s.anchor.z-ref.anchor.z).dot(ref.normal)
    var orientation: float=Vector2(s.normal).dot(ref.normal)
    var total:=0.0
    var wet:=0.0
    var parts: Array[Dictionary]=[]
    for k in range(0,faces.size(),7):
        var activation:=faces[k+6]
        if not is_finite(activation):
            return {}
        var p:=PackedVector2Array()
        for j in 3:
            var v:=Vector2(offset+orientation*faces[k+2*j],faces[k+2*j+1])
            if not v.is_finite():
                return {}
            p.append(v)
        var area:=_area(p)
        if absf(area)<=0.00000001:
            continue
        total+=absf(area)
        if area<0.0:
            p.reverse()
        p=_clip(p,Vector2(1,cap),Vector2(0,cap))
        var clipped:=absf(_area(p))
        if clipped>0.00000001:
            wet+=clipped
            parts.append({"p":p,"activation":activation})
    if absf(total-float(s.native_rating.area_m2))>maxf(0.00005,total*0.0001):
        return {}
    return {"parts":parts,"area":wet}

static func shared(a: Dictionary,b: Dictionary) -> Dictionary:
    if a.has("alias_of") or b.has("alias_of") or not a.has("native_rating") or not b.has("native_rating") or not a.has("native_faces") or not b.has("native_faces"):
        return {}
    if a.get("revision")!=b.get("revision") or a.get("generation")!=b.get("generation") or absf(float(a.control_m)-float(b.control_m))>EPS:
        return {}
    var ca: Vector3=a.anchor
    var cb: Vector3=b.anchor
    var fa: Vector2=a.forward
    var fb: Vector2=b.forward
    var displacement:=Vector2(cb.x-ca.x,cb.z-ca.z)
    if absf(displacement.dot(fa))>EPS or (fa+fb).length()>EPS or (Vector2(a.normal)+Vector2(b.normal)).length()>EPS:
        return {}
    var cap:=minf(float(a.level_m),float(b.level_m))
    if not is_finite(cap) or cap<=float(a.control_m):
        return {}
    var aa:=_triangles(a,a,cap)
    var bb:=_triangles(b,a,cap)
    if aa.is_empty() or bb.is_empty() or aa.parts.size()*bb.parts.size()>MAX_PAIR_TESTS:
        return {}
    var faces:=PackedFloat64Array()
    var area:=0.0
    for x: Dictionary in aa.parts:
        for y: Dictionary in bb.parts:
            var p: PackedVector2Array=x.p
            var q: PackedVector2Array=y.p
            for j in q.size():
                p=_clip(p,q[j],q[(j+1)%q.size()])
                if p.size()<3:
                    break
            if p.size()<3:
                continue
            for j in range(1,p.size()-1):
                var ar:=absf((p[j]-p[0]).cross(p[j+1]-p[0]))*0.5
                if ar<=0.00000001:
                    continue
                area+=ar
                faces.append_array(PackedFloat64Array([p[0].x,p[0].y,p[j].x,p[j].y,p[j+1].x,p[j+1].y,maxf(float(x.activation),float(y.activation))]))
    # The entire observed opening below the common cap must coincide.
    # A small overlapping fragment cannot authorize a shared interface.
    var tol:=maxf(0.00005,area*0.0001)
    if area<=EPS or absf(area-float(aa.area))>tol or absf(area-float(bb.area))>tol:
        return {}
    var rating:=RATING.prepare(faces,area)
    if rating.is_empty():
        return {}
    var joint:=a.duplicate(true)
    joint.level_m=cap
    joint.native_faces=faces
    joint.native_rating=rating
    return joint

# A retained shared plane may close completely or change activation.
# Compare stable plane identity against both previous native receipts.
# A one-sided/mismatched aperture is ambiguity, not a closed-cut proof.
static func edited(a: Dictionary,b: Dictionary,old_a: Dictionary,old_b: Dictionary,floor_m: float,r: int,g: int) -> Dictionary:
    if not is_finite(floor_m):
        return {}
    for pair in [[a,old_a],[b,old_b]]:
        var now: Dictionary=pair[0]
        var old: Dictionary=pair[1]
        if now.get("revision")!=r or now.get("generation")!=g or now.has("alias_of") or not now.has("native_faces") or not now.has("native_rating"):
            return {}
        if now.get("anchor")!=old.get("anchor") or now.get("forward")!=old.get("forward") or now.get("normal")!=old.get("normal"):
            return {}
    if (Vector2(a.forward)+Vector2(b.forward)).length()>EPS or (Vector2(a.normal)+Vector2(b.normal)).length()>EPS:
        return {}
    var offset:=Vector2(b.anchor.x-a.anchor.x,b.anchor.z-a.anchor.z)
    if absf(offset.dot(a.forward))>EPS:
        return {}
    var ra:=RATING.prepare(a.native_faces,float(a.native_rating.area_m2))
    var rb:=RATING.prepare(b.native_faces,float(b.native_rating.area_m2))
    if ra.is_empty() or rb.is_empty():
        return {}
    if a.native_faces.is_empty() and b.native_faces.is_empty() and a.native_rating.area_m2==0.0 and b.native_rating.area_m2==0.0:
        return {"status":"CLOSED"}
    if ra.area_m2<=EPS or rb.area_m2<=EPS or not is_finite(ra.floor_m) or not is_finite(rb.floor_m):
        return {}
    var left:=a.duplicate(true)
    var right:=b.duplicate(true)
    var control:=maxf(floor_m,maxf(ra.floor_m,rb.floor_m))
    left.control_m=control
    right.control_m=control
    var joint:=shared(left,right)
    if joint.is_empty():
        return {}
    joint.control_m=maxf(control,float(joint.native_rating.floor_m))
    if joint.control_m>=joint.level_m:
        return {}
    return {"status":"OPEN","shared":joint}

static func reciprocal(a: Dictionary,b: Dictionary) -> bool:
    return not shared(a,b).is_empty()

static func local_rate(s: Dictionary,a: float,b: float) -> float:
    var high:=maxf(a,b)
    var low:=minf(a,b)
    # Use only the common observed cross section, never widen it by extrapolation.
    var q:=VARIABLE.port_rate(s,minf(high,float(s.level_m)))
    if q.get("status")!="OBSERVED_LOCAL_ESTIMATE":
        return 0.0
    var free:=float(q.free_lps)
    var sill:=float(s.control_m)
    if free<=0.0 or a==b:
        return 0.0
    if low<=sill:
        return signf(a-b)*free
    # Bounded local approximation of critical/submerged response, not a
    # long channel PDE. Native rating is authoritative only for this lab.
    var ratio:=clampf((low-sill)/(high-sill),0.0,1.0)
    var factor:=1.0 if ratio<=2.0/3.0 else ratio*sqrt(2.0*(1.0-ratio))/pow(2.0/3.0,1.5)
    return signf(a-b)*free*clampf(factor,0.0,1.0)
