extends RefCounted
# Bounded adjacent-control graph. All interfaces have the same measured
# crest/limit in this delivery. Stable geometric IDs are never reassigned.
# An observed unresolved outlet gates the next tick until admission.
const BACK=preload("res://scripts/hydraulics/hydraulic_backwater_rating.gd")
const CURVE=preload("res://scripts/hydraulics/hydraulic_backwater_control.gd")
const DT:=0.1
const MAX_ML:=1000000000000
const MAX_NODES:=8
const HEAD_EPS:=0.0005
const Q_EPS:=5.0
var _profiles: Array[Dictionary]=[]
var _edges: Array[Dictionary]=[]
var _frontier: Dictionary={}
var _stocks:=PackedInt64Array()
var _revision: int
var _generation: int
var _crest: float
var _source_identity:=1
var _source_group:=1
var _input:=0
var _tick:=0
var _last: Dictionary={}
var _merged: Dictionary={}
var _merged_stock:=0
var _history: Dictionary={}

func _valid_profile(p: Dictionary) -> bool:
    var c: PackedInt64Array=p.get("capacity_samples_ml",PackedInt64Array())
    if p.get("status")!="OBSERVED_PROFILE" or not p.get("partitioned_control",false) or p.get("authorized",true) or p.get("certified",true) or p.get("revision")!=_revision or p.get("generation")!=_generation or c.size()<2 or c.size()>513 or c[0]!=0 or c[-1]<=0 or c[-1]>MAX_ML/MAX_NODES or p.get("capacity_ml")!=c[-1] or int(p.get("ceiling_ticks",-1))!=int(p.get("floor_ticks",0))+c.size()-1 or float(p.floor_ticks)/16.0>=_crest or float(p.ceiling_ticks)/16.0!=_crest+0.5:
        return false
    for j in range(1,c.size()):
        if c[j]<c[j-1]:
            return false
    return true

func _valid_section(section: Dictionary) -> bool:
    var c: Vector3=section.get("crest",Vector3.INF)
    return c.is_finite() and c.y==_crest and BACK.evaluate(section,_crest+0.5,_crest,_revision,_generation).get("status")=="OBSERVED_LOCAL_EXCHANGE"

func _valid_edge(e: Dictionary,n: int) -> bool:
    var a:=int(e.get("a",-1))
    var b:=int(e.get("b",-1))
    return a>=0 and a<n and b>=0 and b<n and a!=b and _valid_section(e.get("section",{}))

func _duplicate_section(edges: Array[Dictionary],section: Dictionary) -> bool:
    for e in edges:
        if e.section.crest==section.crest:
            return true
    return false

func begin(profiles: Array[Dictionary],edges: Array[Dictionary],initial: PackedInt64Array,frontier: Dictionary,revision: int,generation: int,source_identity: int=1,source_group: int=1) -> bool:
    if not _profiles.is_empty() or profiles.size()<2 or profiles.size()>=MAX_NODES or profiles.size()!=initial.size() or edges.is_empty() or edges.size()>16 or revision<0 or generation<=0 or source_identity<=0 or source_group<=0 or source_group>=MAX_ML:
        return false
    var c: Vector3=edges[0].get("section",{}).get("crest",Vector3.INF)
    if not c.is_finite():
        return false
    _crest=c.y
    _revision=revision
    _generation=generation
    var accepted: Array[Dictionary]=[]
    var total:=0
    for i in range(profiles.size()):
        if not _valid_profile(profiles[i]) or initial[i]<0 or initial[i]>int(profiles[i].capacity_ml):
            return false
        total+=initial[i]
    for e in edges:
        if not _valid_edge(e,profiles.size()) or _duplicate_section(accepted,e.section):
            return false
        accepted.append(e)
    # Connected initial topology, no disconnected accounts.
    if not _connected(accepted,profiles.size()):
        return false
    var f:=int(frontier.get("a",-1))
    if f<0 or f>=profiles.size() or not _valid_section(frontier.get("section",{})) or _duplicate_section(accepted,frontier.section):
        return false
    _profiles=profiles.duplicate(true)
    _edges=edges.duplicate(true)
    _stocks=initial.duplicate()
    _frontier=frontier.duplicate(true)
    _input=total
    _source_identity=source_identity
    _source_group=source_group
    return true

func _connected(edges: Array[Dictionary],n: int) -> bool:
    var reached: Dictionary={0:true}
    for i in range(n):
        for e in edges:
            if reached.has(e.a) or reached.has(e.b):
                reached[e.a]=true
                reached[e.b]=true
    return reached.size()==n

func _levels(stocks: PackedInt64Array) -> PackedFloat64Array:
    var h:=PackedFloat64Array()
    for i in range(_profiles.size()):
        h.append(CURVE.level_at(_profiles[i],stocks[i]))
    return h

func due() -> bool:
    return not _frontier.is_empty() and _stocks[int(_frontier.a)]>=CURVE.volume_at(_profiles[int(_frontier.a)],_crest)

# Only the pinned observed outlet may become a link. The geometry producer
# verifies reciprocal nonoverlapping SDF models first. No input, tick,
# preexisting stock, or stable source ID changes during the transaction.
func append_receiver(source: int,section: Dictionary,profile: Dictionary,revision: int,generation: int) -> bool:
    if revision!=_revision or generation!=_generation or not _merged.is_empty() or _profiles.size()>=MAX_NODES or not due() or source!=int(_frontier.a) or section!=_frontier.section or not _valid_profile(profile):
        return false
    _edges.append({"a":source,"b":_profiles.size(),"section":section.duplicate(true)})
    _profiles.append(profile.duplicate(true))
    _stocks.append(0)
    _frontier={}
    _last={}
    return true

func _trial(staged: PackedInt64Array,moved: PackedInt64Array) -> PackedInt64Array:
    var candidate:=staged.duplicate()
    var donors: Dictionary={}
    for i in range(_edges.size()):
        var e: Dictionary=_edges[i]
        candidate[e.a]-=moved[i]
        candidate[e.b]+=moved[i]
        if moved[i]!=0:
            donors[e.a if moved[i]>0 else e.b]=true
    for i in range(candidate.size()):
        if candidate[i]<0 or candidate[i]>int(_profiles[i].capacity_ml) or (donors.has(i) and candidate[i]<CURVE.volume_at(_profiles[i],_crest)):
            return PackedInt64Array()
    var h:=_levels(candidate)
    for i in range(_edges.size()):
        var e: Dictionary=_edges[i]
        if float(moved[i])*(h[e.a]-h[e.b])< -0.000000001:
            return PackedInt64Array()
    return candidate

func step(dose_ml: int,revision: int,generation: int,source: int=0) -> bool:
    if _profiles.is_empty() or revision!=_revision or generation!=_generation or source!=0 or dose_ml<0 or dose_ml>MAX_ML-_input:
        return false
    if not _merged.is_empty():
        if dose_ml>int(_merged.capacity_ml)-_merged_stock:
            return false
        _merged_stock+=dose_ml
        _input+=dose_ml
        _tick+=1
        return true
    if due() or dose_ml>int(_profiles[0].capacity_ml)-_stocks[0]:
        return false
    var staged:=_stocks.duplicate()
    staged[0]+=dose_ml
    var h:=_levels(staged)
    var desired:=PackedInt64Array()
    var free:=PackedFloat64Array()
    var regimes:=PackedStringArray()
    for e in _edges:
        var r:=BACK.evaluate(e.section,h[e.a],h[e.b],revision,generation)
        if r.get("status")!="OBSERVED_LOCAL_EXCHANGE":
            return false
        desired.append(int(float(r.q_lps)*DT*1000.0))
        free.append(float(r.free_lps))
        regimes.append(str(r.regime))
    var moved:=desired.duplicate()
    var after:=_trial(staged,moved)
    for i in range(64):
        if not after.is_empty():
            break
        for j in range(moved.size()):
            moved[j]=int(float(moved[j])*0.5)
        after=_trial(staged,moved)
    if after.is_empty() or _sum(after)!=_input+dose_ml:
        return false
    var q:=PackedFloat64Array()
    for amount in moved:
        q.append(float(amount)/(DT*1000.0))
    _stocks=after
    _input+=dose_ml
    _tick+=1
    _last={"q_lps":q,"free_lps":free,"regimes":regimes,"moved_ml":moved,"limited":moved!=desired}
    return true

static func _sum(values: PackedInt64Array) -> int:
    var total:=0
    for v in values:
        total+=v
    return total

func can_merge() -> bool:
    if _profiles.is_empty() or not _merged.is_empty() or not _frontier.is_empty() or not _connected(_edges,_profiles.size()) or _last.get("q_lps",PackedFloat64Array()).size()!=_edges.size():
        return false
    var h:=_levels(_stocks)
    var low:=INF
    var high:=-INF
    for level in h:
        low=minf(low,level)
        high=maxf(high,level)
    if low<=_crest or high-low>HEAD_EPS:
        return false
    for j in range(_edges.size()):
        if absf(float(_last.q_lps[j]))>Q_EPS:
            return false
    return true

# A single connected, nearly hydrostatic component. Keep all cut geometry
# as disjoint child pieces (no native coalesce of partitioned models).
# Sum capacity curves on the same 1/16m lattice; never add water twice.
func merge_all(revision: int,generation: int) -> bool:
    if revision!=_revision or generation!=_generation or not can_merge():
        return false
    var floor_tick:=int(_profiles[0].floor_ticks)
    var cap_tick:=int(_profiles[0].ceiling_ticks)
    for p in _profiles:
        floor_tick=mini(floor_tick,int(p.floor_ticks))
        if p.ceiling_ticks!=cap_tick:
            return false
    var curve:=PackedInt64Array()
    for t in range(floor_tick,cap_tick+1):
        var amount:=0
        for p in _profiles:
            amount+=CURVE.volume_at(p,float(t)/16.0)
        curve.append(amount)
    var total:=_sum(_stocks)
    var joined: Dictionary={"floor_ticks":floor_tick,"ceiling_ticks":cap_tick,"capacity_samples_ml":curve,"capacity_ml":curve[-1]}
    if total!=_input or total>curve[-1] or CURVE.level_at(joined,total)<=_crest:
        return false
    var members:=PackedInt32Array()
    for j in range(_profiles.size()):
        members.append(j)
    _history={"member_ids":members,"child_stocks_ml":_stocks.duplicate(),"retired_edges":_edges.duplicate(true),"source_identity":_source_identity,"group_id":maxi(_profiles.size()+1,_source_group+1),"merge_tick":_tick,"merged_ml":total}
    _merged=joined
    _merged_stock=total
    _edges.clear()
    _last={}
    return true

func state() -> Dictionary:
    var merged:=not _merged.is_empty()
    var stocks:=PackedInt64Array([_merged_stock]) if merged else _stocks.duplicate()
    var levels:=PackedFloat64Array()
    if merged:
        levels.resize(_profiles.size())
        levels.fill(CURVE.level_at(_merged,_merged_stock))
    else:
        levels=_levels(_stocks)
    return {"stock_ml":stocks,"levels":levels,"input_ml":_input,"tick":_tick,"last":_last.duplicate(true),"conserved":_sum(stocks)==_input,"authorized":false,"certified":false,"transit_ml":0,"pending_ml":0,"frontier_due":false if merged or _profiles.is_empty() else due(),"frontier":_frontier.duplicate(true),"edge_count":_edges.size(),"account_count":stocks.size(),"source_identity":_source_identity,"source_group":_history.group_id if merged else _source_group,"merge_history":_history.duplicate(true),"merged_capacity_ml":_merged.get("capacity_ml",0)}
