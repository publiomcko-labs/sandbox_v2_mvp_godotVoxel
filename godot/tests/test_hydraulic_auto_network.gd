extends SceneTree
const NETWORK=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const INTERFACE=preload("res://scripts/hydraulics/hydraulic_auto_interface.gd")
func check(ok: bool,msg: String) -> bool:
    if not ok:
        push_error("HYD AUTO FAIL "+msg)
        quit(1)
    return ok

func curve(floor_tick: int,cap_tick: int,per_tick: int) -> Dictionary:
    var c:=PackedInt64Array()
    for i in range(cap_tick-floor_tick+1):
        c.append(i*per_tick)
    return {"floor_ticks":floor_tick,"ceiling_ticks":cap_tick,"capacity_samples_ml":c,"capacity_ml":c[-1]}

func streaming_case() -> bool:
    var n:=NETWORK.new()
    n.streaming_forward=true
    n.add_basin(curve(0,64,100000),5000000)
    n.add_basin(curve(0,16,625))
    n.add_basin(curve(-64,32,1000000))
    n.add_link(0,1,0,1.0,2)
    n.add_link(1,2,0,0.25,3)
    # No invented volume or rate on an unvalidated mouth. Due packets
    # are compacted in one per-link waiting account, not lost or frozen
    # upstream. A higher curve then admits arrivals without loss.
    for i in 15:
        if not n.step(0,1000.0,PackedFloat64Array([1000.0,0.0])) or n.links[0].q_lps!=1000.0 or n.cache_total_ml()!=0:
            return false
    if n.stocks[1]!=10000 or n.waiting_total_ml()<=0 or n.packets.size()>2 or not n.conserved():
        return false
    var before:=n.waiting_total_ml()
    if not n.replace_profile(1,curve(0,32,625)) or not n.step(0,1000.0,PackedFloat64Array([1000.0,0.0])) or n.stocks[1]!=20000 or n.waiting_total_ml()!=before+90000:
        return false
    # Real flow cache, separate from storage and transit. The adapter
    # would arm only after a witnessed crest + complete local inventory.
    if not n.arm_cache(1,1) or n.arm_cache(1,0):
        return false
    var max_q:=0.0
    for i in 350:
        if not n.step(0,1000.0,PackedFloat64Array([1000.0,50.0])) or not n.conserved() or n.stocks[1]>20000 or n.packets.size()>5:
            return false
        max_q=maxf(max_q,float(n.links[1].q_lps))
    if n.waiting_total_ml()!=0 or n.links[1].cache_sent_ml<=0 or max_q<=50.0 or max_q>1050.01 or absf(float(n.links[1].q_lps)-1000.0)>0.01:
        return false
    var cache_before:=n.flow_cache[1]
    var sent_before:=int(n.links[1].cache_sent_ml)
    n.cache_edges.clear()
    # Invalidated proof: no more extra discharge. Account preserved
    # and reabsorbed as storage becomes available.
    if not n.step(0,0.0,PackedFloat64Array([0.0,50.0])) or n.links[1].cache_sent_ml!=sent_before or n.flow_cache[1]>cache_before or not n.conserved():
        return false
    return true

# Replay the reported rate imbalance at a smaller scale. Millions of
# waiting mL must not be emitted in a single tick on cache activation.
func crest_backlog_case() -> bool:
    var n:=NETWORK.new()
    n.streaming_forward=true
    n.add_basin(curve(0,64,100000),5000000)
    n.add_basin(curve(0,32,625))
    n.add_basin(curve(-160,32,1000000))
    n.add_link(0,1,0,1.0,2)
    n.add_link(1,2,0,0.25,3)
    var rates:=PackedFloat64Array([1000.0,285.97])
    for i in 40:
        if not n.step(0,1000.0,rates) or not n.conserved():
            return false
    var waiting:=n.waiting_total_ml()
    if waiting<2000000 or n.cache_total_ml()!=0 or not n.arm_cache(1,1):
        return false
    var max_q:=0.0
    for i in 180:
        if not n.step(0,1000.0,rates) or not n.conserved() or n.stocks[1]>int(n.profiles[1].capacity_ml):
            return false
        if absf(float(n.links[0].q_lps)-1000.0)>0.01:
            return false
        max_q=maxf(max_q,float(n.links[1].q_lps))
    var final_q:=float(n.links[1].q_lps)
    if max_q>1285.981 or max_q<1000.0 or absf(final_q-1000.0)>0.011 or n.waiting_total_ml()!=0 or n.cache_total_ml()>100000:
        return false
    print("HYD AUTO CREST BACKLOG FOCAL PASS old_waiting_ml=",waiting," peak_lps=",max_q," final_lps=",final_q," retained_cache_ml=",n.cache_total_ml()," no_bulk_dump=true conserved=true")
    return true

func fractional_case() -> bool:
    var p:=curve(0,17,1000)
    p.ceiling_m=1.038
    p.capacity_samples_ml[-1]=16608
    p.capacity_ml=16608
    var n:=NETWORK.new()
    n.streaming_forward=true
    if not n.add_basin(p,16000)==0 or absf(n.level(0)-1.0)>0.000001 or n.room(0)!=608:
        return false
    if not n.step(0,3.04,PackedFloat64Array()) or n.stocks[0]!=16304 or absf(n.level(0)-1.019)>0.000001:
        return false
    if not n.step(0,3.04,PackedFloat64Array()) or n.stocks[0]!=16608 or absf(n.level(0)-1.038)>0.000001 or n.room(0)!=0:
        return false
    var bad:=p.duplicate(true)
    bad.ceiling_m=1.0
    if NETWORK.valid_curve(bad):
        return false
    bad.ceiling_m=1.063
    if NETWORK.valid_curve(bad):
        return false
    bad.ceiling_m=NAN
    if NETWORK.valid_curve(bad):
        return false
    print("HYD AUTO FRACTIONAL LEDGER FOCAL PASS cap_m=",n.level(0)," exact_capacity_ml=",n.stocks[0]," conserved=",n.conserved())
    return n.conserved()

func reciprocal_pair_case() -> bool:
    var a: Dictionary={"anchor":Vector3(0,1,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"revision":1,"generation":2,"control_m":1.0,"level_m":2.0,"native_rating":{"area_m2":1.0},"native_faces":PackedFloat64Array([0,1,1,1,1,2,1,0,1,1,2,0,2,1])}
    var b:=a.duplicate(true)
    b.forward=-a.forward
    b.normal=-a.normal
    # Opposite diagonal and different native connection activation.
    b.native_faces=PackedFloat64Array([0,1,-1,1,0,2,1.1,-1,1,-1,2,0,2,1.1])
    var shared:=INTERFACE.shared(a,b)
    if shared.is_empty() or absf(float(shared.native_rating.area_m2)-1.0)>0.0001 or INTERFACE.local_rate(shared,1.9,1.3)<=0.0 or INTERFACE.local_rate(shared,1.3,1.9)>=0.0:
        print("R9PAIR FAIL case 9")
        return false
    var smaller:=b.duplicate(true)
    smaller.level_m=1.5
    smaller.native_faces=PackedFloat64Array([0,1,-1,1,0,1.5,1.1,-1,1,-1,1.5,0,1.5,1.1])
    smaller.native_rating.area_m2=0.5
    if INTERFACE.shared(a,smaller).is_empty():
        print("R9PAIR FAIL case 15")
        return false
    smaller.native_faces=PackedFloat64Array([0,1,-1,1,0,1.5,1.1])
    smaller.native_rating.area_m2=0.25
    if not INTERFACE.shared(a,smaller).is_empty():
        print("R9PAIR FAIL case 19")
        return false
    var n:=NETWORK.new()
    n.streaming_forward=true
    var p:=curve(0,64,1000)
    n.add_basin(p,58000)
    n.add_basin(p)
    var f:=n.add_link(0,1,0,1.0,5)
    var r:=n.add_link(1,0,0,1.0,7)
    if not n.step(0,0.0,PackedFloat64Array([280.0,0.0])):
        return false
    for i in 5:
        if not n.step(0,0.0,PackedFloat64Array([0.0,0.0])):
            return false
    if not n.step(0,0.0,PackedFloat64Array([10.0,2.0])):
        print("R9PAIR FAIL case 28")
        return false
    var pending:=n.transit_ml()
    if pending<=0 or not n.reconcile_links(f,r,shared,0,b) or n.transit_ml()!=pending or n.links[r].superseded_by!=f or not n.links[f].reciprocal or n.links.size()!=2 or n.try_merge(f):
        print("R9PAIR FAIL case 31")
        return false
    for tick in 500:
        var q:=clampf((n.level(0)-n.level(1))*200.0,-100.0,100.0)
        if not n.step(0,0.0,PackedFloat64Array([q,0.0])):
            print("R9PAIR FAIL case 35")
            return false
        if n.groups()==1:
            break
    if n.groups()!=1 or n.transit_ml()!=0 or n.history.size()!=1 or n.links[r].delivered_ml<=0 or n.links[r].sent_ml!=200 or not n.conserved():
        print("R9PAIR FAIL case 39")
        return false
    print("HYD AUTO RECIPROCAL PAIR FOCAL PASS common_aperture=true mixed_triangulation=true unequal_cap=true partial_rejected=true legacy_packets=",pending," merge_history=true conserved=true")
    return true


func reciprocal_merge_cap_case() -> bool:
    var n:=NETWORK.new()
    var p:=curve(0,64,1000)
    if n.add_basin(p,48000)!=0 or n.add_basin(p)!=1 or not n.step(1,480.0,PackedFloat64Array()):
        return false
    var e:=n.add_link(0,1,0,1.0,0,true,{"shared_section":{"level_m":2.0}})
    if e<0 or n.try_merge(e) or n.groups()!=2 or not n.conserved():
        return false
    n.links[e].receipt.shared_section.level_m=3.5
    if not n.try_merge(e) or n.groups()!=1 or n.history.size()!=1 or not n.conserved():
        return false
    print("HYD AUTO RECIPROCAL MERGE CAP FOCAL PASS above_common_cap_rejected=true after_observed_cap_accepted=true history_preserved=true conserved=true")
    return true

func dynamic_fixture(width: float=2.0,stale: bool=false) -> RefCounted:
    var n:=NETWORK.new()
    n.streaming_forward=true
    var a:=curve(0,48,10000000)
    var b:=curve(0,48,20000000)
    for p in [a,b]:
        p.partitioned_control=true
        p.revision=1
        p.generation=2
    n.add_basin(a,289600000) # 1.81 m
    n.add_basin(b)
    for i in 5:
        n.step(1,1000000.0,PackedFloat64Array())
    n.step(1,728000.0,PackedFloat64Array()) # 572800000 mL -> 1.79 m
    var section: Dictionary={"anchor":Vector3(0,1,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"revision":1,"generation":2,"control_m":1.0,"level_m":3.0,"native_rating":{"area_m2":width*2.0},"native_faces":PackedFloat64Array([0,1,width,1,width,3,1,0,1,width,3,0,3,1])}
    var opposite:=section.duplicate(true)
    opposite.forward=-section.forward
    opposite.normal=-section.normal
    opposite.native_faces=PackedFloat64Array([0,1,-width,1,-width,3,1,0,1,-width,3,0,3,1])
    var shared:=INTERFACE.shared(section,opposite)
    if stale:
        shared.revision=2
    var e:=n.add_link(0,1,0,1.0,0,true,{"shared_section":shared})
    n.links[e].dynamic_terminal_observed=true
    return n

func dynamic_step(n: RefCounted,feed: float) -> bool:
    var e: Dictionary=n.links[0]
    var q:=0.0 if e.internal else INTERFACE.local_rate(e.receipt.shared_section,n.level(0),n.level(1))
    return n.step(0,feed,PackedFloat64Array([q]))

func dynamic_merge_case() -> bool:
    var n:=dynamic_fixture()
    var before_head: float=n.level(0)-n.level(1)
    var accepted:=false
    for i in 30:
        if not dynamic_step(n,1000.0) or not n.conserved():
            return false
        if n.links[0].internal:
            accepted=true
            break
    if not accepted or n.groups()!=1 or n.history.size()!=1 or not n.links[0].has("dynamic_merge"):
        print("DYNAMIC FAIL merge ",n.level(0)," ",n.level(1)," ",n.history.size())
        return false
    var proof: Dictionary=n.links[0].dynamic_merge.duplicate(true)
    if absf(float(proof.head_a_m)-float(proof.head_b_m))<=NETWORK.HEAD_EPS or absf(float(proof.required_lps))>float(proof.capacity_ab_lps) or n.history[0].interface.dynamic_merge!=proof:
        return false
    var prior: int=n.input_ml
    var sent:=int(n.links[0].sent_ml)
    var stock_b: int=n.stocks[1]
    for i in 20:
        if not dynamic_step(n,1000.0) or not n.links[0].internal or not n.conserved():
            print("DYNAMIC FAIL maintain ",i," ",n.history.size())
            return false
    if n.input_ml!=prior+2000000 or n.stocks[1]<=stock_b or n.links[0].sent_ml!=sent or absf(n.level(0)-n.level(1))>0.000001:
        return false
    # A feed too large for the observed aperture restores independent
    # leaf stocks BEFORE admitting the dose; no bypass or historic reset.
    var pre: PackedInt64Array=n.stocks.duplicate()
    if not dynamic_step(n,100000.0) or n.groups()!=2 or n.history.size()!=2 or n.history[-1].kind!="SPLIT" or n.history[-1].leaves[0].stock_ml!=pre[0] or n.history[-1].leaves[1].stock_ml!=pre[1] or n.stocks[1]!=pre[1] or not n.conserved():
        return false
    # Narrow, stale, or uncertified terminal evidence cannot merge the
    # same head pair merely because both waterlines are close.
    for mode in ["NARROW","STALE","UNRESOLVED"]:
        var bad:=dynamic_fixture(0.01 if mode=="NARROW" else 2.0,mode=="STALE")
        if mode=="UNRESOLVED":
            bad.links[0].dynamic_terminal_observed=false
        for i in 20:
            if not dynamic_step(bad,1000.0) or not bad.conserved() or bad.groups()!=2:
                print("DYNAMIC FAIL guard ",mode)
                return false
    var changed:=dynamic_fixture()
    for i in 30:
        if not dynamic_step(changed,1000.0):
            return false
        if changed.groups()==1:
            break
    if changed.groups()!=1:
        return false
    changed.add_basin(curve(0,48,1000000))
    changed.add_link(1,2,1,1.0,5)
    if not changed.step(0,1000.0,PackedFloat64Array([0.0,0.0])) or changed.groups()!=3 or changed.history[-1].kind!="SPLIT" or not changed.conserved():
        return false
    print("HYD AUTO DYNAMIC MERGE FOCAL PASS head_before_m=",before_head," required_lps=",proof.required_lps," available_lps=",proof.capacity_ab_lps," error_m=",proof.head_error_m," continuous_feed=true narrow_stale_unresolved_rejected=true demand_and_topology_split=true retained_stock=true no_fake_link_delivery=true conserved=true")
    return true

func _initialize() -> void:
    if not check(reciprocal_pair_case() and reciprocal_merge_cap_case() and fractional_case() and dynamic_merge_case(),"reciprocal pair and fractional terminal ledger"):
        return
    if not check(streaming_case(),"forward arrival/cache/geometry expansion"):
        return
    if not check(crest_backlog_case(),"crest backlog controlled drain"):
        return
    print("HYD AUTO STREAMING CACHE FOCAL PASS no_receiver_throttle=true pending_separate=true curve_growth=true crest_extra=true bounded_pacing=true invalidation=true conserved=true")
    var high:=NETWORK.new()
    var big:=curve(0,64,100000)
    high.add_basin(big,5000000)
    high.add_basin(big)
    high.add_link(0,1,0,1.0,2)
    if not check(high.step(0,1000.0,PackedFloat64Array([2500.0])) and high.links[0].q_lps==2500.0 and high.links[0].sent_ml==250000 and high.stocks[0]==4850000 and high.conserved(),"flow exceeds source without mass creation"):
        return
    if not check(high.links[0].flow_limit=="RATING","rating not source cap"):
        return
    var full:=NETWORK.new()
    full.add_basin(big,5000000)
    full.add_basin(curve(0,16,625))
    full.add_link(0,1,0,1.0,2)
    if not check(full.step(0,1000.0,PackedFloat64Array([2500.0])) and full.links[0].q_lps==100.0 and full.links[0].flow_limit=="RECEIVER_ROOM" and full.conserved(),"receiver room not 1000 cap"):
        return
    print("HYD AUTO UNCAPPED LINK FOCAL PASS source_lps=1000 sent_lps=2500 receiver_limited_lps=100 conserved=true")
    var n:=NETWORK.new()
    var p:=curve(0,64,1000)
    if not check(n.add_basin(p,14000)==0,"initial"):
        return
    if not check(n.due_before_spill(0,1.0,100.0,1.0) and n.level(0)<1.0,"anticipation"):
        return
    for i in range(1,4):
        if not check(n.add_basin(p)==i,"receiver"):
            return
    n.add_link(0,1,0,1.0,3)
    n.add_link(0,2,1,1.0,5)
    n.add_link(1,3,0,0.5,2)
    n.add_link(2,3,0,0.5,2)
    if not check(n.add_link(0,2,1,1.0,2)==-1,"duplicate"):
        return
    for i in range(120):
        if not check(n.step(0,10.0,PackedFloat64Array([3.0,4.0,2.0,3.0])),"diamond"):
            return
    if not check(n.links[2].delivered_ml>0 and n.links[3].delivered_ml>0 and n.transit_ml()>0 and n.stocks[3]>0 and n.groups()==4,"convergence not merge"):
        return
    if not check(not n.cascade_chain().is_empty() and n.cascade_chain().basins.size()==3,"three distinct delivered leaves"):
        return
    var back:=NETWORK.new()
    back.add_basin(p,32000)
    back.add_basin(p)
    back.add_basin(p)
    back.add_link(0,1,0,1.0,1)
    back.add_link(1,0,0,0.1,1)
    back.add_link(1,2,1,0.1,1)
    # A real return flow alone does not certify A -> B -> C.
    for i in 50:
        if not check(back.step(0,0.0,PackedFloat64Array([1.0,1.0,0.0])),"return"):
            return
    if not check(back.links[0].delivered_ml>=1000 and back.links[1].delivered_ml>=1000 and back.cascade_chain().is_empty(),"reject two-basin return"):
        return
    for i in 60:
        if not check(back.step(0,0.0,PackedFloat64Array([1.0,0.0,1.0])),"third receiver"):
            return
    if not check(back.cascade_chain().basins==[1,2,3] and back.conserved(),"distinct forward cascade"):
        return
    print("HYD AUTO CASCADE CHAIN FOCAL PASS three_distinct=true return_rejected=true delivered_ml=",back.cascade_chain().delivered_ml," conserved=true")
    print("HYD AUTO DIAMOND FOCAL PASS input_ml=",n.input_ml," transit_ml=",n.transit_ml()," delivered_ml=",n.delivered_ml," conserved=",n.conserved())
    if not check(n.extended_cascade_chain().is_empty() and back.extended_cascade_chain().is_empty(),"reject diamond and returns as four leaves"):
        return
    back.add_basin(p)
    back.add_link(2,3,0,0.1,3)
    for i in 160:
        if not check(back.step(0,2.0,PackedFloat64Array([1.0,0.0,1.0,0.5])),"fourth receiver"):
            return
    var extended:=back.extended_cascade_chain()
    if not check(extended.get("basins")==[1,2,3,4] and back.conserved(),"four distinct delivered leaves"):
        return
    print("HYD AUTO EXTENDED CASCADE FOCAL PASS chain=",extended," diamond_rejected=true return_rejected=true conserved=true")
    var m:=NETWORK.new()
    m.add_basin(p,0)
    m.add_basin(p)
    m.add_basin(p)
    var a:=m.add_link(0,1,0,1.0,0,true,{"mouth_id":"A-B"})
    var b:=m.add_link(1,2,0,2.0,0,true,{"mouth_id":"B-C"})
    for i in 1200:
        var rates:=PackedFloat64Array([clampf((m.level(0)-m.level(1))*200.0,-50.0,50.0),clampf((m.level(1)-m.level(2))*200.0,-50.0,50.0)])
        if not check(m.step(0,2.0,rates),"merge fill"):
            return
        if m.groups()==1 and m.level(0)>2.5:
            break
    if not check(m.groups()==1 and m.links[a].internal and m.links[b].internal and m.history.size()==2,"merges"):
        return
    var joined:=m.input_ml
    var archived:=m.history[0].duplicate(true)
    # Revalidated new outlet (edit receipt abstracted here); original leaf
    # identity is the destination of every packet and owner of the drain.
    var d:=m.add_basin(curve(-32,64,10000))
    var drain:=m.add_link(0,d,1,0.5,3,false,{"mouth_id":"new_lower_outlet"})
    var first_split:=false
    for i in 1000:
        if not check(m.step(0,0.0,PackedFloat64Array([0.0,0.0,50.0])),"drawdown"):
            return
        if m.groups()==3 and not first_split:
            first_split=true
            if not check(not m.links[b].internal and m.links[a].internal and absf(m.level(2)-2.0)<0.001,"high saddle split"):
                return
        if m.groups()==4:
            break
    if not check(first_split and m.groups()==4 and m.history.size()==4 and m.history[0]==archived and m.links[drain].b==d and m.links[a].a==0 and m.links[b].b==2 and absf(m.level(1)-1.0)<0.001 and m.input_ml==joined and m.conserved(),"split history"):
        return
    for i in 1200:
        var rates:=PackedFloat64Array([clampf((m.level(0)-m.level(1))*200.0,-50.0,50.0),clampf((m.level(1)-m.level(2))*200.0,-50.0,50.0),0.0])
        if not check(m.step(0,2.0,rates),"refill"):
            return
        if m.groups()==2 and m.level(0)>2.5:
            break
    if not check(m.groups()==2 and m.history.size()==6 and m.history[0]==archived and bytes_to_var(var_to_bytes(m.history))==m.history and m.conserved(),"remerge and history serialization"):
        return
    print("HYD AUTO REMERGE FOCAL PASS history=",m.history.size()," history_serialized=true conserved=true")
    print("HYD AUTO REVERSIBLE MERGE FOCAL PASS history=",m.history.size()," partial_split=true stable_ids=true original_curves=true input_ml=",m.input_ml," receiver_ml=",m.stocks[d]," transit_ml=",m.transit_ml()," conserved=",m.conserved())
    var sa: Dictionary={"anchor":Vector3(0,1,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"revision":1,"generation":2,"control_m":1.0,"level_m":2.0,"native_rating":{"area_m2":0.5},"native_faces":PackedFloat64Array([0,1,1,1,0,2,1])}
    var sb:=sa.duplicate(true)
    sb.forward=-sa.forward
    sb.normal=-sa.normal
    sb.native_faces=PackedFloat64Array([0,1,-1,1,0,2,1])
    if not check(INTERFACE.reciprocal(sa,sb),"receipt match"):
        return
    sb.anchor=Vector3(0.1,1,0)
    if not check(not INTERFACE.reciprocal(sa,sb),"reject different plane"):
        return
    print("HYD AUTO INTERFACE FOCAL PASS exact_match=true displaced_rejected=true")
    quit(0)
