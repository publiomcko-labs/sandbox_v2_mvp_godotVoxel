extends RefCounted
# Adapter between existing native variable control volumes and a single
# network ledger. All geometry remains provisional; no production writes.
const NETWORK=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const VARIABLE=preload("res://scripts/hydraulics/hydraulic_variable_discharge.gd")
const INTERFACE=preload("res://scripts/hydraulics/hydraulic_auto_interface.gd")
const OVERFLOW=preload("res://scripts/hydraulics/hydraulic_overflow_launch.gd")
const PARTITION=preload("res://scripts/hydraulics/hydraulic_variable_partition.gd")
const RATING=preload("res://scripts/hydraulics/hydraulic_variable_native_rating.gd")
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const EDIT_INDEX=preload("res://scripts/hydraulics/hydraulic_auto_edit_index.gd")
const ROUTE_EDIT=preload("res://scripts/hydraulics/hydraulic_auto_route_revision.gd")
const ALT_ROUTE=preload("res://scripts/hydraulics/hydraulic_auto_route_recovery.gd")
const RETIRED=preload("res://scripts/hydraulics/hydraulic_auto_retired_route.gd")
const STRANDED=preload("res://scripts/hydraulics/hydraulic_auto_stranded_dom.gd")
const STRANDED_VIEW=preload("res://scripts/hydraulics/hydraulic_implicit_view.gd")
var stranded_queue: Array[Dictionary]=[]
var stranded_attempted: Dictionary={}
var stranded_active: Dictionary={}
var stranded_receipts: Array[Dictionary]=[]
var stranded_next_us:=0
var retired_jobs: Dictionary={}
var retired_owner_waits: Dictionary={}
var retired_receipts: Array[Dictionary]=[]
var edit_index:=EDIT_INDEX.new()
var edit_event: Dictionary={}
var edit_tasks: Array[int]=[]
var edit_receipts: Array[Dictionary]=[]
var route_repairs: Dictionary={}
var route_edit_receipts: Array[Dictionary]=[]
var ledger:=NETWORK.new()
var nodes: Array[Dictionary]=[]
var ports: Dictionary={}
# At most one early search per basin before its canonical cut is accepted.
# This is observation only: provisional receivers never enter the ledger.
var early: Dictionary={}
# Dry DOMs retained independently of rejected launch routes, at most one per source.
var retained_doms: Dictionary={}
var revision: int
var generation: int
var geo: RefCounted
var terrain: Node3D
var source_on:=false
var source_lps:=1000.0
var speed:=1
var replay_source_pending:=false
var replay_source_started:=false
var fault:=""
var _cursor:=0
var _history_seen:=0
var _streams: Array[MeshInstance3D]=[]
var prelaunches:=0
var returned_receivers:=0
var search_visible:=true
var xray:=true
var _first_deliveries: Dictionary={}
var _cascade_reported:=false
var _extended_cascade_reported:=false
var _route_lengths: Array[PackedFloat64Array]=[]
var last_flow_samples: Array[Dictionary]=[]
const FLOW_SAMPLE_TICKS:=100
# Geometry is asynchronous in wall time. At 10x, 60 real seconds
# correspond to 600 simulated seconds of potential incoming water.
# This is a bounded observation lookahead, not a hydraulic time step.
const GEOMETRY_LOOKAHEAD_REAL_S:=60.0
var _forecast_net_lps:=PackedFloat64Array()
var _interface_checked: Dictionary={}


func _init(g: RefCounted,t: Node3D,r: int,gen: int) -> void:
    geo=g
    terrain=t
    revision=r
    generation=gen

func _queue_retired_owners(id: int) -> void:
    for key in edit_index.hits(EDIT_INDEX.profile_box(ledger.profiles[id])):
        if key.x==EDIT_INDEX.LINK and ledger.links[key.y].get("route_retired",false):
            var old: Dictionary=ledger.links[key.y]
            if old.b==id and not edit_event.is_empty():
                ledger.note_route_dirty(key.y,edit_event.bounds)
            retired_jobs[key.y]={}

func _index_basin(id: int) -> void:
    var n:=nodes[id]
    var c: RefCounted=n.control
    edit_index.put(Vector3i(EDIT_INDEX.BASIN,id,0),[EDIT_INDEX.profile_box(ledger.profiles[id])])
    var sections: Array=n.mouths if n.base else n.sections
    for j in sections.size():
        var section: Dictionary=sections[j]
        var boxes: Array[AABB]=[]
        var at: Vector3=section.get("anchor",section.get("position",Vector3.INF))
        if at.is_finite():
            # Candidate footprint plus actual cached SDF tiles below.
            # The route sampler uses the same mouth tile cache.
            boxes.append(AABB(at-Vector3(1.5,2,1.5),Vector3(3,4,3)))
        if j<c.jobs.size():
            for f: Dictionary in c.jobs[j]._tiles.values():
                boxes.append(AABB(Vector3(f.origin),Vector3(f.size)).grow(1.0))
        if j<n.routes.size():
            boxes.append_array(EDIT_INDEX.route_boxes(n.routes[j],2.0))
        edit_index.put(Vector3i(EDIT_INDEX.MOUTH,id,j),boxes)

func _hold_group(id: int,reason: String) -> void:
    for member in ledger.members(id):
        ledger.held_basins[member]=true
        nodes[member].fault=reason
        nodes[member].label.text="Bacia %d | geometria pendente"%[member+1]

# Synchronous dirty event, no polling and no terrain reads at this point.
func terrain_edit(bounds: AABB,next_revision: int,command: int) -> bool:
    if not edit_event.is_empty() or next_revision!=revision+1 or not bounds.has_volume() or not bounds.position.is_finite() or not bounds.size.is_finite():
        fault="EDIT_SEQUENCE_GAP"
        return false
    var dirty:=AABB(bounds.position.floor(),bounds.end.ceil()-bounds.position.floor()).grow(0.001)
    var hits:=edit_index.hits(dirty)
    edit_event={"bounds":bounds,"revision":next_revision,"command":command,"started":Time.get_ticks_msec(),"hits":hits,"patches":{},"mouth_hits":{},"blocked":{},"interfaces":{},"wet_interfaces":{},"wet_families":{},"staged":{},"before_ml":ledger.input_ml,"prior_held_edges":ledger.held_edges.duplicate()}
    edit_tasks.clear()
    # Unpublished observations are epoch-bound. Re-arm only the active
    # candidate and failed anchors intersecting this actual edit.
    if not stranded_active.is_empty():
        stranded_queue.push_front({"edge":stranded_active.edge,"anchor":stranded_active.anchor})
        stranded_attempted.get(stranded_active.edge,{}).erase(stranded_active.anchor)
        stranded_active.clear()
    for edge in stranded_attempted:
        for anchor in stranded_attempted[edge].keys():
            if dirty.has_point(anchor) or Vector3i(EDIT_INDEX.LINK,edge,0) in hits:
                stranded_attempted[edge].erase(anchor)
    # An intervening global revision invalidates unpublished repair work,
    # not its accumulated dirty spans. Reuse the last committed route.
    for key in route_repairs:
        var repair: Dictionary=route_repairs[key]
        repair.erase("job")
        repair.erase("alternate_tried")
        if repair.state!="BLOCKED":
            repair.state="LOCAL"
    for id in early.keys():
        _drop_early(id,"EDIT_OBSERVATION_EPOCH")
    for id in retained_doms.keys():
        var retained: Dictionary=retained_doms[id]
        for visual in [retained.get("preview"),retained.get("label")]:
            if is_instance_valid(visual) and not visual.is_queued_for_deletion():
                visual.queue_free()
    retained_doms.clear()
    var affected: Dictionary={}
    var prior_held:=ledger.held_basins.duplicate()
    var interface_hits: Dictionary={}
    for key in hits:
        if key.x==EDIT_INDEX.LINK:
            if ledger.links[key.y].get("route_retired",false):
                ledger.note_route_dirty(key.y,bounds)
                retired_jobs[key.y]={}
                var legacy: Dictionary=ledger.links[key.y]
                if not legacy.has("superseded_by") and not legacy.get("recovery_only",false):
                    _pending_port(legacy.a,legacy.port)
                    _queue_route_repair(Vector2i(legacy.a,legacy.port),bounds)
                continue
            ledger.held_edges[key.y]=true
            for field in ["reverse_edge","superseded_by"]:
                var other:=int(ledger.links[key.y].get(field,-1))
                if other>=0:
                    ledger.held_edges[other]=true
            var edge: Dictionary=ledger.links[key.y]
            if edge.reciprocal or edge.internal:
                interface_hits[key.y]=true
            elif edge.has("superseded_by") and ledger.links[int(edge.superseded_by)].reciprocal:
                interface_hits[int(edge.superseded_by)]=true
            elif not edge.has("superseded_by"):
                _pending_port(edge.a,edge.port)
                _queue_route_repair(Vector2i(edge.a,edge.port),bounds)
        elif key.x==EDIT_INDEX.MOUTH:
            affected[key.y]=true
            edit_event.patches[key.y]=true
            if not edit_event.mouth_hits.has(key.y):
                edit_event.mouth_hits[key.y]=[]
            edit_event.mouth_hits[key.y].append(key.z)
            _hold_mouth_edge(key.y,key.z)
        else:
            affected[key.y]=true
            edit_event.patches[key.y]=true
    # Isolate edited physical leaves at their existing shared interfaces.
    # Only incident reciprocal edges are invalidated; unrelated members
    # of the old merged component retain their geometry and balance.
    for j in ledger.links.size():
        var edge: Dictionary=ledger.links[j]
        if edge.reciprocal and not edge.get("route_retired",false) and (affected.has(edge.a) or affected.has(edge.b)):
            interface_hits[j]=true
    _begin_wet_family_edits(affected,interface_hits,next_revision)
    for j in interface_hits:
        _begin_interface_edit(j,next_revision)
    for edge in edit_event.wet_interfaces:
        affected[int(ledger.links[edge].a)]=true
        affected[int(ledger.links[edge].b)]=true
    for id in affected:
        if prior_held.has(id):
            edit_event.blocked[id]="PRIOR_EDIT_PENDING"
        if ledger.members(id).size()>1:
            edit_event.blocked[id]="EDIT_MERGED_OWNERSHIP_REQUIRED"
        _hold_group(id,edit_event.blocked.get(id,"EDIT_STORAGE_PATCH"))
    # Rebase immutable metadata on the other dependents. There are no SDF
    # reads here. In-progress observations are restarted only when necessary.
    for i in nodes.size():
        if not affected.has(i) and not ledger.retired_basins.has(i):
            edit_tasks.append(i)
    for i in affected:
        edit_tasks.append(i)
    print("HYD_LAB AUTO_EDIT_EVENT revision=",next_revision," command=",command," hits=",hits," affected_basins=",affected.size()," held_edges=",ledger.held_edges.size()," input_ml=",ledger.input_ml)
    return true

# Preserve canonical port/edge identities across a closed aperture.
func _begin_interface_edit(edge: int,r: int) -> void:
    var link: Dictionary=ledger.links[edge]
    if link.get("wet_saddle",false):
        var unresolved:bool=link.has("interface_edit_pending") or ledger.basin_held(link.a) or ledger.basin_held(link.b)
        if not unresolved and ledger.begin_interface_edit(edge,r):
            edit_event.wet_interfaces[edge]={"attempts":0}
        for id in [int(link.a),int(link.b)]:
            if unresolved or not edit_event.wet_interfaces.has(edge):
                edit_event.blocked[id]="WET_SADDLE_JOINT_EDIT_REQUIRED"
            edit_event.patches[id]=true
            _hold_group(id,"EDIT_WET_SADDLE_PAIR")
        return
    var a:=Vector2i(link.a,link.port)
    var b:=Vector2i(link.b,int(link.receipt.get("receiver_port",-1)))
    if a.y<0 or b.y<0 or a.y>=nodes[a.x].sections.size() or b.y>=nodes[b.x].sections.size():
        _hold_group(a.x,"EDIT_INTERFACE_IDENTITY_REQUIRED")
        return
    if not ledger.begin_interface_edit(edge,r):
        _hold_group(a.x,"EDIT_INTERFACE_SPLIT_REQUIRED")
        return
    edit_event.interfaces[edge]={"a":a,"b":b,"old_a":nodes[a.x].sections[a.y].duplicate(true),"old_b":nodes[b.x].sections[b.y].duplicate(true)}
    _pending_port(a.x,a.y)
    _pending_port(b.x,b.y)

func _finish_interface_edits(event: Dictionary) -> void:
    for edge in event.interfaces:
        var item: Dictionary=event.interfaces[edge]
        var a: Vector2i=item.a
        var b: Vector2i=item.b
        var sa: Dictionary=nodes[a.x].sections[a.y]
        var sb: Dictionary=nodes[b.x].sections[b.y]
        var link: Dictionary=ledger.links[edge]
        var proof: Dictionary=INTERFACE.edited(sa,sb,item.old_a,item.old_b,float(link.interface_edit_floor_m),int(event.revision),generation)
        if ledger.commit_interface_edit(edge,int(event.revision),proof,sa,sb):
            for key in [a,b]:
                var n:=nodes[key.x]
                if proof.status=="OPEN":
                    n.sections[key.y].control_m=proof.shared.control_m
                    n.control.sections[key.y].control_m=proof.shared.control_m
                ports[key]={"state":"LINKED" if proof.status=="OPEN" else "EDIT_INTERFACE_CLOSED","edge":edge}
                _finish_route_port(key)
                _mouth_visuals(key.x)
            print("HYD_LAB AUTO_EDIT_INTERFACE ",proof.status," edge=",edge+1," revision=",event.revision," conserved=",ledger.conserved())
        else:
            print("HYD_LAB AUTO_EDIT_INTERFACE PENDING edge=",edge+1," revision=",event.revision," reason=APERTURE_OR_LEGACY_OWNERSHIP_UNPROVEN conserved=",ledger.conserved())

# The native section can be republished without authorizing an edited
# longitudinal route. Preserve edge ID/packets; route repair is a separate
# transaction. Reciprocal/interface ownership remains a topology gate.
func _hold_mouth_edge(id: int,port: int) -> void:
    var n:=nodes[id]
    if port<n.sections.size():
        port=int(n.sections[port].get("alias_of",port))
    for i in ledger.links.size():
        var e: Dictionary=ledger.links[i]
        if e.get("route_retired",false) or e.get("wet_saddle",false):
            continue
        if (e.a==id and e.port==port) or (e.b==id and int(e.receipt.get("receiver_port",-1))==port):
            ledger.held_edges[i]=true
            if not edit_event.is_empty() and e.a==id and e.port==port and not e.reciprocal and not e.internal and not e.has("superseded_by"):
                ledger.note_route_dirty(i,edit_event.bounds)
            for field in ["reverse_edge","superseded_by"]:
                var other:=int(e.get(field,-1))
                if other>=0:
                    ledger.held_edges[other]=true

func _pending_port(id: int,j: int) -> void:
    var n:=nodes[id]
    if j>=n.sections.size():
        return
    j=int(n.sections[j].get("alias_of",j))
    n.sections[j].edit_route_pending=true
    if not n.has("edit_route_pending"):
        n.edit_route_pending={}
    n.edit_route_pending[j]=true
    _hold_mouth_edge(id,j)
    var key:=Vector2i(id,j)
    if not ports.has(key):
        ports[key]={"queued_tick":ledger.tick}
    ports[key].state="EDIT_ROUTE_PENDING"
    ports[key].reason="EDITED_MOUTH_ROUTE_RECONCILE_REQUIRED"

# Match the retained native cut by plane identity, not by current candidate
# order (recovery can alias earlier nominations). Only changed triangles are
# republished; untouched receipt dictionaries and port IDs survive.
func _edited_sections(id: int,candidate: RefCounted,old_revision: int,r: int) -> Dictionary:
    var n:=nodes[id]
    if n.base:
        return {"ok":true,"sections":n.sections,"changed":[]}
    if not n.model.has_method("network_cut_receipts") or not candidate.has_method("network_cut_receipts"):
        return {"ok":false,"reason":"NATIVE_CUT_RECEIPT_UNAVAILABLE"}
    var before: Dictionary=n.model.network_cut_receipts(old_revision,generation)
    var after: Dictionary=candidate.network_cut_receipts(r,generation)
    if before.get("status")!="OBSERVED_NATIVE_CUTS" or after.get("status")!="OBSERVED_NATIVE_CUTS" or after.sections.size()<before.sections.size() or after.sections.size()>before.sections.size()+1:
        return {"ok":false,"reason":"NATIVE_CUT_RECEIPT_EPOCH_OR_COUNT"}
    var next: Array=n.sections.duplicate(true)
    var changed: Array[int]=[]
    var matched: Dictionary={}
    for k in before.sections.size():
        var a: Dictionary=before.sections[k]
        var b: Dictionary=after.sections[k]
        if a.anchor_xz!=b.anchor_xz or a.forward!=b.forward or b.left_m<a.left_m or b.right_m<a.right_m:
            return {"ok":false,"reason":"CUT_PLANE_OR_BANK_IDENTITY_CHANGED"}
        var owner:=-1
        for j in next.size():
            var old: Dictionary=next[j]
            if old.has("alias_of"):
                continue
            var anchor: Vector3=old.anchor
            var normal: Vector2=old.forward
            if Vector2(anchor.x,anchor.z).distance_to(b.anchor_xz)<=0.00001 and normal.distance_to(b.forward)<=0.00001:
                if owner>=0:
                    return {"ok":false,"reason":"AMBIGUOUS_NATIVE_CUT_IDENTITY"}
                owner=j
        if owner<0 or matched.has(owner):
            return {"ok":false,"reason":"NATIVE_CUT_OWNER_UNMATCHED"}
        matched[owner]=true
        if a.faces==b.faces and a.area_m2==b.area_m2 and a.left_m==b.left_m and a.right_m==b.right_m:
            continue
        var rating:=RATING.prepare(b.faces,b.area_m2)
        if rating.is_empty():
            return {"ok":false,"reason":"EDIT_NATIVE_RATING_INVALID"}
        var section: Dictionary=next[owner]
        var old_area:=float(section.get("native_rating",{}).get("area_m2",-1.0))
        if old_area<0 or absf(old_area-float(a.area_m2))>maxf(0.00005,old_area*0.0001):
            return {"ok":false,"reason":"EDIT_PREVIOUS_RATING_MISMATCH"}
        var sill:=float(section.level_m)
        var faces: PackedFloat64Array=b.faces
        for i in range(0,faces.size(),7):
            for j in [1,3,5]:
                sill=minf(sill,faces[i+j])
        section.native_faces=faces.duplicate()
        section.native_left_m=b.left_m
        section.native_right_m=b.right_m
        section.left_span_m=b.left_m
        section.right_span_m=b.right_m
        section.bank_widened=b.left_m>a.left_m or b.right_m>a.right_m
        section.native_rating=rating
        section.sill_m=sill
        # The longitudinal control is not replaced by a transverse minimum.
        # Never use this provisional rate to send packets on the old route.
        section.edit_route_pending=true
        section.erase("points")
        section.revision=r
        changed.append(owner)
    var added: Dictionary={}
    if after.sections.size()>before.sections.size():
        var b: Dictionary=after.sections[-1]
        var c: RefCounted=n.control
        if not b.get("local_face",false) or next.size()>=VARIABLE.MAX_PORTS or c.jobs.size()!=next.size() or c._mouths.size()!=next.size() or n.routes.size()!=next.size() or n.mouths.size()!=next.size():
            return {"ok":false,"reason":"NEW_OUTLET_INVENTORY_UNALIGNED"}
        var rating:=RATING.prepare(b.faces,b.area_m2)
        if rating.is_empty() or rating.area_m2<=0.0 or not is_finite(float(rating.floor_m)):
            return {"ok":false,"reason":"NEW_OUTLET_NATIVE_RATING_INVALID"}
        var cap:=STORAGE.cap_m(ledger.profiles[id])
        var sill:=float(rating.floor_m)
        var faces: PackedFloat64Array=b.faces
        for i in range(0,faces.size(),7):
            for j in [1,3,5]:
                sill=minf(sill,faces[i+j])
        var forward: Vector2=b.forward
        var anchor:=Vector3(b.anchor_xz.x,sill,b.anchor_xz.y)
        var dir:=Vector3(forward.x,0,forward.y)
        var mouth: Dictionary={"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"position":anchor,"approach":anchor-dir,"downstream":anchor+dir,"revision":r,"generation":generation}
        var job: RefCounted=VARIABLE.MOUTH.new()
        if not job.open_anchor(geo,mouth,r,generation,false):
            return {"ok":false,"reason":"NEW_OUTLET_ANCHOR_INVALID"}
        job._native_affine=true
        var section: Dictionary={"status":"OBSERVED_ADAPTIVE_SECTION","anchor":anchor,"nomination":anchor,"anchor_locked":true,"forward":forward,"normal":Vector2(-forward.y,forward.x),"native_faces":faces.duplicate(),"native_rating":rating,"native_left_m":b.left_m,"native_right_m":b.right_m,"left_span_m":b.left_m,"right_span_m":b.right_m,"sill_m":sill,"control_m":maxf(sill,float(rating.floor_m)),"level_m":cap,"revision":r,"generation":generation,"authorized":false,"certified":false,"edit_route_pending":true,"new_local_outlet":true}
        added={"index":next.size(),"mouth":mouth,"job":job}
        changed.append(next.size())
        next.append(section)
    return {"ok":true,"sections":next,"changed":changed,"added":added}

# Record exactly the dirty event boxes, never an enclosing world-size
# union. One job per canonical port; a second edit restarts only the
# uncommitted local proof at the new epoch.
func _queue_route_repair(key: Vector2i,bounds: AABB) -> void:
    if key.x<0 or key.x>=nodes.size() or key.y<0 or key.y>=nodes[key.x].sections.size():
        return
    var prior: Dictionary=ports.get(key,{})
    var edge:=int(prior.get("repair_edge",prior.get("edge",-1)))
    if edge>=0 and (ledger.links[edge].reciprocal or ledger.links[edge].internal or ledger.links[edge].has("superseded_by")):
        return # merged / shared native interface needs its own transaction
    if edge>=0:
        ledger.note_route_dirty(edge,bounds)
    if not route_repairs.has(key):
        route_repairs[key]={"bounds":[],"edge":edge}
    var repair: Dictionary=route_repairs[key]
    if not repair.bounds.has(bounds):
        repair.bounds.append(bounds)
    var fresh: bool=nodes[key.x].sections[key.y].get("new_local_outlet",false) and nodes[key.x].routes[key.y].is_empty()
    repair.state="ALTERNATE" if fresh else "LOCAL"
    repair.erase("job")
    repair.erase("alternate_tried")
    if fresh:
        repair.alternate_tried=true

func _route_record(key: Vector2i,r: Dictionary,state: String,reason: String) -> void:
    var receipt: Dictionary={"port":key,"edge":r.edge,"revision":revision,"state":state,"reason":reason,"local_cells":r.get("local_cells",0),"route_cells":r.get("route_cells",0),"reused_segments":r.get("reused_segments",0),"conserved":ledger.conserved(),"quarantined_ml":ledger.quarantined_route_ml()}
    route_edit_receipts.append(receipt)
    print("HYD_LAB AUTO_EDIT_ROUTE ",state," receipt=",receipt)

# Stop new emission on an unproved route immediately, but allow its
# already departed suffixes to be reconciled even before a replacement
# receiver exists. An unsuccessful Scout must not freeze safe old water.
func _retire_blocked_route(edge: int) -> void:
    if edge<0:
        return
    var e: Dictionary=ledger.links[edge]
    if e.reciprocal or e.internal or e.has("superseded_by") or not e.has("route_dirty"):
        return
    e.route_retired=true
    e.q_lps=0.0
    ledger.cache_edges.erase(int(e.a))
    retired_jobs[edge]={}

func _route_block(key: Vector2i,r: Dictionary,reason: String) -> int:
    r.state="BLOCKED"
    r.erase("job")
    _retire_blocked_route(int(r.edge))
    ports[key].reason=reason
    _route_record(key,r,"PENDING",reason)
    return key.x

func _alternate_or_block(key: Vector2i,r: Dictionary,reason: String) -> int:
    if r.get("alternate_tried",false):
        return _route_block(key,r,reason)
    r.alternate_tried=true
    r.state="ALTERNATE"
    r.erase("job")
    ports[key].reason="LOCAL_ALTERNATE_"+reason
    return key.x

# Reconcile each affected retired account once, outside the hydraulic tick.
# A new edit invalidates only its indexed legacy path. Pending cohorts stay
# at the frozen modeled anchor instead of advancing through unknown terrain.
func _retired_owner_at(anchor: Vector3) -> int:
    var found:=-1
    for key in edit_index.hits(AABB(anchor-Vector3.ONE*0.001,Vector3.ONE*0.002)):
        if key.x!=EDIT_INDEX.BASIN:
            continue
        if ledger.basin_held(key.y) or ledger.profiles[key.y].revision!=revision:
            return -2
        if nodes[key.y].model.water_contains(revision,generation,anchor):
            if found>=0:
                return -2
            found=key.y
    return found

# If a current DOM owns stranded water but lacks actual room, wait
# on that owner's balance (not a terrain poll or an arbitrary flow cap).
func _retired_wait(owner: int,edge: int,ml: int) -> void:
    if not retired_owner_waits.has(owner):
        retired_owner_waits[owner]={}
    var wait: Dictionary=retired_owner_waits[owner]
    wait[edge]=mini(ml,int(wait.get(edge,ml)))

func _wake_retired_owners() -> void:
    for owner: int in retired_owner_waits.keys():
        if ledger.basin_held(owner):
            continue
        var waits: Dictionary=retired_owner_waits[owner]
        var room:=ledger.room(owner)
        for edge: int in waits.keys():
            if room>=int(waits[edge]):
                retired_jobs[edge]={}
                waits.erase(edge)
        if waits.is_empty():
            retired_owner_waits.erase(owner)

# One automatic independent observation at a time, keyed by the exact
# frozen anchor. No retry loop for an inconclusive geometry; an edit, a
# new owner or explicit retry can re-arm it. No source account is created.
func _queue_stranded(edge: int,anchor: Vector3) -> void:
    if not anchor.is_finite():
        return
    if not stranded_attempted.has(edge):
        stranded_attempted[edge]={}
    if stranded_attempted[edge].has(anchor):
        return
    if stranded_queue.any(func(req: Dictionary)->bool:return req.edge==edge and req.anchor==anchor):
        return
    if stranded_queue.size()>=128:
        return # stock stays with retired accounts and can be retried
    stranded_attempted[edge][anchor]=true
    stranded_queue.append({"edge":edge,"anchor":anchor})

func _stranded_work() -> int:
    if stranded_active.is_empty():
        if stranded_queue.is_empty():
            return -1
        var req: Dictionary=stranded_queue.pop_front()
        var edge:=int(req.edge)
        if not stranded_attempted.has(edge):
            stranded_attempted[edge]={}
        stranded_attempted[edge][req.anchor]=true
        if not ledger.links[edge].get("route_retired",false):
            return ledger.links[edge].a
        var owner:=_retired_owner_at(req.anchor)
        if owner>=0:
            retired_jobs[edge]={}
            return ledger.links[edge].a
        if owner!=-1:
            return ledger.links[edge].a
        # A queued observation can become unnecessary after another pocket
        # accounts for the same anchor. Never allocate empty orphan DOMs.
        if ledger.stranded_ml(edge,req.anchor)<=0:
            return ledger.links[edge].a
        var observer:=STRANDED.new()
        if not observer.begin(geo,req.anchor,revision,generation,_retired_owner_at):
            return ledger.links[edge].a
        stranded_active=req
        stranded_active.job=observer
        print("HYD_LAB AUTO_STRANDED_SCOUT edge=",edge," anchor=",req.anchor," revision=",revision)
        return ledger.links[edge].a
    var edge:=int(stranded_active.edge)
    var job: RefCounted=stranded_active.job
    if not job.work():
        return ledger.links[edge].a
    var proof: Dictionary=job.result
    var id:=-1
    var reason:=str(proof.reason)
    var recovered_edge:=-1
    var moved:=0
    if proof.status in ["OBSERVED_ANCHOR_DOM","OBSERVED_DOWNSTREAM_ROUTE"] and proof.revision==revision and proof.generation==generation and _retired_owner_at(proof.anchor)==-1 and ledger.stranded_ml(edge,proof.anchor)>0:
        var downstream: bool=proof.status=="OBSERVED_DOWNSTREAM_ROUTE"
        var candidate:=int(proof.get("receiver",-1))
        var path: PackedVector3Array=proof.get("route_proof",{}).get("path",PackedVector3Array())
        # Another known reservoir's observed envelope along the path
        # is a conservative earlier-storage ambiguity. Do not bypass it.
        if downstream and not _stranded_route_owners(path,candidate):
            reason="EARLIER_OR_AMBIGUOUS_OWNER"
        elif candidate>=0:
            if downstream and _retired_owner_at(proof.rest)==candidate:
                id=candidate
            else:
                reason="DESTINATION_OWNERSHIP_CHANGED"
        else:
            var view:=STRANDED_VIEW.new()
            terrain.add_child(view)
            var visual_ok:=view.append_shell(proof.shell) and view.replace_top(proof.top,proof.ceiling_ticks)
            var mouths: Array[Dictionary]=[]
            mouths.assign(proof.mouths)
            if visual_ok:
                id=admit(proof.model,mouths,proof.rest)
            if id>=0:
                if not retain_preview(id,view):
                    fault="STRANDED_PREVIEW"
            else:
                view.queue_free()
                reason="DOM_ADMISSION_OR_OVERLAP"
        if id>=0 and downstream:
            recovered_edge=_commit_stranded_route(edge,id,proof)
            if recovered_edge<0:
                reason="STRANDED_ROUTE_COMMIT_REFUSED"
                id=-1
            else:
                moved=int(ledger.links[recovered_edge].rerouted_in_ml)
        elif id>=0:
            retired_jobs[edge]={}
    var receipt: Dictionary={"edge":edge,"anchor":stranded_active.anchor,"revision":revision,"receiver":id,"reason":reason,"recovery_edge":recovered_edge,"routed_ml":moved,"conserved":ledger.conserved()}
    stranded_receipts.append(receipt)
    print("HYD_LAB AUTO_STRANDED_DOM ","PASS" if id>=0 else "PENDING"," receipt=",receipt)
    stranded_active.clear()
    return ledger.links[edge].a

# A broad-phase intersection with another retained basin does not prove
# contact, but it prevents claiming an uninterrupted downstream-only
# route past an earlier possible receiver. No full-network field scan.
func _stranded_route_owners(path: PackedVector3Array,receiver: int) -> bool:
    if path.size()<2:
        return false
    for box in EDIT_INDEX.route_boxes(path,0.001):
        for key in edit_index.hits(box):
            if key.x==EDIT_INDEX.BASIN and key.y!=receiver:
                return false
    return true

func _commit_stranded_route(edge: int,receiver: int,proof: Dictionary) -> int:
    var route: Dictionary=proof.get("route_proof",{})
    var path: PackedVector3Array=route.get("path",PackedVector3Array())
    if not current() or not edit_event.is_empty() or proof.get("revision",-1)!=revision or proof.get("generation",-1)!=generation or route.get("revision",-1)!=revision or route.get("generation",-1)!=generation or path.size()<2 or path[0]!=proof.anchor or path[-1]!=proof.rest or _retired_owner_at(proof.anchor)!=-1 or _retired_owner_at(path[-1])!=receiver or not _stranded_route_owners(path,receiver):
        return -1
    var id:=ledger.recover_stranded_route(edge,receiver,proof.anchor,route)
    if id<0:
        return -1
    while _route_lengths.size()<id:
        _route_lengths.append(RETIRED.lengths(ledger.links[_route_lengths.size()].receipt.get("route",PackedVector3Array())))
    _route_lengths.append(RETIRED.lengths(path))
    edit_index.put(Vector3i(EDIT_INDEX.LINK,id,0),EDIT_INDEX.route_boxes(path,2.0))
    print("HYD_LAB AUTO_STRANDED_ROUTE PASS old_edge=",edge," recovery_edge=",id," receiver=",receiver," moved_ml=",ledger.links[id].rerouted_in_ml," delay_ticks=",ledger.links[id].delay," conserved=",ledger.conserved())
    return id

func _retired_work() -> int:
    for edge: int in retired_jobs:
        var e: Dictionary=ledger.links[edge]
        if not e.get("route_retired",false):
            retired_jobs.erase(edge)
            return e.a
        var job: Dictionary=retired_jobs[edge]
        var path: PackedVector3Array=e.receipt.get("route",PackedVector3Array())
        if path.size()<2 or not e.has("route_hold_tick"):
            retired_jobs.erase(edge)
            return e.a
        if job.is_empty():
            for owner in retired_owner_waits.keys():
                retired_owner_waits[owner].erase(edge)
                if retired_owner_waits[owner].is_empty():
                    retired_owner_waits.erase(owner)
            # An arrival queue is already at the old endpoint, not at
            # the edit. Require current unique DOM ownership there.
            var endpoint_owner:=_retired_owner_at(path[-1])
            e.retired_arrival_open=endpoint_owner==e.b
            if not e.retired_arrival_open and endpoint_owner>=0:
                ledger.settle_retired_waiting(edge,endpoint_owner,path[-1])
                if e.waiting_ml>0:
                    _retired_wait(endpoint_owner,edge,1)
            if endpoint_owner==-1 and e.waiting_ml>0:
                _queue_stranded(edge,path[-1])
            var cohorts: Array[Dictionary]=[]
            for p in ledger.packets:
                if p.edge==edge and not p.get("retired_suffix",false):
                    cohorts.append(p)
            job.merge({"cohorts":cohorts,"cursor":0,"arc":RETIRED.lengths(path),"old_ml":0,"rerouted_ml":0,"settled_ml":0,"pending_ml":0,"epoch":revision},true)
        if job.epoch!=revision:
            retired_jobs[edge]={}
            return e.a
        var replacement:=int(e.get("superseded_by",-1))
        var next_path:=PackedVector3Array()
        var next_arc:=PackedFloat64Array()
        if replacement>=0 and not ledger.edge_held(replacement):
            var target: Dictionary=ledger.links[replacement]
            if not target.reciprocal and target.receipt.get("revision",-1)==revision and target.receipt.get("generation",-1)==generation:
                var candidate: PackedVector3Array=target.receipt.get("route",PackedVector3Array())
                if candidate.size()>=2 and _retired_owner_at(candidate[-1])==target.b:
                    next_path=candidate
                    next_arc=RETIRED.lengths(candidate)
        var start:=Time.get_ticks_usec()
        for op in 16:
            if int(job.cursor)>=job.cohorts.size():
                var record: Dictionary={"edge":edge,"revision":revision,"old_ml":job.old_ml,"rerouted_ml":job.rerouted_ml,"settled_ml":job.settled_ml,"pending_ml":job.pending_ml,"waiting_endpoint_valid":e.retired_arrival_open,"waiting_ml":e.waiting_ml,"conserved":ledger.conserved()}
                retired_receipts.append(record)
                print("HYD_LAB AUTO_RETIRED_ROUTE PASS receipt=",record)
                retired_jobs.erase(edge)
                return e.a
            var p: Dictionary=job.cohorts[job.cursor]
            job.cursor+=1
            if p.edge!=edge or p.get("retired_suffix",false):
                continue
            var ml:=int(p.ml)
            if not p.has("travel_start") and not p.has("anchor_fraction"):
                job.pending_ml+=ml
                continue
            var f:=float(p.get("anchor_fraction",ledger.packet_fraction(p,int(e.route_hold_tick))))
            p.anchor_fraction=f
            var at:=RETIRED.point_at(path,job.arc,f)
            if at.is_empty():
                job.pending_ml+=ml
                continue
            var anchor: Vector3=at.point
            p.recovery_anchor=anchor
            if e.retired_arrival_open and RETIRED.suffix_clear(path,at,e.route_dirty) and ledger.recover_retired_packet(p,edge,f,anchor,"OLD_SUFFIX"):
                job.old_ml+=ml
            else:
                var distance:=-1.0
                if not next_path.is_empty() and not RETIRED.hits(anchor,anchor,e.route_dirty):
                    distance=RETIRED.exact_distance(next_path,next_arc,anchor)
                if distance>=0.0 and next_arc[-1]>RETIRED.EPS and ledger.recover_retired_packet(p,replacement,distance/next_arc[-1],anchor,"NEW_ROUTE"):
                    job.rerouted_ml+=ml
                else:
                    var owner:=_retired_owner_at(anchor)
                    if owner>=0 and ledger.profiles[owner].revision==revision and ledger.settle_retired_packet(p,owner,anchor):
                        job.settled_ml+=ml
                    else:
                        if owner>=0:
                            _retired_wait(owner,edge,ml)
                        elif owner==-1:
                            _queue_stranded(edge,anchor)
                        job.pending_ml+=ml
            if Time.get_ticks_usec()-start>=2000:
                break
        return e.a
    return -1

func _sync_route_section(key: Vector2i,s: Dictionary,path: PackedVector3Array) -> void:
    var n:=nodes[key.x]
    n.sections[key.y]=s
    n.routes[key.y]=path
    var c: RefCounted=n.control
    c.sections[key.y]=s.duplicate(true)
    # Some focal controls are admitted before the route list is populated.
    while c.routes.size()<=key.y:
        c.routes.append(PackedVector3Array())
    c.routes[key.y]=path.duplicate()
    _index_basin(key.x)
    _mouth_visuals(key.x)

func _finish_route_port(key: Vector2i) -> void:
    var n:=nodes[key.x]
    n.sections[key.y].erase("edit_route_pending")
    n.control.sections[key.y].erase("edit_route_pending")
    if n.has("edit_route_pending"):
        n.edit_route_pending.erase(key.y)
        if n.edit_route_pending.is_empty():
            n.control.reason=""
    route_repairs.erase(key)
    _interface_checked.clear()

func _queue_targeted_discovery(key: Vector2i,r: Dictionary,reason: String) -> int:
    # The freshly observed local cut-to-descent witness is ready. Only
    # this port may launch; the old edge remains held during observation.
    if _plans_for(key,nodes[key.x].sections[key.y],nodes[key.x].routes[key.y]).is_empty():
        return _route_block(key,r,"LOCAL_LAUNCH_UNPROVEN")
    _retire_blocked_route(int(r.edge))
    ports[key]={"state":"UNSEEN","queued_tick":ledger.tick,"repair_edge":r.edge,"reason":reason}
    _route_record(key,r,"TARGETED_DISCOVERY",reason)
    route_repairs.erase(key)
    return key.x

func _route_repair_work() -> int:
    for key: Vector2i in route_repairs:
        var r: Dictionary=route_repairs[key]
        var n:=nodes[key.x]
        if r.state=="BLOCKED" or ledger.basin_held(key.x) or n.base or ledger.profiles[key.x].revision!=revision:
            continue
        var edge:=int(r.edge)
        if edge>=0 and (ledger.basin_held(ledger.links[edge].b) or ledger.profiles[ledger.links[edge].b].revision!=revision):
            continue
        var s: Dictionary=n.sections[key.y]
        if not r.has("job"):
            var job: RefCounted=ROUTE_EDIT.new()
            var dirty: Array[AABB]=[]
            dirty.assign(r.bounds)
            if r.state=="ALTERNATE":
                job=ALT_ROUTE.new()
                if not job.begin(geo,s,revision,generation,n.model):
                    return _route_block(key,r,"ALTERNATE_NATIVE_ENVELOPE")
            elif r.state=="LOCAL":
                if key.y>=n.routes.size() or not job.begin(geo,n.routes[key.y],dirty,revision,generation,float(s.level_m),true,int(s.get("route_outlet_index",-1))):
                    return _alternate_or_block(key,r,"LOCAL_WITNESS_UNAVAILABLE")
            elif not job.begin(geo,ledger.links[edge].receipt.get("route",PackedVector3Array()),dirty,revision,generation,float(s.level_m),false,-1,float(s.control_m)):
                return _queue_targeted_discovery(key,r,"RETAINED_ROUTE_UNAVAILABLE")
            r.job=job
        var job: RefCounted=r.job
        if not job.work():
            return key.x
        var proof: Dictionary=job.result
        r.erase("job")
        if r.state in ["LOCAL","ALTERNATE"]:
            r.local_cells=int(r.get("local_cells",0))+int(proof.cells)
            if proof.status!="OBSERVED":
                return _alternate_or_block(key,r,"LOCAL_"+str(proof.reason))
            var path: PackedVector3Array=proof.path
            var cut_index:=int(proof.outlet_index)
            if cut_index<1 or cut_index>=path.size()-1:
                return _alternate_or_block(key,r,"CUT_INDEX")
            var next:=s.duplicate(true)
            var control:=float(next.sill_m)
            for p in path:
                control=maxf(control,p.y)
            var cut:=path[cut_index]
            var offset:=Vector2(cut.x-next.anchor.x,cut.z-next.anchor.z)
            if not next.has("native_faces") or absf(offset.dot(next.forward))>0.0001 or not RATING.supports(next.native_faces,offset.dot(next.normal),cut.y,float(next.level_m)) or control>=float(next.level_m):
                return _alternate_or_block(key,r,"NATIVE_CUT_OR_CONTROL")
            next.control_m=control
            next.route_outlet_index=cut_index
            if next.get("new_local_outlet",false) and proof.has("left"):
                next.left=proof.left
                next.right=proof.right
                next.step_m=proof.step_m
            if _plans_for(key,next,path).is_empty():
                return _alternate_or_block(key,r,"LOCAL_DESCENT_UNPROVEN")
            _sync_route_section(key,next,path)
            if r.state=="ALTERNATE":
                _route_record(key,r,"ALTERNATE_LOCAL_PASS","SAME_NATIVE_CUT")
                return _queue_targeted_discovery(key,r,"ALTERNATE_LOCAL_DESCENT")
            if edge<0:
                return _queue_targeted_discovery(key,r,"EDITED_UNCONNECTED_PORT")
            r.state="LINK"
            return key.x
        r.route_cells=proof.cells
        r.reused_segments=proof.reused_segments
        if proof.status!="OBSERVED":
            return _queue_targeted_discovery(key,r,str(proof.reason))
        var path: PackedVector3Array=proof.path
        var old: Dictionary=ledger.links[edge]
        var cut: Vector3=n.routes[key.y][int(s.route_outlet_index)]
        if path.size()<2 or not path[0].is_equal_approx(cut) or receiver_at(path[-1])!=old.b:
            return _queue_targeted_discovery(key,r,"CUT_OR_RECEIVER_CHANGED")
        # Edited portions may not return to the source footprint.
        # The retained cut itself may be on the closed source boundary.
        var left:=false
        var box:=EDIT_INDEX.profile_box(ledger.profiles[key.x])
        for p in path:
            var within:=p.x>=box.position.x and p.x<=box.end.x and p.z>=box.position.z and p.z<=box.end.z
            if not within or not n.model.water_covers(revision,generation,p):
                left=true
            elif left:
                return _queue_targeted_discovery(key,r,"ROUTE_RETURNS_TO_SOURCE")
        var lengths:=PackedFloat64Array([0.0])
        for k in range(1,path.size()):
            lengths.append(lengths[-1]+path[k-1].distance_to(path[k]))
        if lengths[-1]<=0.0 or not left:
            return _route_block(key,r,"INVALID_REPAIRED_ROUTE")
        var receipt: Dictionary=old.receipt.duplicate(true)
        receipt.merge({"section":s.duplicate(true),"route":path,"revision":revision,"generation":generation,"edit_route_repair":"RETAINED_LOCAL_SPANS","launch_cut":cut},true)
        receipt.section.erase("edit_route_pending")
        # Old launch parameters describe the previous route observation,
        # not a new Scout run. Preserve them in ledger.route_history.
        for field in ["local_prefix_samples","launch_crest","launch_bed","scout_start"]:
            receipt.erase(field)
        var delay:=maxi(1,ceili(lengths[-1]/NETWORK.DT))
        var restored:=ledger.repair_forward_link(edge,old.b,float(s.control_m),delay,receipt,old.get("route_retired",false))
        if restored<0:
            return _route_block(key,r,"LEDGER_ROUTE_COMMIT")
        if restored==edge:
            _route_lengths[edge]=lengths
        else:
            _route_lengths.append(lengths)
            retired_jobs[edge]={}
        edit_index.put(Vector3i(EDIT_INDEX.LINK,restored,0),EDIT_INDEX.route_boxes(path,2.0))
        ports[key]={"state":"LINKED","edge":restored}
        _route_record(key,r,"PASS","RETAINED_RECEIVER")
        _finish_route_port(key)
        return key.x
    return -1

func _retag_section(s: Dictionary,r: int) -> void:
    if s.has("revision"):
        s.revision=r

func _patch_disjoint(id: int,model: RefCounted,profile: Dictionary) -> bool:
    var bounds:=EDIT_INDEX.profile_box(profile)
    for i in nodes.size():
        if i==id or ledger.retired_basins.has(i):
            continue
        var other: Dictionary=ledger.profiles[i]
        if not bounds.intersects(EDIT_INDEX.profile_box(other)):
            continue
        if int(other.revision)!=int(profile.revision) or model.water_overlaps(nodes[i].model):
            return false
    return true

func _rebind_control(id: int,event: Dictionary) -> bool:
    var n:=nodes[id]
    var c: RefCounted=n.control
    var r:=int(event.revision)
    c.revision=r
    c.model_revision=r
    c._base.revision=r
    if n.base:
        c.base_model=n.model
        c._base=ledger.profiles[id].duplicate(true)
        c._seed=n.control_seed
    else:
        c.model=n.model
        c.profile=ledger.profiles[id].duplicate(true)
    for j in c.jobs.size():
        if c.jobs[j]._revision!=r:
            c.jobs[j].apply_epoch(r,generation,[event])
    for s in n.sections:
        _retag_section(s,r)
    for s in n.mouths:
        _retag_section(s,r)
    for s in c._mouths:
        _retag_section(s,r)
    # Dictionary-backed node sections may be an untyped Array (notably at admission).
    # Preserve the typed variable contract and independent copies of receipts.
    var copied_sections: Array[Dictionary]=[]
    copied_sections.assign(n.sections.duplicate(true))
    c.sections=copied_sections
    if not c.cache_receipt.is_empty():
        # The cached inventory may span more than the edited storage
        # roots. Only reuse on a wholly disjoint edit.
        if event.patches.has(id):
            c.cache_receipt.clear()
        else:
            _retag_section(c.cache_receipt,r)
    if not n.get("edit_route_pending",{}).is_empty():
        c._probe=null
        c._route_job=null
        c._outlet_receipt.clear()
        c._outlet_scanned_caps.clear()
        c._ridge_candidate.clear()
        c.status="READY"
        c.reason="EDITED_MOUTH_ROUTE_RECONCILE_REQUIRED"
        c.ready_count=n.ready_count
    elif c.status in ["PORTS","ROUTE","GEOMETRY","OUTLET_SCAN"]:
        # Unpublished work is never committed under a different epoch.
        # Keep the published model, then restart just that pending request.
        c._same_epoch_extension=not n.base
        c._request(c._requested)
    elif event.patches.has(id) and not n.base:
        c._outlet_receipt.clear()
        c._outlet_scanned_caps.clear()
        c._bank_failed_ticks=2147483647
    _index_basin(id)
    n.edit_rebound_revision=r
    if event.patches.has(id):
        _queue_retired_owners(id)
    return true

# Cap split opt-in: a fully published native mouth inventory may
# transfer only canonical cuts and ordinary forward route dependencies.
# Provisional/alias/reciprocal/cache ownership remains held.
func _partition_enabled(id: int,e: Dictionary) -> bool:
    return e.patches.size()==1 and _partition_inventory_ready(id)

func _partition_inventory_ready(id:int)->bool:
    var n:=nodes[id]
    if not n.model.has_method("network_partition_models") or not ledger.leaf_partition_allowed(id,true,not n.base):
        return false
    if n.base:
        if not n.mouths.is_empty() or not n.sections.is_empty() or not n.routes.is_empty():
            return false
        for key: Vector2i in ports:
            if key.x==id:
                return false
        return true
    var c: RefCounted=n.control
    if n.sections.is_empty() or n.sections.size()!=n.routes.size() or n.sections.size()!=n.mouths.size() or n.sections.size()!=c.jobs.size() or not c.outlet_aliases.is_empty() or not c._extension_deferred.is_empty() or not c._subband_deferred.is_empty() or not n.model.has_method("network_cut_receipts"):
        return false
    for j in n.sections.size():
        var key:=Vector2i(id,j)
        if n.sections[j].has("alias_of") or not ports.has(key) or ports[key].state not in ["LINKED","UNSEEN","EDIT_ROUTE_PENDING"]:
            return false
    for key: Vector2i in ports:
        if key.x==id and (key.y<0 or key.y>=n.sections.size()):
            return false
    return true

# Build an explicit map of EVERY incoming edge to a unique current
# native child using the original physical route endpoint. A dirty route
# may inherit the ID only while its ordinary repair remains queued/held.
func _partition_incoming(id: int,models: Array,e: Dictionary) -> Dictionary:
    var mapped: Dictionary={}
    var r:=int(e.revision)
    for j in ledger.links.size():
        var link: Dictionary=ledger.links[j]
        if link.b!=id:
            continue
        var key:=Vector2i(link.a,link.port)
        var path: PackedVector3Array=link.receipt.get("route",PackedVector3Array())
        if path.size()<2 or link.receipt.get("revision",-1)!=r-1 or link.receipt.get("generation",-1)!=generation or ledger.basin_held(link.a) or ledger.profiles[link.a].revision!=r or e.get("prior_held_edges",{}).has(j):
            return {"ok":false}
        if not ports.has(key) or ports[key].get("edge",-1)!=j or key.y<0 or key.y>=nodes[key.x].sections.size() or not nodes[id].model.water_contains(r-1,generation,path[-1]):
            return {"ok":false}
        var route_hit: bool=Vector3i(EDIT_INDEX.LINK,j,0) in e.hits
        var held:=ledger.held_edges.has(j)
        # Check direct intersection as well, so absence of an index
        # entry cannot accidentally authorize a dirty route.
        var dirty:=AABB(e.bounds.position.floor(),e.bounds.end.ceil()-e.bounds.position.floor()).grow(0.002)
        for box in EDIT_INDEX.route_boxes(path,2.0):
            if box.intersects(dirty):
                route_hit=true
        if held:
            if not route_hit or not route_repairs.has(key) or route_repairs[key].edge!=j or not link.get("route_dirty",[]).has(e.bounds):
                return {"ok":false}
        elif route_hit or ports[key].state!="LINKED":
            return {"ok":false}
        var owner:=-1
        for i in models.size():
            if models[i].water_contains(r,generation,path[-1]):
                if owner>=0:
                    return {"ok":false}
                owner=i
        if owner<0:
            return {"ok":false}
        mapped[j]={"child":owner,"endpoint":path[-1],"revision":r,"generation":generation,"held":held}
    return {"ok":true,"edges":mapped}

# Complete cut-to-child proof. Native IDs are mask coordinates, stable
# across a split; adapter port identity is separate from the new dense
# child-local array slot. No new launch/cut is invented here.
func _partition_outlets(id: int,models: Array,e: Dictionary,internal_cuts:Dictionary={})->Dictionary:
    var n:=nodes[id]
    var r:=int(e.revision)
    var per_child: Array=[]
    for i in models.size():
        per_child.append([])
    if n.base:
        return {"ok":true,"ports":per_child,"edges":{}}
    var before: Dictionary=n.model.network_cut_receipts(r-1,generation)
    if before.get("status")!="OBSERVED_NATIVE_CUTS" or before.sections.size()!=n.sections.size():
        return {"ok":false}
    var by_cut: Dictionary={}
    for i in models.size():
        var receipt: Dictionary=models[i].network_cut_receipts(r,generation)
        if receipt.get("status")!="OBSERVED_NATIVE_CUTS":
            return {"ok":false}
        for cut: Dictionary in receipt.sections:
            var cut_id:=int(cut.get("cut_id",-1))
            if internal_cuts.has(Vector2i(i,cut_id)):
                continue
            if cut_id<0 or by_cut.has(cut_id) or float(cut.area_m2)<=0.0:
                return {"ok":false}
            by_cut[cut_id]={"child":i,"cut":cut}
    if by_cut.size()!=before.sections.size():
        return {"ok":false}
    var mapped: Dictionary={}
    var seen: Dictionary={}
    var identities: Dictionary={}
    for j in n.sections.size():
        var old: Dictionary=n.sections[j]
        var old_cut: Dictionary={}
        for cut: Dictionary in before.sections:
            var anchor: Vector3=old.anchor
            if Vector2(anchor.x,anchor.z).distance_to(cut.anchor_xz)<=0.00001 and Vector2(old.forward).distance_to(cut.forward)<=0.00001:
                if not old_cut.is_empty():
                    return {"ok":false}
                old_cut=cut
        var cut_id:=int(old_cut.get("cut_id",-1))
        if not by_cut.has(cut_id) or seen.has(cut_id):
            return {"ok":false}
        seen[cut_id]=true
        var owner: Dictionary=by_cut[cut_id]
        var native: Dictionary=owner.cut
        var child:=int(owner.child)
        var key:=Vector2i(id,j)
        var state: Dictionary=ports[key]
        if native.anchor_xz!=old_cut.anchor_xz or native.forward!=old_cut.forward or native.left_m!=old_cut.left_m or native.right_m!=old_cut.right_m or absf(float(native.area_m2)-float(old_cut.area_m2))>0.00001 or absf(float(old.get("native_rating",{}).get("area_m2",-1.0))-float(old_cut.area_m2))>0.00005:
            return {"ok":false}
        var rating:=RATING.prepare(native.faces,native.area_m2)
        if rating.is_empty():
            return {"ok":false}
        var stable: Vector2i=old.get("port_identity",key)
        if identities.has(stable):
            return {"ok":false}
        identities[stable]=true
        var section:=old.duplicate(true)
        section.native_faces=native.faces.duplicate()
        section.native_rating=rating
        section.native_cut_id=cut_id
        section.port_identity=stable
        section.revision=r
        var slot:=int(per_child[child].size())
        var repair: Dictionary=route_repairs.get(key,{})
        var edge:=int(state.get("edge",-1))
        if edge>=0:
            if edge>=ledger.links.size() or mapped.has(edge):
                return {"ok":false}
            var link: Dictionary=ledger.links[edge]
            var path: PackedVector3Array=link.receipt.get("route",PackedVector3Array())
            if link.a!=id or link.port!=j or path.size()<2 or ledger.basin_held(link.b) or ledger.profiles[link.b].revision!=r or e.get("prior_held_edges",{}).has(edge):
                return {"ok":false}
            var launch: Vector3=path[0]
            var offset:=Vector2(launch.x-section.anchor.x,launch.z-section.anchor.z)
            if not launch.is_finite() or absf(offset.dot(section.forward))>0.0001 or not RATING.supports(section.native_faces,offset.dot(section.normal),launch.y,float(section.level_m)):
                return {"ok":false}
            var held:=ledger.held_edges.has(edge)
            var dirty:=AABB(e.bounds.position.floor(),e.bounds.end.ceil()-e.bounds.position.floor()).grow(0.002)
            var hit:=false
            for box in EDIT_INDEX.route_boxes(path,2.0):
                hit=hit or box.intersects(dirty)
            if held:
                if repair.is_empty() or repair.get("edge",-1)!=edge or not link.get("route_dirty",[]).has(e.bounds) or state.state!="EDIT_ROUTE_PENDING":
                    return {"ok":false}
            elif hit or not repair.is_empty() or state.state!="LINKED" or section.get("edit_route_pending",false):
                return {"ok":false}
            mapped[edge]={"child":child,"port":slot,"old_port":j,"identity":stable,"launch":launch,"section":section,"revision":r,"generation":generation,"held":held}
        elif state.state!="UNSEEN" or not repair.is_empty():
            return {"ok":false}
        per_child[child].append({"old":key,"section":section,"mouth":n.mouths[j].duplicate(true),"path":n.routes[j],"job":n.control.jobs[j],"port_state":state.duplicate(true),"repair":repair})
    return {"ok":true,"ports":per_child,"edges":mapped}

# Adopt the already certified child controls without requesting a new
# capture or launching a mouth job. Keep growth at the observed cap
# until split-family rejoin / extension topology has its own proof.
func _install_partition_ports(id: int,items: Array,p: Dictionary,model: RefCounted,seed: Vector3,stock: int,e: Dictionary)->void:
    var n:=nodes[id]
    var c:=VARIABLE.new()
    n.control=c
    n.base=items.is_empty()
    n.partition_cap_locked=true
    n.sections=[]
    n.mouths=[]
    n.routes=[]
    n.edit_route_pending={}
    n.survey={}
    n.ready_count=1
    c.geo=geo
    c._base=p.duplicate(true)
    c.profile=p.duplicate(true)
    c.base_model=model
    c.model=model
    c._seed=seed
    c.revision=int(e.revision)
    c.model_revision=c.revision
    c.generation=generation
    c.limit_ticks=p.ceiling_ticks
    c._requested=c.limit_ticks
    c.origin=p.origin
    c.upper=Vector3i(p.origin)+Vector3i(p.size)-Vector3i.ONE
    c.stock_ml=stock
    c.initial_ml=stock
    c.input_ml=stock
    c.ready_count=n.ready_count
    c.status="BASE_ONLY" if n.base else "READY"
    for item in items:
        var j: int=n.sections.size()
        var key:=Vector2i(id,j)
        n.sections.append(item.section)
        n.mouths.append(item.mouth)
        n.routes.append(item.path)
        c.sections.append(item.section.duplicate(true))
        c._mouths.append(item.mouth.duplicate(true))
        c.routes.append(item.path)
        c.jobs.append(item.job)
        ports[key]=item.port_state
        if not item.repair.is_empty():
            route_repairs[key]=item.repair
            n.edit_route_pending[j]=true
    c.port_ml.resize(items.size())
    c.actual_lps.resize(items.size())
    c._remainder.resize(items.size())
    _rebind_control(id,e)
    _mouth_visuals(id)

# The binary native producer supplies two opposite local-face receipts.
# Their common positive area and physical floor must agree exactly.
func _wet_saddle_proof(models:Array,profiles:Array[Dictionary],sill:float,r:int)->Dictionary:
    if models.size()!=2 or not is_finite(sill):
        return {}
    var sides:Array[Dictionary]=[]
    for i in 2:
        var model:RefCounted=models[i]
        if not model.has_method("network_cut_receipts"):
            return {}
        var receipt:Dictionary=model.network_cut_receipts(r,generation)
        if receipt.get("status")!="OBSERVED_NATIVE_CUTS" or receipt.get("revision",-1)!=r or receipt.get("generation",-1)!=generation or receipt.get("sections",[]).size()!=1:
            return {}
        var c:Dictionary=receipt.sections[0]
        var bottom:=float(c.get("bottom_m",NAN))
        if not c.get("local_face",false) or int(c.get("cut_id",-1))!=0 or not is_finite(bottom) or absf(bottom-sill)>0.0001:
            return {}
        var forward:Vector2=c.forward
        var at:Vector2=c.anchor_xz
        if not at.is_finite() or not forward.is_finite() or absf(forward.length()-1.0)>0.0001:
            return {}
        var rating:=RATING.prepare(c.faces,float(c.area_m2))
        if rating.is_empty() or rating.area_m2<=0.0 or absf(float(rating.floor_m)-sill)>0.0001:
            return {}
        sides.append({"anchor":Vector3(at.x,sill,at.y),"forward":forward,"normal":Vector2(-forward.y,forward.x),"control_m":sill,"sill_m":sill,"level_m":STORAGE.cap_m(profiles[i]),"native_faces":c.faces,"native_rating":rating,"revision":r,"generation":generation})
    if INTERFACE.shared(sides[0],sides[1]).is_empty():
        return {}
    return {"a":sides[0],"b":sides[1],"sill_m":sill}

# A native face receipt is selected by stable child-local cut coordinate,
# not the order of a dense mouth list. Closed receipts have zero area.
func _wet_side(model:RefCounted,p:Dictionary,cut_id:int,sill:float,r:int,old:Dictionary={})->Dictionary:
    if not model.has_method("network_cut_receipts"):
        return {}
    var receipt:Dictionary=model.network_cut_receipts(r,generation)
    if receipt.get("status")!="OBSERVED_NATIVE_CUTS" or receipt.get("revision")!=r or receipt.get("generation")!=generation:
        return {}
    for c:Dictionary in receipt.sections:
        if c.get("cut_id",-1)!=cut_id:
            continue
        if not c.get("local_face",false):
            return {}
        var at:Vector2=c.anchor_xz
        var forward:Vector2=c.forward
        if not at.is_finite() or not forward.is_finite() or absf(forward.length()-1.0)>0.0001:
            return {}
        var anchor:=Vector3(at.x,sill,at.y)
        if not old.is_empty():
            anchor=old.anchor
            if at!=Vector2(anchor.x,anchor.z) or forward!=old.forward:
                return {}
        var rating:=RATING.prepare(c.faces,float(c.area_m2))
        if rating.is_empty():
            return {}
        return {"anchor":anchor,"forward":forward,"normal":Vector2(-forward.y,forward.x),"control_m":sill,"sill_m":sill,"level_m":STORAGE.cap_m(p),"native_faces":c.faces,"native_rating":rating,"revision":r,"generation":generation}
    return {}

func _wet_family_proof(models:Array,profiles:Array[Dictionary],raw:Array,r:int)->Dictionary:
    var links:Array[Dictionary]=[]
    var internal:Dictionary={}
    for item:Dictionary in raw:
        var a:=int(item.get("a",-1))
        var b:=int(item.get("b",-1))
        var ca:=int(item.get("cut_a",-1))
        var cb:=int(item.get("cut_b",-1))
        var sill:=float(item.get("sill_m",NAN))
        if a<0 or b<0 or a>=models.size() or b>=models.size() or a==b or ca<0 or cb<0 or not is_finite(sill) or item.get("closed",false) or internal.has(Vector2i(a,ca)) or internal.has(Vector2i(b,cb)):
            return {}
        var sa:=_wet_side(models[a],profiles[a],ca,sill,r)
        var sb:=_wet_side(models[b],profiles[b],cb,sill,r)
        if sa.is_empty() or sb.is_empty() or INTERFACE.shared(sa,sb).is_empty():
            return {}
        internal[Vector2i(a,ca)]=true
        internal[Vector2i(b,cb)]=true
        links.append({"a_index":a,"b_index":b,"cut_a":ca,"cut_b":cb,"a":sa,"b":sb,"sill_m":sill})
    # Exhaustive receipt inventory: a new internal cut must be represented
    # exactly once in the network, and external cuts handled separately.
    return {"links":links,"internal":internal} if not links.is_empty() else {}

func _publish_cap_partition(id: int,candidate: RefCounted,e: Dictionary,receipt: Dictionary) -> bool:
    if not _partition_enabled(id,e):
        return false
    var r:=int(e.revision)
    var split: Dictionary=candidate.network_partition_models(r,generation)
    var wet_split:bool=split.get("status")=="OBSERVED_WET_CHILDREN"
    if split.get("status")!="OBSERVED_CAP_CHILDREN" and not wet_split:
        return false
    if wet_split and receipt.get("reason")!="WET_SADDLE_CHILDREN":
        return false
    var models: Array=split.get("models",[])
    var amounts: PackedInt64Array=split.get("stock_ml",PackedInt64Array())
    if models.size()<2 or models.size()!=amounts.size() or models.size()!=int(receipt.get("pool_count",-1)):
        return false
    var profiles: Array[Dictionary]=[]
    var seeds:=PackedVector3Array()
    for i in models.size():
        var model: RefCounted=models[i]
        if not is_instance_valid(model):
            return false
        var p: Dictionary=model.storage_profile(r,generation)
        var anchor: Vector3=p.get("hydraulic_anchor",Vector3.INF)
        if not STORAGE.valid(p) or p.get("partitioned_water",false) or not anchor.is_finite() or not model.water_contains(r,generation,anchor) or not _patch_disjoint(id,model,p):
            return false
        for j in i:
            if model.water_overlaps(models[j]):
                return false
        profiles.append(p)
        seeds.append(anchor)
    var incoming:=_partition_incoming(id,models,e)
    if not incoming.ok:
        receipt.reason="CAP_SPLIT_INCOMING_ENDPOINT_UNPROVEN"
        return false
    var had_cuts:bool=not nodes[id].base
    var wet:Dictionary={}
    var internal:Dictionary={}
    var generalized:bool=wet_split and split.has("wet_links") and (models.size()>2 or split.wet_links.size()>1 or had_cuts)
    if wet_split:
        if generalized:
            wet=_wet_family_proof(models,profiles,split.wet_links,r)
            internal=wet.get("internal",{})
        else:
            wet=_wet_saddle_proof(models,profiles,float(split.get("sill_m",NAN)),r)
        if wet.is_empty() or not is_finite(float(split.get("sill_m",NAN))) or not is_equal_approx(float(split.sill_m),float(receipt.get("split_sill",NAN))):
            receipt.reason="WET_SADDLE_INTERFACE_UNPROVEN"
            return false
    if generalized and not had_cuts:
        for k in models.size():
            var native:Dictionary=models[k].network_cut_receipts(r,generation)
            for cut:Dictionary in native.get("sections",[]):
                if not internal.has(Vector2i(k,int(cut.cut_id))):
                    return false
    var outlets:=_partition_outlets(id,models,e,internal)
    if not outlets.ok:
        receipt.reason="CAP_SPLIT_OUTLET_PROOF_UNAVAILABLE"
        return false
    var ids:=ledger.partition_leaf(id,profiles,amounts,r,incoming.edges,outlets.edges,wet)
    if ids.is_empty():
        return false
    # Native profiles + fresh native models have already passed disjoint
    # validation. Do not run admission again (it would debit/seed stock).
    var n:=nodes[id]
    if had_cuts:
        for j in n.sections.size():
            var old_key:=Vector2i(id,j)
            ports.erase(old_key)
            route_repairs.erase(old_key)
            edit_index.remove(Vector3i(EDIT_INDEX.MOUTH,id,j))
    if is_instance_valid(n.preview) and not n.preview.is_queued_for_deletion():
        n.preview.queue_free()
        n.preview=null
    n.model=models[0]
    n.history_models.append(models[0])
    n.control_seed=seeds[0]
    n.rest=seeds[0]
    n.label.position=seeds[0]+Vector3.UP
    n.render_head=NAN
    n.fault=""
    var empty: Array[Dictionary]=[]
    if had_cuts or wet_split:
        _install_partition_ports(id,outlets.ports[0],profiles[0],models[0],seeds[0],amounts[0],e)
    else:
        n.control=VARIABLE.new()
        n.control.open(geo,profiles[0],empty,seeds[0],amounts[0],models[0],3,true)
        _rebind_control(id,e)
    n.partition_family=Vector2i(id,r)
    for i in range(1,ids.size()):
        _attach_basin(ids[i],models[i],empty,seeds[i],seeds[i],profiles[i],amounts[i])
        nodes[ids[i]].partition_family=n.partition_family
        if had_cuts or wet_split:
            _install_partition_ports(ids[i],outlets.ports[i],profiles[i],models[i],seeds[i],amounts[i],e)
        else:
            _rebind_control(ids[i],e)
    if wet_split:
        var saddle_edges:Array=ledger.history[-1].saddle_edges
        for child in ids:
            nodes[child].erase("partition_family")
            nodes[child].partition_cap_locked=true
            if generalized:
                nodes[child].wet_family={"ids":Array(ids),"edges":saddle_edges.duplicate()}
            else:
                nodes[child].wet_saddle_edge=int(saddle_edges[0])
        receipt["saddle_edge"]=int(saddle_edges[0])
        receipt["saddle_edges"]=saddle_edges
        print("HYD_LAB AUTO_EDIT_WET_PARTITION PASS parent=",id+1," children=",ids," stock_ml=",amounts," sill_m=",split.sill_m," saddles=",saddle_edges.size()," revision=",r," conserved=",ledger.conserved())
    if had_cuts:
        _interface_checked.clear()
    receipt["outgoing_attribution"]=ledger.history[-1].outgoing_attribution
    receipt["incoming_attribution"]=ledger.history[-1].incoming_attribution
    receipt["child_ids"]=ids
    receipt["child_stock_ml"]=amounts
    receipt["stock_total_ml"]=ledger.history[-1].stock_ml
    if not wet_split:
        print("HYD_LAB AUTO_EDIT_CAP_PARTITION PASS parent=",id+1," children=",ids," stock_ml=",amounts," revision=",r," conserved=",ledger.conserved())
    return ledger.conserved()

# A cap rejoin is a family transaction, before per-child edit copies.
# All touched live siblings must share the actual split lineage; the
# native producer additionally checks its immutable in-memory token.
func _rejoin_family_ids(e:Dictionary)->PackedInt32Array:
    var ids:=PackedInt32Array()
    if e.patches.size()<2 or e.patches.size()>8 or not e.interfaces.is_empty():
        return ids
    var family:Vector2i=Vector2i(-1,-1)
    for id in e.patches:
        var n:Dictionary=nodes[id]
        var f:Vector2i=n.get("partition_family",Vector2i(-1,-1))
        if f.x<0 or e.blocked.has(id) or retired_owner_waits.has(id) or e.mouth_hits.has(id) or not ledger.leaf_partition_allowed(id,true,true) or ledger.profiles[id].revision!=int(e.revision)-1:
            return PackedInt32Array()
        if family.x<0:
            family=f
        if family!=f:
            return PackedInt32Array()
        ids.append(id)
    ids.sort()
    if ids[0]!=family.x or not nodes[ids[0]].model.has_method("network_rejoin_models"):
        return PackedInt32Array()
    for id in nodes.size():
        if not ledger.retired_basins.has(id) and nodes[id].get("partition_family",Vector2i(-1,-1))==family and not ids.has(id):
            return PackedInt32Array()
    return ids

# Preserve ordinary route hold/discovery semantics. The old physical
# route is immutable, including the exact launch and receiver witness.
func _rejoin_route_guard(key:Vector2i,edge:int,path:PackedVector3Array,e:Dictionary)->bool:
    if not ports.has(key) or ports[key].get("edge",-1)!=edge or e.get("prior_held_edges",{}).has(edge) or path.size()<2:
        return false
    var hit:bool=Vector3i(EDIT_INDEX.LINK,edge,0) in e.hits
    var dirty:=AABB(e.bounds.position.floor(),e.bounds.end.ceil()-e.bounds.position.floor()).grow(0.002)
    for box in EDIT_INDEX.route_boxes(path,2.0):
        hit=hit or box.intersects(dirty)
    if ledger.held_edges.has(edge):
        return hit and ports[key].state=="EDIT_ROUTE_PENDING" and route_repairs.has(key) and route_repairs[key].edge==edge and ledger.links[edge].get("route_dirty",[]).has(e.bounds)
    return not hit and ports[key].state=="LINKED" and not route_repairs.has(key)

func _rejoin_inventory(ids:PackedInt32Array,model:RefCounted,e:Dictionary)->Dictionary:
    var r:=int(e.revision)
    var primary:=int(ids[0])
    var receipt:Dictionary=model.network_cut_receipts(r,generation)
    if receipt.get("status")!="OBSERVED_NATIVE_CUTS":
        return {"ok":false}
    var by_cut:Dictionary={}
    for cut:Dictionary in receipt.sections:
        var cut_id:=int(cut.get("cut_id",-1))
        if cut_id<0 or by_cut.has(cut_id) or float(cut.area_m2)<=0.0:
            return {"ok":false}
        by_cut[cut_id]=cut
    var items:Array=[]
    var by_port:Dictionary={}
    var seen:Dictionary={}
    var identities:Dictionary={}
    for id in ids:
        var n:Dictionary=nodes[id]
        var c:RefCounted=n.control
        var prior:Dictionary=n.model.network_cut_receipts(r-1,generation)
        if prior.get("status")!="OBSERVED_NATIVE_CUTS" or prior.sections.size()!=n.sections.size() or n.sections.size()!=n.mouths.size() or n.sections.size()!=n.routes.size() or n.sections.size()!=c.jobs.size() or not c.outlet_aliases.is_empty() or not c._extension_deferred.is_empty() or not c._subband_deferred.is_empty():
            return {"ok":false}
        for j in n.sections.size():
            var key:=Vector2i(id,j)
            var old:Dictionary=n.sections[j]
            var old_cut:Dictionary={}
            if old.has("alias_of") or not ports.has(key):
                return {"ok":false}
            for cut:Dictionary in prior.sections:
                var anchor:Vector3=old.anchor
                if Vector2(anchor.x,anchor.z).distance_to(cut.anchor_xz)<=0.00001 and Vector2(old.forward).distance_to(cut.forward)<=0.00001:
                    if not old_cut.is_empty():
                        return {"ok":false}
                    old_cut=cut
            var cut_id:=int(old_cut.get("cut_id",-1))
            if not by_cut.has(cut_id) or seen.has(cut_id):
                return {"ok":false}
            seen[cut_id]=true
            var native:Dictionary=by_cut[cut_id]
            if native.anchor_xz!=old_cut.anchor_xz or native.forward!=old_cut.forward or native.left_m!=old_cut.left_m or native.right_m!=old_cut.right_m or absf(float(native.area_m2)-float(old_cut.area_m2))>0.00001 or absf(float(old.get("native_rating",{}).get("area_m2",-1.0))-float(old_cut.area_m2))>0.00005:
                return {"ok":false}
            var rating:=RATING.prepare(native.faces,native.area_m2)
            var stable:Vector2i=old.get("port_identity",key)
            if rating.is_empty() or identities.has(stable):
                return {"ok":false}
            identities[stable]=true
            var section:=old.duplicate(true)
            section.native_faces=native.faces.duplicate()
            section.native_rating=rating
            section.native_cut_id=cut_id
            section.port_identity=stable
            section.revision=r
            var state:Dictionary=ports[key]
            var repair:Dictionary=route_repairs.get(key,{})
            if state.state not in ["LINKED","UNSEEN","EDIT_ROUTE_PENDING"]:
                return {"ok":false}
            if int(state.get("edge",-1))<0 and (state.state!="UNSEEN" or not repair.is_empty() or state.has("repair_edge")):
                return {"ok":false}
            by_port[key]=items.size()
            items.append({"old":key,"section":section,"mouth":n.mouths[j].duplicate(true),"path":n.routes[j],"job":c.jobs[j],"port_state":state.duplicate(true),"repair":repair})
        for key:Vector2i in ports:
            if key.x==id and not by_port.has(key):
                return {"ok":false}
    if seen.size()!=by_cut.size():
        return {"ok":false}
    var mapped:Dictionary={}
    for edge in ledger.links.size():
        var link:Dictionary=ledger.links[edge]
        var src:=ids.has(int(link.a))
        var dst:=ids.has(int(link.b))
        if not src and not dst:
            continue
        var other:int=link.b if src else link.a
        var key:=Vector2i(link.a,link.port)
        var path:PackedVector3Array=link.receipt.get("route",PackedVector3Array())
        if src and dst or ledger.basin_held(other) or ledger.profiles[other].revision!=r or not _rejoin_route_guard(key,edge,path,e):
            return {"ok":false}
        var slot:=int(by_port.get(key,-1)) if src else int(link.port)
        if slot<0 or (not src and slot>=nodes[link.a].sections.size()):
            return {"ok":false}
        var section:Dictionary=items[slot].section if src else nodes[link.a].sections[slot]
        var stable:Vector2i=section.get("port_identity",key)
        if src:
            var launch:Vector3=path[0]
            var offset:=Vector2(launch.x-section.anchor.x,launch.z-section.anchor.z)
            if not launch.is_finite() or absf(offset.dot(section.forward))>0.0001 or not RATING.supports(section.native_faces,offset.dot(section.normal),launch.y,float(section.level_m)):
                return {"ok":false}
        else:
            var endpoint:Vector3=path[-1]
            if not endpoint.is_finite() or not nodes[link.b].model.water_contains(r-1,generation,endpoint) or not model.water_contains(r,generation,endpoint):
                return {"ok":false}
        mapped[edge]={"old_a":link.a,"old_b":link.b,"old_port":link.port,"a":primary if src else link.a,"b":primary if dst else link.b,"port":slot,"identity":stable,"section":section,"route":path,"held":ledger.held_edges.has(edge),"revision":r,"generation":generation}
    for item in items:
        var edge:=int(item.port_state.get("edge",-1))
        if edge>=0 and not mapped.has(edge):
            return {"ok":false}
    return {"ok":true,"items":items,"edges":mapped}

func _publish_cap_rejoin(ids:PackedInt32Array,model:RefCounted,e:Dictionary,receipt:Dictionary)->bool:
    var r:=int(e.revision)
    var p:Dictionary=model.storage_profile(r,generation)
    var anchor:Vector3=p.get("hydraulic_anchor",Vector3.INF)
    if not STORAGE.valid(p) or p.get("partitioned_water",false) or not anchor.is_finite() or not model.water_contains(r,generation,anchor):
        return false
    var total:=0
    for id in ids:
        total+=ledger.stocks[id]
        if not model.water_contains(r,generation,nodes[id].control_seed):
            return false
    if total!=int(receipt.get("stock_total_ml",-1)):
        return false
    var bounds:=EDIT_INDEX.profile_box(p)
    for id in nodes.size():
        if ids.has(id) or ledger.retired_basins.has(id) or not bounds.intersects(EDIT_INDEX.profile_box(ledger.profiles[id])):
            continue
        if ledger.profiles[id].revision!=r or model.water_overlaps(nodes[id].model):
            return false
    var inventory:=_rejoin_inventory(ids,model,e)
    if not inventory.ok or not ledger.rejoin_family(ids,p,total,r,inventory.edges):
        return false
    var primary:=int(ids[0])
    # Old numerical leaf IDs remain aliases in the ledger. Remove their
    # active indexes/display ownership, retaining historical records.
    for id in ids:
        var n:Dictionary=nodes[id]
        edit_index.remove(Vector3i(EDIT_INDEX.BASIN,id,0))
        for j in n.sections.size():
            var key:=Vector2i(id,j)
            ports.erase(key)
            route_repairs.erase(key)
            edit_index.remove(Vector3i(EDIT_INDEX.MOUTH,id,j))
        if is_instance_valid(n.preview) and not n.preview.is_queued_for_deletion():
            n.preview.queue_free()
        n.preview=null
        n.erase("partition_family")
        if id!=primary:
            n.retired_to=primary
            n.surface.visible=false
            n.label.visible=false
            for mark in n.marks:
                mark.queue_free()
            n.marks.clear()
    var n:Dictionary=nodes[primary]
    n.model=model
    n.history_models.append(model)
    n.control_seed=anchor
    n.rest=anchor
    n.label.position=anchor+Vector3.UP
    n.render_head=NAN
    n.fault=""
    _install_partition_ports(primary,inventory.items,p,model,anchor,total,e)
    _interface_checked.clear()
    receipt["child_ids"]=ids
    receipt["retired_ids"]=ids.slice(1)
    receipt["attribution"]=ledger.history[-1].attribution
    print("HYD_LAB AUTO_EDIT_CAP_REJOIN PASS primary=",primary+1," previous_children=",ids," stock_ml=",total," revision=",r," conserved=",ledger.conserved())
    return ledger.conserved()

# Return true when the edit is consumed by the family transaction.
# Ordinary independent local patches may still run on non-rejoining
# events; a proven cap union with unsafe wet/route ownership stays held.
func _try_cap_rejoin(e:Dictionary)->bool:
    var ids:=_rejoin_family_ids(e)
    if ids.is_empty():
        return false
    var r:=int(e.revision)
    var p:Dictionary=ledger.profiles[ids[0]]
    var lo:=Vector3i(e.bounds.position.floor())
    var hi:=Vector3i(e.bounds.end.ceil())
    var origin:Vector3i=p.origin
    var last:=origin+Vector3i(p.size)-Vector3i.ONE
    var a:Vector3i=(lo-Vector3i.ONE).max(origin)
    var b:Vector3i=(hi+Vector3i.ONE).min(last)
    var size:=b-a+Vector3i.ONE
    if mini(size.x,mini(size.y,size.z))<3 or maxi(size.x,maxi(size.y,size.z))>64 or (size.x-1)*(size.y-1)*(size.z-1)>3072:
        return false
    var f:Dictionary=geo.capture_field(a,size)
    if not f.get("available",false) or f.get("revision")!=r or f.get("generation")!=generation or f.get("origin")!=a or f.get("size")!=size:
        return false
    var models:Array=[]
    var amounts:=PackedInt64Array()
    var total:=0
    for id in ids:
        models.append(nodes[id].model)
        amounts.append(ledger.stocks[id])
        total+=ledger.stocks[id]
    var receipt:Dictionary=models[0].network_rejoin_models(models,amounts,f.bytes,a,size,r,generation,lo,hi)
    var status:String=receipt.get("status","INCONCLUSIVE")
    if status!="REJOINED" and receipt.get("reason")!="REJOIN_WET_SADDLE_PENDING":
        return false
    var model:RefCounted=receipt.get("model")
    receipt.erase("model")
    var ok:bool=status=="REJOINED" and is_instance_valid(model) and _publish_cap_rejoin(ids,model,e,receipt)
    if not ok:
        for id in ids:
            _hold_group(id,"EDIT_PENDING_CAP_REJOIN")
        if status=="REJOINED":
            receipt.reason="REJOIN_NETWORK_OWNERSHIP_UNPROVEN"
    edit_receipts.append({"revision":r,"basin":int(ids[0]),"accepted":ok,"stock_before_ml":total,"stock_after_ml":total,"receipt":receipt,"conserved":ledger.conserved()})
    for id in ids:
        edit_tasks.erase(id)
    return true

# Joint cap-family transaction, including a nested division or reunion of
# only a connected subset, including retained ordinary external cuts.
# Keep the previously qualified binary full-rejoin path first.
func _try_cap_family_edit(e:Dictionary)->bool:
    if e.get("cap_family_done",false):
        return false
    var ids:=_rejoin_family_ids(e)
    if ids.is_empty() or not nodes[ids[0]].model.has_method("network_cap_family_patch"):
        return false
    var cut_family:=false
    for id in ids:
        if not _partition_inventory_ready(id):
            return false
        cut_family=cut_family or bool(ledger.profiles[id].get("partitioned_control",false))
    if cut_family and ids.size()==2 and not e.get("rejoin_attempted",false):
        e.rejoin_attempted=true
        if _try_cap_rejoin(e):
            e.cap_family_done=true
            return true
    var r:=int(e.revision)
    var p:Dictionary=ledger.profiles[ids[0]]
    var lo:=Vector3i(e.bounds.position.floor())
    var hi:=Vector3i(e.bounds.end.ceil())
    var origin:Vector3i=p.origin
    var last:=origin+Vector3i(p.size)-Vector3i.ONE
    var job:Dictionary=e.get("cap_family_job",{})
    var a:Vector3i=job.get("a",(lo-Vector3i.ONE).max(origin))
    var b:Vector3i=job.get("b",(hi+Vector3i.ONE).min(last))
    var size:=b-a+Vector3i.ONE
    var receipt:Dictionary={"status":"INCONCLUSIVE","reason":"CAP_FAMILY_CAPTURE_OR_BUDGET"}
    var models_before:Array=[]
    var live:=PackedInt64Array()
    var total:=0
    for id in ids:
        models_before.append(nodes[id].model)
        live.append(ledger.stocks[id])
        total+=ledger.stocks[id]
    var accepted:=false
    if not (a==origin and b==last) and mini(size.x,mini(size.y,size.z))>=3 and maxi(size.x,maxi(size.y,size.z))<=64 and (size.x-1)*(size.y-1)*(size.z-1)<=3072:
        var f:Dictionary=geo.capture_field(a,size)
        if f.get("available",false) and f.get("revision")==r and f.get("generation")==generation and f.get("origin")==a and f.get("size")==size:
            var so:Vector3i=job.get("slab_origin",Vector3i.ZERO)
            var ss:Vector3i=job.get("slab_size",Vector3i.ZERO)
            var slab:=PackedByteArray()
            if job.has("slab_origin"):
                var data:Dictionary=geo.capture_field(so,ss)
                if not data.get("available",false) or data.get("revision")!=r or data.get("generation")!=generation or data.get("origin")!=so or data.get("size")!=ss:
                    if Time.get_ticks_msec()-int(e.started)<10000:
                        return true
                    receipt.reason="CAP_FAMILY_LOWER_SLAB_UNAVAILABLE"
                else:
                    slab=data.bytes
            if not job.has("slab_origin") or not slab.is_empty():
                receipt=models_before[0].network_cap_family_patch(models_before,live,f.bytes,a,size,r,generation,lo,hi,slab,so,ss)
                if receipt.get("reason")=="LOWER_ENVELOPE_SLAB_REQUIRED" and not job.has("slab_origin"):
                    job.slab_origin=receipt.slab_origin
                    job.slab_size=receipt.slab_size
                    e.cap_family_job=job
                    return true
                if receipt.get("frontier_known",false) and int(job.get("attempts",0))<4:
                    var frontier:Vector3i=receipt.frontier
                    var minimum:=origin
                    if frontier.y<origin.y and frontier.x>=origin.x and frontier.x<last.x and frontier.z>=origin.z and frontier.z<last.z:
                        minimum.y-=12
                    if a.y<origin.y:
                        minimum.y-=12 if minimum.y==origin.y else 0
                    var na:Vector3i=a.min(frontier-Vector3i.ONE).max(minimum)
                    var nb:Vector3i=b.max(frontier+Vector3i(2,2,2)).min(last)
                    if frontier.y<origin.y:
                        na.y=maxi(minimum.y,mini(na.y,lo.y-1))
                    if na!=a or nb!=b:
                        job.a=na
                        job.b=nb
                        job.attempts=int(job.get("attempts",0))+1
                        job.erase("slab_origin")
                        job.erase("slab_size")
                        e.cap_family_job=job
                        return true
                if receipt.get("status")=="CAP_FAMILY_RECONCILED":
                    accepted=_publish_cap_family(ids,receipt,e)
                    if not accepted:
                        receipt.reason="CAP_FAMILY_NETWORK_PROOF_UNAVAILABLE"
        elif Time.get_ticks_msec()-int(e.started)<10000:
            return true
    if not accepted:
        for id in ids:
            _hold_group(id,"EDIT_PENDING_"+str(receipt.reason))
    receipt.erase("models")
    edit_receipts.append({"revision":r,"basin":ids[0],"accepted":accepted,"stock_before_ml":total,"stock_after_ml":total,"receipt":receipt,"conserved":ledger.conserved()})
    for id in ids:
        edit_tasks.erase(id)
    e.cap_family_done=true
    e.rejoin_attempted=true
    return true

# Compose the qualified split and full-rejoin port inventories for every
# component of the joint cover. All maps are private until the ledger
# accepts the complete current-stock and transport transaction.
func _cap_family_outlets(ids:PackedInt32Array,models:Array,profiles:Array[Dictionary],parents:Array,e:Dictionary)->Dictionary:
    var per_child:Array=[]
    var mapped:Dictionary={}
    var done:Dictionary={}
    var r:=int(e.revision)
    for k in models.size():
        per_child.append([])
    for k in models.size():
        var group:PackedInt32Array=parents[k]
        if group.is_empty():
            return {"ok":false}
        var group_ids:=PackedInt32Array()
        for i in group:
            if i<0 or i>=ids.size() or group_ids.has(ids[i]):
                return {"ok":false}
            group_ids.append(ids[i])
        if group.size()==1:
            var i:=int(group[0])
            if done.has(i):
                continue
            done[i]=true
            var slots:=PackedInt32Array()
            var submodels:Array=[]
            for j in models.size():
                if parents[j]==group:
                    slots.append(j)
                    submodels.append(models[j])
            var p:=_partition_outlets(ids[i],submodels,e)
            if not p.ok:
                return {"ok":false}
            for j in slots.size():
                per_child[slots[j]]=p.ports[j]
            for edge in p.edges:
                if mapped.has(edge):
                    return {"ok":false}
                var proof:Dictionary=p.edges[edge]
                proof.child=slots[int(proof.child)]
                mapped[edge]=proof
        else:
            var has_outlets:=false
            for id in group_ids:
                if done.has(ids.find(id)):
                    return {"ok":false}
                done[ids.find(id)]=true
                has_outlets=has_outlets or not nodes[id].base
            if not has_outlets:
                continue
            var p:=_rejoin_inventory(group_ids,models[k],e)
            if not p.ok:
                return {"ok":false}
            per_child[k]=p.items
            for edge in p.edges:
                var m:Dictionary=p.edges[edge]
                if not group_ids.has(int(m.old_a)):
                    continue # Incoming is independently mapped over ALL outputs.
                if mapped.has(edge):
                    return {"ok":false}
                mapped[edge]={"child":k,"port":m.port,"old_port":m.old_port,"identity":m.identity,"launch":m.route[0],"section":m.section,"revision":r,"generation":generation,"held":m.held}
    if done.size()!=ids.size():
        return {"ok":false}
    # Even owners with no mouth retain native cut metadata. Check the
    # exact positive-aperture list against the resulting port inventory.
    var cut_ids:Dictionary={}
    var identities:Dictionary={}
    for k in models.size():
        if not profiles[k].get("partitioned_control",false):
            if not per_child[k].is_empty():
                return {"ok":false}
            continue
        if not models[k].has_method("network_cut_receipts"):
            return {"ok":false}
        var receipt:Dictionary=models[k].network_cut_receipts(r,generation)
        if receipt.get("status")!="OBSERVED_NATIVE_CUTS" or receipt.sections.size()!=per_child[k].size():
            return {"ok":false}
        for item in per_child[k]:
            var cut_id:=int(item.section.get("native_cut_id",-1))
            var identity:Vector2i=item.section.port_identity
            if cut_id<0 or cut_ids.has(cut_id) or identities.has(identity):
                return {"ok":false}
            var count:=0
            for cut in receipt.sections:
                if int(cut.get("cut_id",-1))==cut_id and float(cut.area_m2)>0.0:
                    count+=1
            if count!=1:
                return {"ok":false}
            cut_ids[cut_id]=true
            identities[identity]=true
    return {"ok":true,"ports":per_child,"edges":mapped}

func _publish_cap_family(ids:PackedInt32Array,receipt:Dictionary,e:Dictionary)->bool:
    var r:=int(e.revision)
    var models:Array=receipt.get("models",[])
    var parents:Array=receipt.get("parents",[])
    var amounts:PackedInt64Array=receipt.get("stock_ml",PackedInt64Array())
    if models.is_empty() or models.size()!=parents.size() or models.size()!=amounts.size() or models.size()!=int(receipt.get("pool_count",-1)):
        return false
    var profiles:Array[Dictionary]=[]
    for k in models.size():
        var model:RefCounted=models[k]
        if not is_instance_valid(model):
            return false
        var p:Dictionary=model.storage_profile(r,generation)
        var seed:Vector3=p.get("hydraulic_anchor",Vector3.INF)
        if not STORAGE.valid(p) or p.get("partitioned_water",false) or not seed.is_finite() or not model.water_contains(r,generation,seed):
            return false
        for j in k:
            if model.water_overlaps(models[j]):
                return false
        for j in nodes.size():
            if ids.has(j) or ledger.retired_basins.has(j) or not EDIT_INDEX.profile_box(p).intersects(EDIT_INDEX.profile_box(ledger.profiles[j])):
                continue
            if ledger.profiles[j].revision!=r or model.water_overlaps(nodes[j].model):
                return false
        profiles.append(p)
    var incoming:Dictionary={}
    for id in ids:
        var proof:=_partition_incoming(id,models,e)
        if not proof.ok:
            return false
        for j in proof.edges:
            if incoming.has(j):
                return false
            incoming[j]=proof.edges[j]
    var inventory:=_cap_family_outlets(ids,models,profiles,parents,e)
    if not inventory.ok:
        return false
    var output:=ledger.reconcile_cap_family(ids,profiles,amounts,parents,incoming,r,inventory.edges)
    if output.is_empty():
        return false
    # Only now replace display/control ownership. Ledger assigned every
    # current mL and packet before any historical ID was retired.
    var empty:Array[Dictionary]=[]
    for id in ids:
        var n:=nodes[id]
        n.erase("partition_family")
        for j in n.sections.size():
            var key:=Vector2i(id,j)
            ports.erase(key)
            route_repairs.erase(key)
            edit_index.remove(Vector3i(EDIT_INDEX.MOUTH,id,j))
        if output.has(id):
            continue
        edit_index.remove(Vector3i(EDIT_INDEX.BASIN,id,0))
        n.retired_to=ledger.canonical_basin(id)
        n.surface.visible=false
        n.label.visible=false
        if is_instance_valid(n.preview) and not n.preview.is_queued_for_deletion():
            n.preview.queue_free()
        n.preview=null
        for mark in n.marks:
            mark.queue_free()
        n.marks.clear()
    var family:=Vector2i(int(output[0]),r)
    for k in output.size():
        var id:=int(output[k])
        var model:RefCounted=models[k]
        var p:Dictionary=profiles[k]
        var seed:Vector3=p.hydraulic_anchor
        if id==nodes.size():
            _attach_basin(id,model,empty,seed,seed,p,amounts[k])
        else:
            var n:=nodes[id]
            n.model=model
            n.history_models.append(model)
            n.control_seed=seed
            n.rest=seed
            n.label.position=seed+Vector3.UP
            n.render_head=NAN
            n.fault=""
            if is_instance_valid(n.preview) and not n.preview.is_queued_for_deletion():
                n.preview.queue_free()
            n.preview=null
        if output.size()>1:
            nodes[id].partition_family=family
        _install_partition_ports(id,inventory.ports[k],p,model,seed,amounts[k],e)
    _interface_checked.clear()
    receipt.child_ids=output
    receipt.attribution=ledger.history[-1].attribution
    receipt.outgoing_attribution=ledger.history[-1].outgoing_attribution
    print("HYD_LAB AUTO_CAP_FAMILY_RECONCILE PASS revision=",r," old=",ids," current=",output," parents=",parents," stock_ml=",amounts," conserved=",ledger.conserved())
    return ledger.conserved()

# Publication is separated from native work so two intersecting dirty
# envelopes can authenticate one another at the SAME revision.
# Keep the old plane identity (including anchor Y); only the actual native
# aperture and activation floor change. Empty on both sides proves closure.
func _wet_edit_sections(models:Array,profiles:Array[Dictionary],edge:int,r:int,sill:float)->Array[Dictionary]:
    var link:Dictionary=ledger.links[edge]
    var old:Array=[link.receipt.section,link.receipt.reciprocal_section]
    var sides:Array[Dictionary]=[]
    for k in 2:
        var receipt:Dictionary=models[k].network_cut_receipts(r,generation)
        if receipt.get("status")!="OBSERVED_NATIVE_CUTS" or receipt.get("revision")!=r or receipt.get("generation")!=generation or receipt.get("sections",[]).size()!=1:
            return []
        var c:Dictionary=receipt.sections[0]
        var at:Vector3=old[k].anchor
        if not c.get("local_face",false) or c.get("cut_id",-1)!=0 or c.get("anchor_xz")!=Vector2(at.x,at.z) or c.get("forward")!=old[k].forward:
            return []
        var rating:=RATING.prepare(c.faces,float(c.area_m2))
        if rating.is_empty():
            return []
        sides.append({"anchor":at,"forward":old[k].forward,"normal":old[k].normal,"control_m":sill,"sill_m":sill,"level_m":STORAGE.cap_m(profiles[k]),"native_faces":c.faces,"native_rating":rating,"revision":r,"generation":generation})
    return sides

# General wet families are one transaction even when only one seam was
# edited. No sibling is allowed to rebase or publish a partial model.
func _begin_wet_family_edits(affected:Dictionary,interface_hits:Dictionary,r:int)->void:
    for id in affected.keys():
        var family:Dictionary=nodes[int(id)].get("wet_family",{})
        if family.is_empty() or edit_event.wet_families.has(int(family.ids[0])):
            continue
        var pending:=false
        for owner in family.ids:
            if ledger.basin_held(int(owner)):
                pending=true
        for j in family.edges:
            if ledger.links[int(j)].has("interface_edit_pending"):
                pending=true
        if not pending:
            for j in family.edges:
                if not ledger.begin_interface_edit(int(j),r):
                    pending=true
        for owner in family.ids:
            affected[int(owner)]=true
            edit_event.patches[int(owner)]=true
            if pending:
                edit_event.blocked[int(owner)]="WET_FAMILY_PRIOR_PENDING"
            _hold_group(int(owner),"EDIT_WET_FAMILY")
        for j in family.edges:
            interface_hits.erase(int(j))
        edit_event.wet_families[int(family.ids[0])]={"family":family,"attempts":0}

# Preserve external mouth inventory and route identity; no new cut or
# trajectory is authorized by reissuing the native activation/rating.
func _wet_family_outlets(id:int,model:RefCounted,r:int)->Dictionary:
    var n:=nodes[id]
    var items:Array=[]
    if n.base:
        return {"ok":true,"items":items}
    var native:Dictionary=model.network_cut_receipts(r,generation)
    if native.get("status")!="OBSERVED_NATIVE_CUTS" or native.get("revision")!=r or native.get("generation")!=generation:
        return {"ok":false}
    for j in n.sections.size():
        var old:Dictionary=n.sections[j]
        var cut_id:=int(old.get("native_cut_id",-1))
        var section:Dictionary={}
        for cut:Dictionary in native.sections:
            if int(cut.get("cut_id",-1))!=cut_id:
                continue
            var anchor:Vector3=old.anchor
            if cut.anchor_xz!=Vector2(anchor.x,anchor.z) or cut.forward!=old.forward or absf(float(cut.area_m2)-float(old.native_rating.area_m2))>0.00005:
                return {"ok":false}
            var rating:=RATING.prepare(cut.faces,float(cut.area_m2))
            if rating.is_empty() or rating.area_m2<=0.0:
                return {"ok":false}
            section=old.duplicate(true)
            section.native_faces=cut.faces
            section.native_rating=rating
            section.revision=r
            section.control_m=maxf(float(old.control_m),float(rating.floor_m))
            if section.control_m>=float(section.level_m):
                return {"ok":false}
        var key:=Vector2i(id,j)
        if section.is_empty() or not ports.has(key) or j>=n.control.jobs.size():
            return {"ok":false}
        items.append({"section":section,"mouth":n.mouths[j].duplicate(true),"path":n.routes[j],"job":n.control.jobs[j],"port_state":ports[key].duplicate(true),"repair":route_repairs.get(key,{})})
    return {"ok":true,"items":items}

func _try_wet_family_edit(e:Dictionary)->bool:
    if e.wet_families.is_empty():
        return false
    var key:int=e.wet_families.keys()[0]
    var item:Dictionary=e.wet_families[key]
    var ids:Array=item.family.ids
    var edges:Array=item.family.edges
    var r:=int(e.revision)
    var p:Dictionary=ledger.profiles[key]
    var lo:=Vector3i(e.bounds.position.floor())
    var hi:=Vector3i(e.bounds.end.ceil())
    var origin:Vector3i=p.origin
    var last:=origin+Vector3i(p.size)-Vector3i.ONE
    var a:Vector3i=item.get("a",(lo-Vector3i.ONE).max(origin))
    var b:Vector3i=item.get("b",(hi+Vector3i.ONE).min(last))
    var size:=b-a+Vector3i.ONE
    var receipt:Dictionary={"status":"INCONCLUSIVE","reason":"WET_FAMILY_CAPTURE_OR_OWNERSHIP"}
    var amounts:=PackedInt64Array()
    var old_models:Array=[]
    var allowed:=true
    for id in ids:
        amounts.append(ledger.stocks[int(id)])
        old_models.append(nodes[int(id)].model)
        if e.blocked.has(int(id)):
            allowed=false
    var ok:=false
    if allowed and old_models[0].has_method("network_wet_saddle_patch") and not (a==origin and b==last) and mini(size.x,mini(size.y,size.z))>=3 and maxi(size.x,maxi(size.y,size.z))<=64 and (size.x-1)*(size.y-1)*(size.z-1)<=3072:
        var f:Dictionary=geo.capture_field(a,size)
        if f.get("available",false) and f.get("revision")==r and f.get("generation")==generation and f.get("origin")==a and f.get("size")==size:
            receipt=old_models[0].network_wet_saddle_patch(old_models,amounts,f.bytes,a,size,r,generation,lo,hi)
            if receipt.get("frontier_known",false) and int(item.attempts)<4:
                var frontier:Vector3i=receipt.frontier
                var na:Vector3i=a.min(frontier-Vector3i.ONE).max(origin)
                var nb:Vector3i=b.max(frontier+Vector3i(2,2,2)).min(last)
                if na!=a or nb!=b:
                    item.a=na
                    item.b=nb
                    item.attempts+=1
                    return true
            if receipt.get("status") in ["WET_FAMILY_PATCHED","WET_PAIR_PATCHED"] and receipt.get("stock_ml")==amounts:
                var models:Array=receipt.get("models",[])
                var profiles:Array[Dictionary]=[]
                var inventory:Array=[]
                var valid:bool=models.size()==ids.size()
                for k in models.size():
                    if not valid or not is_instance_valid(models[k]):
                        valid=false
                        break
                    var np:Dictionary=models[k].storage_profile(r,generation)
                    var seed:Vector3=np.get("hydraulic_anchor",Vector3.INF)
                    if not STORAGE.valid(np) or not seed.is_finite() or not models[k].water_contains(r,generation,seed):
                        valid=false
                        break
                    for j in k:
                        if models[k].water_overlaps(models[j]):
                            valid=false
                    for j in nodes.size():
                        if ids.has(j) or ledger.retired_basins.has(j) or not EDIT_INDEX.profile_box(np).intersects(EDIT_INDEX.profile_box(ledger.profiles[j])):
                            continue
                        if ledger.profiles[j].revision!=r or models[k].water_overlaps(nodes[j].model):
                            valid=false
                    var external:=_wet_family_outlets(int(ids[k]),models[k],r)
                    if not external.ok:
                        valid=false
                        break
                    inventory.append(external.items)
                    profiles.append(np)
                var seam_proofs:Dictionary={}
                var ordinary:Dictionary={}
                if valid:
                    for native:Dictionary in receipt.get("wet_links",[]):
                        var ai:=int(native.get("a",-1))
                        var bi:=int(native.get("b",-1))
                        var sill:=float(native.get("sill_m",NAN))
                        if ai<0 or bi<0 or ai>=ids.size() or bi>=ids.size() or not is_finite(sill):
                            valid=false
                            break
                        var matched:=-1
                        for j in edges:
                            var link:Dictionary=ledger.links[int(j)]
                            if link.a==ids[ai] and link.b==ids[bi] and int(link.wet_cut_a)==int(native.cut_a) and int(link.wet_cut_b)==int(native.cut_b):
                                matched=int(j)
                        if matched<0 or seam_proofs.has(matched):
                            valid=false
                            break
                        var old:Dictionary=ledger.links[matched].receipt
                        var sa:=_wet_side(models[ai],profiles[ai],int(native.cut_a),sill,r,old.section)
                        var sb:=_wet_side(models[bi],profiles[bi],int(native.cut_b),sill,r,old.reciprocal_section)
                        if sa.is_empty() or sb.is_empty():
                            valid=false
                            break
                        seam_proofs[matched]={"a":sa,"b":sb,"sill_m":sill,"closed":native.closed}
                    valid=valid and seam_proofs.size()==edges.size()
                if valid:
                    for j in ledger.links.size():
                        var link:Dictionary=ledger.links[j]
                        var ai:=ids.find(int(link.a))
                        var bi:=ids.find(int(link.b))
                        if edges.has(j) or (ai<0 and bi<0):
                            continue
                        var path:PackedVector3Array=link.receipt.get("route",PackedVector3Array())
                        if path.size()<2 or link.reciprocal or link.internal or (ai>=0 and bi>=0):
                            valid=false
                            break
                        var proof:Dictionary={"revision":r,"generation":generation,"held":ledger.held_edges.has(j)}
                        if bi>=0:
                            for k in models.size():
                                if models[k].water_contains(r,generation,path[-1])!=(k==bi):
                                    valid=false
                            proof.endpoint=path[-1]
                        if ai>=0:
                            var slot:=int(link.port)
                            if slot<0 or slot>=inventory[ai].size():
                                valid=false
                                break
                            var section:Dictionary=inventory[ai][slot].section
                            var launch:Vector3=path[0]
                            var offset:=Vector2(launch.x-section.anchor.x,launch.z-section.anchor.z)
                            if not launch.is_finite() or absf(offset.dot(section.forward))>0.0001 or not RATING.supports(section.native_faces,offset.dot(section.normal),launch.y,float(section.level_m)):
                                valid=false
                            proof.launch=launch
                            proof.section=section
                        ordinary[j]=proof
                if valid:
                    ok=ledger.commit_wet_family_edit(ids,profiles,amounts,seam_proofs,ordinary,r)
                if ok:
                    for k in ids.size():
                        var id:=int(ids[k])
                        var n:=nodes[id]
                        n.model=models[k]
                        n.history_models.append(models[k])
                        n.control_seed=profiles[k].hydraulic_anchor
                        n.rest=n.control_seed
                        n.render_head=NAN
                        n.fault=""
                        _install_partition_ports(id,inventory[k],profiles[k],models[k],n.control_seed,amounts[k],e)
                    print("HYD_LAB AUTO_WET_FAMILY_EDIT PASS revision=",r," owners=",ids," saddles=",edges," external_edges=",ordinary.size()," stocks_ml=",amounts," conserved=",ledger.conserved())
                else:
                    receipt.reason="WET_FAMILY_NETWORK_PROOF_UNAVAILABLE"
        elif Time.get_ticks_msec()-int(e.started)<10000:
            return true
    if not ok:
        for id in ids:
            _hold_group(int(id),"EDIT_PENDING_"+str(receipt.reason))
    receipt.erase("models")
    var total:=0
    for amount in amounts:
        total+=amount
    edit_receipts.append({"revision":r,"basin":key,"accepted":ok,"stock_before_ml":total,"stock_after_ml":total,"receipt":receipt,"conserved":ledger.conserved()})
    for id in ids:
        edit_tasks.erase(int(id))
    e.wet_families.erase(key)
    return true

func _try_wet_saddle_edit(e:Dictionary)->bool:
    if e.wet_interfaces.is_empty():
        return false
    var edge:int=e.wet_interfaces.keys()[0]
    var item:Dictionary=e.wet_interfaces[edge]
    var link:Dictionary=ledger.links[edge]
    var ids:Array[int]=[int(link.a),int(link.b)]
    var r:=int(e.revision)
    var p:Dictionary=ledger.profiles[ids[0]]
    var lo:=Vector3i(e.bounds.position.floor())
    var hi:=Vector3i(e.bounds.end.ceil())
    var origin:Vector3i=p.origin
    var last:=origin+Vector3i(p.size)-Vector3i.ONE
    var a:Vector3i=item.get("a",(lo-Vector3i.ONE).max(origin))
    var b:Vector3i=item.get("b",(hi+Vector3i.ONE).min(last))
    var size:=b-a+Vector3i.ONE
    var receipt:Dictionary={"status":"INCONCLUSIVE","reason":"WET_PAIR_CAPTURE_OR_OWNERSHIP"}
    var amounts:=PackedInt64Array([ledger.stocks[ids[0]],ledger.stocks[ids[1]]])
    var old_models:Array=[nodes[ids[0]].model,nodes[ids[1]].model]
    var ok:=false
    if not e.blocked.has(ids[0]) and not e.blocked.has(ids[1]) and old_models[0].has_method("network_wet_saddle_patch") and not (a==origin and b==last) and mini(size.x,mini(size.y,size.z))>=3 and maxi(size.x,maxi(size.y,size.z))<=64 and (size.x-1)*(size.y-1)*(size.z-1)<=3072:
        var f:Dictionary=geo.capture_field(a,size)
        if f.get("available",false) and f.get("revision")==r and f.get("generation")==generation and f.get("origin")==a and f.get("size")==size:
            receipt=old_models[0].network_wet_saddle_patch(old_models,amounts,f.bytes,a,size,r,generation,lo,hi)
            if receipt.get("frontier_known",false) and int(item.attempts)<4:
                var frontier:Vector3i=receipt.frontier
                var na:Vector3i=a.min(frontier-Vector3i.ONE).max(origin)
                var nb:Vector3i=b.max(frontier+Vector3i(2,2,2)).min(last)
                if na!=a or nb!=b:
                    item.a=na
                    item.b=nb
                    item.attempts+=1
                    return true
            if receipt.get("status")=="WET_PAIR_PATCHED" and receipt.get("stock_ml") == amounts:
                var models:Array=receipt.get("models",[])
                receipt.erase("models")
                var profiles:Array[Dictionary]=[]
                var valid:bool=models.size()==2
                for k in models.size():
                    if not valid or not is_instance_valid(models[k]):
                        valid=false
                        break
                    var np:Dictionary=models[k].storage_profile(r,generation)
                    var seed:Vector3=np.get("hydraulic_anchor",Vector3.INF)
                    if not STORAGE.valid(np) or not seed.is_finite() or not models[k].water_contains(r,generation,seed):
                        valid=false
                        break
                    profiles.append(np)
                if valid:
                    valid=not models[0].water_overlaps(models[1])
                    for k in 2:
                        for j in nodes.size():
                            if ids.has(j) or ledger.retired_basins.has(j) or not EDIT_INDEX.profile_box(profiles[k]).intersects(EDIT_INDEX.profile_box(ledger.profiles[j])):
                                continue
                            if ledger.profiles[j].revision!=r or models[k].water_overlaps(nodes[j].model):
                                valid=false
                    # Ordinary incoming dependencies stay on their original
                    # ID only with the exact retained endpoint still owned.
                    for j in ledger.links.size():
                        var incoming:Dictionary=ledger.links[j]
                        var k:int=ids.find(int(incoming.b))
                        if j==edge or k<0:
                            continue
                        var path:PackedVector3Array=incoming.receipt.get("route",PackedVector3Array())
                        if incoming.reciprocal or incoming.internal or path.size()<2 or not models[k].water_contains(r,generation,path[-1]) or models[1-k].water_contains(r,generation,path[-1]):
                            valid=false
                var sill:=float(receipt.get("split_sill",NAN))
                var closed:bool=receipt.get("reason")=="WET_SADDLE_CLOSED"
                if valid and is_finite(sill):
                    var sides:=_wet_edit_sections(models,profiles,edge,r,sill)
                    if sides.size()==2:
                        ok=ledger.commit_wet_saddle_edit(edge,r,profiles,amounts,sides[0],sides[1],sill,closed)
                if ok:
                    for k in 2:
                        var id:=ids[k]
                        var n:=nodes[id]
                        n.model=models[k]
                        n.history_models.append(models[k])
                        n.control_seed=profiles[k].hydraulic_anchor
                        n.rest=n.control_seed
                        n.render_head=NAN
                        n.fault=""
                        _install_partition_ports(id,[],profiles[k],models[k],n.control_seed,amounts[k],e)
                    print("HYD_LAB AUTO_WET_SADDLE_EDIT PASS edge=",edge," revision=",r," status=",link.receipt.interface_edit_status," sill_m=",sill," stocks_ml=",amounts," conserved=",ledger.conserved())
                else:
                    receipt.reason="WET_PAIR_NETWORK_PROOF_UNAVAILABLE"
        elif Time.get_ticks_msec()-int(e.started)<10000:
            return true
    if not ok:
        for id in ids:
            _hold_group(id,"EDIT_PENDING_"+str(receipt.reason))
    receipt.erase("models")
    edit_receipts.append({"revision":r,"basin":ids[0],"accepted":ok,"stock_before_ml":amounts[0]+amounts[1],"stock_after_ml":ledger.stocks[ids[0]]+ledger.stocks[ids[1]],"receipt":receipt,"conserved":ledger.conserved()})
    for id in ids:
        edit_tasks.erase(id)
    e.wet_interfaces.erase(edge)
    return true

func _publish_edit_candidate(id: int,candidate: RefCounted,next: Dictionary,section_update: Dictionary,e: Dictionary) -> bool:
    var n:=nodes[id]
    var r:=int(e.revision)
    var stock: int=ledger.stocks[id]
    var bounds: AABB=e.bounds
    var accepted:=false
    if ledger.replace_profile(id,next):
        n.model=candidate
        n.sections=section_update.sections
        var added: Dictionary=section_update.get("added",{})
        if not added.is_empty():
            var ctl: RefCounted=n.control
            n.mouths.append(added.mouth.duplicate(true))
            n.routes.append(PackedVector3Array())
            ctl._mouths.append(added.mouth.duplicate(true))
            ctl.jobs.append(added.job)
            ctl.routes.append(PackedVector3Array())
            ctl.port_ml.resize(ctl.jobs.size())
            ctl.actual_lps.resize(ctl.jobs.size())
            ctl._remainder.resize(ctl.jobs.size())
            print("HYD_LAB AUTO_EDIT_NEW_OUTLET PASS basin=",id+1," port=",int(added.index)+1," revision=",r," preserved_stock_ml=",stock," local_native_face=true")
        for j in e.mouth_hits.get(id,[]):
            _pending_port(id,int(j))
            if int(j)<n.sections.size():
                _queue_route_repair(Vector2i(id,int(n.sections[j].get("alias_of",j))),bounds)
        for j in section_update.changed:
            _pending_port(id,int(j))
            _queue_route_repair(Vector2i(id,j),bounds)
            var section: Dictionary=n.sections[j]
            print("HYD_LAB AUTO_EDIT_MOUTH PASS basin=",id+1," port=",j+1," revision=",r," anchor=",section.anchor," sill_m=",section.sill_m," area_m2=",section.native_rating.area_m2," route_pending=true")
        if not n.get("edit_route_pending",{}).is_empty():
            _mouth_visuals(id)
        n.history_models.append(candidate)
        n.control_seed=next.get("hydraulic_anchor",n.control_seed)
        n.rest=n.control_seed
        n.render_head=NAN
        n.fault=""
        if _rebind_control(id,e):
            ledger.held_basins.erase(id)
            accepted=true
        else:
            _hold_group(id,"EDIT_CONTROL_REBIND_REQUIRED")
    return accepted

# Check the whole staged set before any profile is made visible. If one
# owner is rejected, its old envelope is stale: iteratively reject only
# other candidates whose envelopes actually intersect it.
func _publish_staged_edits(e: Dictionary) -> void:
    var staged: Dictionary=e.staged
    var invalid: Dictionary={}
    var updated:=true
    while updated:
        updated=false
        for id in staged:
            if invalid.has(id):
                continue
            var item: Dictionary=staged[id]
            var box:=EDIT_INDEX.profile_box(item.profile)
            for other in nodes.size():
                if other==id or ledger.retired_basins.has(other):
                    continue
                var paired: bool=staged.has(other) and not invalid.has(other)
                var p: Dictionary=staged[other].profile if paired else ledger.profiles[other]
                if not box.intersects(EDIT_INDEX.profile_box(p)):
                    continue
                var model: RefCounted=staged[other].model if paired else nodes[other].model
                if int(p.revision)!=int(e.revision) or item.model.water_overlaps(model):
                    invalid[id]=true
                    updated=true
                    break
    for id in staged:
        var item: Dictionary=staged[id]
        var accepted: bool=not invalid.has(id) and _publish_edit_candidate(id,item.model,item.profile,item.sections,e)
        if not accepted:
            _hold_group(id,"EDIT_PENDING_STAGED_OWNERSHIP")
        var record: Dictionary={"revision":e.revision,"basin":id,"accepted":accepted,"stock_before_ml":item.stock,"stock_after_ml":ledger.stocks[id],"receipt":item.receipt,"conserved":ledger.conserved()}
        edit_receipts.append(record)
        print("HYD_LAB AUTO_EDIT_STORAGE ","PASS" if accepted else "PENDING"," basin=",id+1," receipt=",record," scout_relaunches=0")
    staged.clear()

# One owner per frame. Native patch observes only edited samples and their
# bounded connectivity halo; the ledger commits after the replacement passes.
func edit_work() -> bool:
    if edit_event.is_empty():
        return true
    if geo.revision!=int(edit_event.revision):
        fault="EDIT_SEQUENCE_GAP"
        return false
    if not geo._generation_matches(generation):
        if Time.get_ticks_msec()-int(edit_event.started)>10000:
            fault="EDIT_STREAMING_EPOCH_REQUIRED"
        return false
    var e:=edit_event
    var r:=int(e.revision)
    # Retag geometry that is provably disjoint before advancing any
    # unrelated hydraulic tick. These are metadata-only operations.
    while not edit_tasks.is_empty() and not e.patches.has(edit_tasks[0]) and not e.blocked.has(edit_tasks[0]):
        var owner: int=edit_tasks.pop_front()
        var node:=nodes[owner]
        var prior: Dictionary=ledger.profiles[owner]
        var bounds: AABB=e.bounds
        if int(prior.revision)!=r-1:
            continue
        if node.model.network_rebase_disjoint(Vector3i(bounds.position.floor()),Vector3i(bounds.end.ceil()),r,generation):
            prior.revision=r
            if not _rebind_control(owner,e):
                _hold_group(owner,"EDIT_CONTROL_REBIND_REQUIRED")
        else:
            _hold_group(owner,"EDIT_DISJOINT_RECEIPT_REQUIRED")
    revision=r
    # Mark the untouched interface receipts current before independent ticks.
    for j in ledger.links.size():
        if ledger.edge_held(j):
            continue
        var link:=ledger.links[j]
        _retag_section(link.receipt,r)
        for field in ["section","shared_section","reciprocal_section"]:
            if link.receipt.has(field):
                _retag_section(link.receipt[field],r)
    if _try_wet_family_edit(e):
        return false
    if _try_wet_saddle_edit(e):
        return false
    if _try_cap_family_edit(e):
        return false
    if not e.get("rejoin_attempted",false):
        e.rejoin_attempted=true
        if _try_cap_rejoin(e):
            return false
    if not edit_tasks.is_empty():
        var id:=edit_tasks[0]
        var n:=nodes[id]
        var previous: Dictionary=ledger.profiles[id]
        var old_revision:=int(previous.revision)
        if old_revision!=r-1 or e.blocked.has(id):
            edit_tasks.pop_front()
            return false
        var bounds: AABB=e.bounds
        var lo:=Vector3i(bounds.position.floor())
        var hi:=Vector3i(bounds.end.ceil())
        if not e.has("candidate"):
            e.candidate=n.model.network_edit_copy(old_revision,generation)
            e.patch_event={"bounds":bounds,"revision":r,"command":e.command,"reconcile_cuts":not n.base,"reconcile_banks":not n.base,"reconcile_outlets":not n.base,"partition_children":_partition_enabled(id,e)}
        var candidate: RefCounted=e.candidate
        var receipt: Dictionary={"status":"INCONCLUSIVE","reason":"EDITABLE_CONTROL_UNAVAILABLE"}
        if is_instance_valid(candidate):
            receipt=STORAGE.patch_model(candidate,geo,previous,e.patch_event,generation,ledger.stocks[id])
            if receipt.status=="PENDING" and Time.get_ticks_msec()-int(e.started)<10000:
                return false
        var stock: int=ledger.stocks[id]
        var accepted:=false
        if receipt.status=="PARTITIONED":
            accepted=_publish_cap_partition(id,candidate,e,receipt)
        elif receipt.status=="PATCHED":
            var next: Dictionary=candidate.storage_profile(r,generation)
            var section_update: Dictionary={"ok":true,"sections":n.sections,"changed":[]}
            if not n.base and (e.mouth_hits.has(id) or receipt.get("reason") in ["LOCAL_CUT_EQUIVALENT_BOUNDARY","LOCAL_NEW_OUTLET_EQUIVALENT_BOUNDARY"]):
                section_update=_edited_sections(id,candidate,old_revision,r)
            if not section_update.ok:
                receipt.reason=section_update.reason
            if section_update.ok and STORAGE.valid(next) and not next.get("partitioned_water",false) and candidate.network_sync_water(r,generation):
                if not e.interfaces.is_empty() or e.patches.size()>1:
                    # Dirty owners are held and isolated. Their current mL
                    # cannot change while these per-owner patches are staged.
                    var ids:=ledger.members(id)
                    if ids.size()==1 and NETWORK.valid_curve(next) and stock+ledger._reserved(ids)<=int(next.capacity_ml):
                        e.staged[id]={"model":candidate,"profile":next,"sections":section_update,"receipt":receipt,"stock":stock}
                        e.erase("candidate")
                        e.erase("patch_event")
                        edit_tasks.pop_front()
                        return false
                elif _patch_disjoint(id,candidate,next):
                    accepted=_publish_edit_candidate(id,candidate,next,section_update,e)
        if not accepted:
            _hold_group(id,"EDIT_PENDING_"+str(receipt.get("reason","COMMIT")))
        var record: Dictionary={"revision":r,"basin":id,"accepted":accepted,"stock_before_ml":stock,"stock_after_ml":receipt.get("stock_total_ml",ledger.stocks[id]),"receipt":receipt,"conserved":ledger.conserved()}
        edit_receipts.append(record)
        print("HYD_LAB AUTO_EDIT_STORAGE ", "PASS" if accepted else "PENDING"," basin=",id+1," receipt=",record," scout_relaunches=0")
        e.erase("candidate")
        e.erase("patch_event")
        edit_tasks.pop_front()
        return false
    _publish_staged_edits(e)
    _finish_interface_edits(e)
    revision=r
    # Receipts for untouched links remain geometrically identical. Never
    # reauthor an edited edge, or alter its queued packet destination.
    for j in ledger.links.size():
        if ledger.edge_held(j):
            continue
        var link:=ledger.links[j]
        _retag_section(link.receipt,r)
        for field in ["section","shared_section","reciprocal_section"]:
            if link.receipt.has(field):
                _retag_section(link.receipt[field],r)
        if link.receipt.has("dynamic_merge"):
            _retag_section(link.receipt.dynamic_merge,r)
    _interface_checked.clear()
    edit_event={}
    print("HYD_LAB AUTO_EDIT_COMMIT PASS revision=",r," held_basins=",ledger.held_basins.keys()," held_edges=",ledger.held_edges.keys()," conserved=",ledger.conserved()," input_ml=",ledger.input_ml)
    return true

func current() -> bool:
    return is_instance_valid(geo) and geo.revision==revision and geo._generation_matches(generation)

# Replay-only dry preparation. A candidate preview, self/return link or
# unresolved reciprocal interface cannot authorize the automatic source.
# The real cascade PASS still requires actual >=1 L delivered on each edge.
func arm_replay_source() -> void:
    if replay_source_started or replay_source_pending:
        return
    replay_source_pending=true
    source_on=false
    print("HYD_LAB AUTO_REPLAY_SOURCE_ARMED tick=",ledger.tick," policy=WAIT_DISTINCT_FORWARD_CHAIN source_on=false")

func toggle_source() -> void:
    if replay_source_pending:
        print("HYD_LAB AUTO_SOURCE_COMMAND tick=",ledger.tick," enabled=false reason=REPLAY_WAIT_CHAIN")
        return
    source_on=not source_on
    print("HYD_LAB AUTO_SOURCE_COMMAND tick=",ledger.tick," enabled=",source_on," source_lps=",source_lps," stock_ml=",ledger.stocks[0] if not ledger.stocks.is_empty() else 0)

func _prepared_forward(e: Dictionary) -> bool:
    return not e.has("superseded_by") and not e.reciprocal and not e.internal and not e.get("reciprocal_pending",false) and not nodes[e.a].base and e.port<nodes[e.a].sections.size()

func try_replay_source() -> bool:
    if not replay_source_pending or not current() or not fault.is_empty() or not ledger.conserved():
        return false
    for i in ledger.links.size():
        var a:=ledger.links[i]
        if a.a!=0 or ledger.edge_held(i) or not _prepared_forward(a):
            continue
        for j in ledger.links.size():
            var b:=ledger.links[j]
            if b.a!=a.b or b.b==0 or b.b==b.a or ledger.edge_held(j) or not _prepared_forward(b):
                continue
            replay_source_pending=false
            replay_source_started=true
            source_on=true
            source_lps=1000.0
            speed=10
            print("HYD_LAB AUTO_REPLAY_SOURCE_STARTED PASS basins=",[1,int(a.b)+1,int(b.b)+1]," edges=",[i+1,j+1]," tick=",ledger.tick," source_lps=",source_lps," speed=",speed," stock_ml=",ledger.stocks[0]," input_ml=",ledger.input_ml)
            return true
    return false

func _disjoint(model: RefCounted,except: int=-1) -> bool:
    if not is_instance_valid(model):
        return false
    for i in nodes.size():
        if i!=except and not ledger.retired_basins.has(i) and model.water_overlaps(nodes[i].model):
            return false
    return true

func _mesh(color: Color) -> MeshInstance3D:
    var m:=MeshInstance3D.new()
    var mat:=StandardMaterial3D.new()
    mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    mat.cull_mode=BaseMaterial3D.CULL_DISABLED
    mat.albedo_color=color
    m.material_override=mat
    terrain.add_child(m)
    return m

func _label(at: Vector3,caption: String,color: Color) -> Label3D:
    var label:=Label3D.new()
    label.position=at
    label.text=caption
    label.modulate=color
    label.billboard=BaseMaterial3D.BILLBOARD_ENABLED
    label.font_size=36
    label.pixel_size=0.008
    label.no_depth_test=xray
    terrain.add_child(label)
    return label

func _mouth_visuals(id: int) -> void:
    var n:=nodes[id]
    for mark in n.marks:
        mark.queue_free()
    n.marks.clear()
    var accepted: bool=not n.base
    var sections: Array=n.sections if accepted else n.mouths
    var profiles:=0
    for j in sections.size():
        var section: Dictionary=sections[j] if accepted else n.survey.get(j,sections[j])
        var measured: bool=accepted or n.survey.has(j)
        if section.has("alias_of"):
            continue
        var at: Vector3=section.get("anchor",section.get("position",Vector3.INF))
        if not at.is_finite():
            continue
        var color:=Color(1.0,0.24,0.7) if measured else Color(1.0,0.58,0.09)
        var mark:=_mesh(color)
        mark.material_override.no_depth_test=xray
        var sphere:=SphereMesh.new()
        sphere.radius=0.15
        sphere.height=0.3
        mark.mesh=sphere
        mark.position=at+Vector3.UP*0.15
        n.marks.append(mark)
        var label:=_label(at+Vector3.UP*0.55,"B%d boca %d | %s"%[id+1,j+1,"nativa / rota pendente" if accepted and section.get("edit_route_pending",false) else "nativa" if accepted else "perfil local (pendente)" if measured else "candidata"],color)
        n.marks.append(label)
        # Draw the actual retained native cross-section, not a guessed rectangle.
        var faces: PackedFloat64Array=section.get("native_faces",PackedFloat64Array())
        if accepted and not faces.is_empty() and faces.size()%7==0:
            var normal: Vector2=section.normal
            var triangles:=PackedVector3Array()
            for k in range(0,faces.size(),7):
                for v in 3:
                    var u:=faces[k+2*v]
                    triangles.append(Vector3(at.x+normal.x*u,faces[k+2*v+1],at.z+normal.y*u))
            var arrays: Array=[]
            arrays.resize(Mesh.ARRAY_MAX)
            arrays[Mesh.ARRAY_VERTEX]=triangles
            var cut:=ArrayMesh.new()
            cut.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
            var panel:=_mesh(Color(1.0,0.24,0.7,0.55))
            panel.material_override.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
            panel.material_override.no_depth_test=xray
            panel.mesh=cut
            n.marks.append(panel)
        var points: PackedVector3Array=section.get("points",PackedVector3Array())
        if measured and points.size()>=3:
            profiles+=1
            var line:=ImmediateMesh.new()
            line.surface_begin(Mesh.PRIMITIVE_LINE_STRIP)
            for point in points:
                line.surface_add_vertex(point+Vector3.UP*0.035)
            line.surface_end()
            var outline:=_mesh(Color(1.0,0.24,0.82))
            outline.material_override.no_depth_test=xray
            outline.mesh=line
            n.marks.append(outline)
            # Pending profile is a measured vertical SDF section at the
            # survey cap, not liquid and not yet a native cut receipt.
            if not accepted:
                var triangles:=PackedVector3Array()
                var level:=float(section.level_m)
                for k in range(points.size()-1):
                    var a:=points[k]
                    var b:=points[k+1]
                    if a.y>=level and b.y>=level:
                        continue
                    if a.y>=level:
                        a=b.lerp(a,(level-b.y)/(a.y-b.y))
                    if b.y>=level:
                        b=a.lerp(b,(level-a.y)/(b.y-a.y))
                    var ta:=Vector3(a.x,level,a.z)
                    var tb:=Vector3(b.x,level,b.z)
                    triangles.append_array(PackedVector3Array([a,b,ta,b,tb,ta]))
                if not triangles.is_empty():
                    var arrays: Array=[]
                    arrays.resize(Mesh.ARRAY_MAX)
                    arrays[Mesh.ARRAY_VERTEX]=triangles
                    var cut:=ArrayMesh.new()
                    cut.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
                    var panel:=_mesh(Color(1.0,0.24,0.7,0.58))
                    panel.material_override.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
                    panel.material_override.no_depth_test=xray
                    panel.mesh=cut
                    n.marks.append(panel)
            var route: PackedVector3Array=PackedVector3Array()
            if accepted and j<n.routes.size():
                route=n.routes[j]
            elif not accepted and j<n.control._paths.size():
                route=n.control._paths[j]
            var launches:=_plans_for(Vector2i(id,j),section,route)
            if not launches.is_empty():
                var plan: Dictionary=launches[0]
                var ridge:=_mesh(Color(1.0,0.8,0.1))
                var ridge_mesh:=SphereMesh.new()
                ridge_mesh.radius=0.10
                ridge_mesh.height=0.20
                ridge.mesh=ridge_mesh
                ridge.position=plan.crest+Vector3.UP*0.12
                ridge.material_override.no_depth_test=xray
                n.marks.append(ridge)
                n.marks.append(_label(plan.crest+Vector3.UP*0.32,"Cume B%d/%d"%[id+1,j+1],Color(1.0,0.8,0.1)))
    print("HYD_LAB AUTO_MOUTH_VISUAL PASS basin=",id+1," measured=",accepted," profiles=",profiles," objects=",n.marks.size())

func _sync_local_visual(id: int) -> void:
    var n:=nodes[id]
    if not n.base:
        return
    var c: RefCounted=n.control
    var changed:=false
    for j in c._candidate.size():
        if n.survey.get(j,{})!=c._candidate[j]:
            n.survey[j]=c._candidate[j].duplicate(true)
            changed=true
            if j<c._paths.size() and not c._paths[j].is_empty():
                var launches:=_plans_for(Vector2i(id,j),c._candidate[j],c._paths[j])
                if launches.is_empty():
                    print("HYD_LAB AUTO_DOWNSTREAM_SEED_PENDING basin=",id+1," port=",j+1," reason=NO_OBSERVED_DESCENT_OUTSIDE_SOURCE")
                else:
                    var plan: Dictionary=launches[0]
                    print("HYD_LAB AUTO_DOWNSTREAM_SEED PASS basin=",id+1," port=",j+1," cut=",plan.cut," crest=",plan.crest," seed=",plan.seed_bed," attempts=",launches.size())
    if not c._route_section.is_empty() and n.survey.get(c._scan,{})!=c._route_section:
        n.survey[c._scan]=c._route_section.duplicate(true)
        changed=true
    if changed:
        _mouth_visuals(id)

func retain_preview(id: int,view: Node3D) -> bool:
    # Transfer ownership of the FINAL DOM view before the lab discards the
    # transient candidate. The preview has no water accounting authority.
    if id<0 or id>=nodes.size() or not is_instance_valid(view) or view.top_count<=0 or view.is_queued_for_deletion() or is_instance_valid(nodes[id].preview):
        return false
    nodes[id].preview=view
    view.set_search_visible(search_visible)
    view.set_xray(xray)
    print("HYD_LAB AUTO_BASIN_VISUAL PASS basin=",id+1," shell_vertices=",view.shell_count," top_vertices=",view.top_count," stock_ml=",ledger.stocks[id]," visible=",search_visible)
    return true

func set_search_visible(enabled: bool) -> void:
    search_visible=enabled
    for e in early.values()+retained_doms.values():
        var view: Node3D=e.get("preview")
        if is_instance_valid(view):
            view.set_search_visible(enabled)
    for n in nodes:
        if is_instance_valid(n.preview):
            n.preview.set_search_visible(enabled)

func set_xray(enabled: bool) -> void:
    xray=enabled
    for e in early.values()+retained_doms.values():
        var view: Node3D=e.get("preview")
        if is_instance_valid(view):
            view.set_xray(enabled)
        var label: Label3D=e.get("label")
        if is_instance_valid(label):
            label.no_depth_test=enabled
    for n in nodes:
        if is_instance_valid(n.preview):
            n.preview.set_xray(enabled)
        n.label.no_depth_test=enabled
        for mark in n.marks:
            if mark is Label3D:
                mark.no_depth_test=enabled
            else:
                mark.material_override.no_depth_test=enabled

# A route endpoint is not necessarily the seed used by native DOM. In
# particular, different free tetrahedra can yield different initial activation.
func _control_seed(model: RefCounted,rest: Vector3,dom_seed: Variant) -> Vector3:
    if dom_seed==null:
        return rest
    if typeof(dom_seed)!=TYPE_VECTOR3 or not Vector3(dom_seed).is_finite() or not model.water_contains(revision,generation,dom_seed):
        return Vector3.INF
    return dom_seed

# Attach an already allocated ledger account; the normal admission path
# and atomic cap-partition path share the exact same adapter construction.
func _attach_basin(id: int,model: RefCounted,mouths: Array[Dictionary],rest: Vector3,control_seed: Vector3,base: Dictionary,initial: int) -> void:
    var ctl:=VARIABLE.new()
    ctl.open(geo,base,mouths,control_seed,initial,model,3,true)
    nodes.append({"model":model,"base":true,"control":ctl,"sections":[],"routes":[],"mouths":mouths.duplicate(true),"surface":_mesh(STORAGE.CURRENT_COLOR),"render_head":NAN,"render_stock":-1,"render_state":"","ready_count":0,"wide_retry":false,"extension_failed":false,"fault":"","history_models":[model],"preview":null,"marks":[],"survey":{},"rest":rest,"control_seed":control_seed,"label":_label(rest+Vector3.UP*1.0,"Bacia %d | %s"%[id+1,"vazia" if initial==0 else "origem"],Color(0.4,0.85,1.0))})
    nodes[id].surface.visible=false
    _index_basin(id)
    _mouth_visuals(id)
    _queue_retired_owners(id)

func admit(model: RefCounted,mouths: Array[Dictionary],rest: Vector3,dom_seed: Variant=null) -> int:
    var why:="STALE" if not current() else "MODEL_OVERLAP_OR_MISSING" if not _disjoint(model) else "REST_OUTSIDE_RETAINED_POOL" if not model.water_contains(revision,generation,rest) else ""
    if not why.is_empty():
        print("HYD_LAB AUTO_RECEIVER_REJECT reason=",why," rest=",rest," native_seed=",dom_seed," basins=",nodes.size())
        return -1
    var control_seed:=_control_seed(model,rest,dom_seed)
    if not control_seed.is_finite():
        return -1
    var base: Dictionary=model.storage_profile(revision,generation)
    if not STORAGE.valid(base) or base.get("partitioned_water",false):
        return -1
    var initial:=roundi(float(base.capacity_ml)*0.85) if nodes.is_empty() else 0
    var id:=ledger.add_basin(base,initial)
    if id<0:
        return -1
    _attach_basin(id,model,mouths,rest,control_seed,base,initial)
    var ctl: RefCounted=nodes[id].control
    if dom_seed!=null:
        print("HYD_LAB AUTO_DOM_CONTROL_SEED PASS basin=",id+1," route_rest=",rest," native_seed=",control_seed," floor_ticks=",base.floor_ticks," ceiling_ticks=",base.ceiling_ticks," capacity_ml=",base.capacity_ml)
    print("HYD_LAB AUTO_INITIAL_CONTROL basin=",id+1," requested_ticks=",ctl._requested," wide_limit_ticks=",ctl.initial_wide_limit," status=",ctl.status)
    print("HYD_LAB AUTO_BASIN PASS id=",id+1," base_ml=",base.capacity_ml," initial_ml=",initial," mouths=",mouths.size()," conserved=",ledger.conserved())
    return id

func receiver_at(rest: Vector3) -> int:
    var found:=-1
    for i in nodes.size():
        if not ledger.basin_held(i) and nodes[i].model.water_contains(revision,generation,rest):
            if found>=0:
                return -2
            found=i
    return found

func _compatible(id: int,sections: Array[Dictionary]) -> bool:
    # A pending or linked canonical outlet must retain identity on extension.
    var n:=nodes[id]
    for key: Vector2i in ports:
        if key.x!=id:
            continue
        if key.y>=sections.size() or sections[key.y].has("alias_of"):
            return false
        var old: Dictionary=n.sections[key.y]
        var next: Dictionary=sections[key.y]
        if old.anchor!=next.anchor or old.forward!=next.forward or absf(float(old.control_m)-float(next.control_m))>0.0001:
            return false
        if ports[key].has("edge"):
            var edge: Dictionary=ledger.links[int(ports[key].edge)]
            if edge.reciprocal:
                var other_id:=int(edge.b if edge.a==id else edge.a)
                var other_port:=int(edge.receipt.receiver_port if edge.a==id else edge.port)
                if INTERFACE.shared(next,nodes[other_id].sections[other_port]).is_empty():
                    return false # retain the last common aperture
    return true

func _publish(id: int) -> bool:
    var n:=nodes[id]
    var c: RefCounted=n.control
    if not _disjoint(c.model,id) or not _compatible(id,c.sections) or not ledger.replace_profile(id,c.profile):
        n.fault="CONTROL_OVERLAP_OR_PORT_TOPOLOGY"
        n.extension_failed=true
        return false
    n.model=c.model
    n.history_models.append(c.model)
    n.base=false
    n.mouths=c._mouths.duplicate(true)
    n.sections=c.sections.duplicate(true)
    n.routes=c.routes.duplicate(true)
    n.ready_count=c.ready_count
    n.render_head=NAN
    n.fault=""
    for j in n.sections.size():
        if n.sections[j].has("alias_of"):
            continue
        var key:=Vector2i(id,j)
        if not ports.has(key):
            ports[key]={"state":"UNSEEN","queued_tick":ledger.tick}
            print("HYD_LAB AUTO_DISCOVERY_QUEUED basin=",id+1," port=",j+1," tick=",ledger.tick," stock_ml=",ledger.stocks[id]," source_on=",source_on)
    _index_basin(id)
    _queue_retired_owners(id)
    _mouth_visuals(id)
    print("HYD_LAB AUTO_CONTROL PASS basin=",id+1," cap_m=",STORAGE.cap_m(c.profile)," ports=",c.distinct_cuts()," stock_ml=",ledger.stocks[id]," tick=",ledger.tick)
    if n.has("growth_started_ms"):
        print("HYD_LAB AUTO_CONTROL_TIMING basin=",id+1," cap_m=",STORAGE.cap_m(c.profile)," elapsed_ms=",Time.get_ticks_msec()-int(n.growth_started_ms)," tick_from=",n.growth_started_tick," tick_to=",ledger.tick," dispatches=",n.get("growth_dispatches",0)," work_us=",n.get("growth_work_us",0))
        n.erase("growth_started_ms")
    _reciprocal_links()
    _reconcile_early(id)
    return true

# Use committed volume (stock + packets already reserved) and net
# prospective inflow, not only the visible water height. Demand is the
# pre-allocation rate: once reservation fills, admitted inflow alone
# would misleadingly report zero. Outgoing actual dose frees capacity.
func _update_growth_forecast(rates: PackedFloat64Array) -> void:
    _forecast_net_lps.resize(nodes.size())
    _forecast_net_lps.fill(0.0)
    for i in rates.size():
        var e:=ledger.links[i]
        if e.internal or e.has("superseded_by") or e.get("reciprocal_pending",false):
            continue
        var demand:=rates[i]
        var actual: float=e.q_lps
        # Observed supplemental crest-cache supply is real committed
        # inflow, including after a receiver splits into independent leaves.
        # Forecast the larger of demand and actual forward supply; this
        # only schedules observation, never changes the accepted rating.
        var inbound:=maxf(demand,actual) if not e.reciprocal and actual>0.0 else demand
        if inbound>0.0:
            _forecast_net_lps[e.b]+=inbound
        elif inbound<0.0:
            _forecast_net_lps[e.a]-=inbound
        if actual>0.0:
            _forecast_net_lps[e.a]-=actual
        elif actual<0.0:
            _forecast_net_lps[e.b]+=actual

# A reciprocal link shares geometry even while one reservoir is dry.
# Its smaller published cap must follow the opposite *actual* wet head,
# not wait for its own much larger storage curve to fill first. Only
# request bounded observation; neither the ledger nor the rating changes
# until the opposite native cut is reconciled and the profile published.
func _reciprocal_growth_need(i: int) -> Dictionary:
    if not current() or i<0 or i>=nodes.size() or nodes[i].base or ledger.members(i).size()!=1:
        return {}
    var cap:=STORAGE.cap_m(ledger.profiles[i])
    for j in ledger.links.size():
        var e: Dictionary=ledger.links[j]
        if not e.reciprocal or e.internal or e.has("superseded_by") or e.get("reciprocal_pending",false) or (e.a!=i and e.b!=i):
            continue
        var other:=int(e.b if e.a==i else e.a)
        var receiver_port:=int(e.receipt.get("receiver_port",-1))
        var shared: Dictionary=e.receipt.get("shared_section",{})
        if receiver_port<0 or e.port>=nodes[e.a].sections.size() or receiver_port>=nodes[e.b].sections.size() or shared.is_empty() or nodes[other].base:
            continue
        if shared.get("revision")!=revision or shared.get("generation")!=generation or ledger.stocks[other]<=0:
            continue
        var common:=float(shared.get("level_m",NAN))
        var source_head:=ledger.level(other)
        # Only the side limiting the proven common aperture is eligible.
        # A small lookahead of one regular height band avoids oscillation.
        if not is_finite(common) or cap>common+0.0001 or source_head<=float(e.sill) or source_head<common-0.0625:
            continue
        return {"edge":j+1,"other":other+1,"common_cap_m":common,"opposite_head_m":source_head}
    return {}

func _growth_need(i: int) -> Dictionary:
    if not current():
        return {}
    var ids:=ledger.members(i)
    var cap:=STORAGE.cap_m(ledger.profiles[i])
    if ids.size()>1:
        # Expand the limiting published leaf, not every member. The
        # shared native aperture still limits combined storage until both
        # sides have reconciled their next observed band.
        var common:=ledger._cap(ids)
        if cap>common+0.0001:
            return {}
        cap=common
    var head:=ledger.level(i)
    var net:=0.0
    for j in ids:
        if j<_forecast_net_lps.size():
            net+=_forecast_net_lps[j]
    if ids.has(0) and source_on:
        net+=source_lps
    var horizon:=GEOMETRY_LOOKAHEAD_REAL_S*float(speed)
    var interface_need:=_reciprocal_growth_need(i)
    if not interface_need.is_empty():
        return {"reason":"RECIPROCAL_APERTURE_LOOKAHEAD","head_m":head,"cap_m":cap,"stock_ml":ledger.stocks[i],"reserved_ml":ledger.incoming_ml(i),"room_ml":ledger.room(i),"net_lps":net,"horizon_sim_s":horizon,"interface":interface_need}
    var near: bool=ledger._sum(ids)>0 and head>=cap-0.015
    # Preserve the old physical-level fallback; forecast does not allow
    # unobserved capacity or manufacture mass. No expansion from a dry,
    # un-fed receiver or from a settled zero-net-flow condition.
    var room_ml:=ledger.room(i)
    var incoming:=ledger.incoming_ml(i) if ledger.streaming_forward else 0
    var effective_room:=maxi(0,room_ml-incoming)
    if not near and net<=0.0 and (incoming<=0 or effective_room>0):
        return {}
    if not near and float(effective_room)>maxf(0.0,net)*1000.0*horizon:
        return {}
    var reserved_ml:=incoming if ledger.streaming_forward else int(ledger.profiles[i].capacity_ml)-ledger.stocks[i]-room_ml
    return {"reason":"MERGED_LOOKAHEAD" if ids.size()>1 else "NEAR_CAP" if near else "COMMITTED_LOOKAHEAD","head_m":head,"cap_m":cap,"stock_ml":ledger._sum(ids),"reserved_ml":reserved_ml,"room_ml":room_ml,"net_lps":net,"horizon_sim_s":horizon}

# During an independent DOM observation, only already published controls
# can progress. The active route's source and any early/retained candidate
# stay frozen until admission; all native probes are private and stepped
# serially on the main thread. The caller owns the wall-time cadence.
func work(active_source: int=-1) -> int:
    if not current() or nodes.is_empty() or active_source>=nodes.size():
        return -1
    if edit_event.is_empty():
        if active_source<0:
            var repairing:=_route_repair_work()
            if repairing>=0:
                return repairing
        var resolving:=_retired_work()
        if resolving>=0:
            return resolving
        if active_source<0 and Time.get_ticks_usec()>=stranded_next_us:
            var started:=Time.get_ticks_usec()
            var stranded:=_stranded_work()
            if stranded>=0:
                stranded_next_us=Time.get_ticks_usec()+maxi(16000,(Time.get_ticks_usec()-started)*2)
                return stranded
    # One bounded geometry dispatch per frame. Source and receiver ticks do
    # not wait for unrelated mouth measurement.
    for k in nodes.size():
        var i:=(_cursor+k)%nodes.size()
        var n:=nodes[i]
        var c: RefCounted=n.control
        if ledger.basin_held(i) or not n.get("edit_route_pending",{}).is_empty() or n.extension_failed or n.get("partition_cap_locked",false) or (active_source>=0 and (i==active_source or n.base or early.has(i) or retained_doms.has(i))):
            continue
        c.stock_ml=ledger.stocks[i]
        if c.status in ["PORTS","ROUTE","GEOMETRY","OUTLET_SCAN"]:
            var started:=Time.get_ticks_usec()
            c.work()
            if n.has("growth_started_ms"):
                n.growth_dispatches=int(n.get("growth_dispatches",0))+1
                n.growth_work_us=int(n.get("growth_work_us",0))+Time.get_ticks_usec()-started
            _sync_local_visual(i)
            _cursor=(i+1)%nodes.size()
            if c.status=="READY" and c.ready_count!=n.ready_count:
                _publish(i)
            return i
        if c.status=="READY" and c.ready_count!=n.ready_count:
            _publish(i)
            _cursor=(i+1)%nodes.size()
            return i
        if c.status in ["BASE_ONLY","INCONCLUSIVE"]:
            # Start close to the crest. If that narrow observed band
            # cannot validate, try the original larger band once. No
            # assumed bank, dropped cut or extrapolated capacity.
            if n.base and not n.wide_retry and c.jobs.size()>0 and c._requested<c.initial_wide_limit and c.can_retry_wide():
                n.wide_retry=true
                c._request(c.initial_wide_limit)
                print("HYD_LAB AUTO_BANK_RETRY basin=",i+1," limit_ticks=",c.initial_wide_limit," policy=WIDE_FALLBACK")
                return i
            if n.fault!=c.reason:
                n.fault=c.reason
                print("HYD_LAB AUTO_CONTROL_PENDING basin=",i+1," reason=",n.fault," stock_ml=",ledger.stocks[i])
            continue
        if c.status=="READY":
            var need:=_growth_need(i)
            if not need.is_empty():
                if c.expand():
                    n.growth_started_ms=Time.get_ticks_msec()
                    n.growth_started_tick=ledger.tick
                    n.growth_dispatches=0
                    n.growth_work_us=0
                    print("HYD_LAB AUTO_CONTROL_PREFETCH basin=",i+1," tick=",ledger.tick," reason=",need.reason," head_m=",need.head_m," cap_m=",need.cap_m," stock_ml=",need.stock_ml," reserved_ml=",need.reserved_ml," room_ml=",need.room_ml," net_lps=",need.net_lps," horizon_sim_s=",need.horizon_sim_s," requested_ticks=",c._requested," interface=",need.get("interface",{}))
                _cursor=(i+1)%nodes.size()
                return i
    return -1

func _plans_for(key: Vector2i,section: Dictionary,path: PackedVector3Array) -> Array[Dictionary]:
    return OVERFLOW.plans_after_crest(section,path,nodes[key.x].model,revision,generation)

func is_early(key: Vector2i) -> bool:
    return early.has(key.x) and early[key.x].key==key and early[key.x].state=="SCOUT"

func plans(key: Vector2i) -> Array[Dictionary]:
    var n:=nodes[key.x]
    if ports.has(key):
        if ports[key].state=="EDIT_ROUTE_PENDING":
            return []
        return _plans_for(key,n.sections[key.y],n.routes[key.y])
    if is_early(key):
        return early[key.x].plans
    var c: RefCounted=n.control
    if key.y>=c._candidate.size() or key.y>=c._paths.size():
        return []
    return _plans_for(key,c._candidate[key.y],c._paths[key.y])

func candidate() -> Vector2i:
    # Canonical outlets first. Initial local-route witnesses may nominate
    # an early Scout even while native source partition is still pending.
    # Only one speculative route per basin, to avoid repeating aliases.
    var best:=Vector2i(-1,-1)
    var priority:=INF
    for key: Vector2i in ports:
        if ledger.basin_held(key.x) or ports[key].state!="UNSEEN":
            continue
        var sill:=float(nodes[key.x].sections[key.y].control_m)
        if not is_finite(sill):
            continue
        if best.x<0 or key.x<best.x or (key.x==best.x and (sill<priority or (sill==priority and key.y<best.y))):
            best=key
            priority=sill
    if best.x>=0:
        return best
    for i in nodes.size():
        var n:=nodes[i]
        if ledger.basin_held(i) or not n.base or early.has(i):
            continue
        var c: RefCounted=n.control
        if not c.status in ["PORTS","ROUTE","GEOMETRY","BASE_ONLY","INCONCLUSIVE"]:
            continue
        for j in mini(c._candidate.size(),c._paths.size()):
            var key:=Vector2i(i,j)
            if not plans(key).is_empty():
                return key
    return best

func started(key: Vector2i) -> void:
    var h:=ledger.level(key.x)
    var sill: float
    var queued:=ledger.tick
    var phase:="CANONICAL"
    if ports.has(key):
        ports[key].state="SCOUT"
        queued=int(ports[key].get("queued_tick",ledger.tick))
        sill=float(nodes[key.x].sections[key.y].control_m)
    else:
        var launch_plans:=plans(key)
        var c: RefCounted=nodes[key.x].control
        sill=float(c._candidate[key.y].control_m)
        early[key.x]={"key":key,"state":"SCOUT","plans":launch_plans,"section":c._candidate[key.y].duplicate(true),"survey_path":c._paths[key.y].duplicate(),"revision":revision,"generation":generation}
        phase="LOCAL_WITNESS"
        print("HYD_LAB AUTO_EARLY_QUEUED basin=",key.x+1," mouth=",key.y+1," tick=",ledger.tick," control_state=",c.status," no_transfer=true")
    if h<sill:
        prelaunches+=1
    print("HYD_LAB AUTO_SCOUT_TRIGGER basin=",key.x+1," port=",key.y+1," head_m=",h," sill_m=",sill," before_spill=",h<sill," tick=",ledger.tick," policy=EAGER"," phase=",phase," stock_ml=",ledger.stocks[key.x]," source_on=",source_on," queued_tick=",queued)

func reject(key: Vector2i,reason: String) -> void:
    if is_early(key):
        early[key.x].state="BLOCKED"
        early[key.x].reason=reason
    elif ports.has(key):
        ports[key].state="BLOCKED"
        ports[key].reason=reason
    print("HYD_LAB AUTO_ROUTE_PENDING port=",key," reason=",reason," conserved=",ledger.conserved())

func record_early(key: Vector2i,plan: Dictionary,path: PackedVector3Array,rest: Vector3,model: RefCounted=null,mouths: Array[Dictionary]=[],view: Node3D=null,dom_seed: Variant=null) -> bool:
    if not current() or not is_early(key) or not OVERFLOW.departure(plan,path,rest,nodes[key.x].model,revision,generation).ok:
        return false
    var target:=receiver_at(rest)
    if target==-2 or target==key.x:
        return false
    if target<0:
        if not _disjoint(model) or not model.water_contains(revision,generation,rest) or not STORAGE.valid(model.storage_profile(revision,generation)) or not is_instance_valid(view) or view.top_count<=0:
            return false
        if plan.get("scout_method","GRAVITY")=="GEOMETRIC" and (dom_seed==null or not _control_seed(model,rest,dom_seed).is_finite()):
            return false
        if dom_seed!=null and not _control_seed(model,rest,dom_seed).is_finite():
            return false
    var e: Dictionary=early[key.x]
    e.state="OBSERVED"
    e.plan=plan.duplicate(true)
    e.path=path.duplicate()
    e.rest=rest
    e.dom_seed=dom_seed
    e.model=model
    e.mouths=mouths.duplicate(true)
    e.preview=view
    if is_instance_valid(view):
        view.set_search_visible(search_visible)
        view.set_xray(xray)
        e.label=_label(rest+Vector3.UP*0.8,"Receptor candidato B%d | sem transferencia"%[key.x+1],Color(0.4,0.85,1.0))
    print("HYD_LAB AUTO_EARLY_RECEIVER PASS basin=",key.x+1," mouth=",key.y+1," existing=",target>=0," preview=",is_instance_valid(view)," provisional_ml=0 existing_stock_ml=",ledger.stocks[target] if target>=0 else 0," no_transfer=true")
    return true

func _drop_early(id: int,why: String) -> void:
    if not early.has(id):
        return
    var e: Dictionary=early[id]
    for visual in [e.get("preview"),e.get("label")]:
        if is_instance_valid(visual) and not visual.is_queued_for_deletion():
            visual.queue_free()
    early.erase(id)
    print("HYD_LAB AUTO_EARLY_RETIRED basin=",id+1," reason=",why)

func _same_plan(a: Dictionary,b: Dictionary) -> bool:
    return Vector3(a.start).is_equal_approx(b.start) and Vector3(a.direction).is_equal_approx(b.direction) and Vector3(a.forward).is_equal_approx(b.forward) and is_equal_approx(float(a.min_advance),float(b.min_advance)) and is_equal_approx(float(a.speed),float(b.speed)) and a.get("crest")==b.get("crest") and a.get("prefix")==b.get("prefix")

# A remesured bank can change the chosen launch ray without invalidating
# the complete earlier observed path. Reuse ONLY a geometric Scout on the
# same locked plane, with positive current native face support and the
# original local path/seed still valid outside the published source.
func _early_reuse_rejected(id: int,port: int,why: String) -> Dictionary:
    print("HYD_LAB AUTO_EARLY_NATIVE_REUSE_REJECT basin=",id+1," port=",port+1," reason=",why)
    return {}

func _revalidate_geometric_plan(id: int,port: int,e: Dictionary) -> Dictionary:
    if e.plan.get("scout_method","GRAVITY")!="GEOMETRIC":
        return _early_reuse_rejected(id,port,"NOT_GEOMETRIC")
    var old: Dictionary=e.get("section",{})
    var path: PackedVector3Array=e.get("survey_path",PackedVector3Array())
    var next: Dictionary=nodes[id].sections[port]
    if old.is_empty() or path.size()<3 or not PARTITION.compatible(next,old):
        return _early_reuse_rejected(id,port,"INCOMPATIBLE_SECTION_OR_TRACE")
    var faces: PackedFloat64Array=next.get("native_faces",PackedFloat64Array())
    if faces.is_empty() or faces.size()%7!=0 or not next.has("left") or not next.has("right") or not next.has("step_m"):
        return _early_reuse_rejected(id,port,"NO_NATIVE_FACES")
    var crossings:=PARTITION.crossings(next,path)
    if crossings.size()!=1:
        return _early_reuse_rejected(id,port,"NONUNIQUE_CROSSING")
    var witness: Dictionary=crossings[0]
    if not RATING.supports(faces,witness.u,witness.bed,float(next.level_m)):
        return _early_reuse_rejected(id,port,"NATIVE_FACE_UNSUPPORTED")
    var source: RefCounted=nodes[id].model
    # First preserve the exact earlier plan when resurvey only changed
    # the selected ray. No new trace/prefix is needed in this case.
    if old.anchor==next.anchor and old.forward==next.forward:
        var section:=next.duplicate(true)
        section.route_outlet_index=old.route_outlet_index
        for plan in OVERFLOW.plans_after_crest(section,path,source,revision,generation):
            if _same_plan(plan,e.plan) and OVERFLOW.departure(plan,e.path,e.rest,source,revision,generation).ok:
                return e.plan
    # Canonical representative moved: rebase the LOCAL prefix at the
    # actual crossing of the original observed route and the final native
    # plane. The geometric Scout trace and its DOM receipt stay intact.
    # Do not join different rays by a guessed connector or replay gravity.
    var plan: Dictionary=e.plan.duplicate(true)
    var seed: Vector3=plan.get("seed_bed",Vector3.INF)
    var start: Vector3=plan.get("start",Vector3.INF)
    if not seed.is_finite() or not start.is_equal_approx(seed+Vector3.UP*OVERFLOW.LIFT):
        return _early_reuse_rejected(id,port,"INVALID_ORIGINAL_SEED")
    var seed_index:=path.find(seed)
    var k:=int(witness.segment)
    if seed_index<=k or k<0 or k+1>=path.size():
        return _early_reuse_rejected(id,port,"CUT_AFTER_SEED")
    var a: Vector3=next.anchor
    var f: Vector2=next.forward
    var p:=Vector2(path[k].x-a.x,path[k].z-a.z).dot(f)
    var q:=Vector2(path[k+1].x-a.x,path[k+1].z-a.z).dot(f)
    if p>0.00001 or q<=0.00001 or q-p<=0.00001:
        return _early_reuse_rejected(id,port,"CUT_WRONG_DIRECTION")
    var cut:=path[k].lerp(path[k+1],clampf(-p/(q-p),0.0,1.0))
    if cut.y>float(next.level_m) or cut.y>float(next.control_m)+0.0001:
        return _early_reuse_rejected(id,port,"CUT_ABOVE_CONTROL")
    var prefix:=PackedVector3Array([cut])
    var crest:=cut
    var forward:=Vector3(f.x,0,f.y).normalized()
    for i in range(k+1,seed_index+1):
        var v:=path[i]
        if not v.is_finite() or OVERFLOW.horizontal(v-cut).dot(forward)<-0.00001 or v.y>float(next.control_m)+0.0001:
            return _early_reuse_rejected(id,port,"PREFIX_OUTSIDE_CONTROL")
        if v.y>=crest.y-0.00001:
            crest=v
        if not v.is_equal_approx(prefix[-1]):
            prefix.append(v)
    var advance:=OVERFLOW.horizontal(seed-crest).dot(forward)
    if prefix.size()<2 or crest.y-seed.y<0.025 or advance<0.125 or Vector3(plan.direction).dot(forward)<0.5 or source.water_covers(revision,generation,seed):
        return _early_reuse_rejected(id,port,"DEPARTURE_SEED_INVALID")
    for v: Vector3 in e.path:
        if source.water_covers(revision,generation,v):
            return _early_reuse_rejected(id,port,"TRACE_RETURNS_TO_SOURCE")
    plan.merge({"cut":cut,"prefix":prefix,"crest":crest,"forward":forward,"min_advance":minf(0.5,advance),"rebound_cut":true},true)
    if not OVERFLOW.departure(plan,e.path,e.rest,source,revision,generation).ok:
        return _early_reuse_rejected(id,port,"DEPARTURE_REJECTED")
    return plan


func _reconcile_early(id: int) -> void:
    if not early.has(id):
        return
    var e: Dictionary=early[id]
    if e.state!="OBSERVED" or e.revision!=revision or e.generation!=generation:
        _drop_early(id,"NO_CURRENT_EARLY_RECEIVER")
        return
    # The accepted representative may change during cut retries. Reuse
    # only a Scout actually launched from the final canonical plan, with
    # departure rechecked against the newly published source footprint.
    var match_key:=Vector2i(-1,-1)
    var match_plan: Dictionary={}
    for j in nodes[id].sections.size():
        var key:=Vector2i(id,j)
        if not ports.has(key) or ports[key].state!="UNSEEN":
            continue
        var accepted: Dictionary={}
        for plan in plans(key):
            if _same_plan(plan,e.plan) and OVERFLOW.departure(plan,e.path,e.rest,nodes[id].model,revision,generation).ok:
                accepted=e.plan
                break
        if accepted.is_empty():
            accepted=_revalidate_geometric_plan(id,j,e)
            if not accepted.is_empty():
                print("HYD_LAB AUTO_EARLY_NATIVE_REUSE PASS basin=",id+1," port=",j+1," same_cut=",not accepted.get("rebound_cut",false)," native_witness=true original_trace=true")
        if not accepted.is_empty():
            if match_key.x>=0 and match_key!=key:
                _drop_early(id,"AMBIGUOUS_CANONICAL_ROUTE")
                return
            match_key=key
            match_plan=accepted
    if match_key.x<0:
        if e.plan.get("scout_method","GRAVITY")=="GEOMETRIC" and is_instance_valid(e.get("model")) and is_instance_valid(e.get("preview")) and _disjoint(e.model):
            if not retained_doms.has(id):
                retained_doms[id]=e
                early.erase(id)
                print("HYD_LAB AUTO_DOM_RETAINED basin=",id+1," reason=CANONICAL_ROUTE_CHANGED no_transfer=true")
                return
        _drop_early(id,"CANONICAL_ROUTE_CHANGED")
        return
    var target:=receiver_at(e.rest)
    var reused:=target>=0
    if target==id or target==-2:
        _drop_early(id,"SELF_OR_AMBIGUOUS")
        return
    if target<0:
        var view: Node3D=e.get("preview")
        if not is_instance_valid(view) or view.top_count<=0 or view.is_queued_for_deletion():
            _drop_early(id,"PREVIEW_UNAVAILABLE")
            return
        target=admit(e.model,e.mouths,e.rest,e.get("dom_seed"))
        if target<0:
            _drop_early(id,"RECEIVER_OVERLAP_OR_PROFILE")
            return
        if not retain_preview(target,view):
            fault="EARLY_PREVIEW_COMMIT"
            _drop_early(id,fault)
            return
        e.preview=null
    ports[match_key].state="SCOUT"
    if not connect_receiver(match_key,target,e.path,reused,match_plan):
        reject(match_key,"EARLY_LINK_COMMIT")
        fault="EARLY_LINK_COMMIT"
        _drop_early(id,fault)
        return
    print("HYD_LAB AUTO_EARLY_PROMOTED PASS basin=",id+1," port=",match_key.y+1," receiver=",target+1," conserved=",ledger.conserved())
    _drop_early(id,"PROMOTED")

# A new accepted launch may prove its way to a retained dry DOM directly
# or through a fresh rim survey's measured sublevel descent. Old route
# authority is never restored. Check the current native seed, cap, epoch,
# ownership and departure before admitting the original geometry.
func reuse_retained_dom(key: Vector2i,plan: Dictionary,trace: PackedVector3Array,rest: Vector3,survey: Dictionary={},seed: Vector3=Vector3.INF) -> bool:
    if not current() or not retained_doms.has(key.x) or not ports.has(key) or ports[key].state!="SCOUT" or plan.get("scout_method")!="GEOMETRIC":
        return false
    var e: Dictionary=retained_doms[key.x]
    if e.revision!=revision or e.generation!=generation or not _disjoint(e.model) or not is_instance_valid(e.preview) or e.preview.is_queued_for_deletion():
        return false
    var joined:=trace
    var endpoint:=rest
    if not e.model.water_contains(revision,generation,rest):
        var profile: Dictionary=e.model.storage_profile(revision,generation)
        if not STORAGE.valid(profile) or survey.get("ceiling_ticks")!=profile.ceiling_ticks or not seed.is_finite() or not e.model.water_contains(revision,generation,seed):
            return false
        # Independent new rim must reproduce a known nomination of the
        # same retained component; a similar volume alone is insufficient.
        var crest: Vector3=survey.get("crest",Vector3.INF)
        var same_rim:=false
        for mouth: Dictionary in e.mouths:
            if crest.is_finite() and Vector3(mouth.get("position",Vector3.INF)).distance_to(crest)<=0.125:
                same_rim=true
                break
        if not same_rim:
            return false
        joined=OVERFLOW.geometric_dom_tail(trace,rest,survey,seed,e.model,nodes[key.x].model,revision,generation)
        if joined.is_empty():
            return false
        endpoint=joined[-1]
    if receiver_at(endpoint)!=-1 or not OVERFLOW.departure(plan,joined,endpoint,nodes[key.x].model,revision,generation).ok:
        return false
    # Use the original DOM seed, not the new scout stop.
    var target:=admit(e.model,e.mouths,endpoint,e.dom_seed)
    if target<0:
        return false
    if not retain_preview(target,e.preview) or not connect_receiver(key,target,joined,false,plan):
        fault="RETAINED_DOM_COMMIT"
        return false
    if is_instance_valid(e.get("label")):
        e.label.queue_free()
    retained_doms.erase(key.x)
    print("HYD_LAB AUTO_DOM_REUSE PASS basin=",key.x+1," receiver=",target+1," survey_tail=",endpoint!=rest," native_rebuild=false points=",joined.size()," conserved=",ledger.conserved())
    return true

func retry_pending() -> void:
    stranded_attempted.clear()
    for i in ledger.links.size():
        if ledger.links[i].get("route_retired",false):
            retired_jobs[i]={}
    for key in route_repairs:
        route_repairs[key].erase("job")
        if route_repairs[key].state=="BLOCKED":
            route_repairs[key].state="LOCAL"
            route_repairs[key].erase("alternate_tried")
    for key: Vector2i in ports:
        if ports[key].state=="BLOCKED":
            ports[key].state="UNSEEN"
            ports[key].queued_tick=ledger.tick
    for i in nodes.size():
        if ledger.retired_basins.has(i):
            continue
        if early.has(i) and early[i].state=="BLOCKED":
            _drop_early(i,"MANUAL_RETRY")
        var c: RefCounted=nodes[i].control
        if nodes[i].base and c.status=="BASE_ONLY":
            c.retry_base()

func connect_receiver(key: Vector2i,b: int,trace: PackedVector3Array,reused: bool,plan: Dictionary={}) -> bool:
    var path:=OVERFLOW.transport_path(plan,trace)
    if not ports.has(key) or ports[key].state!="SCOUT" or key.x==b or b<0 or b>=nodes.size() or ledger.retired_basins.has(b) or path.size()<2:
        return false
    var s: Dictionary=nodes[key.x].sections[key.y]
    var length:=0.0
    var cumulative:=PackedFloat64Array([0.0])
    for i in range(1,path.size()):
        length+=path[i-1].distance_to(path[i])
        cumulative.append(length)
    if length<=0.0:
        return false
    # Provisional advective delay at 1m/s. Scout frame/CPU speed is not
    # hydraulic speed; no pressure propagation inferred from this delay.
    var delay:=maxi(1,ceili(length/NETWORK.DT))
    var receipt: Dictionary={"section":s.duplicate(true),"route":path.duplicate(),"revision":revision,"generation":generation,"scout_method":plan.get("scout_method","GRAVITY")}
    if plan.has("prefix"):
        receipt.local_prefix_samples=plan.prefix.size()
        receipt.launch_cut=plan.cut
        receipt.launch_crest=plan.crest
        receipt.launch_bed=plan.seed_bed
        receipt.scout_start=plan.start
    var old_edge:=int(ports[key].get("repair_edge",-1))
    var edge: int
    if old_edge>=0:
        # The ordinary Scout + native DOM acceptance path supplies the
        # new receiver proof. Do not mutate any previous packet.
        receipt.edit_route_repair="TARGETED_DISCOVERY"
        receipt.section.erase("edit_route_pending")
        edge=ledger.repair_forward_link(old_edge,b,float(s.control_m),delay,receipt,true)
    else:
        receipt.section.erase("edit_route_pending")
        edge=ledger.add_link(key.x,b,key.y,float(s.control_m),delay,false,receipt)
    if edge<0:
        return false
    if edge==_route_lengths.size():
        _route_lengths.append(cumulative)
    else:
        _route_lengths[edge]=cumulative
    if old_edge>=0 and old_edge!=edge:
        # Keep the retired route spatially indexed: later edits must
        # invalidate the old suffix/arrival proofs too.
        retired_jobs[old_edge]={}
    edit_index.put(Vector3i(EDIT_INDEX.LINK,edge,0),EDIT_INDEX.route_boxes(path,2.0))
    ports[key]={"state":"LINKED","edge":edge}
    if old_edge>=0 or nodes[key.x].get("edit_route_pending",{}).has(key.y):
        _finish_route_port(key)
        print("HYD_LAB AUTO_EDIT_ROUTE_DISCOVERY PASS edge=",edge+1," old_edge=",old_edge+1," receiver=",b+1," quarantined_ml=",ledger.quarantined_route_ml()," conserved=",ledger.conserved())
    if reused:
        returned_receivers+=1
    print("HYD_LAB AUTO_LINK PASS edge=",edge+1," from=",key.x+1," to=",b+1," port=",key.y+1," existing=",reused," delay_ticks=",delay," scout_method=",receipt.scout_method)
    print("HYD_LAB AUTO_RECEIVER_WAITING basin=",b+1," stock_ml=",ledger.stocks[b]," edge=",edge+1," delay_s=",delay*NETWORK.DT)
    _reciprocal_links()
    return true

func _reciprocal_links() -> void:
    # A pair may have been independently connected while the two native
    # profiles were at different heights. Reconcile again on publication;
    # do not require the returning port to still be UNSEEN.
    for i in ledger.links.size():
        var e: Dictionary=ledger.links[i]
        if ledger.edge_held(i) or e.has("superseded_by") or e.get("wet_saddle",false):
            continue
        var a: Dictionary=nodes[e.a].sections[e.port]
        var b:=nodes[e.b]
        if e.reciprocal:
            var port:=int(e.receipt.get("receiver_port",-1))
            if port<0 or port>=b.sections.size():
                continue # historical synthetic link
            var signature: Array=[nodes[e.a].ready_count,b.ready_count]
            var key:=Vector2i(i,port)
            if _interface_checked.get(key,[])!=signature:
                var joint:=INTERFACE.shared(a,b.sections[port])
                # Cache both accepted and rejected current signatures;
                # a failed intersection must not be repeated every tick.
                _interface_checked[key]=signature
                if not joint.is_empty():
                    var previous:=float(e.receipt.get("shared_section",{}).get("level_m",NAN))
                    e.receipt.shared_section=joint
                    e.receipt.reciprocal_section=b.sections[port].duplicate(true)
                    if not is_finite(previous) or absf(float(joint.level_m)-previous)>0.0001:
                        print("HYD_LAB AUTO_RECIPROCAL_REFRESH PASS edge=",i+1," old_cap_m=",previous," common_cap_m=",joint.level_m," cap_a=",a.level_m," cap_b=",b.sections[port].level_m," common_area_m2=",joint.native_rating.area_m2," conserved=",ledger.conserved())
                else:
                    print("HYD_LAB AUTO_RECIPROCAL_REFRESH_PENDING edge=",i+1," cap_a=",a.level_m," cap_b=",b.sections[port].level_m," reason=COMMON_NATIVE_APERTURE_UNPROVEN")
            continue
        for j in b.sections.size():
            var key:=Vector2i(e.b,j)
            if not ports.has(key):
                continue
            var target: Dictionary=ports[key]
            var reverse:=-1
            if target.state=="LINKED":
                reverse=int(target.edge)
                var back: Dictionary=ledger.links[reverse]
                if reverse==i or back.a!=e.b or back.b!=e.a or back.reciprocal or back.has("superseded_by"):
                    continue
            elif target.state not in ["UNSEEN","RECIPROCAL_PENDING"]:
                continue
            var checked:=Vector2i(i,j)
            var signature: Array=[nodes[e.a].ready_count,b.ready_count,reverse]
            if _interface_checked.get(checked,[])==signature:
                continue
            _interface_checked[checked]=signature
            var joint:=INTERFACE.shared(a,b.sections[j])
            if joint.is_empty():
                if reverse>=0:
                    print("HYD_LAB AUTO_RECIPROCAL_PENDING from=",e.a+1," to=",e.b+1," cap_a=",a.level_m," cap_b=",b.sections[j].level_m," reason=COMMON_NATIVE_APERTURE_UNPROVEN")
                continue
            if not ledger.reconcile_links(i,reverse,joint,j,b.sections[j]):
                continue
            ports[key]={"state":"LINKED","edge":i}
            print("HYD_LAB AUTO_RECIPROCAL PASS edge=",i+1," receiver_port=",j+1," previous_reverse_edge=",reverse+1," common_cap_m=",joint.level_m," common_area_m2=",joint.native_rating.area_m2," conserved=",ledger.conserved())
            break

func _refresh_flow_cache() -> void:
    var old: Dictionary=ledger.cache_edges.duplicate()
    ledger.cache_edges.clear()
    if not ledger.streaming_forward:
        return
    for i in nodes.size():
        var n:=nodes[i]
        var c: RefCounted=n.control
        if ledger.basin_held(i) or n.base or n.extension_failed or c.cache_receipt.is_empty() or c.reason!="CREST_FLOW_CACHE_OBSERVED":
            continue
        var proof: Dictionary=c.cache_receipt
        var j:=int(proof.port)
        if proof.revision!=revision or proof.generation!=generation or not proof.inventory_complete or absf(STORAGE.cap_m(ledger.profiles[i])-float(proof.cap_m))>0.0001 or j>=n.sections.size() or j<0 or n.sections[j].anchor!=proof.anchor or n.sections[j].forward!=proof.forward:
            continue
        var key:=Vector2i(i,j)
        if not ports.has(key) or ports[key].state!="LINKED":
            continue
        # Do not shortcut a pending new mouth, unknown route or reciprocal
        # topology. The selected outgoing edge retains its existing delay.
        var pending:=false
        for other: Vector2i in ports:
            if other.x==i and ports[other].state!="LINKED":
                pending=true
                break
        for e in ledger.links:
            if (e.a==i or e.b==i) and (e.reciprocal or e.get("reciprocal_pending",false)):
                pending=true
                break
        if not pending:
            ledger.arm_cache(i,int(ports[key].edge))
    for id in ledger.cache_edges:
        if old.get(id,-1)!=ledger.cache_edges[id]:
            print("HYD_LAB AUTO_CREST_CACHE_ARMED basin=",int(id)+1," edge=",int(ledger.cache_edges[id])+1," tick=",ledger.tick," proof=",nodes[id].control.cache_receipt," provisional=true")
    for id in old:
        if not ledger.cache_edges.has(id):
            print("HYD_LAB AUTO_CREST_CACHE_DISARMED basin=",int(id)+1," tick=",ledger.tick," retained_ml=",ledger.flow_cache[id])

# Only current published terminal geometry with every known outlet
# accounted for may opt into dynamic common-pool approximation.
func _refresh_dynamic_candidates() -> void:
    for j in ledger.links.size():
        var e:=ledger.links[j]
        if ledger.edge_held(j) or not e.reciprocal or e.has("superseded_by"):
            continue
        var a:=int(e.a)
        var b:=int(e.b)
        var shared: Dictionary=e.receipt.get("shared_section",{})
        var receiver:=int(e.receipt.get("receiver_port",-1))
        var ok: bool=not nodes[a].base and not nodes[b].base and receiver>=0 and shared.get("revision",-1)==revision and shared.get("generation",-1)==generation and shared.has("native_rating")
        if ok:
            for id in [a,b]:
                var expected:=int(e.port) if id==a else receiver
                if expected<0 or expected>=nodes[id].sections.size():
                    ok=false
                    break
                for k in nodes[id].sections.size():
                    if nodes[id].sections[k].has("alias_of"):
                        continue
                    var key:=Vector2i(id,k)
                    if k!=expected or not ports.has(key) or ports[key].state!="LINKED" or ports[key].get("edge",-1)!=j:
                        ok=false
                        break
        e.dynamic_terminal_observed=ok

func step() -> bool:
    if not current() or not fault.is_empty():
        return false
    _refresh_dynamic_candidates()
    var rates:=PackedFloat64Array()
    # Same pre-step heads and rating used by hydraulic allocation. Sampling
    # at 10 simulated seconds is independent of frame rate and F8 speed.
    var sample_now: bool=(ledger.tick+1)%FLOW_SAMPLE_TICKS==0
    var samples: Array[Dictionary]=[]
    for edge in ledger.links.size():
        var e:=ledger.links[edge]
        var recovery_only: bool=e.get("recovery_only",false)
        var s: Dictionary={} if recovery_only else e.receipt.get("shared_section",e.receipt.section) if e.get("wet_saddle",false) else nodes[e.a].sections[e.port]
        var a:=ledger.level(e.a)
        var b:=ledger.level(e.b)
        var q:=0.0
        var free: Dictionary={"status":"RECOVERY_ONLY","free_lps":0.0,"area_m2":0.0} if recovery_only else {}
        if not ledger.edge_held(edge) and not e.internal and e.reciprocal:
            q=INTERFACE.local_rate(e.receipt.get("shared_section",s),a,b)
        elif not ledger.edge_held(edge) and not e.internal and not e.has("superseded_by") and not e.get("reciprocal_pending",false) and b<float(e.sill):
            free=VARIABLE.port_rate(s,a)
            q=float(free.get("free_lps",0.0))
        rates.append(q)
        if sample_now:
            if free.is_empty() and not recovery_only:
                free=VARIABLE.port_rate(s,a)
            var dest: int=e.a if q<0.0 else e.b
            samples.append({"a":e.a,"b":e.b,"head_m":a,"receiver_head_m":b,"sill_m":e.sill,"cap_m":s.get("level_m",e.sill),"free_lps":free.get("free_lps",-1.0),"rating_status":free.get("status","INCONCLUSIVE"),"area_m2":free.get("area_m2",-1.0),"common_cap_m":e.receipt.get("shared_section",{}).get("level_m",NAN),"requested_lps":q,"sent_before_ml":e.sent_ml,"source_stock_ml":ledger.stocks[e.a],"receiver_stock_ml":ledger.stocks[e.b],"receiver_room_ml":ledger.room(dest),"reciprocal":e.reciprocal,"internal":e.internal,"reciprocal_pending":e.get("reciprocal_pending",false)})
    _refresh_flow_cache()
    if not ledger.step(0,source_lps if source_on else 0.0,rates):
        fault="LEDGER"
        return false
    _wake_retired_owners()
    _update_growth_forecast(rates)
    if sample_now:
        last_flow_samples.clear()
        for i in samples.size():
            var receipt:=samples[i]
            var e:=ledger.links[i]
            # Derive the actual dose from the integer ledger; q_lps may
            # have been reset by a topology transition in this same tick.
            receipt["tick"]=ledger.tick
            receipt["edge"]=i+1
            receipt["sent_lps"]=float(int(e.sent_ml)-int(receipt.sent_before_ml))*signf(float(receipt.requested_lps))/(NETWORK.DT*1000.0)
            receipt["sent_total_ml"]=e.sent_ml
            receipt["delivered_total_ml"]=e.delivered_ml
            receipt["flow_limit"]=e.get("flow_limit","UNKNOWN")
            receipt["conserved"]=ledger.conserved()
            last_flow_samples.append(receipt)
            print("HYD_LAB AUTO_LINK_FLOW tick=",receipt.tick," edge=",receipt.edge," from=",int(receipt.a)+1," to=",int(receipt.b)+1," head_m=",receipt.head_m," receiver_head_m=",receipt.receiver_head_m," sill_m=",receipt.sill_m," cap_m=",receipt.cap_m," free_lps=",receipt.free_lps," area_m2=",receipt.area_m2," requested_lps=",receipt.requested_lps," common_cap_m=",receipt.common_cap_m," sent_lps=",receipt.sent_lps," sent_total_ml=",receipt.sent_total_ml," delivered_total_ml=",receipt.delivered_total_ml," source_stock_ml=",receipt.source_stock_ml," receiver_stock_ml=",receipt.receiver_stock_ml," receiver_room_ml=",receipt.receiver_room_ml," reciprocal=",receipt.reciprocal," internal=",receipt.internal," reciprocal_pending=",receipt.reciprocal_pending," rating_status=",receipt.rating_status," flow_limit=",receipt.flow_limit," waiting_ml=",e.get("waiting_ml",0)," receiver_cache_ml=",ledger.flow_cache[e.b]," cache_sent_total_ml=",e.get("cache_sent_ml",0)," conserved=",receipt.conserved)
    for i in ledger.links.size():
        var e:=ledger.links[i]
        if int(e.delivered_ml)>0 and not _first_deliveries.has(i):
            _first_deliveries[i]=true
            if e.get("wet_saddle",false):
                var reverse:bool=rates[i]<0.0
                var dest:int=e.a if reverse else e.b
                print("HYD_LAB AUTO_WET_SADDLE_FIRST_SPILL PASS edge=",i+1," from=",(e.b if reverse else e.a)+1," to=",dest+1," delivered_ml=",e.delivered_ml," receiver_stock_ml=",ledger.stocks[dest]," tick=",ledger.tick)
            else:
                print("HYD_LAB AUTO_FIRST_DELIVERY PASS edge=",i+1," from=",e.a+1," to=",e.b+1," delivered_ml=",e.delivered_ml," receiver_stock_ml=",ledger.stocks[e.b]," tick=",ledger.tick)
    if not _cascade_reported:
        var chain:=ledger.cascade_chain()
        if not chain.is_empty():
            _cascade_reported=true
            print("HYD_LAB AUTO_CASCADE_CHAIN PASS basins=",chain.basins," edges=",chain.edges," delivered_ml=",chain.delivered_ml," tick=",ledger.tick," conserved=",ledger.conserved())
    if not _extended_cascade_reported and ledger.links.size()>=3:
        var chain:=ledger.extended_cascade_chain()
        if not chain.is_empty():
            _extended_cascade_reported=true
            print("HYD_LAB AUTO_EXTENDED_CASCADE PASS basins=",chain.basins," edges=",chain.edges," delivered_ml=",chain.delivered_ml," tick=",ledger.tick," conserved=",ledger.conserved())
    for i in range(_history_seen,ledger.history.size()):
        var event: Dictionary=ledger.history[i]
        print("HYD_LAB AUTO_",event.kind," PASS event=",event.id," members=",event.members," edge=",event.edge+1," head_m=",event.head_m," stock_ml=",event.stock_ml," conserved=",ledger.conserved()," dynamic=",event.interface.has("dynamic_merge")," dynamic_proof=",event.interface.get("dynamic_merge",{})," release_reason=",event.interface.get("dynamic_release_reason",""))
    _history_seen=ledger.history.size()
    _reciprocal_links()
    return true

func status_line() -> String:
    var dry:=0
    var queued:=0
    var scouting:=0
    var first_due: int=-1
    for id in ledger.stocks.size():
        if not ledger.retired_basins.has(id) and ledger.stocks[id]==0:
            dry+=1
    for key: Vector2i in ports:
        if ports[key].state=="UNSEEN":
            queued+=1
        elif ports[key].state=="SCOUT":
            scouting+=1
    var provisional:=0
    for e in early.values()+retained_doms.values():
        if e.state=="SCOUT":
            scouting+=1
        elif e.state=="OBSERVED":
            provisional+=1
    for packet in ledger.packets:
        if ledger.packet_receivable(packet) and (first_due<0 or int(packet.due)<first_due):
            first_due=int(packet.due)
    var eta:="sem pacotes" if first_due<0 else "proxima chegada em %.1f s sim."%[maxi(0,first_due-ledger.tick)*NETWORK.DT]
    if ledger.quarantined_route_ml()>0:
        eta+=" | %.3f L retidos em rota antiga"%[ledger.quarantined_route_ml()/1000.0]
    if _cascade_reported:
        eta+=" | cascata observada"
    if replay_source_pending:
        eta+=" | fonte automatica aguarda links A-B-C"
    return "%d bacias (%d vazias) | %d receptores candidatos | %d bocas na fila, %d Scout | %s"%[nodes.size()-ledger.retired_basins.size(),dry,provisional,queued,scouting,eta]

func _inflight_spans() -> Dictionary:
    # Each packet occupies one tick of visual travel. Keep gaps; don't paint
    # a complete downstream stream at the instant of first emission.
    var spans: Dictionary={}
    for packet in ledger.packets:
        var i:=int(packet.edge)
        if not ledger.packet_receivable(packet):
            continue
        var delay:=maxi(1,int(ledger.links[i].delay))
        var width:=1.0/float(delay)
        var start:=clampf(ledger.packet_fraction(packet,ledger.tick) if packet.has("travel_start") else 1.0-float(int(packet.due)-ledger.tick)/float(delay),0.0,1.0-width)
        if not spans.has(i):
            spans[i]=[]
        spans[i].append(Vector2(start,minf(1.0,start+width)))
    for i in spans:
        spans[i].sort_custom(func(a: Vector2,b: Vector2)->bool: return a.x<b.x)
        var merged: Array[Vector2]=[]
        for span: Vector2 in spans[i]:
            if not merged.is_empty() and span.x<=merged[-1].y+0.000001:
                merged[-1].y=maxf(merged[-1].y,span.y)
            else:
                merged.append(span)
        spans[i]=merged
    return spans

func draw() -> bool:
    if not current():
        fault="SURFACE_EPOCH"
        return false
    for i in nodes.size():
        var n:=nodes[i]
        if ledger.basin_held(i):
            continue
        var h:=ledger.level(i)
        var stock: int=ledger.stocks[i]
        if n.render_head==h and n.render_stock==stock:
            continue
        var vertices:=PackedVector3Array()
        var state:="DRY"
        if stock>0:
            var section: Dictionary=n.model.storage_section(revision,generation,h) if n.base else n.model.water_section(revision,generation,h)
            var expected: String="OBSERVED_STORAGE_SECTION" if n.base else "OBSERVED_WATER_SECTION"
            if section.get("status")!=expected or not section.has("vertices") or not section.vertices is PackedVector3Array:
                fault="SURFACE_RECEIPT_"+str(i+1)+"_"+str(section.get("status","MISSING"))
                print("HYD_LAB AUTO_SURFACE_REJECT basin=",i+1," reason=",fault," stock_ml=",stock," head_m=",h," tick=",ledger.tick)
                return false
            vertices=section.vertices
            state="SUBRESOLUTION" if vertices.is_empty() else "WET"
        # A valid section can have no triangles at tiny positive volume.
        # The curve/ledger is the stock authority, not the render mesh.
        # Do not create fake water, clamp volume or freeze other basins.
        if state=="SUBRESOLUTION":
            n.surface.visible=false
            if n.render_state!=state:
                print("HYD_LAB AUTO_SURFACE_SUBRESOLUTION basin=",i+1," stock_ml=",stock," head_m=",h," tick=",ledger.tick," conserved=",ledger.conserved())
        elif not STORAGE.commit_surface(n.surface,vertices,stock):
            fault="SURFACE_MESH_"+str(i+1)
            print("HYD_LAB AUTO_SURFACE_REJECT basin=",i+1," reason=",fault," stock_ml=",stock," head_m=",h," tick=",ledger.tick)
            return false
        elif state=="WET" and n.render_state=="SUBRESOLUTION":
            print("HYD_LAB AUTO_SURFACE_RESOLVED PASS basin=",i+1," stock_ml=",stock," vertices=",vertices.size()," tick=",ledger.tick," conserved=",ledger.conserved())
        n.render_state=state
        n.render_head=h
        n.render_stock=stock
        n.label.text="Bacia %d | %s"%[i+1,"vazia, pronta" if stock==0 else "%.3f L%s"%[stock," (superficie sub-resolucao)" if state=="SUBRESOLUTION" else ""]]
        n.label.position=Vector3(n.rest.x,maxf(n.rest.y,h)+0.8,n.rest.z)
    # The blue segments are an indication of actual in-flight ledger
    # packets along the observed route, not a second water account.
    while _streams.size()<ledger.links.size():
        _streams.append(_mesh(Color(0.04,0.34,0.91)))
    var active:=_inflight_spans()
    for i in ledger.links.size():
        var e:=ledger.links[i]
        var node:=_streams[i]
        var show_flow: bool=not e.internal and not e.reciprocal and active.has(i) and (e.get("route_retired",false) or (not ledger.edge_held(i) and not e.has("superseded_by")))
        if show_flow:
            var path: PackedVector3Array=e.receipt.route
            var lengths:=_route_lengths[i]
            var total:=lengths[-1]
            var spans: Array=active[i]
            var mesh:=ImmediateMesh.new()
            mesh.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
            var width:=clampf(sqrt(absf(float(e.q_lps))/100.0)*0.12,0.025,0.3)
            var stride:=maxi(1,ceili(float(path.size())/1000.0))
            var drawn:=false
            var cursor:=0
            for k in range(0,path.size()-1,stride):
                var next:=mini(k+stride,path.size()-1)
                var lo:=lengths[k]/total
                var hi:=lengths[next]/total
                if hi<=lo:
                    continue
                while cursor<spans.size() and spans[cursor].y<=lo:
                    cursor+=1
                if cursor>=spans.size():
                    break
                var j:=cursor
                while j<spans.size() and spans[j].x<hi:
                    var span: Vector2=spans[j]
                    var a:=path[k].lerp(path[next],(maxf(lo,span.x)-lo)/(hi-lo))+Vector3.UP*0.03
                    var b:=path[k].lerp(path[next],(minf(hi,span.y)-lo)/(hi-lo))+Vector3.UP*0.03
                    var dir:=Vector3(b.x-a.x,0,b.z-a.z)
                    if dir.length_squared()>=0.0000001:
                        var side:=dir.normalized().cross(Vector3.UP)*width
                        drawn=true
                        for v in [a-side,b-side,a+side,a+side,b-side,b+side]:
                            mesh.surface_add_vertex(v)
                    j+=1
            if drawn:
                mesh.surface_end()
                node.mesh=mesh
            else:
                show_flow=false
        node.visible=show_flow
    return true

func close() -> void:
    for id in early.keys():
        _drop_early(id,"SESSION_CLOSE")
    for e in retained_doms.values():
        for visual in [e.get("preview"),e.get("label")]:
            if is_instance_valid(visual) and not visual.is_queued_for_deletion():
                visual.queue_free()
    retained_doms.clear()
    for n in nodes:
        for visual in [n.surface,n.preview,n.label]+n.marks:
            if is_instance_valid(visual) and not visual.is_queued_for_deletion():
                visual.queue_free()
    for n in _streams:
        if is_instance_valid(n):
            n.queue_free()

