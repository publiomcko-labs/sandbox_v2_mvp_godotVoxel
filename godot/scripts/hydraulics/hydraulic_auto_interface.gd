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

static func reciprocal(a: Dictionary,b: Dictionary) -> bool:
    if a.has("alias_of") or b.has("alias_of") or not a.has("native_rating") or not b.has("native_rating") or not a.has("native_faces") or not b.has("native_faces"):
        return false
    if a.get("revision")!=b.get("revision") or a.get("generation")!=b.get("generation") or absf(float(a.control_m)-float(b.control_m))>EPS or absf(float(a.level_m)-float(b.level_m))>EPS:
        return false
    var ca: Vector3=a.anchor
    var cb: Vector3=b.anchor
    var fa: Vector2=a.forward
    var fb: Vector2=b.forward
    if Vector2(ca.x-cb.x,ca.z-cb.z).length()>EPS or (fa+fb).length()>EPS:
        return false
    var ka:=_key(a)
    return not ka.is_empty() and ka==_key(b) and float(a.native_rating.area_m2)>EPS and float(b.native_rating.area_m2)>EPS

static func local_rate(s: Dictionary,a: float,b: float) -> float:
    var high:=maxf(a,b)
    var low:=minf(a,b)
    var q:=VARIABLE.port_rate(s,high)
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
