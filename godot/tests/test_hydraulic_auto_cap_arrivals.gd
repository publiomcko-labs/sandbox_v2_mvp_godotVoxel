extends "res://tests/test_hydraulic_auto_cap_partition.gd"

# The already accepted routes are injected at the normal connect_receiver
# boundary; the custom runner must prove actual native child ownership.
# These fixtures do not certify a natural Scout run or new mouth geometry.
func _arrival_case(terrain: Node3D,use_native: bool,mode: String)->bool:
    var g:=Geo.new()
    var s:=SESSION.new(g,terrain,0,1)
    var l: RefCounted=s.ledger
    l.streaming_forward=true
    var empty: Array[Dictionary]=[]
    var a: RefCounted=_native(g,false) if use_native else Mock.new(0)
    var donor: RefCounted=_native(g,true) if use_native else Mock.new(3)
    if not is_instance_valid(a) or not is_instance_valid(donor) or s.admit(a,empty,Vector3(-3,.125,.125))!=0 or s.admit(donor,empty,Vector3(40,.125,.125))!=1:
        return false
    var stock:=CURVE.volume_at(l.profiles[0],25.0/16.0)
    var donor_stock:=CURVE.volume_at(l.profiles[1],1.75)
    l.stocks[0]=stock
    l.stocks[1]=donor_stock
    l.input_ml=stock+donor_stock
    var n: Dictionary=s.nodes[1]
    n.base=false
    n.control.model=donor
    n.control.profile=l.profiles[1].duplicate(true)
    n.control.status="READY"
    var right:=Vector3(4.125,.125,.125)
    var left:=Vector3(-4.125,.125,.125)
    if mode=="UNKNOWN":
        left=Vector3(0,1.25,0)
    var rpath:=PackedVector3Array([Vector3(38,.5,0),right])
    var lpath:=PackedVector3Array([Vector3(38,.5,2),Vector3(30,.4,12),Vector3(-4.125,.3,12),left])
    if mode=="DIRTY_NEW":
        rpath=PackedVector3Array([Vector3(38,.5,0),Vector3(.5,.3,0),right])
    if mode=="DIRTY" or mode=="UNKNOWN":
        lpath=PackedVector3Array([Vector3(38,.5,2),left])
    for i in 2:
        var path: PackedVector3Array=rpath if i==0 else lpath
        var section: Dictionary={"anchor":path[0],"control_m":.1,"revision":0,"generation":1}
        n.sections.append(section)
        n.control.sections.append(section.duplicate(true))
        var local:=PackedVector3Array([Vector3(40,.6,i*2),path[0]])
        n.routes.append(local)
        n.control.routes.append(local)
        var key:=Vector2i(1,i)
        s.ports[key]={"state":"SCOUT"}
        if not s.connect_receiver(key,0,path,true,{"scout_method":"FIXTURE_ACCEPTED"}):
            return false
    s._index_basin(1)
    if not l.step(1,0.0,PackedFloat64Array([10.0,20.0])) or l.packets.size()!=2:
        return false
    # Explicit already-arrived waiting account at the same physical
    # endpoint, sourced from real donor stock (no extra input).
    l.stocks[1]-=650
    l.links[0].sent_ml+=650
    l.links[0].waiting_ml=650
    var packets: Array=l.packets.duplicate(true)
    var before: PackedInt64Array=l.stocks.duplicate()
    var sent: Array=[l.links[0].sent_ml,l.links[1].sent_ml]
    var transit: int=l.transit_ml()
    var reads:=g.full_reads
    if not l.conserved() or not _edit(s,g,1,WALL):
        return false
    if mode=="UNKNOWN":
        if not l.basin_held(0) or l.stocks!=before or l.packets!=packets or l.links[0].b!=0 or l.links[1].b!=0 or l.transit_ml()!=transit or not l.conserved():
            return false
        print("HYD AUTO CAP ARRIVAL UNKNOWN PASS native=",use_native," no_partial_commit=true conserved=true")
        s.close()
        return true
    if l.basin_held(0) or s.nodes.size()!=3 or l.stocks[0]+l.stocks[2]!=stock or l.stocks[1]!=before[1] or l.links.size()!=2 or l.links[0].b!=2 or l.links[1].b!=0 or l.transit_ml()!=transit or l.links[0].waiting_ml!=650 or not l.conserved():
        print("arrival partition failed ",s.edit_receipts)
        return false
    if l.history[-1].incoming_attribution.size()!=2 or s.receiver_at(right)!=2 or s.receiver_at(left)!=0 or s.ports[Vector2i(1,0)].edge!=0 or s.ports[Vector2i(1,1)].edge!=1:
        return false
    for i in packets.size():
        var new_p: Dictionary=l.packets[i]
        var old: Dictionary=packets[i]
        if new_p.edge!=old.edge or new_p.ml!=old.ml or new_p.due!=old.due or new_p.travel_start!=old.travel_start or new_p.travel_ticks!=old.travel_ticks or new_p.b!=(2 if old.edge==0 else 0):
            return false
        if new_p.edge==0 and new_p.receiver_lineage[-1].endpoint!=right:
            return false
    if l.edge_held(0)!=(mode=="DIRTY_NEW") or l.edge_held(1)!=(mode=="DIRTY") or l.links[0].receipt.route!=rpath or l.links[1].receipt.route!=lpath or l.links[0].sent_ml!=sent[0] or l.links[1].sent_ml!=sent[1]:
        return false
    var split: PackedInt64Array=l.stocks.duplicate()
    for i in 1000:
        if not l.step(1,0.0,PackedFloat64Array([0.0,0.0])):
            return false
    var right_delivered:=0 if mode=="DIRTY_NEW" else 1650
    var left_delivered:=0 if mode=="DIRTY" else 2000
    if l.stocks[2]!=split[2]+right_delivered or l.stocks[0]!=split[0]+left_delivered or l.stocks[1]!=split[1] or l.transit_ml()!=3650-right_delivered-left_delivered or l.links[0].delivered_ml!=right_delivered or l.links[1].delivered_ml!=left_delivered or g.full_reads!=reads or s.prelaunches!=0 or not l.conserved():
        return false
    print("HYD AUTO CAP ARRIVAL ","NATIVE" if use_native else "FOCAL"," PASS mode=",mode," stock_ml=",stock," waiting_ml=650 packet_ml=3000 delivered_ml=",l.delivered_ml," held_ml=",l.transit_ml()," stable_edge=true stable_due=true no_scout=true full_recaptures=0 conserved=true")
    s.close()
    return true

func _arrival_ledger_guards()->bool:
    var l:=NETWORK.new()
    var parent:=Mock.new(0).storage_profile(0,1)
    var donor:=Mock.new(3).storage_profile(1,1)
    l.add_basin(parent,10000)
    l.add_basin(donor)
    l.held_basins[0]=true
    var path:=PackedVector3Array([Vector3(40,1,0),Vector3(4,.125,0)])
    l.add_link(1,0,0,.1,30,false,{"route":path,"revision":0,"generation":1})
    var c: Array[Dictionary]=[Mock.new(1,1).storage_profile(1,1),Mock.new(2,1).storage_profile(1,1)]
    var valid: Dictionary={0:{"child":1,"endpoint":path[-1],"revision":1,"generation":1,"held":false}}
    var orig:=l.stocks.duplicate()
    var wrong:=valid.duplicate(true)
    wrong[0].endpoint=Vector3.ZERO
    if not l.partition_leaf(0,c,PackedInt64Array([5000,5000]),1,wrong).is_empty() or not l.partition_leaf(0,c,PackedInt64Array([5000,5000]),1,{}).is_empty() or l.stocks!=orig or l.links[0].b!=0:
        return false
    # Reserve more incoming volume than child room, while total parent
    # capacity is sufficient. Non-streaming policy must not weaken.
    l.packets.append({"edge":0,"b":0,"ml":32000,"due":30})
    l.input_ml+=32000
    if not l.partition_leaf(0,c,PackedInt64Array([5000,5000]),1,valid).is_empty() or l.stocks!=orig or l.links[0].b!=0:
        return false
    l.streaming_forward=true
    l.flow_cache[0]=1
    l.input_ml+=1
    if not l.partition_leaf(0,c,PackedInt64Array([5000,5000]),1,valid).is_empty() or l.stocks!=orig or l.links[0].b!=0 or not l.conserved():
        return false
    print("HYD AUTO CAP ARRIVAL GUARDS PASS missing_map=true endpoint_mismatch=true reserved_capacity=true unresolved_cache=true no_partial_commit=true")
    return true

func _run()->void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    var ok:=_arrival_ledger_guards()
    for mode in ["DISJOINT","DIRTY","DIRTY_NEW","UNKNOWN"]:
        ok=ok and _arrival_case(terrain,false,mode)
        if ClassDB.class_exists("DomainSnapshotProbe"):
            ok=ok and _arrival_case(terrain,true,mode)
    if not ok:
        push_error("HYD AUTO CAP ARRIVAL FAIL")
        quit(1)
        return
    quit(0)
