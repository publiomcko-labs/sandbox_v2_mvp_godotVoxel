extends SceneTree
const INDEX=preload("res://scripts/hydraulics/hydraulic_auto_edit_index.gd")
const NETWORK=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
func _initialize() -> void:
    call_deferred("_run")

func _curve() -> Dictionary:
    var curve:=PackedInt64Array()
    for i in range(33):
        curve.append(i*1000)
    return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":0,"generation":1,"origin":Vector3i.ZERO,"size":Vector3i(2,3,2),"floor_ticks":0,"ceiling_ticks":32,"capacity_samples_ml":curve,"capacity_ml":curve[-1]}

func _index_case() -> bool:
    var ix:=INDEX.new()
    var a:=Vector3i(INDEX.BASIN,0,0)
    var b:=Vector3i(INDEX.BASIN,1,0)
    var m:=Vector3i(INDEX.MOUTH,0,0)
    var l:=Vector3i(INDEX.LINK,0,0)
    ix.put(a,[AABB(Vector3(-9,0,-9),Vector3(8,5,8))])
    ix.put(b,[AABB(Vector3(21,0,0),Vector3(4,5,5))])
    ix.put(m,[AABB(Vector3(-2,0,-2),Vector3(2,5,2))])
    ix.put(l,INDEX.route_boxes(PackedVector3Array([Vector3.ZERO,Vector3(12,1,0),Vector3(24,0,0)]),0.5))
    if ix.hits(AABB(Vector3(-7,1,-7),Vector3.ONE))!=[a] or ix.hits(AABB(Vector3(10,0,0),Vector3.ONE))!=[l] or not ix.hits(AABB(Vector3(100,0,0),Vector3.ONE)).is_empty():
        return false
    ix.put(a,[AABB(Vector3(-12,0,-12),Vector3(2,5,2))])
    return ix.hits(AABB(Vector3(-7,1,-7),Vector3.ONE)).is_empty()

func _ledger_case() -> bool:
    var n:=NETWORK.new()
    n.streaming_forward=true
    for i in 4:
        n.add_basin(_curve(),16000 if i==0 else 0)
    n.add_link(0,1,0,0.0,2)
    n.add_link(0,2,1,0.0,2)
    n.add_link(2,3,0,0.0,2)
    if not n.step(0,100.0,PackedFloat64Array([10,10,0])):
        return false
    n.held_edges[0]=true
    n.held_basins[1]=true
    var held_stock:=n.stocks[1]
    var held_sent: int=n.links[0].sent_ml
    for i in 8:
        if not n.step(0,100.0,PackedFloat64Array([10,10,1])):
            return false
    if n.stocks[1]!=held_stock or n.links[0].sent_ml!=held_sent or n.links[0].delivered_ml!=0 or n.links[1].delivered_ml<=0 or n.stocks[3]<=0 or n.transit_ml()<=0:
        return false
    n.held_edges.clear()
    n.held_basins.clear()
    return n.step(0,0.0,PackedFloat64Array([0,0,0])) and n.stocks[1]==held_sent and n.conserved()

func _run() -> void:
    if not _index_case() or not _ledger_case():
        push_error("HYD AUTO EDIT ROUTER FOCAL FAIL")
        quit(1)
        return
    print("HYD AUTO EDIT ROUTER FOCAL PASS spatial=true negative_tiles=true isolated_hold=true in_flight_preserved=true independent_transfer=true conserved=true")
    quit(0)
