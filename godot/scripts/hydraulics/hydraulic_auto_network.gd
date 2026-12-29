extends RefCounted
# Single integer-mL ledger; physical leaf IDs and links are never destroyed
# by equalization. A group is the connected component of wet internal cuts.
const CURVE=preload("res://scripts/hydraulics/hydraulic_backwater_control.gd")
const DT:=0.1
const HEAD_EPS:=0.002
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

static func valid_curve(p: Dictionary) -> bool:
    var c: PackedInt64Array=p.get("capacity_samples_ml",PackedInt64Array())
    if c.size()<2 or c[0]!=0 or c[-1]<=0 or c[-1]>LIMIT or int(p.get("ceiling_ticks",0))-int(p.get("floor_ticks",0))+1!=c.size() or c[-1]!=int(p.get("capacity_ml",-1)):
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
    input_ml+=initial
    return profiles.size()-1

func add_link(a: int,b: int,port: int,sill: float,delay: int,reciprocal: bool=false,receipt: Dictionary={}) -> int:
    if a<0 or a>=profiles.size() or b<0 or b>=profiles.size() or a==b or port<0 or not is_finite(sill) or delay<0 or (reciprocal and delay!=0):
        return -1
    for e in links:
        if e.a==a and e.port==port:
            return -1
    links.append({"a":a,"b":b,"port":port,"sill":sill,"delay":delay,"reciprocal":reciprocal,"internal":false,"q_lps":0.0,"sent_ml":0,"delivered_ml":0,"remainder":0.0,"receipt":receipt.duplicate(true)})
    return links.size()-1

# Qualification, not a simulation rule: require two actual forward
# deliveries A -> B -> C across three distinct leaf IDs. A return to A,
# empty preview, packets in flight or reciprocal aggregate counters alone
# cannot certify the real cascade. One litre per edge avoids a 1 mL pass.
func cascade_chain(source: int=0,minimum_ml: int=CASCADE_MIN_DELIVERED_ML) -> Dictionary:
    var reached: Dictionary={}
    for i in links.size():
        var e:=links[i]
        if e.a==source and not e.reciprocal and e.delivered_ml>=minimum_ml:
            reached[e.b]=i
    for i in links.size():
        var e:=links[i]
        if not e.reciprocal and reached.has(e.a) and e.b!=source and e.b!=e.a and e.delivered_ml>=minimum_ml:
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
        if e.reciprocal or e.delivered_ml<minimum_ml:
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
    return total

func conserved() -> bool:
    var total:=transit_ml()
    for i in stocks.size():
        if stocks[i]<0 or stocks[i]>int(profiles[i].capacity_ml):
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
        h=minf(h,float(profiles[i].ceiling_ticks)/16.0)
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
        if ids.has(int(p.b)):
            total+=int(p.ml)
    return total

func room(i: int) -> int:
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

func try_merge(edge: int) -> bool:
    var e:=links[edge]
    if e.internal or not e.reciprocal or e.delay!=0:
        return false
    for packet in packets:
        if packet.edge==edge:
            return false
    var a:=members(e.a)
    var b:=members(e.b)
    if a.has(int(e.b)):
        if level(e.a)>float(e.sill)+HEAD_EPS:
            e.internal=true
        return false
    var ha:=_head(a,_sum(a))
    var hb:=_head(b,_sum(b))
    if minf(ha,hb)<=float(e.sill)+HEAD_EPS or absf(ha-hb)>HEAD_EPS:
        return false
    var ids:=a.duplicate()
    ids.append_array(b)
    ids.sort()
    var total:=_sum(ids)
    if total+_reserved(ids)>_vol(ids,_cap(ids)):
        return false
    var h:=_head(ids,total)
    if h<=maxf(float(e.sill),maxf(_split_floor(a),_split_floor(b)))+HEAD_EPS:
        return false
    var before:=stocks.duplicate()
    if not _distribute(ids,total):
        stocks=before
        return false
    e.internal=true
    e.q_lps=0.0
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
    if source<0 or source>=profiles.size() or rates.size()!=links.size() or not is_finite(dose_lps) or dose_lps<0.0 or dose_lps>1000000.0 or input_ml>=LIMIT-100000000:
        return false
    for i in rates.size():
        if not is_finite(rates[i]) or absf(rates[i])>1000000.0 or (rates[i]<0.0 and not links[i].reciprocal):
            return false
    tick+=1
    for i in range(packets.size()-1,-1,-1):
        var p:=packets[i]
        if p.due>tick:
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
        e["flow_limit"]="INTERNAL" if e.internal else "NO_REQUEST"
        if e.internal or rates[i]==0.0:
            continue
        var a: int=e.a if rates[i]>0 else e.b
        var b: int=e.b if rates[i]>0 else e.a
        var ids:=members(a)
        var key:=ids[0]
        if ids.has(b):
            continue
        var available:=_sum(ids)-int(staged_out.get(key,0))
        var floor_m:=maxf(float(e.sill),_split_floor(ids))
        var requested:=absf(rates[i])*100.0+float(e.remainder)
        var take:=mini(floori(requested),maxi(0,available-_vol(ids,floor_m)))
        e.flow_limit="SOURCE_STOCK_ABOVE_SILL" if take<floori(requested) else "RATING"
        var dest:=members(b)
        var destkey:=dest[0]
        var room_ml:=maxi(0,room(b)-int(staged_in.get(destkey,0)))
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
        if take<=0:
            continue
        staged_out[key]=int(staged_out.get(key,0))+take
        staged_in[destkey]=int(staged_in.get(destkey,0))+take
        moves.append({"edge":i,"b":b,"ml":take})
        e.sent_ml+=take
        e.q_lps=float(take)/100.0*signf(rates[i])
    for key in staged_out:
        var ids:=members(key)
        _distribute(ids,_sum(ids)-int(staged_out[key]))
        _split_at_sill(ids)
    for m in moves:
        var e:=links[m.edge]
        if e.delay>0 or room(m.b)<int(m.ml):
            packets.append({"edge":m.edge,"b":m.b,"ml":m.ml,"due":tick+maxi(1,int(e.delay))})
        else:
            var ids:=members(m.b)
            _distribute(ids,_sum(ids)+int(m.ml))
            delivered_ml+=int(m.ml)
            e.delivered_ml+=int(m.ml)
    var ask:=dose_lps*100.0+_dose_rem
    var dose:=mini(floori(ask),room(source))
    _dose_rem=ask-floor(ask)
    var ids:=members(source)
    _distribute(ids,_sum(ids)+dose)
    input_ml+=dose
    blocked_ml+=floori(ask)-dose
    for i in links.size():
        try_merge(i)
    return conserved()

func replace_profile(i: int,p: Dictionary) -> bool:
    if i<0 or i>=profiles.size() or not valid_curve(p):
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
        if not seen.has(i):
            seen.append_array(members(i))
            n+=1
    return n
