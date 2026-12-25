extends RefCounted
# Only nominate an adjacent return in the existing serial cascade.
# An observed link is provenance, not a proof of shared storage.
static func _live_mouth(m: Dictionary,revision: int,generation: int) -> bool:
    if m.get("status")!="OBSERVED_LOCAL_RIM" or m.get("authorized",true) or m.get("certified",true) or m.get("revision")!=revision or m.get("generation")!=generation or typeof(m.get("activation_ticks"))!=TYPE_INT:
        return false
    for key in ["position","approach","downstream"]:
        if typeof(m.get(key))!=TYPE_VECTOR3 or not Vector3(m[key]).is_finite():
            return false
    return true

static func classify(models: Array, mouths: Array, routes: Array, revision: int, generation: int) -> Dictionary:
    var n:=models.size()
    if n==0 or mouths.size()!=n or routes.size()!=n-1 or generation<=0:
        return {"kind":"INVALID","reason":"CASCADE_IDENTITY"}
    var tail: Dictionary=mouths[-1]
    if not _live_mouth(tail,revision,generation) or not is_instance_valid(models[-1]):
        return {"kind":"INVALID","reason":"TAIL_MOUTH_STALE_OR_INVALID"}
    if not models[-1].water_covers(revision,generation,tail.approach) or models[-1].water_covers(revision,generation,tail.downstream):
        return {"kind":"INVALID","reason":"TAIL_MOUTH_NOT_SEPARATE"}
    var receivers: Array[int]=[]
    for i in range(n-1):
        if not is_instance_valid(models[i]):
            return {"kind":"INVALID","reason":"MODEL_MISSING"}
        if models[i].water_covers(revision,generation,tail.downstream):
            receivers.append(i)
    if receivers.is_empty():
        return {"kind":"NEW_RECEIVER","reason":"NO_KNOWN_RETURN"}
    if receivers.size()!=1:
        return {"kind":"BLOCKED","reason":"RETURN_AMBIGUOUS","receivers":receivers}
    if receivers[0]!=n-2:
        return {"kind":"BLOCKED","reason":"NON_ADJACENT_RETURN","receiver":receivers[0]+1}
    var prev: Dictionary=mouths[-2]
    if not _live_mouth(prev,revision,generation):
        return {"kind":"BLOCKED","reason":"PREDECESSOR_MOUTH_STALE"}
    var a: Dictionary=models[-2].water_profile(revision,generation)
    var b: Dictionary=models[-1].water_profile(revision,generation)
    if a.get("status")!="OBSERVED_PROFILE" or b.get("status")!="OBSERVED_PROFILE" or a.get("ceiling_ticks")!=prev.activation_ticks or b.get("ceiling_ticks")!=tail.activation_ticks:
        return {"kind":"BLOCKED","reason":"PROFILE_MOUTH_LEVEL_MISMATCH"}
    if prev.activation_ticks!=tail.activation_ticks:
        return {"kind":"BLOCKED","reason":"DIFFERENT_HEAD_RETURN"}
    var route: PackedVector3Array=routes[-1]
    if route.size()<2 or not route[0].is_finite() or not route[-1].is_finite() or route[0].distance_to(Vector3(prev.position)+Vector3.UP*0.12)>0.0625 or not models[-2].water_covers(revision,generation,prev.approach):
        return {"kind":"BLOCKED","reason":"NO_ADMITTED_FORWARD_ROUTE"}
    # The prior admitted Scout may have travelled a curved route or started
    # on a different part of a broad sill. Its first sampled downstream
    # column need not lie inside the final receiver footprint.
    return {"kind":"MERGE_CANDIDATE","reason":"RETURN_TO_LINKED_PREDECESSOR","receiver":n-1,"tail":n,"ceiling_ticks":int(tail.activation_ticks),"crossing_upper":int(tail.activation_ticks)+1,"mouth_distance_m":Vector3(prev.position).distance_to(tail.position),"reciprocal_coverage":models[-1].water_covers(revision,generation,prev.downstream)}
