extends RefCounted
# Expand an actual observed receiver, based on its own complete local
# mouth inventory. Only the existing one/two opposite X-plane cuts are
# supported. An unknown outlet or mismatch leaves the graph unchanged.
const SHORELINE=preload("res://scripts/hydraulics/hydraulic_expanded_shoreline.gd")
const BACKWATER=preload("res://scripts/hydraulics/hydraulic_backwater_geometry.gd")
const SURCHARGE=preload("res://scripts/hydraulics/hydraulic_surcharge.gd")
const EPS:=0.0002

static func reciprocal(a: RefCounted,b: RefCounted,section: Dictionary,revision: int,generation: int) -> Dictionary:
    if not is_instance_valid(a) or not is_instance_valid(b) or a.water_overlaps(b):
        return {"reason":"OVERLAP_OR_EPOCH"}
    var c: Vector3=section.get("crest",Vector3.INF)
    if not c.is_finite():
        return {"reason":"INVALID_SECTION"}
    var widths:=PackedFloat64Array()
    for h: float in [c.y-0.0625,c.y+0.25,c.y+0.5]:
        var sa: Dictionary=a.water_section(revision,generation,h)
        var sb: Dictionary=b.water_section(revision,generation,h)
        if sa.get("status")!="OBSERVED_WATER_SECTION" or sb.get("status")!="OBSERVED_WATER_SECTION":
            return {"reason":"SECTION_UNAVAILABLE"}
        var wa:=BACKWATER.plane_width(sa.vertices,c.x)
        var wb:=BACKWATER.plane_width(sb.vertices,c.x)
        if absf(wa-wb)>EPS or (h<c.y and maxf(wa,wb)>EPS) or (h>c.y and minf(wa,wb)<=EPS):
            return {"reason":"RECIPROCAL_WIDTH","h":h,"a":wa,"b":wb}
        widths.append(wb)
    return {"status":"OBSERVED_RECIPROCAL","widths":widths}

static func expand(geo: RefCounted,upstream: RefCounted,incoming: Dictionary,old: RefCounted,mouths: Array,partial: bool,rest: Vector3,revision: int,generation: int) -> Dictionary:
    if partial or mouths.is_empty() or mouths.size()>2 or not is_instance_valid(old) or not old.water_contains(revision,generation,rest):
        return {"reason":"RECEIVER_INVENTORY_OR_REST"}
    var c: Vector3=incoming.get("crest",Vector3.INF)
    var base: Dictionary=old.water_profile(revision,generation)
    if not c.is_finite() or base.get("status")!="OBSERVED_PROFILE" or base.get("partitioned_control",true) or base.get("ceiling_ticks")!=roundi(c.y*16.0)-1:
        return {"reason":"RECEIVER_BASE_CEILING"}
    var sections: Array[Dictionary]=[]
    var extra: Dictionary={}
    var seen:=false
    for mouth: Dictionary in mouths:
        var section: Dictionary=mouth.get("rating_section",{})
        var pos: Vector3=mouth.get("position",Vector3.INF)
        if not pos.is_finite() or section.get("status")!="OBSERVED_SECTION" or section.get("crest")!=pos or section.get("revision")!=revision or section.get("generation")!=generation or absf(pos.y-c.y)>EPS or absf(pos.z-c.z)>EPS:
            return {"reason":"RECEIVER_MOUTH_NOT_RATED","mouth":mouth}
        if pos.distance_to(c)<EPS:
            if seen or section.points!=incoming.points:
                return {"reason":"RETURN_MOUTH_MISMATCH"}
            seen=true
        elif extra.is_empty():
            extra=mouth
        else:
            return {"reason":"DUPLICATE_FRONTIER"}
        sections.append(section)
    if not seen:
        return {"reason":"RETURN_MOUTH_MISSING"}
    var built: Dictionary
    if extra.is_empty():
        built=BACKWATER.receiver(geo,upstream,incoming,rest,revision,generation)
        if built.get("status")!="OBSERVED_RECEIVER_CONTROL":
            return built
    else:
        var cap:=float(base.ceiling_ticks)/16.0
        var top: Dictionary=old.water_section(revision,generation,cap)
        if top.get("status")!="OBSERVED_WATER_SECTION":
            return {"reason":"BASE_SECTION_UNAVAILABLE"}
        var proof:=SURCHARGE.capture_planform(geo,top.vertices,cap,c.y+0.5,revision,generation)
        proof["vertices"]=top.vertices
        proof["base_ml"]=base.capacity_ml
        built=SHORELINE.capture(geo,old,proof,sections,rest,revision,generation)
        if built.get("status")!="OBSERVED_EXPANDED_SHORELINE":
            return built
    var model: RefCounted=built.model
    var p: Dictionary=model.water_profile(revision,generation)
    var curve: PackedInt64Array=p.get("capacity_samples_ml",PackedInt64Array())
    var old_curve: PackedInt64Array=base.capacity_samples_ml
    if p.get("floor_ticks")!=base.floor_ticks or p.get("ceiling_ticks")!=roundi((c.y+0.5)*16.0) or curve.size()<=old_curve.size() or curve.slice(0,old_curve.size())!=old_curve:
        return {"reason":"BASE_CURVE_CHANGED"}
    var contact:=reciprocal(upstream,model,incoming,revision,generation)
    if contact.get("status")!="OBSERVED_RECIPROCAL" or not model.water_contains(revision,generation,rest):
        return contact
    return {"status":"OBSERVED_DYNAMIC_CONTROL","model":model,"profile":p,"frontier":extra,"widths":contact.widths,"base_ml":base.capacity_ml,"cut_left":built.cut_left,"cut_right":built.cut_right}
