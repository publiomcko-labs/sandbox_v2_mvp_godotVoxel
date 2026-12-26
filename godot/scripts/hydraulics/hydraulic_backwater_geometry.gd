extends RefCounted
# Receiver-side native control volumes across observed shared saddle planes.
# Closed dry outer boundaries, one admitted portal side; no lower exit.
const EPS:=0.0002

static func plane_width(vertices: PackedVector3Array,x: float) -> float:
    var width:=0.0
    for i in range(0,vertices.size(),3):
        for j in range(3):
            var a:=vertices[i+j]
            var b:=vertices[i+(j+1)%3]
            if absf(a.x-x)<EPS and absf(b.x-x)<EPS:
                width+=absf(a.z-b.z)
    return width

static func receiver(geo: RefCounted,source: RefCounted,section: Dictionary,rest: Vector3,revision: int,generation: int) -> Dictionary:
    var c: Vector3=section.get("crest",Vector3.INF)
    if not c.is_finite() or not rest.is_finite() or not is_instance_valid(source) or not ClassDB.class_exists("DomainSnapshotProbe") or section.get("revision")!=revision or section.get("generation")!=generation or absf(c.x-roundf(c.x))>EPS or absf(c.z-roundf(c.z))>EPS or c.x==0.0 or signf(c.x)*(rest.x-c.x)<=0.25 or rest.y>=c.y:
        return {"reason":"BACKWATER_RECEIVER_INPUT"}
    var p: Dictionary=source.water_profile(revision,generation)
    if not p.get("partitioned_control",false) or p.get("authorized",true) or p.get("certified",true):
        return {"reason":"BACKWATER_SOURCE_PROFILE"}
    var points: PackedVector3Array=section.get("points",PackedVector3Array())
    if points.size()<3:
        return {"reason":"BACKWATER_MOUTH_SECTION"}
    var zlo:=c.z
    var zhi:=c.z
    for v in points:
        if not v.is_finite() or absf(v.x-c.x)>EPS:
            return {"reason":"BACKWATER_MOUTH_PLANE"}
        zlo=minf(zlo,v.z)
        zhi=maxf(zhi,v.z)
    var plane:=roundi(c.x)
    var other:=plane+roundi(signf(c.x))*12
    var origin:=Vector3i(mini(plane,other),floori(rest.y)-2,roundi(c.z)-8)
    var limit:=float(p.ceiling_ticks)/16.0
    var upper:=Vector3i(maxi(plane,other),ceili(limit)+1,roundi(c.z)+8)
    var size:=upper-origin+Vector3i.ONE
    if size.x<2 or size.y<2 or size.z<2 or size.x*size.y*size.z>262144:
        return {"reason":"BACKWATER_CAPTURE_LIMIT"}
    var field: Dictionary=geo.capture_field(origin,size)
    if not field.get("available",false) or field.get("revision")!=revision or field.get("generation")!=generation or field.get("origin")!=origin or field.get("size")!=size:
        return {"reason":"BACKWATER_CAPTURE_UNKNOWN","origin":origin,"size":size}
    var native: RefCounted=ClassDB.instantiate("DomainSnapshotProbe")
    if not is_instance_valid(native) or not native.has_method("begin_implicit_cut"):
        return {"reason":"BACKWATER_NATIVE_UNAVAILABLE"}
    var result: Dictionary=native.begin_implicit_cut(field.bytes,origin,size,revision,generation,rest,int(p.ceiling_ticks),Vector2i(floori(zlo),ceili(zhi)),roundi(c.y*16.0)-1)
    for i in range(128):
        if result.get("status")!="PENDING":
            break
        result=native.step_implicit(revision,generation,256,2000)
    if result.get("status")!="READY" or (int(result.get("cut_left",0))<=0 if c.x>0 else int(result.get("cut_right",0))<=0) or (int(result.get("cut_right",0))!=0 if c.x>0 else int(result.get("cut_left",0))!=0):
        return {"reason":"BACKWATER_OTHER_EXIT_OR_UNKNOWN","work":result}
    var model: RefCounted=native.implicit_water_model(revision,generation)
    if not is_instance_valid(model) or geo.revision!=revision or not geo._generation_matches(generation) or source.water_overlaps(model) or not model.water_contains(revision,generation,rest):
        return {"reason":"BACKWATER_RECEIVER_OVERLAP_OR_EPOCH"}
    # Positive reciprocal cross-section along the very same interface.
    # Check two levels and no contact below the observed crest.
    var widths:=PackedFloat64Array()
    for h: float in [c.y-0.0625,c.y+0.25,c.y+0.5]:
        var a: Dictionary=source.water_section(revision,generation,h)
        var b: Dictionary=model.water_section(revision,generation,h)
        if a.get("status")!="OBSERVED_WATER_SECTION" or b.get("status")!="OBSERVED_WATER_SECTION":
            return {"reason":"BACKWATER_RECIPROCAL_SECTION"}
        var wa:=plane_width(a.vertices,c.x)
        var wb:=plane_width(b.vertices,c.x)
        if absf(wa-wb)>EPS or (h<c.y and maxf(wa,wb)>EPS) or (h>c.y and minf(wa,wb)<=EPS):
            return {"reason":"BACKWATER_RECIPROCAL_WIDTH","level":h,"source_width":wa,"receiver_width":wb}
        widths.append(wb)
    return {"status":"OBSERVED_RECEIVER_CONTROL","model":model,"widths":widths,"cut_left":result.cut_left,"cut_right":result.cut_right,"profile":model.water_profile(revision,generation)}
