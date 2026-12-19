extends "res://tests/rpl3_g21_rev7.gd"
# SCOUT2 shadow: runs the unchanged rev7 replay and, every few samples, asks the
# native session for a READ-ONLY scout replay of the live RPL basins/openings.
# The scout never writes to the RPL; results are only recorded in the report.
const SHADOW_EVERY:int=4
var _shadow:Array=[]
var _sample_count:int=0

func _shadow_summary(r:Dictionary) -> Dictionary:
    var matched:int=0
    var compared:int=0
    var linked:int=0
    for m:Dictionary in r.get("mouths",[]):
        if bool(m.get("linked",false)):
            linked+=1
        if String(m.get("rpl_receiver","")) != "":
            compared+=1
            if bool(m.get("receiver_match",false)):
                matched+=1
    return {"ok":r.get("ok",false),"error":r.get("error",""),
        "revision":r.get("revision",0),"basins":r.get("basins",0),
        "mouths_total":r.get("mouths_total",0),"mouths_loaded":r.get("mouths_loaded",0),
        "linked":linked,"rpl_receiver_compared":compared,"receiver_match":matched,
        "unresolved_scouts":r.get("unresolved_scouts",0),
        "sdf_queries":r.get("sdf_queries",0),"unknown_answers":r.get("unknown_answers",0),
        "scout_steps":r.get("scout_steps",0),"elapsed_ms":r.get("elapsed_ms",0.0)}

func _record_sample() -> void:
    super._record_sample()
    _sample_count+=1
    if _sample_count%SHADOW_EVERY!=1:
        return
    var t0:int=Time.get_ticks_usec()
    var r:Dictionary=runtime.session.scout_shadow_probe(runtime.world)
    var wall_ms:float=float(Time.get_ticks_usec()-t0)/1000.0
    var entry:Dictionary=_shadow_summary(r)
    entry["wall_ms"]=wall_ms
    entry["sample_index"]=_sample_count
    entry["mouths"]=r.get("mouths",[])
    _shadow.append(entry)
    report["scout_shadow"]=_shadow
    if _shadow.size()==1 or _shadow.size()%3==0:
        for m:Dictionary in r.get("mouths",[]):
            var line:Dictionary=m.duplicate()
            var poly:Array=m.get("polyline",[])
            line.erase("polyline")
            line["polyline_head"]=poly.slice(0,6)
            line["polyline_tail"]=poly.slice(maxi(poly.size()-4,0))
            line["polyline_points"]=m.get("polyline",[]).size()
            print("SCOUT2_SHADOW_MOUTH ",JSON.stringify(line))
    print("SCOUT2_SHADOW_SAMPLE ",JSON.stringify(_shadow_summary(r))," wall_ms=",wall_ms)
