extends SceneTree
const MERGE=preload("res://scripts/hydraulics/hydraulic_merge_nomination.gd")

class Model extends RefCounted:
    var regions: Array[Rect2]
    var ticks: int
    func _init(r: Array[Rect2],t: int) -> void:
        regions=r
        ticks=t
    func water_covers(revision: int,generation: int,p: Vector3) -> bool:
        if revision!=7 or generation!=3:
            return false
        return regions.any(func(r: Rect2) -> bool: return r.has_point(Vector2(p.x,p.z)))
    func water_profile(revision: int,generation: int) -> Dictionary:
        return {"status":"OBSERVED_PROFILE","ceiling_ticks":ticks} if revision==7 and generation==3 else {"status":"STALE"}

func mouth(x: float,approach: float,downstream: float,ticks: int) -> Dictionary:
    return {"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"revision":7,"generation":3,"position":Vector3(x,float(ticks+1)/16,0),"approach":Vector3(approach,float(ticks)/16-0.5,0),"downstream":Vector3(downstream,float(ticks)/16-0.5,0),"activation_ticks":ticks}

func route(m: Dictionary) -> PackedVector3Array:
    return PackedVector3Array([Vector3(m.position)+Vector3.UP*0.12,m.downstream])

func edge(id: int,from: int,to: int,ml: int) -> Dictionary:
    return {"link_id":id,"from":from,"to":to,"arrived_ml":ml,"emitted_ml":ml,"travel_ticks":12,"length_m":1.0,"rate_ml_tick":100}
func retired(e: Dictionary,from_group: int,to_group: int) -> Dictionary:
    var r:=e.duplicate(true)
    r.erase("from")
    r.erase("to")
    r["from_group"]=from_group
    r["to_group"]=to_group
    return r
func basin(id: int,stock: int,capacity: int) -> Dictionary:
    return {"group_id":id,"stock_ml":stock,"capacity_ml":capacity,"pending_ml":0,"height_m":1.0}
func state(basins: Array,links: Array,full: bool,total: int,count: int) -> Dictionary:
    return {"basins":basins,"links":links,"conserved":true,"full":full,"input_ml":total,"total_ml":total,"source_identity":1,"source_group":1,"tick":100,"pending_ml":0,"transit_ml":0,"merge_count":count}

func _initialize() -> void:
    var a:=Model.new([Rect2(-2,-1,4,2)],50)
    var b:=Model.new([Rect2(8,-1,4,2)],20)
    var c:=Model.new([Rect2(28,-1,4,2)],30)
    var d:=Model.new([Rect2(18,-1,4,2)],20)
    var ab:=mouth(5,1,9,50)
    var ac:=mouth(6,1,29,50)
    var bd:=mouth(15,11,19,20)
    var cd:=mouth(25,29,21,30)
    var db:=mouth(15,19,11,20)
    var models: Array=[a,b,c,d]
    var mouths: Array=[ab,ac,bd,cd]
    var routes: Array=[route(ab),route(ac),route(bd),route(cd)]
    var old:=state([basin(1,100,100),basin(2,200,200),basin(3,300,300),basin(4,400,400)],[edge(1,0,1,400),edge(2,0,2,500),edge(3,1,3,200),edge(4,2,3,200)],true,1000,0)
    var result:=MERGE.classify_network(models,old,routes,mouths,3,db,7,3)
    var ok: bool=result.kind=="MERGE_CANDIDATE" and result.parent==1 and result.child==3 and result.edge_id==3
    var partial:=old.duplicate(true)
    partial.full=false
    ok=ok and MERGE.classify_network(models,partial,routes,mouths,3,db,7,3).kind=="WAIT"
    ok=ok and MERGE.classify_network(models,old,routes,mouths,2,cd,7,3).kind=="NEW_RECEIVER"
    ok=ok and MERGE.classify_network(models,old,routes,mouths,3,db,8,3).kind=="INVALID"
    ok=ok and MERGE.classify_network(models,old,[route(ab),route(ac),route(cd),route(cd)],mouths,3,db,7,3).reason=="NO_ADMITTED_FORWARD_ROUTE"
    var outward:=old.duplicate(true)
    outward.links.append(edge(5,1,2,10))
    ok=ok and MERGE.classify_network(models,outward,routes+[route(cd)],mouths+[cd],3,db,7,3).reason=="EXTERNAL_OUTLET_REQUIRES_REARBITRATION"
    var mid:=state([basin(1,100,100),basin(5,600,800),basin(3,300,300)],[edge(1,0,1,400),edge(2,0,2,500),edge(4,2,1,200)],false,1000,1)
    mid.last_merge={"group":5,"left":2,"right":4,"retired_links":[retired(old.links[2],2,4)]}
    var audit:=MERGE.audit_pair(old,mid,1,3)
    ok=ok and not audit.is_empty() and audit.retained==[0,1,3] and audit.removed==2 and audit.joined==1
    var corrupt:=mid.duplicate(true)
    corrupt.links[2].arrived_ml+=1
    ok=ok and MERGE.audit_pair(old,corrupt,1,3).is_empty()
    var joined:=Model.new([Rect2(8,-1,4,2),Rect2(18,-1,4,2)],30)
    mid.full=true
    mid.basins[1].stock_ml=800
    mid.total_ml=1200
    mid.input_ml=1200
    mid.links[0].arrived_ml+=100
    mid.links[0].emitted_ml+=100
    mid.links[1].arrived_ml+=100
    mid.links[1].emitted_ml+=100
    mid.links[2].arrived_ml+=100
    mid.links[2].emitted_ml+=100
    var bc:=mouth(25,21,29,30)
    var second:=MERGE.classify_network([a,joined,c],mid,[route(ab),route(ac),route(cd)],[ab,ac,cd],1,bc,7,3)
    ok=ok and second.kind=="MERGE_CANDIDATE" and second.parent==2 and second.child==1
    var final:=state([basin(1,100,100),basin(6,1100,1400)],[edge(1,0,1,500),edge(2,0,1,600)],false,1200,2)
    final.last_merge={"group":6,"left":3,"right":5,"retired_links":[retired(mid.links[2],3,5)]}
    var mapped:=MERGE.audit_pair(mid,final,2,1)
    ok=ok and not mapped.is_empty() and mapped.retained==[0,1] and mapped.removed==2 and mapped.joined==1
    a.ticks=30
    var bcd:=Model.new([Rect2(8,-1,4,2),Rect2(18,-1,4,2),Rect2(28,-1,4,2)],30)
    var m1:=mouth(5,1,9,30)
    var m2:=mouth(6,1,29,30)
    var back:=mouth(5,9,1,30)
    final.full=true
    final.basins[1].stock_ml=1400
    final.total_ml=1500
    final.input_ml=1500
    var parallel:=MERGE.classify_network([a,bcd],final,[route(m1),route(m2)],[m1,m2],1,back,7,3)
    ok=ok and parallel.kind=="MERGE_CANDIDATE" and parallel.edge_ids==[1,2]
    ok=ok and MERGE.classify_network([a,bcd],final,[route(m1),route(m1)],[m1,m2],1,back,7,3).reason=="NO_ADMITTED_FORWARD_ROUTE"
    var unified:=state([basin(7,1500,2000)],[],false,1500,3)
    unified.source_group=7
    unified.last_merge={"group":7,"left":1,"right":6,"retired_links":[retired(final.links[0],1,6),retired(final.links[1],1,6)]}
    var multi:=MERGE.audit_pair(final,unified,0,1)
    ok=ok and not multi.is_empty() and multi.removed_indices==[0,1] and multi.retained.is_empty()
    var bad:=unified.duplicate(true)
    bad.last_merge.retired_links[1].arrived_ml+=1
    ok=ok and MERGE.audit_pair(final,bad,0,1).is_empty()
    bad=unified.duplicate(true)
    bad.last_merge.retired_links.pop_back()
    ok=ok and MERGE.audit_pair(final,bad,0,1).is_empty()
    print("HYD NETWORK MULTILINK NOMINATION ","PASS" if ok else "FAIL"," result=",parallel," audit=",multi)
    print("HYD NETWORK MERGE NOMINATION FOCAL ","PASS" if ok else "FAIL"," first=",result," second=",second," remap=",mapped)
    quit(0 if ok else 1)
