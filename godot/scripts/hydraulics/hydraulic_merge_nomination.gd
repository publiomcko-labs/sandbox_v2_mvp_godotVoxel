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

# Graph arbitration: use the admitted edge's own mouth, not the primary
# mouth or position of a basin in the array. Lower receivers still run Scout.
static func classify_network(models: Array,state: Dictionary,routes: Array,edge_mouths: Array,child: int,mouth: Dictionary,revision: int,generation: int) -> Dictionary:
    var links: Array=state.get("links",[])
    var basins: Array=state.get("basins",[])
    if child<0 or child>=models.size() or basins.size()!=models.size() or links.size()!=routes.size() or routes.size()!=edge_mouths.size() or not state.get("conserved",false) or generation<=0:
        return {"kind":"INVALID","reason":"NETWORK_IDENTITY"}
    if not _live_mouth(mouth,revision,generation) or not is_instance_valid(models[child]) or not models[child].water_covers(revision,generation,mouth.approach) or models[child].water_covers(revision,generation,mouth.downstream):
        return {"kind":"INVALID","reason":"MOUTH_NOT_SEPARATE_OR_STALE"}
    var receivers: Array[int]=[]
    for i in range(models.size()):
        if not is_instance_valid(models[i]):
            return {"kind":"INVALID","reason":"MODEL_MISSING"}
        if i!=child and models[i].water_covers(revision,generation,mouth.downstream):
            receivers.append(i)
    if receivers.is_empty():
        return {"kind":"NEW_RECEIVER","reason":"NO_KNOWN_RETURN"}
    if receivers.size()!=1:
        return {"kind":"BLOCKED","reason":"RETURN_AMBIGUOUS"}
    var parent:=receivers[0]
    var a: Dictionary=models[parent].water_profile(revision,generation)
    var b: Dictionary=models[child].water_profile(revision,generation)
    if a.get("status")!="OBSERVED_PROFILE" or b.get("status")!="OBSERVED_PROFILE" or b.get("ceiling_ticks")!=mouth.activation_ticks:
        return {"kind":"BLOCKED","reason":"PROFILE_MOUTH_LEVEL_MISMATCH"}
    if int(a.ceiling_ticks)<int(b.ceiling_ticks):
        return {"kind":"NEW_RECEIVER","reason":"KNOWN_LOWER_RECEIVER_REQUIRES_SCOUT"}
    if int(a.ceiling_ticks)!=int(b.ceiling_ticks):
        return {"kind":"BLOCKED","reason":"DIFFERENT_HEAD_RETURN"}
    var internal:=-1
    var edge_ids: Array[int]=[]
    var nearest:=INF
    for i in range(links.size()):
        var e: Dictionary=links[i]
        if int(e.from)==parent and int(e.to)==child:
            var prev: Dictionary=edge_mouths[i]
            var route: PackedVector3Array=routes[i]
            if not _live_mouth(prev,revision,generation) or int(prev.activation_ticks)!=int(a.ceiling_ticks) or route.size()<2 or not route[0].is_finite() or not route[-1].is_finite() or route[0].distance_to(Vector3(prev.position)+Vector3.UP*0.12)>0.0625 or not models[parent].water_covers(revision,generation,prev.approach):
                return {"kind":"BLOCKED","reason":"NO_ADMITTED_FORWARD_ROUTE"}
            var link_id:=int(e.link_id)
            if link_id<=0 or link_id in edge_ids:
                return {"kind":"INVALID","reason":"DUPLICATE_INTERNAL_LINK_ID"}
            edge_ids.append(link_id)
            var distance:=Vector3(prev.position).distance_to(mouth.position)
            if distance<nearest:
                nearest=distance
                internal=i
        elif int(e.from) in [parent,child]:
            # Cannot preserve a currently active outward port under a new
            # head until it has been re-surveyed. Never discard it.
            return {"kind":"BLOCKED","reason":"EXTERNAL_OUTLET_REQUIRES_REARBITRATION"}
    if internal<0 or child==0:
        return {"kind":"BLOCKED","reason":"NO_ADMITTED_FORWARD_ROUTE"}
    var prev: Dictionary=edge_mouths[internal]
    if not state.get("full",false):
        return {"kind":"WAIT","reason":"FILL_NETWORK_BEFORE_MERGE"}
    return {"kind":"MERGE_CANDIDATE","reason":"RETURN_TO_LINKED_PREDECESSOR","receiver":parent+1,"tail":child+1,"parent":parent,"child":child,"edge_id":int(links[internal].link_id),"edge_ids":edge_ids,"ceiling_ticks":int(b.ceiling_ticks),"crossing_upper":int(b.ceiling_ticks)+1,"mouth_distance_m":Vector3(prev.position).distance_to(mouth.position),"reciprocal_coverage":models[child].water_covers(revision,generation,prev.downstream)}

# Stable ID mapping: the ledger is authoritative. Verify all unrelated
# stocks and every retained physical route, including parallel incoming links.
static func audit_pair(before: Dictionary,after: Dictionary,parent: int,child: int) -> Dictionary:
    var old: Array=before.get("basins",[])
    var new: Array=after.get("basins",[])
    var prior: Array=before.get("links",[])
    var links: Array=after.get("links",[])
    if parent<0 or child<=0 or parent==child or parent>=old.size() or child>=old.size() or not before.get("full",false) or old.size()!=new.size()+1 or not after.get("conserved",false):
        return {}
    for key in ["total_ml","input_ml","source_identity","tick"]:
        if before.get(key)!=after.get(key):
            return {}
    if after.get("pending_ml",-1)!=0 or after.get("transit_ml",-1)!=0 or int(after.get("merge_count",-1))!=int(before.get("merge_count",-1))+1:
        return {}
    var joined:=parent-int(parent>child)
    var merge: Dictionary=after.get("last_merge",{})
    if merge.get("left")!=old[parent].group_id or merge.get("right")!=old[child].group_id or merge.get("group")!=new[joined].group_id or int(new[joined].stock_ml)!=int(old[parent].stock_ml)+int(old[child].stock_ml) or int(new[joined].capacity_ml)<=int(new[joined].stock_ml):
        return {}
    if after.get("source_group")!=(new[joined].group_id if parent==0 else before.get("source_group")):
        return {}
    for i in range(old.size()):
        if i not in [parent,child] and old[i]!=new[i-int(i>child)]:
            return {}
    var retained: Array[int]=[]
    var removed: Array[int]=[]
    var receipts: Array=merge.get("retired_links",[])
    var ids: Array[int]=[]
    for i in range(prior.size()):
        var e: Dictionary=prior[i]
        if int(e.link_id)<=0 or int(e.link_id) in ids:
            return {}
        ids.append(int(e.link_id))
        if int(e.from)==parent and int(e.to)==child:
            var expected: Dictionary=e.duplicate(true)
            expected.erase("from")
            expected.erase("to")
            expected["from_group"]=old[parent].group_id
            expected["to_group"]=old[child].group_id
            if e.emitted_ml!=e.arrived_ml or receipts.count(expected)!=1:
                return {}
            removed.append(i)
    if removed.is_empty() or receipts.size()!=removed.size() or prior.size()!=links.size()+removed.size():
        return {}
    for e: Dictionary in links:
        var match_index:=-1
        for i in range(prior.size()):
            if e.link_id==prior[i].link_id:
                if match_index>=0:
                    return {}
                match_index=i
        if match_index<0 or match_index in removed or match_index in retained:
            return {}
        var expected: Dictionary=prior[match_index].duplicate(true)
        var dest:=int(expected.to)
        if dest==child:
            dest=parent
        expected.to=dest-int(dest>child)
        expected.from=int(expected.from)-int(int(expected.from)>child)
        if expected!=e:
            return {}
        retained.append(match_index)
    return {"joined":joined,"removed":removed[0],"removed_indices":removed,"retained":retained}
