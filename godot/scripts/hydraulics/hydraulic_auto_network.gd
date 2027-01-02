extends RefCounted
# Single integer-mL ledger; physical leaf IDs and links are never destroyed
# by equalization. A group is the connected component of wet internal cuts.
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const CURVE=preload("res://scripts/hydraulics/hydraulic_backwater_control.gd")
const INTERFACE=preload("res://scripts/hydraulics/hydraulic_auto_interface.gd")
const DT:=0.1
const HEAD_EPS:=0.002
# Coarse common-pool approximation only at a witnessed submerged aperture.
# Each leaf may move by at most a quarter of its actual local height band.
# This does not change HEAD_EPS or the independent exchange rating.
const DYNAMIC_BAND_FRACTION:=0.25
const DYNAMIC_REVIEW_TICKS:=10
const LIMIT:=9000000000000000
const CASCADE_MIN_DELIVERED_ML:=1000
var profiles: Array[Dictionary]=[]
var stocks:=PackedInt64Array()
var links: Array[Dictionary]=[]
var packets: Array[Dictionary]=[]
var history: Array[Dictionary]=[]
var input_ml:=0
var blocked_ml:=0
var delivered_ml:=0
var tick:=0
var _dose_rem:=0.0
# Experimental forward transport: the receiving storage curve does not
# throttle an already observed downhill route. Arrived but unaccommodated
# water waits in a single integer per link; it is not lake volume.
var streaming_forward:=false
var flow_cache:=PackedInt64Array()
# Only the adapter may arm an edge after a positive crest witness.
var cache_edges: Dictionary={}
# Revision barriers are geometry ownership, not a loss or a global pause.
var held_basins: Dictionary={}
var held_edges: Dictionary={}
# Rejoin retires the old physical leaf without reusing its numerical ID.
# The alias is lineage, never an additional capacity or water account.
var retired_basins: Dictionary={}
func canonical_basin(i: int)->int:
    while retired_basins.has(i):
        i=int(retired_basins[i])
    return i

func basin_held(i: int) -> bool:
    return held_basins.has(i) or retired_basins.has(i)

func edge_held(i: int) -> bool:
    var e:=links[i]
    return e.get("route_retired",false) or held_edges.has(i) or basin_held(e.a) or basin_held(e.b)


# Capture the edit tick BEFORE more hydraulic ticks run. A held route
# does not advance its old cohorts while discovery is pending.
func note_route_dirty(edge: int,bounds: AABB) -> void:
    var e:=links[edge]
    if not e.has("route_dirty"):
        e.route_dirty=[]
        e.route_hold_tick=tick
    if not e.route_dirty.has(bounds):
        e.route_dirty.append(bounds)
    if e.get("route_retired",false):
        e.retired_arrival_open=false
        for p in packets:
            if p.edge==edge and p.get("retired_suffix",false):
                p.anchor_fraction=packet_fraction(p,tick)
                p.retired_suffix=false
    held_edges[edge]=true

func packet_fraction(p: Dictionary,at_tick: int) -> float:
    var duration:=maxi(1,int(p.get("travel_ticks",1)))
    var start:=float(p.get("start_fraction",0.0))
    var elapsed:=clampf(float(at_tick-int(p.get("travel_start",at_tick)))/float(duration),0.0,1.0)
    return lerpf(start,1.0,elapsed)

func packet_receivable(p: Dictionary) -> bool:
    var e:=links[p.edge]
    if e.get("route_retired",false):
        return p.get("retired_suffix",false) and e.get("retired_arrival_open",false) and not basin_held(p.b)
    return not edge_held(p.edge) and not basin_held(p.b)

func waiting_receivable(edge: int) -> bool:
    var e:=links[edge]
    if e.get("route_retired",false):
        return e.get("retired_arrival_open",false) and not basin_held(e.b)
    return not edge_held(edge)

# A released suffix retains its old receiver; rerouted volume is moved
# between existing accounts once, not debited from the emitter again.
func recover_retired_packet(p: Dictionary,replacement: int,fraction: float,anchor: Vector3,mode: String) -> bool:
    var old:=int(p.edge)
    if old<0 or old>=links.size() or not links[old].get("route_retired",false) or not packets.has(p) or p.get("retired_suffix",false) or not anchor.is_finite() or not is_finite(fraction) or fraction<0.0 or fraction>1.0:
        return false
    var e:=links[old]
    var target:=old
    if mode=="NEW_ROUTE":
        if replacement<0 or replacement>=links.size() or e.get("superseded_by",-1)!=replacement or edge_held(replacement) or links[replacement].reciprocal:
            return false
        target=replacement
    elif mode!="OLD_SUFFIX" or not e.get("retired_arrival_open",false):
        return false
    var t:=links[target]
    var duration:=maxi(1,ceili(float(t.delay)*(1.0-fraction)))
    var lineage: Array=p.get("route_lineage",[])
    lineage.append({"edge":old,"anchor":anchor,"tick":tick,"mode":mode,"old_due":p.due})
    p.route_lineage=lineage
    p.merge({"edge":target,"b":t.b,"due":tick+duration,"travel_start":tick,"travel_ticks":duration,"start_fraction":fraction,"retired_suffix":target==old,"recovered_from_edge":old,"recovery_anchor":anchor},true)
    p.erase("anchor_fraction")
    if target!=old:
        e.rerouted_out_ml=int(e.get("rerouted_out_ml",0))+int(p.ml)
        t.rerouted_in_ml=int(t.get("rerouted_in_ml",0))+int(p.ml)
    return conserved()

# Only still-frozen cohorts at the exact observed anchor are eligible.
# An arrival queue is at its previous endpoint, not at the original donor.
func stranded_ml(edge: int,anchor: Vector3) -> int:
    if edge<0 or edge>=links.size() or not anchor.is_finite():
        return 0
    var e:=links[edge]
    if not e.get("route_retired",false):
        return 0
    var total:=0
    for p in packets:
        if p.edge==edge and not p.get("retired_suffix",false) and p.has("anchor_fraction") and p.get("recovery_anchor",Vector3.INF)==anchor:
            total+=int(p.ml)
    var old_path: PackedVector3Array=e.receipt.get("route",PackedVector3Array())
    if not old_path.is_empty() and old_path[-1]==anchor and not e.get("retired_arrival_open",false):
        total+=int(e.waiting_ml)
    return total

# Recovery-only account has no mouth, source rate, or new source debit.
# Use the same modeled travel clock as forward links, with conserved
# lineage, waiting room and re-edit semantics of a retired account.
func recover_stranded_route(edge: int,b: int,anchor: Vector3,proof: Dictionary) -> int:
    if b<0 or b>=profiles.size() or basin_held(b) or not conserved() or stranded_ml(edge,anchor)<=0:
        return -1
    var e:=links[edge]
    var path: PackedVector3Array=proof.get("path",PackedVector3Array())
    if proof.get("status")!="OBSERVED" or not proof.get("exact_trace",false) or proof.get("revision",-1)!=profiles[b].revision or proof.get("generation",-1)!=profiles[b].generation or proof.get("cells",0)<=0 or path.size()<2 or path[0]!=anchor or path[0].y-path[-1].y<0.004:
        return -1
    var length:=0.0
    for i in range(1,path.size()):
        if not path[i].is_finite() or path[i].y>path[i-1].y:
            return -1
        length+=path[i-1].distance_to(path[i])
    if not is_finite(length) or length<=0.0:
        return -1
    var id:=links.size()
    var delay:=maxi(1,ceili(length/DT))
    var receipt: Dictionary={"route":path.duplicate(),"revision":proof.revision,"generation":proof.generation,"scout_method":"STRANDED_AFFINE","anchor":anchor,"route_cells":proof.cells,"recovery_only":true}
    links.append({"a":e.a,"b":b,"port":-1,"sill":anchor.y,"delay":delay,"reciprocal":false,"internal":false,"q_lps":0.0,"sent_ml":0,"delivered_ml":0,"remainder":0.0,"waiting_ml":0,"cache_sent_ml":0,"receipt":receipt,"route_retired":true,"recovery_only":true,"retired_arrival_open":true,"route_dirty":[],"route_hold_tick":tick,"recovery_parent":edge,"rerouted_in_ml":0})
    var moved:=0
    for p in packets:
        if p.edge!=edge or p.get("retired_suffix",false) or not p.has("anchor_fraction") or p.get("recovery_anchor",Vector3.INF)!=anchor:
            continue
        var lineage: Array=p.get("route_lineage",[])
        lineage.append({"edge":edge,"anchor":anchor,"tick":tick,"mode":"STRANDED_ROUTE","old_due":p.due})
        p.route_lineage=lineage
        p.merge({"edge":id,"b":b,"due":tick+delay,"travel_start":tick,"travel_ticks":delay,"start_fraction":0.0,"retired_suffix":true,"recovered_from_edge":edge,"recovery_anchor":anchor},true)
        p.erase("anchor_fraction")
        moved+=int(p.ml)
    var old_path: PackedVector3Array=e.receipt.get("route",PackedVector3Array())
    if not old_path.is_empty() and old_path[-1]==anchor and not e.get("retired_arrival_open",false) and e.waiting_ml>0:
        var ml:=int(e.waiting_ml)
        e.waiting_ml=0
        packets.append({"edge":id,"b":b,"ml":ml,"due":tick+delay,"travel_start":tick,"travel_ticks":delay,"start_fraction":0.0,"retired_suffix":true,"recovered_from_edge":edge,"recovery_anchor":anchor,"route_lineage":[{"edge":edge,"anchor":anchor,"tick":tick,"mode":"STRANDED_WAITING_ROUTE","old_due":tick}]})
        moved+=ml
    e.rerouted_out_ml=int(e.get("rerouted_out_ml",0))+moved
    links[id].rerouted_in_ml=moved
    return id

# A newly observed DOM may own the actual stranded anchor. Do not accept
# proximity or the new route's destination as a substitute for ownership.
func settle_retired_packet(p: Dictionary,b: int,anchor: Vector3) -> bool:
    var edge:=int(p.edge)
    if edge<0 or edge>=links.size() or not links[edge].get("route_retired",false) or not packets.has(p) or b<0 or b>=profiles.size() or basin_held(b) or not anchor.is_finite() or room(b)<int(p.ml):
        return false
    var ids:=members(b)
    var before:=stocks.duplicate()
    if not _distribute(ids,_sum(ids)+int(p.ml)):
        stocks=before
        return false
    var e:=links[edge]
    e.settled_ml=int(e.get("settled_ml",0))+int(p.ml)
    e.settlements=e.get("settlements",[])
    e.settlements.append({"receiver":b,"anchor":anchor,"ml":p.ml,"tick":tick,"revision":profiles[b].revision})
    delivered_ml+=int(p.ml)
    packets.erase(p)
    return conserved()

func settle_retired_waiting(edge: int,b: int,anchor: Vector3) -> bool:
    if edge<0 or edge>=links.size() or b<0 or b>=profiles.size() or basin_held(b) or not anchor.is_finite():
        return false
    var e:=links[edge]
    if not e.get("route_retired",false) or b==e.b or e.waiting_ml<=0:
        return false
    var take:=mini(int(e.waiting_ml),room(b))
    if take<=0:
        return false
    var ids:=members(b)
    var before:=stocks.duplicate()
    if not _distribute(ids,_sum(ids)+take):
        stocks=before
        return false
    e.waiting_ml-=take
    e.settled_ml=int(e.get("settled_ml",0))+take
    e.settlements=e.get("settlements",[])
    e.settlements.append({"receiver":b,"anchor":anchor,"ml":take,"tick":tick,"revision":profiles[b].revision,"arrived_waiting":true})
    delivered_ml+=take
    return conserved()

func waiting_total_ml() -> int:
    var total:=0
    for e in links:
        total+=int(e.get("waiting_ml",0))
    return total

func cache_total_ml() -> int:
    var total:=0
    for v in flow_cache:
        total+=v
    return total

func incoming_ml(i: int) -> int:
    var ids:=members(i)
    var total:=0
    for p in packets:
        if ids.has(int(p.b)) and (not links[p.edge].get("route_retired",false) or packet_receivable(p)):
            total+=int(p.ml)
    for j in links.size():
        var e:=links[j]
        if ids.has(int(e.b)) and (not e.get("route_retired",false) or waiting_receivable(j)):
            total+=int(e.get("waiting_ml",0))
    return total

func arm_cache(i: int,edge: int) -> bool:
    if not streaming_forward or i<0 or i>=profiles.size() or edge<0 or edge>=links.size() or links[edge].a!=i or links[edge].has("superseded_by") or links[edge].reciprocal or links[edge].internal or links[edge].get("reciprocal_pending",false) or members(i).size()!=1:
        return false
    cache_edges[i]=edge
    return true

func _cache_edge_open(i: int,rates: PackedFloat64Array) -> bool:
    if basin_held(i) or not streaming_forward or not cache_edges.has(i) or members(i).size()!=1:
        return false
    var j:=int(cache_edges[i])
    if j<0 or j>=links.size():
        return false
    var e:=links[j]
    return not edge_held(j) and e.a==i and not e.has("superseded_by") and not e.internal and not e.reciprocal and not e.get("reciprocal_pending",false) and rates[j]>0.0 and level(e.b)<float(e.sill) and level(i)>float(e.sill)

func _credit_delivery(edge: int,ml: int) -> void:
    delivered_ml+=ml
    links[edge].delivered_ml+=ml

# Move due forward packets into per-link arrival queues. Admit only real
# volume into the lake; use the separate through-flow account exclusively
# at a witnessed crest, where a current downhill link remains open.
func _receive_forward(rates: PackedFloat64Array) -> PackedInt64Array:
    var fresh:=PackedInt64Array()
    fresh.resize(profiles.size())
    for i in range(packets.size()-1,-1,-1):
        var p:=packets[i]
        if p.due>tick or not packet_receivable(p):
            continue
        if links[p.edge].reciprocal and not p.get("legacy_forward",false):
            var ids:=members(p.b)
            if _sum(ids)+int(p.ml)>_vol(ids,_cap(ids)):
                continue
            _distribute(ids,_sum(ids)+int(p.ml))
            _credit_delivery(p.edge,int(p.ml))
            packets.remove_at(i)
            continue
        links[p.edge].waiting_ml+=int(p.ml)
        fresh[p.b]+=int(p.ml)
        packets.remove_at(i)
    # Reabsorb retained through-flow when a new curve/ordinary outflow
    # creates real storage room; never lose it on a policy change.
    for i in flow_cache.size():
        if flow_cache[i]<=0 or basin_held(i):
            continue
        var take:=mini(flow_cache[i],room(i))
        if take>0:
            var ids:=members(i)
            _distribute(ids,_sum(ids)+take)
            flow_cache[i]-=take
    for j in links.size():
        var e:=links[j]
        var amount:=int(e.waiting_ml)
        if amount<=0 or not waiting_receivable(j):
            continue
        var b:=int(e.b)
        var take:=mini(amount,room(b))
        if take>0:
            var ids:=members(b)
            _distribute(ids,_sum(ids)+take)
            e.waiting_ml-=take
            _credit_delivery(j,take)
        if e.waiting_ml>0 and _cache_edge_open(b,rates) and stocks[b]==int(profiles[b].capacity_ml):
            var excess:=int(e.waiting_ml)
            flow_cache[b]+=excess
            e.waiting_ml=0
            _credit_delivery(j,excess)
    return fresh


static func valid_curve(p: Dictionary) -> bool:
    var c: PackedInt64Array=p.get("capacity_samples_ml",PackedInt64Array())
    if not STORAGE.valid_cap(p) or c.size()<2 or c[0]!=0 or c[-1]<=0 or c[-1]>LIMIT or int(p.get("ceiling_ticks",0))-int(p.get("floor_ticks",0))+1!=c.size() or c[-1]!=int(p.get("capacity_ml",-1)):
        return false
    for i in range(1,c.size()):
        if c[i]<c[i-1]:
            return false
    return true

func add_basin(p: Dictionary,initial: int=0) -> int:
    if not valid_curve(p) or initial<0 or initial>int(p.capacity_ml) or (not profiles.is_empty() and initial!=0):
        return -1
    profiles.append(p.duplicate(true))
    stocks.append(initial)
    flow_cache.append(0)
    input_ml+=initial
    return profiles.size()-1

# Active forward routes may inherit a uniquely observed native
# child at either endpoint. Legacy/reciprocal/cache dependencies require
# a different ownership transaction.
func leaf_partition_allowed(id: int,allow_incoming: bool=false,allow_outgoing: bool=false) -> bool:
    if id<0 or id>=profiles.size() or not basin_held(id) or members(id).size()!=1 or flow_cache[id]!=0 or cache_edges.has(id) or not conserved():
        return false
    for edge in links:
        if edge.a!=id and edge.b!=id:
            continue
        if (edge.a==id and not allow_outgoing) or (edge.b==id and not allow_incoming) or edge.reciprocal or edge.internal or edge.get("route_retired",false) or edge.has("superseded_by") or edge.has("reverse_edge") or edge.get("reciprocal_pending",false) or edge.port<0:
            return false
    for p in packets:
        var j:=int(p.get("edge",-1))
        if j<0 or j>=links.size():
            return false
        if p.b==id or links[j].b==id or links[j].a==id:
            if p.b!=links[j].b or p.get("legacy_forward",false) or p.get("retired_suffix",false) or p.has("anchor_fraction") or int(p.ml)<=0:
                return false
    return true

func partition_leaf(id: int,children: Array[Dictionary],amounts: PackedInt64Array,r: int,incoming: Dictionary={},outgoing: Dictionary={},wet: Dictionary={}) -> PackedInt32Array:
    if not leaf_partition_allowed(id,not incoming.is_empty(),not outgoing.is_empty()) or children.size()<2 or children.size()>8 or children.size()!=amounts.size():
        return PackedInt32Array()
    var prior: Dictionary=profiles[id]
    if int(prior.revision)+1!=r:
        return PackedInt32Array()
    var total:=0
    for i in children.size():
        var p: Dictionary=children[i]
        if not valid_curve(p) or p.get("revision")!=r or p.get("generation")!=prior.generation or p.get("partitioned_water",false) or amounts[i]<0 or amounts[i]>int(p.capacity_ml) or total>LIMIT-amounts[i]:
            return PackedInt32Array()
        total+=amounts[i]
    if total!=stocks[id]:
        return PackedInt32Array()
    # Every internal aperture is independently witnessed; install the
    # entire connected graph together with the exact leaf accounts.
    var saddles:Array[Dictionary]=[]
    if not wet.is_empty():
        var specifications:Array=wet.get("links",[{"a_index":0,"b_index":1,"a":wet.get("a"),"b":wet.get("b"),"sill_m":wet.get("sill_m"),"cut_a":0,"cut_b":0}])
        var adjacency:Dictionary={}
        var seen_cuts:Dictionary={}
        for spec in specifications:
            var a:=int(spec.get("a_index",-1))
            var b:=int(spec.get("b_index",-1))
            var ca:=int(spec.get("cut_a",-1))
            var cb:=int(spec.get("cut_b",-1))
            if a<0 or b<0 or a>=children.size() or b>=children.size() or a==b or ca<0 or cb<0 or seen_cuts.has(Vector2i(a,ca)) or seen_cuts.has(Vector2i(b,cb)) or not children[a].get("partitioned_control",false) or not children[b].get("partitioned_control",false):
                return PackedInt32Array()
            seen_cuts[Vector2i(a,ca)]=true
            seen_cuts[Vector2i(b,cb)]=true
            var sill:=float(spec.get("sill_m",NAN))
            var joint:=INTERFACE.shared(spec.get("a",{}),spec.get("b",{}))
            if joint.is_empty() or not is_finite(sill) or absf(sill-float(joint.control_m))>0.0001 or joint.revision!=r or joint.generation!=prior.generation:
                return PackedInt32Array()
            if float(joint.level_m)!=STORAGE.cap_m(children[a]) or float(joint.level_m)!=STORAGE.cap_m(children[b]) or absf(float(joint.native_rating.floor_m)-sill)>0.0001 or minf(CURVE.level_at(children[a],amounts[a]),CURVE.level_at(children[b],amounts[b]))>=sill:
                return PackedInt32Array()
            if not adjacency.has(a):
                adjacency[a]=[]
            if not adjacency.has(b):
                adjacency[b]=[]
            adjacency[a].append(b)
            adjacency[b].append(a)
            saddles.append({"spec":spec,"shared":joint})
        var reached:Dictionary={0:true}
        var queue:Array=[0]
        while not queue.is_empty():
            for j in adjacency.get(queue.pop_front(),[]):
                if not reached.has(j):
                    reached[j]=true
                    queue.append(j)
        if reached.size()!=children.size():
            return PackedInt32Array()
    # Verify a complete map before modifying a single stock, edge or
    # packet. Recheck receipt identity, exact endpoint and revision.
    var reserved:=PackedInt64Array()
    reserved.resize(children.size())
    var by_edge: Dictionary={}
    for packet in packets:
        if packet.b==id or links[int(packet.edge)].a==id:
            if not by_edge.has(packet.edge):
                by_edge[packet.edge]=[]
            by_edge[packet.edge].append(packet)
    var expected:=0
    for j in links.size():
        var e:=links[j]
        if e.b!=id:
            continue
        expected+=1
        var proof: Dictionary=incoming.get(j,{})
        var child:=int(proof.get("child",-1))
        var path: PackedVector3Array=e.receipt.get("route",PackedVector3Array())
        if child<0 or child>=children.size() or path.size()<2 or not path[-1].is_finite() or proof.get("endpoint",Vector3.INF)!=path[-1] or proof.get("revision",-1)!=r or proof.get("generation",-1)!=prior.generation or e.receipt.get("revision",-1)!=prior.revision or e.receipt.get("generation",-1)!=prior.generation:
            return PackedInt32Array()
        if basin_held(e.a) or profiles[e.a].revision!=r or profiles[e.a].generation!=prior.generation:
            return PackedInt32Array()
        # A route invalidated by this edit stays held. A previously
        # blocked or retired route cannot be reauthorized by partition.
        if bool(proof.get("held",false))!=held_edges.has(j):
            return PackedInt32Array()
        if not streaming_forward:
            for packet in by_edge.get(j,[]):
                reserved[child]+=int(packet.ml)
    if expected!=incoming.size():
        return PackedInt32Array()
    # Exact outgoing cut proof is supplied by the session/native model.
    # Validate complete edge mapping, uniqueness of the new port slot,
    # current destination and unchanged physical launch.
    var out_count:=0
    var used_ports: Dictionary={}
    for j in links.size():
        var e:=links[j]
        if e.a!=id:
            continue
        out_count+=1
        var proof: Dictionary=outgoing.get(j,{})
        var child:=int(proof.get("child",-1))
        var port:=int(proof.get("port",-1))
        var key:=Vector2i(child,port)
        var path: PackedVector3Array=e.receipt.get("route",PackedVector3Array())
        var section: Dictionary=proof.get("section",{})
        var stable: Vector2i=proof.get("identity",Vector2i(-1,-1))
        if child<0 or child>=children.size() or port<0 or used_ports.has(key) or path.size()<2 or not path[0].is_finite() or proof.get("launch",Vector3.INF)!=path[0] or proof.get("old_port",-1)!=e.port or stable.x<0 or stable.y<0 or proof.get("revision",-1)!=r or proof.get("generation",-1)!=prior.generation:
            return PackedInt32Array()
        if e.receipt.get("revision",-1)!=prior.revision or e.receipt.get("generation",-1)!=prior.generation or e.get("source_port_identity",Vector2i(id,e.port))!=stable or section.get("revision",-1)!=r or section.get("generation",-1)!=prior.generation or section.get("port_identity")!=stable:
            return PackedInt32Array()
        if basin_held(e.b) or profiles[e.b].revision!=r or profiles[e.b].generation!=prior.generation or bool(proof.get("held",false))!=held_edges.has(j):
            return PackedInt32Array()
        used_ports[key]=true
    if out_count!=outgoing.size():
        return PackedInt32Array()
    for i in children.size():
        if reserved[i]>int(children[i].capacity_ml)-amounts[i]:
            return PackedInt32Array()
    var head:=level(id)
    var prior_leaf: Dictionary={"id":id,"profile":prior.duplicate(true),"stock_ml":stocks[id]}
    var ids:=PackedInt32Array([id])
    profiles[id]=children[0].duplicate(true)
    stocks[id]=amounts[0]
    for i in range(1,children.size()):
        ids.append(profiles.size())
        profiles.append(children[i].duplicate(true))
        stocks.append(amounts[i])
        flow_cache.append(0)
    # Same physical endpoint and route, only native owner ID changes.
    # Waiting volume is attached to its edge; packet travel clocks and
    # source debits stay untouched. Record immutable destination lineage.
    var attributed: Array[Dictionary]=[]
    for j in incoming:
        var e:=links[int(j)]
        var proof: Dictionary=incoming[j]
        var target:=int(ids[int(proof.child)])
        var record: Dictionary={"edge":int(j),"from":id,"to":target,"endpoint":proof.endpoint,"revision":r,"tick":tick,"waiting_ml":int(e.waiting_ml),"in_flight_ml":0,"route_held":held_edges.has(j)}
        for packet in by_edge.get(j,[]):
            record.in_flight_ml+=int(packet.ml)
            if target!=id:
                var lineage: Array=packet.get("receiver_lineage",[])
                lineage.append({"from":id,"to":target,"revision":r,"endpoint":proof.endpoint})
                packet.receiver_lineage=lineage
                packet.b=target
        e.b=target
        var history_receivers: Array=e.get("receiver_lineage",[])
        history_receivers.append(record.duplicate(true))
        e.receiver_lineage=history_receivers
        attributed.append(record)
    var sources: Array[Dictionary]=[]
    for j in outgoing:
        var e:=links[int(j)]
        var proof: Dictionary=outgoing[j]
        var target:=int(ids[int(proof.child)])
        var record: Dictionary={"edge":int(j),"from":id,"to":target,"old_port":e.port,"port":proof.port,"identity":proof.identity,"launch":proof.launch,"revision":r,"tick":tick,"sent_ml":e.sent_ml,"delivered_ml":e.delivered_ml,"waiting_ml":e.waiting_ml,"in_flight_ml":0,"route_held":held_edges.has(j)}
        for packet in by_edge.get(j,[]):
            record.in_flight_ml+=int(packet.ml)
            # The original donor has already paid for this packet.
            # Retain provenance without changing destination or clock.
            var lineage: Array=packet.get("source_lineage",[])
            lineage.append({"from":id,"to":target,"old_port":e.port,"port":proof.port,"identity":proof.identity,"revision":r})
            packet.source_lineage=lineage
        var line: Array=e.get("source_lineage",[])
        line.append(record.duplicate(true))
        e.source_lineage=line
        e.source_port_identity=proof.identity
        e.a=target
        e.port=proof.port
        if not held_edges.has(j):
            # Geometry and path are unchanged; only the certified native
            # rating/activation and owner are current. Keep prior receipt.
            var old: Array=e.get("route_history",[])
            old.append({"receipt":e.receipt.duplicate(true),"sill":e.sill,"delay":e.delay,"receiver":e.b,"tick":tick,"source":id})
            e.route_history=old
            e.receipt.section=proof.section.duplicate(true)
            e.receipt.revision=r
        sources.append(record)
    held_basins.erase(id)
    var saddle_edge:=-1
    var saddle_edges:Array[int]=[]
    for entry in saddles:
        var spec:Dictionary=entry.spec
        if saddle_edge<0:
            saddle_edge=links.size()
        saddle_edges.append(links.size())
        var proof:Dictionary={"revision":r,"generation":prior.generation,"section":spec.a.duplicate(true),"reciprocal_section":spec.b.duplicate(true),"shared_section":entry.shared}
        links.append({"a":ids[int(spec.a_index)],"b":ids[int(spec.b_index)],"port":-1,"sill":spec.sill_m,"delay":0,"reciprocal":true,"internal":false,"wet_saddle":true,"wet_family_size":ids.size(),"wet_graph_family":ids.size()>2 or saddles.size()>1,"wet_cut_a":int(spec.cut_a),"wet_cut_b":int(spec.cut_b),"q_lps":0.0,"sent_ml":0,"delivered_ml":0,"remainder":0.0,"waiting_ml":0,"cache_sent_ml":0,"receipt":proof})
    history.append({"id":history.size()+1,"kind":"EDIT_CAP_PARTITION" if saddle_edge<0 else "EDIT_WET_PARTITION","tick":tick,"edge":saddle_edge,"saddle_edges":saddle_edges,"members":Array(ids),"leaves":[prior_leaf],"interface":{} if saddle_edge<0 else links[saddle_edge].duplicate(true),"head_m":head,"stock_ml":total,"transit_ml":transit_ml(),"child_stocks_ml":amounts.duplicate(),"incoming_attribution":attributed,"outgoing_attribution":sources,"revision":r})
    return ids

# Repartition a complete cap-disconnected family in one ledger commit.
# Every output has either a single parent (retained/split) or a set of
# parents (physical reunion). Ordinary incoming cohorts follow the proved
# endpoint; ordinary outgoing cohorts retain the original launch and port.
# Reciprocal/legacy/cache ownership is still governed by its own proof.
func reconcile_cap_family(ids:PackedInt32Array,children:Array[Dictionary],amounts:PackedInt64Array,parents:Array,incoming:Dictionary,r:int,outgoing:Dictionary={})->PackedInt32Array:
    var empty:=PackedInt32Array()
    if ids.size()<2 or ids.size()>8 or children.is_empty() or children.size()>8 or children.size()!=amounts.size() or children.size()!=parents.size() or not conserved():
        return empty
    var old:Dictionary={}
    var leaves:Array[Dictionary]=[]
    var g:=-1
    var cut_family:bool=false
    for id in ids:
        if old.has(id) or retired_basins.has(id) or not leaf_partition_allowed(id,true,true) or int(profiles[id].revision)!=r-1:
            return empty
        if g<0:
            g=int(profiles[id].generation)
        if int(profiles[id].generation)!=g:
            return empty
        cut_family=cut_family or bool(profiles[id].get("partitioned_control",false))
        old[id]=stocks[id]
        leaves.append({"id":id,"profile":profiles[id].duplicate(true),"stock_ml":stocks[id]})
    var assigned:=PackedInt64Array()
    var uses:=PackedInt32Array()
    var joined:Dictionary={}
    assigned.resize(ids.size())
    uses.resize(ids.size())
    var output:=PackedInt32Array()
    var retained:Dictionary={}
    var aliases:Dictionary={}
    var next_id:=profiles.size()
    for k in children.size():
        var p:=children[k]
        var group:PackedInt32Array=parents[k]
        if group.is_empty() or not valid_curve(p) or int(p.revision)!=r or int(p.generation)!=g or p.get("partitioned_water",false) or bool(p.get("partitioned_control",false))!=cut_family or amounts[k]<0 or amounts[k]>int(p.capacity_ml):
            return empty
        var prior:=-1
        var sum:=0
        for i in group:
            if i<0 or i>=ids.size() or i<=prior or joined.has(i):
                return empty
            prior=i
            if group.size()>1 and uses[i]>0:
                return empty
            uses[i]+=1
            sum+=stocks[ids[i]]
            if group.size()>1:
                joined[i]=true
        if group.size()>1 and sum!=amounts[k]:
            return empty
        if group.size()==1:
            assigned[group[0]]+=amounts[k]
            if assigned[group[0]]>stocks[ids[group[0]]]:
                return empty
        var target:=int(ids[group[0]])
        if retained.has(target):
            if group.size()>1:
                return empty
            target=next_id
            next_id+=1
        retained[target]=true
        output.append(target)
        if group.size()>1:
            for i in range(1,group.size()):
                aliases[ids[group[i]]]=target
    for i in ids.size():
        if uses[i]==0 or (not joined.has(i) and assigned[i]!=stocks[ids[i]]):
            return empty
    # Complete incoming map. Reserve each still airborne amount if that
    # ledger mode reserves transit capacity; never reschedule a cohort.
    var expected:=0
    var reserved:=PackedInt64Array()
    reserved.resize(children.size())
    for j in links.size():
        var link:=links[j]
        if not old.has(link.b):
            continue
        expected+=1
        var proof:Dictionary=incoming.get(j,{})
        var k:=int(proof.get("child",-1))
        var path:PackedVector3Array=link.receipt.get("route",PackedVector3Array())
        if old.has(link.a) or k<0 or k>=children.size() or not parents[k].has(ids.find(link.b)) or path.size()<2 or not path[-1].is_finite() or proof.get("endpoint",Vector3.INF)!=path[-1] or proof.get("revision",-1)!=r or proof.get("generation",-1)!=g or link.receipt.get("revision",-1)!=r-1 or link.receipt.get("generation",-1)!=g or proof.get("held",false)!=held_edges.has(j) or basin_held(link.a) or int(profiles[link.a].revision)!=r or int(profiles[link.a].generation)!=g:
            return empty
        if not streaming_forward:
            for packet in packets:
                if int(packet.edge)==j:
                    reserved[k]+=int(packet.ml)
    if expected!=incoming.size():
        return empty
    # Reuse the same stable outgoing launch/port contract as partition_leaf.
    # The session proves native cut ownership and supplies one complete map.
    var out_count:=0
    var used_ports:Dictionary={}
    var identities:Dictionary={}
    for j in links.size():
        var link:=links[j]
        if not old.has(link.a):
            continue
        out_count+=1
        var proof:Dictionary=outgoing.get(j,{})
        var k:=int(proof.get("child",-1))
        var port:=int(proof.get("port",-1))
        var key:=Vector2i(k,port)
        var path:PackedVector3Array=link.receipt.get("route",PackedVector3Array())
        var section:Dictionary=proof.get("section",{})
        var stable:Vector2i=proof.get("identity",Vector2i(-1,-1))
        if old.has(link.b) or not cut_family or k<0 or k>=children.size() or not parents[k].has(ids.find(link.a)) or port<0 or used_ports.has(key) or identities.has(stable) or path.size()<2 or not path[0].is_finite() or proof.get("launch",Vector3.INF)!=path[0] or proof.get("old_port",-1)!=link.port or stable.x<0 or stable.y<0 or proof.get("revision",-1)!=r or proof.get("generation",-1)!=g:
            return empty
        if link.receipt.get("revision",-1)!=r-1 or link.receipt.get("generation",-1)!=g or link.get("source_port_identity",Vector2i(link.a,link.port))!=stable or section.get("revision",-1)!=r or section.get("generation",-1)!=g or section.get("port_identity")!=stable or basin_held(link.b) or profiles[link.b].revision!=r or profiles[link.b].generation!=g or bool(proof.get("held",false))!=held_edges.has(j):
            return empty
        used_ports[key]=true
        identities[stable]=true
    if out_count!=outgoing.size():
        return empty
    for k in children.size():
        if reserved[k]>int(children[k].capacity_ml)-amounts[k]:
            return empty
    # All checks precede mutation. New IDs append in output order, aliases
    # retain zero stock and historical geometry. Input is never re-debited.
    var attribution:Array[Dictionary]=[]
    for j in incoming:
        var link:=links[int(j)]
        var target:=int(output[int(incoming[j].child)])
        var record:Dictionary={"edge":int(j),"from":link.b,"to":target,"endpoint":incoming[j].endpoint,"revision":r,"tick":tick,"waiting_ml":link.waiting_ml,"in_flight_ml":0,"route_held":held_edges.has(j)}
        for packet in packets:
            if int(packet.edge)!=int(j):
                continue
            record.in_flight_ml+=int(packet.ml)
            if int(packet.b)!=target:
                var lineage:Array=packet.get("receiver_lineage",[])
                lineage.append({"from":link.b,"to":target,"revision":r,"endpoint":incoming[j].endpoint})
                packet.receiver_lineage=lineage
                packet.b=target
        var lineage:Array=link.get("receiver_lineage",[])
        lineage.append(record.duplicate(true))
        link.receiver_lineage=lineage
        link.b=target
        attribution.append(record)
    var sources:Array[Dictionary]=[]
    for j in outgoing:
        var link:=links[int(j)]
        var proof:Dictionary=outgoing[j]
        var target:=int(output[int(proof.child)])
        var source:int=link.a
        var record:Dictionary={"edge":int(j),"from":source,"to":target,"old_port":link.port,"port":proof.port,"identity":proof.identity,"launch":proof.launch,"revision":r,"tick":tick,"sent_ml":link.sent_ml,"delivered_ml":link.delivered_ml,"waiting_ml":link.waiting_ml,"in_flight_ml":0,"route_held":held_edges.has(j)}
        for packet in packets:
            if int(packet.edge)!=int(j):
                continue
            record.in_flight_ml+=int(packet.ml)
            var lineage:Array=packet.get("source_lineage",[])
            lineage.append({"from":source,"to":target,"old_port":link.port,"port":proof.port,"identity":proof.identity,"revision":r})
            packet.source_lineage=lineage
        var line:Array=link.get("source_lineage",[])
        line.append(record.duplicate(true))
        link.source_lineage=line
        link.source_port_identity=proof.identity
        link.a=target
        link.port=proof.port
        if not held_edges.has(j):
            var history_routes:Array=link.get("route_history",[])
            history_routes.append({"receipt":link.receipt.duplicate(true),"sill":link.sill,"delay":link.delay,"receiver":link.b,"tick":tick,"source":source})
            link.route_history=history_routes
            link.receipt.section=proof.section.duplicate(true)
            link.receipt.revision=r
        sources.append(record)
    for k in output.size():
        var id:=int(output[k])
        if id==profiles.size():
            profiles.append(children[k].duplicate(true))
            stocks.append(amounts[k])
            flow_cache.append(0)
        else:
            profiles[id]=children[k].duplicate(true)
            stocks[id]=amounts[k]
    for id in ids:
        held_basins.erase(id)
        if aliases.has(id):
            stocks[id]=0
            retired_basins[id]=aliases[id]
    history.append({"id":history.size()+1,"kind":"EDIT_CAP_FAMILY_RECONCILE","tick":tick,"edge":-1,"members":Array(output),"leaves":leaves,"parents":parents.duplicate(true),"child_stocks_ml":amounts.duplicate(),"attribution":attribution,"outgoing_attribution":sources,"retired":aliases,"revision":r})
    return output

# Atomic inverse of cap partition, only with current native union proof.
# Complete ordinary forward-edge mapping is verified before any account
# changes. Old IDs remain historical aliases and cannot receive water.
func rejoin_family(ids: PackedInt32Array,p: Dictionary,stock: int,r: int,mapped: Dictionary)->bool:
    if ids.size()<2 or ids.size()>8 or not valid_curve(p) or p.get("partitioned_water",false) or p.get("revision",-1)!=r or not conserved():
        return false
    var primary:=int(ids[0])
    var seen: Dictionary={}
    var total:=0
    var old_stocks:=PackedInt64Array()
    var leaves:Array[Dictionary]=[]
    for id in ids:
        if id<0 or id>=profiles.size() or seen.has(id) or retired_basins.has(id) or not leaf_partition_allowed(id,true,true) or profiles[id].revision!=r-1 or profiles[id].generation!=p.generation:
            return false
        seen[id]=true
        total+=stocks[id]
        old_stocks.append(stocks[id])
        leaves.append({"id":id,"profile":profiles[id].duplicate(true),"stock_ml":stocks[id]})
    var members_before:Array[int]=[]
    members_before.assign(Array(ids))
    if total!=stock or total+_reserved(members_before)>int(p.capacity_ml):
        return false
    var used: Dictionary={}
    var expected:=0
    for j in links.size():
        var e:=links[j]
        var src:=seen.has(e.a)
        var dst:=seen.has(e.b)
        if not src and not dst:
            continue
        expected+=1
        var other:int=e.b if src else e.a
        var proof:Dictionary=mapped.get(j,{})
        var path:PackedVector3Array=e.receipt.get("route",PackedVector3Array())
        if (src and dst) or basin_held(other) or profiles[other].revision!=r or profiles[other].generation!=p.generation or path.size()<2 or proof.get("route",PackedVector3Array())!=path:
            return false
        var new_a:int=primary if src else e.a
        var new_b:int=primary if dst else e.b
        var slot:=int(proof.get("port",-1))
        var stable:Vector2i=proof.get("identity",Vector2i(-1,-1))
        if proof.get("old_a",-1)!=e.a or proof.get("old_b",-1)!=e.b or proof.get("old_port",-1)!=e.port or proof.get("a",-1)!=new_a or proof.get("b",-1)!=new_b or slot<0 or (not src and slot!=e.port) or stable!=e.get("source_port_identity",Vector2i(e.a,e.port)):
            return false
        if proof.get("revision",-1)!=r or proof.get("generation",-1)!=p.generation or e.receipt.get("revision",-1)!=r-1 or e.receipt.get("generation",-1)!=p.generation or bool(proof.get("held",false))!=held_edges.has(j):
            return false
        var section:Dictionary=proof.get("section",{})
        if section.get("revision",-1)!=r or section.get("generation",-1)!=p.generation or (src and section.get("port_identity")!=stable):
            return false
        var key:=Vector2i(new_a,slot)
        if used.has(key):
            return false
        used[key]=true
    if expected!=mapped.size():
        return false
    # All stock, reservation, endpoint and slot checks passed. No
    # mutation of a previous packet's amount, due tick or travel clock.
    var attribution:Array[Dictionary]=[]
    for j in mapped:
        var e:=links[int(j)]
        var proof:Dictionary=mapped[j]
        var src:=seen.has(e.a)
        var dst:=seen.has(e.b)
        var record:Dictionary={"edge":int(j),"old_a":e.a,"old_b":e.b,"old_port":e.port,"a":proof.a,"b":proof.b,"port":proof.port,"identity":proof.identity,"revision":r,"tick":tick,"sent_ml":e.sent_ml,"delivered_ml":e.delivered_ml,"waiting_ml":e.waiting_ml,"in_flight_ml":0,"route_held":held_edges.has(j)}
        for packet in packets:
            if packet.edge!=j:
                continue
            record.in_flight_ml+=int(packet.ml)
            if src:
                var lineage:Array=packet.get("source_lineage",[])
                lineage.append({"from":e.a,"to":proof.a,"old_port":e.port,"port":proof.port,"identity":proof.identity,"revision":r})
                packet.source_lineage=lineage
            elif dst and e.b!=proof.b:
                var lineage:Array=packet.get("receiver_lineage",[])
                lineage.append({"from":e.b,"to":proof.b,"revision":r,"endpoint":proof.route[-1]})
                packet.receiver_lineage=lineage
                packet.b=proof.b
        if src:
            var lineage:Array=e.get("source_lineage",[])
            lineage.append(record.duplicate(true))
            e.source_lineage=lineage
            e.source_port_identity=proof.identity
        if dst:
            var lineage:Array=e.get("receiver_lineage",[])
            lineage.append({"edge":int(j),"from":e.b,"to":proof.b,"revision":r,"endpoint":proof.route[-1],"tick":tick,"waiting_ml":record.waiting_ml,"in_flight_ml":record.in_flight_ml,"route_held":record.route_held})
            e.receiver_lineage=lineage
        var old:Array=e.get("route_history",[])
        old.append({"receipt":e.receipt.duplicate(true),"sill":e.sill,"delay":e.delay,"receiver":e.b,"source":e.a,"tick":tick})
        e.route_history=old
        e.a=proof.a
        e.b=proof.b
        e.port=proof.port
        if not held_edges.has(j):
            e.receipt.section=proof.section.duplicate(true)
            e.receipt.revision=r
        attribution.append(record)
    profiles[primary]=p.duplicate(true)
    stocks[primary]=total
    for id in ids:
        held_basins.erase(id)
        if id!=primary:
            stocks[id]=0
            retired_basins[id]=primary
    history.append({"id":history.size()+1,"kind":"EDIT_CAP_REJOIN","tick":tick,"edge":-1,"members":Array(ids),"leaves":leaves,"interface":{},"head_m":level(primary),"stock_ml":total,"transit_ml":transit_ml(),"child_stocks_ml":old_stocks,"attribution":attribution,"revision":r})
    return conserved()

func add_link(a: int,b: int,port: int,sill: float,delay: int,reciprocal: bool=false,receipt: Dictionary={}) -> int:
    if a<0 or a>=profiles.size() or b<0 or b>=profiles.size() or retired_basins.has(a) or retired_basins.has(b) or a==b or port<0 or not is_finite(sill) or delay<0 or (reciprocal and delay!=0):
        return -1
    for e in links:
        if e.a==a and e.port==port and not e.get("route_retired",false):
            return -1
    links.append({"a":a,"b":b,"port":port,"sill":sill,"delay":delay,"reciprocal":reciprocal,"internal":false,"q_lps":0.0,"sent_ml":0,"delivered_ml":0,"remainder":0.0,"waiting_ml":0,"cache_sent_ml":0,"receipt":receipt.duplicate(true)})
    if receipt.get("section",{}).has("port_identity"):
        links[-1].source_port_identity=receipt.section.port_identity
    return links.size()-1

# A repaired route keeps the same edge/packet IDs if the receiver is
# unchanged. A different receiver gets a new edge; legacy packets and
# waiting volume stay quarantined on the old account, never redirected.
func repair_forward_link(edge: int,b: int,sill: float,delay: int,receipt: Dictionary,replace_route: bool=false) -> int:
    if edge<0 or edge>=links.size() or b<0 or b>=profiles.size() or not held_edges.has(edge) or not is_finite(sill) or delay<1 or not conserved():
        return -1
    var e:=links[edge]
    if e.a==b or e.internal or e.reciprocal or e.has("superseded_by") or basin_held(e.a) or basin_held(b) or receipt.get("revision",-1)!=profiles[e.a].revision or receipt.get("revision",-1)!=profiles[b].revision or receipt.get("generation",-1)!=profiles[e.a].generation or receipt.get("generation",-1)!=profiles[b].generation or receipt.get("route",PackedVector3Array()).size()<2:
        return -1
    var old: Dictionary={"receipt":e.receipt.duplicate(true),"sill":e.sill,"delay":e.delay,"receiver":e.b,"tick":tick}
    if b==e.b and not replace_route and not e.get("route_retired",false):
        if not e.has("route_history"):
            e.route_history=[]
        e.route_history.append(old)
        e.receipt=receipt.duplicate(true)
        e.sill=sill
        e.delay=delay
        e.q_lps=0.0
        e.erase("reciprocal_pending")
        held_edges.erase(edge)
        e.erase("route_dirty")
        e.erase("route_hold_tick")
        cache_edges.erase(int(e.a))
        return edge
    # Preflight every duplicate before mutating the old edge.
    for i in links.size():
        if i!=edge and links[i].a==e.a and links[i].port==e.port and not links[i].get("route_retired",false):
            return -1
    var was_retired: bool=e.get("route_retired",false)
    e.route_retired=true
    var replacement:=add_link(e.a,b,e.port,sill,delay,false,receipt)
    if replacement<0:
        if not was_retired:
            e.erase("route_retired")
        return -1
    e.superseded_by=replacement
    e.q_lps=0.0
    e.erase("reciprocal_pending")
    links[replacement].previous_route_edge=edge
    if e.has("source_port_identity"):
        links[replacement].source_port_identity=e.source_port_identity
    cache_edges.erase(int(e.a))
    return replacement

func quarantined_route_ml() -> int:
    var total:=0
    for e in links:
        if e.get("route_retired",false) and not e.get("retired_arrival_open",false):
            total+=int(e.waiting_ml)
    for p in packets:
        if links[p.edge].get("route_retired",false) and not packet_receivable(p):
            total+=int(p.ml)
    return total

# Promote two observed opposite links to one interface without changing
# any existing edge ID, packet destination, delivered counter or stock.
# Old forward packets keep their original arrival cadence; the inactive
# reverse edge remains in the ledger for its history and pending arrivals.
func reconcile_links(edge: int,reverse: int,section: Dictionary,receiver_port: int,receiver_section: Dictionary) -> bool:
    if edge<0 or edge>=links.size() or reverse>=links.size() or reverse==edge or section.is_empty() or receiver_port<0:
        return false
    var a:=links[edge]
    if a.reciprocal or a.internal or a.has("superseded_by") or not conserved():
        return false
    if reverse>=0:
        var b:=links[reverse]
        if b.a!=a.b or b.b!=a.a or b.port!=receiver_port or b.reciprocal or b.internal or b.has("superseded_by"):
            return false
        b.superseded_by=edge
        b.q_lps=0.0
        b.erase("reciprocal_pending")
        a.reverse_edge=reverse
    if streaming_forward:
        for p in packets:
            if p.edge==edge:
                p.legacy_forward=true
    a.reciprocal=true
    a.delay=0
    a.q_lps=0.0
    a.remainder=0.0
    a.erase("reciprocal_pending")
    a.receipt.reciprocal_section=receiver_section.duplicate(true)
    a.receipt.receiver_port=receiver_port
    a.receipt.shared_section=section.duplicate(true)
    cache_edges.erase(int(a.a))
    cache_edges.erase(int(a.b))
    return conserved()

# Terrain notification invalidates the shared aperture synchronously.
# Stocks already represent the current per-leaf water shares; do not
# replay the old merge receipt or move any transit/cache account.
func begin_interface_edit(edge: int,r: int) -> bool:
    var e:=links[edge]
    if not e.reciprocal or e.has("superseded_by") or e.get("route_retired",false):
        return false
    var ids:=members(e.a)
    var before:=stocks.duplicate()
    var h:=_head(ids,_sum(ids))
    if not e.has("interface_edit_floor_m"):
        e.interface_edit_floor_m=float(e.sill)
    held_edges[edge]=true
    var reverse:=int(e.get("reverse_edge",-1))
    if reverse>=0:
        held_edges[reverse]=true
    e.interface_edit_pending=r
    e.q_lps=0.0
    e.remainder=0.0
    if e.internal:
        e.internal=false
        if not members(e.a).has(int(e.b)):
            _event("EDIT_SPLIT",edge,ids,before,h)
    e.erase("dynamic_merge")
    e.erase("dynamic_release_reason")
    cache_edges.erase(int(e.a))
    cache_edges.erase(int(e.b))
    return stocks==before and conserved()

# Only a new two-sided, current, native aperture receipt can reactivate
# an edge. Legacy forward cohorts need their own route recovery proof.
func commit_interface_edit(edge: int,r: int,proof: Dictionary,a: Dictionary,b: Dictionary) -> bool:
    var e:=links[edge]
    if not e.reciprocal or e.internal or e.get("interface_edit_pending",-1)!=r or basin_held(e.a) or basin_held(e.b) or not conserved():
        return false
    if profiles[e.a].revision!=r or profiles[e.b].revision!=r or a.get("revision")!=r or b.get("revision")!=r:
        return false
    var reverse:=int(e.get("reverse_edge",-1))
    if int(e.waiting_ml)>0 or (reverse>=0 and int(links[reverse].waiting_ml)>0):
        return false
    for p in packets:
        if p.edge==edge or p.edge==reverse:
            return false
    if proof.get("status") not in ["OPEN","CLOSED"]:
        return false
    var old_a: Dictionary=e.receipt.get("section",{})
    var old_b: Dictionary=e.receipt.get("reciprocal_section",{})
    var verified:=INTERFACE.edited(a,b,old_a,old_b,float(e.interface_edit_floor_m),r,int(profiles[e.a].generation))
    if verified.is_empty() or verified!=proof or profiles[e.a].generation!=profiles[e.b].generation:
        return false
    if not e.has("interface_edit_history"):
        e.interface_edit_history=[]
    e.interface_edit_history.append({"revision":r,"tick":tick,"previous_section":old_a.duplicate(true),"previous_shared_section":e.receipt.get("shared_section",{}).duplicate(true),"previous_reciprocal_section":old_b.duplicate(true),"result":proof.status})
    e.receipt.section=a.duplicate(true)
    e.receipt.reciprocal_section=b.duplicate(true)
    e.receipt.section.erase("edit_route_pending")
    e.receipt.reciprocal_section.erase("edit_route_pending")
    e.receipt.revision=r
    e.receipt.generation=a.generation
    e.receipt.interface_edit_status=proof.status
    e.erase("interface_edit_pending")
    if proof.status=="OPEN":
        e.receipt.shared_section=proof.shared.duplicate(true)
        e.receipt.shared_section.erase("edit_route_pending")
        e.receipt.section.control_m=proof.shared.control_m
        e.receipt.reciprocal_section.control_m=proof.shared.control_m
        e.sill=float(proof.shared.control_m)
        held_edges.erase(edge)
    else:
        # No stale rating remains available to an active balance.
        e.receipt.erase("shared_section")
        held_edges[edge]=true
    return conserved()

# Joint storage and interface publication. No profile/edge changes until
# both stocks, reservations, epochs and the complete common aperture agree.
func commit_wet_saddle_edit(edge:int,r:int,next:Array[Dictionary],amounts:PackedInt64Array,a:Dictionary,b:Dictionary,sill:float,closed:bool)->bool:
    var e:=links[edge]
    if not e.get("wet_saddle",false) or e.internal or e.get("interface_edit_pending",-1)!=r or not held_edges.has(edge) or not conserved() or next.size()!=2 or amounts.size()!=2:
        return false
    var ids:Array[int]=[int(e.a),int(e.b)]
    var g:=int(profiles[ids[0]].generation)
    for k in 2:
        var id:=ids[k]
        var p:=next[k]
        var group:Array[int]=[id]
        if not basin_held(id) or members(id).size()!=1 or stocks[id]!=amounts[k] or profiles[id].revision!=r-1 or profiles[id].generation!=g or not valid_curve(p) or p.get("revision")!=r or p.get("generation")!=g or not p.get("partitioned_control",false) or p.get("partitioned_water",false) or amounts[k]+_reserved(group)>int(p.capacity_ml):
            return false
    if e.waiting_ml!=0 or e.get("reverse_edge",-1)!=-1 or flow_cache[ids[0]]!=0 or flow_cache[ids[1]]!=0:
        return false
    for packet in packets:
        if packet.edge==edge:
            return false
    for j in links.size():
        var other:=links[j]
        if j!=edge and (ids.has(int(other.a)) or ids.has(int(other.b))) and (other.reciprocal or other.internal or ids.has(int(other.a))):
            return false
    if not is_finite(sill) or float(a.level_m)!=STORAGE.cap_m(next[0]) or float(b.level_m)!=STORAGE.cap_m(next[1]):
        return false
    var proof:=INTERFACE.edited(a,b,e.receipt.section,e.receipt.reciprocal_section,sill,r,g)
    if proof.get("status")!=("CLOSED" if closed else "OPEN"):
        return false
    if not closed and (absf(float(proof.shared.control_m)-sill)>0.0001 or absf(float(proof.shared.native_rating.floor_m)-sill)>0.0001):
        return false
    var audit:Array=e.get("interface_edit_history",[])
    audit.append({"revision":r,"tick":tick,"previous":e.receipt.duplicate(true),"result":proof.status,"stocks_ml":amounts.duplicate()})
    e.interface_edit_history=audit
    for k in 2:
        profiles[ids[k]]=next[k].duplicate(true)
        held_basins.erase(ids[k])
    e.receipt={"revision":r,"generation":g,"section":a.duplicate(true),"reciprocal_section":b.duplicate(true),"interface_edit_status":proof.status}
    e.sill=sill
    e.erase("interface_edit_pending")
    if closed:
        held_edges[edge]=true
    else:
        e.receipt.shared_section=proof.shared
        held_edges.erase(edge)
    return conserved()

# Atomic multi-owner graph revision, including the existing external
# forward cohorts. Validate all accounts, all seams and every ordinary
# edge before publishing any model profile or rating.
func commit_wet_family_edit(ids:Array,next:Array[Dictionary],amounts:PackedInt64Array,seams:Dictionary,ordinary:Dictionary,r:int)->bool:
    if ids.size()<2 or ids.size()>8 or ids.size()!=next.size() or ids.size()!=amounts.size() or not conserved():
        return false
    for id in ids:
        if int(id)<0 or int(id)>=profiles.size():
            return false
    var members_seen:Dictionary={}
    var g:=int(profiles[int(ids[0])].generation)
    for k in ids.size():
        var id:=int(ids[k])
        var p:=next[k]
        var group:Array[int]=[id]
        if members_seen.has(id) or not basin_held(id) or members(id).size()!=1 or stocks[id]!=amounts[k] or profiles[id].revision!=r-1 or profiles[id].generation!=g or flow_cache[id]!=0 or cache_edges.has(id):
            return false
        members_seen[id]=true
        if not valid_curve(p) or p.get("revision")!=r or p.get("generation")!=g or not p.get("partitioned_control",false) or p.get("partitioned_water",false) or stocks[id]+_reserved(group)>int(p.capacity_ml):
            return false
    var verified:Dictionary={}
    var ordinary_count:=0
    for j in links.size():
        var link:=links[j]
        var a:=ids.find(int(link.a))
        var b:=ids.find(int(link.b))
        if a<0 and b<0:
            continue
        if link.get("wet_saddle",false):
            var entry:Dictionary=seams.get(j,{})
            if a<0 or b<0 or int(link.get("wet_family_size",0))!=ids.size() or entry.is_empty() or not held_edges.has(j) or link.internal or link.get("interface_edit_pending",-1)!=r or link.waiting_ml!=0 or link.has("reverse_edge") or link.has("superseded_by"):
                return false
            var sa:Dictionary=entry.a
            var sb:Dictionary=entry.b
            var sill:=float(entry.get("sill_m",NAN))
            if not is_finite(sill) or float(sa.level_m)!=STORAGE.cap_m(next[a]) or float(sb.level_m)!=STORAGE.cap_m(next[b]):
                return false
            var proof:=INTERFACE.edited(sa,sb,link.receipt.section,link.receipt.reciprocal_section,sill,r,g)
            if proof.get("status")!=("CLOSED" if entry.closed else "OPEN"):
                return false
            if not entry.closed and (absf(float(proof.shared.control_m)-sill)>0.0001 or absf(float(proof.shared.native_rating.floor_m)-sill)>0.0001):
                return false
            verified[j]=proof
        else:
            ordinary_count+=1
            var proof:Dictionary=ordinary.get(j,{})
            var path:PackedVector3Array=link.receipt.get("route",PackedVector3Array())
            if (a>=0 and b>=0) or proof.is_empty() or link.reciprocal or link.internal or link.get("route_retired",false) or link.has("superseded_by") or link.has("reverse_edge") or link.get("reciprocal_pending",false) or path.size()<2 or proof.get("revision")!=r or proof.get("generation")!=g or proof.get("held")!=held_edges.has(j):
                return false
            var peer:=int(link.b if a>=0 else link.a)
            if basin_held(peer) or profiles[peer].revision!=r or profiles[peer].generation!=g:
                return false
            if b>=0 and proof.get("endpoint",Vector3.INF)!=path[-1]:
                return false
            if a>=0:
                var section:Dictionary=proof.get("section",{})
                if proof.get("launch",Vector3.INF)!=path[0] or section.get("revision")!=r or section.get("generation")!=g or section.get("port_identity",Vector2i(link.a,link.port))!=link.get("source_port_identity",Vector2i(link.a,link.port)):
                    return false
    if verified.size()!=seams.size() or ordinary_count!=ordinary.size():
        return false
    for packet in packets:
        if seams.has(int(packet.edge)):
            return false
        if ordinary.has(int(packet.edge)) and (packet.b!=links[int(packet.edge)].b or packet.get("legacy_forward",false) or packet.get("retired_suffix",false) or packet.has("anchor_fraction")):
            return false
    for k in ids.size():
        profiles[int(ids[k])]=next[k].duplicate(true)
        held_basins.erase(int(ids[k]))
    for j in seams:
        var entry:Dictionary=seams[j]
        var proof:Dictionary=verified[j]
        var link:=links[int(j)]
        var audit:Array=link.get("interface_edit_history",[])
        audit.append({"revision":r,"tick":tick,"previous":link.receipt.duplicate(true),"result":proof.status,"stocks_ml":amounts.duplicate()})
        link.interface_edit_history=audit
        link.receipt={"revision":r,"generation":g,"section":entry.a.duplicate(true),"reciprocal_section":entry.b.duplicate(true),"interface_edit_status":proof.status}
        link.sill=entry.sill_m
        link.erase("interface_edit_pending")
        if entry.closed:
            held_edges[j]=true
        else:
            link.receipt.shared_section=proof.shared
            held_edges.erase(j)
    for j in ordinary:
        var link:=links[int(j)]
        if held_edges.has(j):
            continue
        if ordinary[j].has("section"):
            link.receipt.section=ordinary[j].section.duplicate(true)
            link.sill=float(ordinary[j].section.control_m)
        link.receipt.revision=r
    return conserved()

# Qualification, not a simulation rule: require two actual forward
# deliveries A -> B -> C across three distinct leaf IDs. A return to A,
# empty preview, packets in flight or reciprocal aggregate counters alone
# cannot certify the real cascade. One litre per edge avoids a 1 mL pass.
func cascade_chain(source: int=0,minimum_ml: int=CASCADE_MIN_DELIVERED_ML) -> Dictionary:
    var reached: Dictionary={}
    for i in links.size():
        var e:=links[i]
        if e.a==source and not e.reciprocal and not e.get("route_retired",false) and e.delivered_ml>=minimum_ml:
            reached[e.b]=i
    for i in links.size():
        var e:=links[i]
        if not e.reciprocal and not e.get("route_retired",false) and reached.has(e.a) and e.b!=source and e.b!=e.a and e.delivered_ml>=minimum_ml:
            var first: int=reached[e.a]
            return {"basins":[source+1,int(e.a)+1,int(e.b)+1],"edges":[first+1,i+1],"delivered_ml":[links[first].delivered_ml,e.delivered_ml]}
    return {}

# Separate qualification of a fourth basin. A diamond or a return
# cycle must not pass as an extended forward cascade. Inspect delivered
# integer doses only, never links that merely exist or have transit.
func extended_cascade_chain(source: int=0,minimum_ml: int=CASCADE_MIN_DELIVERED_ML) -> Dictionary:
    var outgoing: Dictionary={}
    for i in links.size():
        var e:=links[i]
        if e.reciprocal or e.get("route_retired",false) or e.delivered_ml<minimum_ml:
            continue
        if not outgoing.has(e.a):
            outgoing[e.a]=[]
        outgoing[e.a].append(i)
    for a: int in outgoing.get(source,[]):
        var b: int=links[a].b
        for second: int in outgoing.get(b,[]):
            var c: int=links[second].b
            if c==source or c==b:
                continue
            for third: int in outgoing.get(c,[]):
                var d: int=links[third].b
                if d==source or d==b or d==c:
                    continue
                return {"basins":[source+1,b+1,c+1,d+1],"edges":[a+1,second+1,third+1],"delivered_ml":[links[a].delivered_ml,links[second].delivered_ml,links[third].delivered_ml]}
    return {}

func transit_ml() -> int:
    var total:=0
    for packet in packets:
        total+=int(packet.ml)
    return total+waiting_total_ml()

func conserved() -> bool:
    var total:=transit_ml()+cache_total_ml()
    if flow_cache.size()!=stocks.size():
        return false
    for v in flow_cache:
        if v<0:
            return false
    for e in links:
        if retired_basins.has(e.a) or retired_basins.has(e.b) or int(e.get("waiting_ml",0))<0:
            return false
    for packet in packets:
        if retired_basins.has(packet.b):
            return false
    for i in stocks.size():
        if stocks[i]<0 or stocks[i]>int(profiles[i].capacity_ml) or (retired_basins.has(i) and (stocks[i]!=0 or flow_cache[i]!=0)):
            return false
        total+=stocks[i]
    return total==input_ml

func members(seed: int) -> Array[int]:
    var out: Array[int]=[seed]
    var i:=0
    while i<out.size():
        for e in links:
            if not e.internal:
                continue
            var other: int=e.b if e.a==out[i] else e.a if e.b==out[i] else -1
            if other>=0 and not out.has(other):
                out.append(other)
        i+=1
    out.sort()
    return out

func _sum(ids: Array[int]) -> int:
    var total:=0
    for i in ids:
        total+=stocks[i]
    return total

func _vol(ids: Array[int],h: float) -> int:
    var n:=0
    for i in ids:
        n+=CURVE.volume_at(profiles[i],h)
    return n

func _cap(ids: Array[int]) -> float:
    var h:=INF
    for i in ids:
        h=minf(h,STORAGE.cap_m(profiles[i]))
    # An internal aperture is part of the group's validated envelope.
    # Retain the lower common cut until both sides have published more.
    if ids.size()>1:
        for e in links:
            if e.internal and ids.has(int(e.a)) and ids.has(int(e.b)):
                var joint: Dictionary=e.receipt.get("shared_section",{})
                if joint.has("level_m"):
                    h=minf(h,float(joint.level_m))
    return h

func _head(ids: Array[int],v: int) -> float:
    if ids.size()==1:
        return CURVE.level_at(profiles[ids[0]],v)
    var lo:=INF
    for i in ids:
        lo=minf(lo,float(profiles[i].floor_ticks)/16.0)
    var hi:=_cap(ids)
    for k in 56:
        var h:=(lo+hi)*0.5
        if _vol(ids,h)<v:
            lo=h
        else:
            hi=h
    return hi

func level(i: int) -> float:
    var ids:=members(i)
    return _head(ids,_sum(ids))

# Current geometry, not pre-merge stock, determines each leaf's share.
func _distribute(ids: Array[int],v: int) -> bool:
    if v<0 or v>_vol(ids,_cap(ids)):
        return false
    if ids.size()==1:
        stocks[ids[0]]=v
        return true
    var h:=_head(ids,v)
    var assigned:=0
    for i in ids:
        stocks[i]=CURVE.volume_at(profiles[i],h)
        assigned+=stocks[i]
    var residual:=v-assigned
    for i in ids:
        var delta:=clampi(residual,-stocks[i],CURVE.volume_at(profiles[i],_cap(ids))-stocks[i])
        stocks[i]+=delta
        residual-=delta
    return residual==0

func _reserved(ids: Array[int]) -> int:
    var total:=0
    for p in packets:
        if ids.has(int(p.b)) and not links[p.edge].get("route_retired",false) and (not streaming_forward or (links[p.edge].reciprocal and not p.get("legacy_forward",false))):
            total+=int(p.ml)
    return total

func room(i: int) -> int:
    if retired_basins.has(i):
        return 0
    var ids:=members(i)
    return maxi(0,_vol(ids,_cap(ids))-_sum(ids)-_reserved(ids))

func _split_floor(ids: Array[int]) -> float:
    var sill:=-INF
    for e in links:
        if e.internal and ids.has(int(e.a)):
            sill=maxf(sill,float(e.sill))
    return sill

func _event(kind: String,edge: int,ids: Array[int],before: PackedInt64Array,head: float) -> void:
    var old: Array[Dictionary]=[]
    for i in ids:
        old.append({"id":i,"profile":profiles[i].duplicate(true),"stock_ml":before[i]})
    history.append({"id":history.size()+1,"kind":kind,"tick":tick,"edge":edge,"members":ids.duplicate(),"leaves":old,"interface":links[edge].duplicate(true),"head_m":head,"stock_ml":_sum(ids),"transit_ml":transit_ml()})

# Dynamic grouping is deliberately confined to a terminal pair: no hidden
# head loss may be erased along a through-flow route or an unresolved cut.
func _dynamic_terminal(edge: int) -> bool:
    var e:=links[edge]
    if not streaming_forward or not e.get("dynamic_terminal_observed",false) or e.get("reciprocal_pending",false):
        return false
    for i in links.size():
        if i==edge or links[i].has("superseded_by"):
            continue
        var other:=links[i]
        if other.a==e.a or other.a==e.b or (other.reciprocal and (other.b==e.a or other.b==e.b)):
            return false
    return true

func _local_band(p: Dictionary,h: float) -> float:
    var x:=STORAGE.sample_coordinate(p,h)
    var c: PackedInt64Array=p.capacity_samples_ml
    var j:=clampi(floori(x),0,c.size()-2)
    return STORAGE.sample_height(p,j+1)-STORAGE.sample_height(p,j)

# For the same exact total volume, evaluate the two most asymmetric
# admissible waterlines around the common head. The native rating must
# support the necessary exchange inside this geometric error envelope.
func _dynamic_aperture(edge: int,ids: Array[int],total: int,h: float) -> Dictionary:
    var e:=links[edge]
    var a:=int(e.a)
    var b:=int(e.b)
    var joint: Dictionary=e.receipt.get("shared_section",{})
    if not _dynamic_terminal(edge) or ids.size()!=2 or joint.get("native_faces",PackedFloat64Array()).is_empty() or joint.get("native_rating",{}).is_empty():
        return {}
    for i in ids:
        var p:=profiles[i]
        if not p.get("partitioned_control",false) or p.get("revision",-1)!=joint.get("revision",-2) or p.get("generation",-1)!=joint.get("generation",-2):
            return {}
    var error:=DYNAMIC_BAND_FRACTION*minf(_local_band(profiles[a],h),_local_band(profiles[b],h))
    var sill:=float(e.sill)
    var cap:=float(joint.get("level_m",NAN))
    if not is_finite(cap) or error<=0.0 or h-error<=sill+HEAD_EPS or h+error>minf(cap,_cap(ids)):
        return {}
    var low_a:=maxi(CURVE.volume_at(profiles[a],h-error),total-CURVE.volume_at(profiles[b],h+error))
    var high_a:=mini(CURVE.volume_at(profiles[a],h+error),total-CURVE.volume_at(profiles[b],h-error))
    if low_a>=high_a:
        return {}
    var qa:=INTERFACE.local_rate(joint,CURVE.level_at(profiles[a],high_a),CURVE.level_at(profiles[b],total-high_a))
    var qb:=-INTERFACE.local_rate(joint,CURVE.level_at(profiles[a],low_a),CURVE.level_at(profiles[b],total-low_a))
    if not is_finite(qa) or not is_finite(qb) or minf(qa,qb)<=0.0:
        return {}
    return {"head_error_m":error,"common_head_m":h,"common_cap_m":cap,"capacity_ab_lps":qa,"capacity_ba_lps":qb,"low_a_ml":low_a,"high_a_ml":high_a}

func _required_exchange(edge: int,ids: Array[int],before_total: int,after_total: int,external_a: int) -> float:
    var a:=int(links[edge].a)
    var va0:=CURVE.volume_at(profiles[a],_head(ids,before_total))
    var va1:=CURVE.volume_at(profiles[a],_head(ids,after_total))
    return float(external_a-(va1-va0))/(DT*1000.0)

func _capacity_covers(proof: Dictionary,q: float) -> bool:
    return not proof.is_empty() and is_finite(q) and q<=float(proof.capacity_ab_lps) and q>=-float(proof.capacity_ba_lps)

# Check the *next* actual arrival envelope before any common-pool
# redistribution. Loss of the terminal proof, excessive inflow, or a
# changed geometry restores independent leaves at their current stocks.
# No historical stock is restored and no link transfer is manufactured.
func _guard_dynamic_pairs(source: int,dose_lps: float) -> void:
    for j in links.size():
        var e:=links[j]
        if edge_held(j) or not e.internal or not e.has("dynamic_merge"):
            continue
        var ids:=members(int(e.a))
        var total:=_sum(ids)
        var h:=_head(ids,total)
        var proof:=_dynamic_aperture(j,ids,total,h)
        var incoming:=PackedInt64Array([0,0])
        if not proof.is_empty():
            for p in packets:
                if p.due<=tick and packet_receivable(p):
                    if p.b==e.a:
                        incoming[0]+=int(p.ml)
                    elif p.b==e.b:
                        incoming[1]+=int(p.ml)
            for k in links.size():
                if k!=j and waiting_receivable(k):
                    if links[k].b==e.a:
                        incoming[0]+=int(links[k].waiting_ml)
                    elif links[k].b==e.b:
                        incoming[1]+=int(links[k].waiting_ml)
            if source==e.a:
                incoming[0]+=floori(dose_lps*DT*1000.0+_dose_rem)
            elif source==e.b:
                incoming[1]+=floori(dose_lps*DT*1000.0+_dose_rem)
        var safe:=not proof.is_empty()
        if safe and incoming[0]+incoming[1]>room(int(e.a)):
            safe=false
        if safe and incoming[0]>0:
            safe=_capacity_covers(proof,_required_exchange(j,ids,total,total+incoming[0],incoming[0]))
        if safe and incoming[1]>0:
            safe=_capacity_covers(proof,_required_exchange(j,ids,total,total+incoming[1],0))
        if not safe:
            var before:=stocks.duplicate()
            e.internal=false
            e.dynamic_reject_tick=tick
            e.dynamic_release_reason="TERMINAL_OR_EXCHANGE_ENVELOPE"
            _event("SPLIT",j,ids,before,h)
            e.erase("dynamic_merge")

# A multi-owner common pool is a quiet approximation, not a shortcut
# around finite saddle ratings. All members of the component release at
# once before any external load; cycles cannot retain a hidden bypass.
func _guard_wet_pairs(source:int,dose_lps:float,rates:PackedFloat64Array)->void:
    var visited:Dictionary={}
    for j in links.size():
        var e:=links[j]
        if not e.get("wet_saddle",false) or not e.internal or visited.has(int(e.a)):
            continue
        var ids:=members(e.a)
        for id in ids:
            visited[id]=true
        var forced:bool=ids.has(source) and dose_lps>0.0
        for packet in packets:
            if ids.has(int(packet.b)) and packet.due<=tick and packet_receivable(packet):
                forced=true
        var seams:Array[int]=[]
        for k in links.size():
            var other:=links[k]
            if ids.has(int(other.a)) and ids.has(int(other.b)) and other.internal and other.get("wet_saddle",false):
                seams.append(k)
                if edge_held(k) or (other.get("wet_graph_family",other.get("wet_family_size",0)>2) and not _quiet_wet_aperture(k)):
                    forced=true
                continue
            if ids.has(int(other.b)) and other.waiting_ml>0 and waiting_receivable(k):
                forced=true
            if not edge_held(k) and (ids.has(int(other.a)) or ids.has(int(other.b))) and rates[k]!=0.0:
                forced=true
        if forced:
            var before:=stocks.duplicate()
            var head:=_head(ids,_sum(ids))
            for k in seams:
                var edge:=links[k]
                edge.internal=false
                edge.dynamic_reject_tick=tick
                edge.wet_release_tick=tick
                _event("SPLIT",k,ids,before,head)

# Actual two-sided native receipt, current owners, submerged positive
# aperture, no old forward cohorts. Do not infer compatibility from
# equal waterlines or from merely sharing a family id.
func _quiet_wet_aperture(j:int)->bool:
    var e:=links[j]
    if edge_held(j) or not e.get("wet_saddle",false) or not e.get("wet_graph_family",e.get("wet_family_size",0)>2) or not e.reciprocal or e.delay!=0 or e.waiting_ml!=0 or e.has("reverse_edge") or e.has("superseded_by") or e.get("dynamic_reject_tick",-1)==tick:
        return false
    var joint:Dictionary=e.receipt.get("shared_section",{})
    var rating:Dictionary=joint.get("native_rating",{})
    var cap:=float(joint.get("level_m",NAN))
    var sill:=float(e.sill)
    if joint.is_empty() or rating.is_empty() or joint.get("native_faces",PackedFloat64Array()).is_empty() or not is_finite(cap) or not is_finite(sill) or absf(float(rating.get("floor_m",INF))-sill)>0.0001:
        return false
    for id in [int(e.a),int(e.b)]:
        var p:=profiles[id]
        if p.get("revision",-1)!=joint.get("revision",-2) or p.get("generation",-1)!=joint.get("generation",-2) or not p.get("partitioned_control",false) or p.get("partitioned_water",false) or flow_cache[id]!=0 or cache_edges.has(id):
            return false
        var h:=CURVE.level_at(p,stocks[id])
        if h<=sill+HEAD_EPS or h>cap:
            return false
    for packet in packets:
        if packet.edge==j:
            return false
    return true

# Snapshot load before transfers so coincident arrival and withdrawal
# cannot masquerade as quiet merely because the net stock stayed fixed.
func _quiet_wet_load(source:int,dose_lps:float)->Dictionary:
    var busy:Dictionary={}
    if dose_lps>0.0:
        busy[source]=true
    for packet in packets:
        if packet.due<=tick and packet_receivable(packet):
            busy[int(packet.b)]=true
    for j in links.size():
        if links[j].waiting_ml>0 and waiting_receivable(j):
            busy[int(links[j].b)]=true
    return busy

# Form complete connected quiet components from the current edge graph.
# Reuniting a chain or a cycle is a single ledger transaction: prove the
# overall head envelope, every aperture and common cap before altering
# any stock or edge. Independent finite exchange remains authoritative
# whenever any member or seam fails the quiet proof.
func _merge_quiet_wet_groups(before_step:PackedInt64Array,rates:PackedFloat64Array,busy:Dictionary)->void:
    var adjacency:Dictionary={}
    for j in links.size():
        if not _quiet_wet_aperture(j):
            continue
        var e:=links[j]
        if absf(CURVE.level_at(profiles[e.a],stocks[e.a])-CURVE.level_at(profiles[e.b],stocks[e.b]))>HEAD_EPS:
            continue
        for id in [int(e.a),int(e.b)]:
            if not adjacency.has(id):
                adjacency[id]=[]
            adjacency[id].append(j)
    var visited:Dictionary={}
    for seed in adjacency:
        if visited.has(seed):
            continue
        var ids:Array[int]=[int(seed)]
        var edges:Dictionary={}
        visited[seed]=true
        var cursor:=0
        while cursor<ids.size():
            var id:=ids[cursor]
            cursor+=1
            for j in adjacency[id]:
                edges[j]=true
                var e:=links[int(j)]
                var peer:=int(e.b if e.a==id else e.a)
                if not visited.has(peer):
                    visited[peer]=true
                    ids.append(peer)
        ids.sort()
        var cap:=INF
        var low:=INF
        var high:=-INF
        var sill:=-INF
        var ready:=true
        var new_edges:Array[int]=[]
        for id in ids:
            if busy.has(id) or before_step[id]!=stocks[id] or flow_cache[id]!=0 or cache_edges.has(id):
                ready=false
            for member in members(id):
                if not ids.has(member):
                    ready=false
            var h:=CURVE.level_at(profiles[id],stocks[id])
            low=minf(low,h)
            high=maxf(high,h)
            cap=minf(cap,STORAGE.cap_m(profiles[id]))
        for j in links.size():
            var e:=links[j]
            if not ids.has(int(e.a)) and not ids.has(int(e.b)):
                continue
            if edges.has(j):
                sill=maxf(sill,float(e.sill))
                cap=minf(cap,float(e.receipt.shared_section.level_m))
                if not e.internal:
                    new_edges.append(j)
            elif e.internal or (not edge_held(j) and rates[j]!=0.0):
                ready=false
        var total:=_sum(ids)
        if not ready or new_edges.is_empty() or high-low>HEAD_EPS or low<=sill+HEAD_EPS or high>cap or total+_reserved(ids)>_vol(ids,cap):
            continue
        var old:=stocks.duplicate()
        for j in new_edges:
            links[j].internal=true
        var head:=_head(ids,total)
        if head<=sill+HEAD_EPS or head>cap or not _distribute(ids,total) or not conserved():
            stocks=old
            for j in new_edges:
                links[j].internal=false
            continue
        for j in new_edges:
            links[j].q_lps=0.0
            links[j].remainder=0.0
            _event("MERGE",j,ids,old,head)

func try_merge(edge: int,before_step: PackedInt64Array=PackedInt64Array()) -> bool:
    var e:=links[edge]
    if e.get("wet_graph_family",e.get("wet_family_size",0)>2):
        return false # multi-owner groups use the atomic graph transaction below
    if edge_held(edge) or e.internal or not e.reciprocal or e.delay!=0 or e.get("dynamic_reject_tick",-1)==tick:
        return false
    var reverse:=int(e.get("reverse_edge",-1))
    if int(e.waiting_ml)>0 or (reverse>=0 and int(links[reverse].waiting_ml)>0):
        return false
    for packet in packets:
        if packet.edge==edge or packet.edge==reverse:
            return false
    var a:=members(e.a)
    var b:=members(e.b)
    if a.has(int(e.b)):
        if level(e.a)>float(e.sill)+HEAD_EPS:
            e.internal=true
        return false
    var ha:=_head(a,_sum(a))
    var hb:=_head(b,_sum(b))
    if minf(ha,hb)<=float(e.sill)+HEAD_EPS:
        return false
    var joint: Dictionary=e.receipt.get("shared_section",{})
    var dynamic:=false
    var external_a:=0
    var external_b:=0
    # A real continuously fed pair cannot turn an equal-level instant
    # into a permanent bypass. Measure external volume independently of
    # the reciprocal dose already moved this tick.
    if joint.has("native_rating") and before_step.size()==stocks.size() and a.size()==1 and b.size()==1:
        var moved:=roundi(float(e.q_lps)*DT*1000.0)
        external_a=stocks[e.a]-before_step[e.a]+moved
        external_b=stocks[e.b]-before_step[e.b]-moved
        dynamic=external_a!=0 or external_b!=0
    if e.get("wet_saddle",false) and dynamic:
        return false
    if absf(ha-hb)>HEAD_EPS and not dynamic:
        return false
    # A released approximation cannot reconnect merely because splitting
    # left two identical waterlines. Require a new dynamic receipt or a
    # genuine, quiet finite exchange at a still-observed terminal cut.
    if e.has("dynamic_release_reason") and not dynamic and (not _dynamic_terminal(edge) or absf(float(e.q_lps))<=0.0):
        return false
    if dynamic and (tick%DYNAMIC_REVIEW_TICKS!=0 or not _dynamic_terminal(edge) or external_a<0 or external_b<0):
        return false
    # Cheap necessary bound before solving the combined curve.
    if dynamic and absf(ha-hb)>2.0*DYNAMIC_BAND_FRACTION/16.0:
        return false
    var ids:=a.duplicate()
    ids.append_array(b)
    ids.sort()
    var total:=_sum(ids)
    for i in ids:
        if flow_cache[i]>0:
            return false
    if total+_reserved(ids)>_vol(ids,_cap(ids)):
        return false
    var h:=_head(ids,total)
    if not joint.is_empty() and (not is_finite(float(joint.get("level_m",NAN))) or maxf(h,maxf(ha,hb))>float(joint.level_m)+HEAD_EPS or total+_reserved(ids)>_vol(ids,float(joint.level_m))):
        return false
    if h<=maxf(float(e.sill),maxf(_split_floor(a),_split_floor(b)))+HEAD_EPS:
        return false
    var proof: Dictionary={}
    if dynamic:
        proof=_dynamic_aperture(edge,ids,total,h)
        if proof.is_empty() or maxf(absf(ha-h),absf(hb-h))>float(proof.head_error_m):
            return false
        var required:=_required_exchange(edge,ids,total-external_a-external_b,total,external_a)
        # Also reject extrapolated feed at the present curve cap. A quiet
        # current aperture may not legitimately carry a high new demand.
        if not _capacity_covers(proof,required):
            return false
        proof.required_lps=required
        proof.head_a_m=ha
        proof.head_b_m=hb
        proof.external_ml=[external_a,external_b]
    var before:=stocks.duplicate()
    if not _distribute(ids,total):
        stocks=before
        return false
    e.internal=true
    e.q_lps=0.0
    e.erase("dynamic_release_reason")
    if dynamic:
        proof.reassigned_a_ml=stocks[e.a]-before[e.a]
        proof.reassigned_b_ml=stocks[e.b]-before[e.b]
        e.dynamic_merge=proof
    _event("MERGE",edge,ids,before,h)
    return conserved()

func _split_at_sill(ids: Array[int]) -> void:
    if ids.size()<2:
        return
    var h:=_head(ids,_sum(ids))
    var before:=stocks.duplicate()
    for i in links.size():
        var e:=links[i]
        if e.internal and ids.has(int(e.a)) and _sum(ids)<=_vol(ids,float(e.sill)):
            e.internal=false
            _event("SPLIT",i,ids,before,h)
            e.erase("dynamic_merge")
    var seen: Array[int]=[]
    for i in ids:
        if seen.has(i):
            continue
        var part:=members(i)
        seen.append_array(part)
        _distribute(part,_sum(part))

func due_before_spill(i: int,sill: float,net_lps: float,lookahead: float) -> bool:
    var ids:=members(i)
    var missing:=_vol(ids,sill)-_sum(ids)
    return missing<=0 or (net_lps>0.0 and missing<=net_lps*1000.0*lookahead)

# Simultaneous demands sampled before tick; allocate distinct outlets once.
func step(source: int,dose_lps: float,rates: PackedFloat64Array) -> bool:
    if source<0 or source>=profiles.size() or retired_basins.has(source) or rates.size()!=links.size() or not is_finite(dose_lps) or dose_lps<0.0 or dose_lps>1000000.0 or input_ml>=LIMIT-100000000:
        return false
    for i in rates.size():
        if not is_finite(rates[i]) or absf(rates[i])>1000000.0 or (rates[i]<0.0 and not links[i].reciprocal):
            return false
    tick+=1
    _guard_wet_pairs(source,dose_lps,rates)
    _guard_dynamic_pairs(source,dose_lps)
    var before_step:=stocks.duplicate()
    var quiet_load:=_quiet_wet_load(source,dose_lps)
    var fresh:=PackedInt64Array()
    fresh.resize(profiles.size())
    if streaming_forward:
        fresh=_receive_forward(rates)
        if _cache_edge_open(source,rates):
            fresh[source]+=floori(dose_lps*100.0)
    else:
        for i in range(packets.size()-1,-1,-1):
            var p:=packets[i]
            if p.due>tick or not packet_receivable(p):
                continue
            var ids:=members(p.b)
            if _sum(ids)+int(p.ml)>_vol(ids,_cap(ids)):
                continue
            _distribute(ids,_sum(ids)+int(p.ml))
            delivered_ml+=int(p.ml)
            links[p.edge].delivered_ml+=int(p.ml)
            packets.remove_at(i)
    var staged_out: Dictionary={}
    var staged_in: Dictionary={}
    var moves: Array[Dictionary]=[]
    var order: Array[int]=[]
    for i in links.size():
        order.append(i)
    order.sort_custom(func(a: int,b: int)->bool: return links[a].sill>links[b].sill if links[a].sill!=links[b].sill else a<b)
    for i in order:
        var e:=links[i]
        e.q_lps=0.0
        e["flow_limit"]="SUPERSEDED" if e.has("superseded_by") else "INTERNAL" if e.internal else "NO_REQUEST"
        if e.get("recovery_only",false):
            e.flow_limit="RECOVERY_ONLY"
            continue
        if edge_held(i):
            e.flow_limit="EDIT_PENDING"
            continue
        if e.internal or e.has("superseded_by") or rates[i]==0.0:
            continue
        var requested_rate:=float(rates[i])
        if e.get("wet_saddle",false):
            var native_rate:=INTERFACE.local_rate(e.receipt.shared_section,level(e.a),level(e.b))
            if signf(native_rate)!=signf(requested_rate) or not is_finite(native_rate):
                e.flow_limit="WET_SADDLE_HEAD"
                continue
            requested_rate=signf(native_rate)*minf(absf(native_rate),absf(requested_rate))
        var a: int=e.a if requested_rate>0 else e.b
        var b: int=e.b if requested_rate>0 else e.a
        var ids:=members(a)
        var key:=ids[0]
        if ids.has(b):
            continue
        var available:=_sum(ids)-int(staged_out.get(key,0))
        var floor_m:=maxf(float(e.sill),_split_floor(ids))
        var requested:=absf(requested_rate)*100.0+float(e.remainder)
        var take:=mini(floori(requested),maxi(0,available-_vol(ids,floor_m)))
        e.flow_limit="SOURCE_STOCK_ABOVE_SILL" if take<floori(requested) else "RATING"
        var dest:=members(b)
        var destkey:=dest[0]
        var room_ml:=maxi(0,room(b)-int(staged_in.get(destkey,0)))
        if not streaming_forward or e.reciprocal:
            if room_ml<take:
                e.flow_limit="RECEIVER_ROOM"
            take=mini(take,room_ml)
        if e.reciprocal:
            var before_b:=_sum(dest)+int(staged_in.get(destkey,0))
            var lo:=0
            var hi:=take
            while lo<hi:
                var mid:=lo+((hi-lo+1)>>1)
                if _head(ids,available-mid)>=_head(dest,before_b+mid):
                    lo=mid
                else:
                    hi=mid-1
            if lo<take:
                e.flow_limit="RECIPROCAL_HEAD"
            take=lo
        e.remainder=requested-floor(requested)
        # Supplemental due volume is debited exclusively from the
        # crest through-flow account, not from the physical reservoir.
        var extra:=0
        if a==e.a and cache_edges.get(a,-1)==i and _cache_edge_open(a,rates) and flow_cache[a]>0:
            # Do not dump an arbitrarily large accumulated backlog in
            # one frame. Match observed arriving throughput or nominal Q.
            extra=mini(flow_cache[a],maxi(fresh[a],floori(requested)))
            flow_cache[a]-=extra
            e.cache_sent_ml+=extra
            if extra>0:
                e.flow_limit="CREST_CACHE"
        if take+extra<=0:
            continue
        staged_out[key]=int(staged_out.get(key,0))+take
        staged_in[destkey]=int(staged_in.get(destkey,0))+take+extra
        moves.append({"edge":i,"b":b,"ml":take+extra})
        e.sent_ml+=take+extra
        e.q_lps=float(take+extra)/100.0*signf(requested_rate)
    for key in staged_out:
        var ids:=members(key)
        _distribute(ids,_sum(ids)-int(staged_out[key]))
        _split_at_sill(ids)
    for m in moves:
        var e:=links[m.edge]
        if (streaming_forward and not e.reciprocal) or e.delay>0 or room(m.b)<int(m.ml):
            var travel:=maxi(1,int(e.delay))
            packets.append({"edge":m.edge,"b":m.b,"ml":m.ml,"due":tick+travel,"travel_start":tick,"travel_ticks":travel,"start_fraction":0.0})
        else:
            var ids:=members(m.b)
            _distribute(ids,_sum(ids)+int(m.ml))
            delivered_ml+=int(m.ml)
            e.delivered_ml+=int(m.ml)
    var ask:=dose_lps*100.0+_dose_rem
    var dose:=0 if basin_held(source) else mini(floori(ask),room(source))
    _dose_rem=ask-floor(ask)
    var ids:=members(source)
    if not basin_held(source):
        _distribute(ids,_sum(ids)+dose)
    var accepted_cache:=0
    if floori(ask)>dose and _cache_edge_open(source,rates) and stocks[source]==int(profiles[source].capacity_ml):
        accepted_cache=floori(ask)-dose
        flow_cache[source]+=accepted_cache
    input_ml+=dose+accepted_cache
    blocked_ml+=floori(ask)-dose-accepted_cache
    for i in links.size():
        try_merge(i,before_step)
    _merge_quiet_wet_groups(before_step,rates,quiet_load)
    return conserved()

func replace_profile(i: int,p: Dictionary) -> bool:
    if i<0 or i>=profiles.size() or retired_basins.has(i) or not valid_curve(p):
        return false
    var ids:=members(i)
    var old:=profiles[i]
    var before:=stocks.duplicate()
    var total:=_sum(ids)
    profiles[i]=p.duplicate(true)
    if total+_reserved(ids)>_vol(ids,_cap(ids)) or (ids.size()>1 and _head(ids,total)<=_split_floor(ids)):
        profiles[i]=old
        return false
    if not _distribute(ids,total) or not conserved():
        profiles[i]=old
        stocks=before
        return false
    return true

func groups() -> int:
    var seen: Array[int]=[]
    var n:=0
    for i in profiles.size():
        if not retired_basins.has(i) and not seen.has(i):
            seen.append_array(members(i))
            n+=1
    return n
