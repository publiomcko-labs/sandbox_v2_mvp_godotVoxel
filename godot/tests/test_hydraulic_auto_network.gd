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

func _initialize() -> void:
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
