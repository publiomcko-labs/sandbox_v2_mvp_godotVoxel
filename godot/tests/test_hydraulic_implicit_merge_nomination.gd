extends SceneTree
const MERGE=preload("res://scripts/hydraulics/hydraulic_merge_nomination.gd")

class Model extends RefCounted:
    var region: Rect2
    var ticks: int
    func _init(r: Rect2,t: int) -> void:
        region=r
        ticks=t
    func water_covers(revision: int,generation: int,p: Vector3) -> bool:
        return revision==1 and generation==12657 and region.has_point(Vector2(p.x,p.z))
    func water_profile(revision: int,generation: int) -> Dictionary:
        return {"status":"OBSERVED_PROFILE","ceiling_ticks":ticks} if revision==1 and generation==12657 else {"status":"STALE"}

func mouth(crest: Vector3,approach: Vector3,downstream: Vector3,ticks: int) -> Dictionary:
    return {"status":"OBSERVED_LOCAL_RIM","authorized":false,"certified":false,"minimum_proven":false,"position":crest,"approach":approach,"downstream":downstream,"activation_ticks":ticks,"revision":1,"generation":12657}

func _initialize() -> void:
    # Owner-reported coordinates, separate mouth markers and negative
    # equal cap. Mock footprints deliberately do NOT require reciprocal
    # coverage of the first raster downhill point; the admitted link is
    # the incoming observation. Actual SDF merge remains native-owned.
    var a:=Model.new(Rect2(-30,168,8,5),11)
    var b:=Model.new(Rect2(-27,200,12,19),-33)
    var c:=Model.new(Rect2(-22,220,4.5,12),-33)
    var ma:=mouth(Vector3(-26,0.692308,174),Vector3(-26,0.6,172),Vector3(-26,0.465116,177.5),11)
    var mb:=mouth(Vector3(-17,-2,219.5),Vector3(-18,-2.162791,216.5),Vector3(-17,-2.261539,221),-33)
    var mc:=mouth(Vector3(-19,-2,219),Vector3(-18,-2.171875,221),Vector3(-19.5,-2.255814,217),-33)
    var ab:=PackedVector3Array([Vector3(ma.position)+Vector3.UP*0.12,Vector3(-35.97889,-4.883746,203.9754)])
    var bc:=PackedVector3Array([Vector3(mb.position)+Vector3.UP*0.12,Vector3(-18,-3.486022,227.9641)])
    var models: Array=[a,b,c]
    var mouths: Array=[ma,mb,mc]
    var links: Array=[ab,bc]
    var result:=MERGE.classify(models,mouths,links,1,12657)
    var initial:=MERGE.classify([a],[ma],[],1,12657)
    var stale:=MERGE.classify(models,mouths,links,2,12657)
    var bad_route:=MERGE.classify(models,mouths,[ab,ab],1,12657)
    var different:=mb.duplicate(true)
    different.activation_ticks=-32
    b.ticks=-32
    var different_head:=MERGE.classify(models,[ma,different,mc],links,1,12657)
    b.ticks=-33
    var wrong:=mc.duplicate(true)
    wrong.downstream=Vector3(-26,0.65,172)
    var nonadjacent:=MERGE.classify(models,[ma,mb,wrong],links,1,12657)
    var original:=a.region
    a.region=b.region
    var ambiguous:=MERGE.classify(models,mouths,links,1,12657)
    a.region=original
    var open:=mc.duplicate(true)
    open.downstream=Vector3(-14,-2.3,235)
    var external:=MERGE.classify(models,[ma,mb,open],links,1,12657)
    var ok: bool=result.kind=="MERGE_CANDIDATE" and result.receiver==2 and result.tail==3 and result.ceiling_ticks==-33 and result.crossing_upper==-32 and result.mouth_distance_m>2.0 and not result.reciprocal_coverage and initial.kind=="NEW_RECEIVER" and stale.kind=="INVALID" and bad_route.reason=="NO_ADMITTED_FORWARD_ROUTE" and different_head.reason=="DIFFERENT_HEAD_RETURN" and nonadjacent.reason=="NON_ADJACENT_RETURN" and ambiguous.reason=="RETURN_AMBIGUOUS" and external.kind=="NEW_RECEIVER"
    print("HYD MERGE NOMINATION FOCAL ","PASS" if ok else "FAIL"," result=",result," stale=",stale.kind," route=",bad_route.reason," head=",different_head.reason," nonadjacent=",nonadjacent.reason," ambiguous=",ambiguous.reason," external=",external.kind)
    quit(0 if ok else 1)
