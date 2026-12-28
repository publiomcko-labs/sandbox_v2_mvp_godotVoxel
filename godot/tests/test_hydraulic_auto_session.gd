extends SceneTree
const SESSION=preload("res://scripts/hydraulics/hydraulic_auto_session.gd")
class Geo extends RefCounted:
    var revision:=0
    func _generation_matches(g: int) -> bool:
        return g==1
class Model extends RefCounted:
    var id: int
    func _init(n: int) -> void:
        id=n
    func water_overlaps(other: RefCounted) -> bool:
        return other.id==id
    func water_contains(_r: int,_g: int,point: Vector3) -> bool:
        return absf(point.x-id*10.0)<1.0
    func storage_profile(_r: int,_g: int) -> Dictionary:
        var curve:=PackedInt64Array()
        for k in 65:
            curve.append(k*1000)
        return {"status":"OBSERVED_STORAGE","authorized":false,"certified":false,"revision":0,"generation":1,"origin":Vector3i(0,0,0),"size":Vector3i(2,5,2),"floor_ticks":0,"ceiling_ticks":64,"capacity_samples_ml":curve,"capacity_ml":curve[-1]}
    func storage_section(_r: int,_g: int,h: float) -> Dictionary:
        return {"status":"OBSERVED_STORAGE_SECTION","vertices":PackedVector3Array([Vector3(id*10,h,0),Vector3(id*10+1,h,0),Vector3(id*10,h,1)])}

func _initialize() -> void:
    var terrain:=Node3D.new()
    root.add_child(terrain)
    var s:=SESSION.new(Geo.new(),terrain,0,1)
    var empty: Array[Dictionary]=[]
    if s.admit(Model.new(0),empty,Vector3.ZERO)!=0 or s.admit(Model.new(1),empty,Vector3(10,0,0))!=1 or s.admit(Model.new(1),empty,Vector3(10,0,0))!=-1:
        push_error("HYD AUTO ADAPTER FAIL disjoint admission")
        quit(1)
        return
    # Isolate orchestration from native SDF producer. Native rating receipt
    # shape is supplied rather than calling a real Voxel backend.
    var section: Dictionary={"anchor":Vector3(0,3.8,0),"forward":Vector2.RIGHT,"normal":Vector2(0,1),"route_outlet_index":1,"control_m":3.8,"level_m":4.0,"native_rating":{"area_m2":0.2,"floor_m":3.8,"strips":PackedFloat64Array([3.8,4.0,0.0,2.0,3.8])}}
    s.nodes[0].sections=[section]
    s.nodes[0].routes=[PackedVector3Array([Vector3(-1,3.6,0),Vector3(0,3.8,0),Vector3(1,3.7,0),Vector3(2,3.5,0)])]
    s.nodes[0].mouths=[{}]
    s.ports[Vector2i(0,0)]={"state":"UNSEEN"}
    s.source_on=true
    s.source_lps=50.0
    var key:=s.candidate()
    if key!=Vector2i(0,0) or s.plans(key).is_empty() or s.ledger.level(0)>=3.8:
        push_error("HYD AUTO ADAPTER FAIL anticipation")
        quit(1)
        return
    s.started(key)
    if s.candidate()!=Vector2i(-1,-1) or not s.connect_receiver(key,1,PackedVector3Array([Vector3(0,3.92,0),Vector3(10,0,0)]),true):
        push_error("HYD AUTO ADAPTER FAIL route")
        quit(1)
        return
    for i in 250:
        if not s.step():
            push_error("HYD AUTO ADAPTER FAIL balance")
            quit(1)
            return
    if not s.draw() or s.ledger.stocks[1]<=0 or s.ledger.delivered_ml<=0 or not s.ledger.conserved() or s.prelaunches!=1 or s.returned_receivers!=1:
        push_error("HYD AUTO ADAPTER FAIL delivery")
        quit(1)
        return
    print("HYD AUTO ADAPTER FOCAL PASS before_spill=true duplicate_guard=true overlap_guard=true receiver_ml=",s.ledger.stocks[1]," transit_ml=",s.ledger.transit_ml()," conserved=true")
    s.close()
    terrain.queue_free()
    quit(0)
