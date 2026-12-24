extends "res://tests/rpl3_g21_rev7.gd"
# SCOUT2 shadow: runs the unchanged rev7 replay and, every few samples, asks the
# native session for a READ-ONLY scout replay of the live RPL basins/openings.
# The scout never writes to the RPL; results are only recorded in the report.
const SHADOW_EVERY:int=1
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

func _series_line(r:Dictionary) -> String:
    var t:Dictionary=_rpl_truth()
    var ops:Array=[]
    for o:Dictionary in t.get("openings",[]):
        if String(o.get("source","")).begins_with("hydro"):
            continue
        ops.append([o.get("id",""),o.get("transported_litres",0),o.get("emitted_litres",0)])
    var bs:Array=[]
    for b:Dictionary in t.get("basins",[]):
        bs.append([b.get("id",""),b.get("litres",0),b.get("received_litres",0)])
    var ms:Array=[]
    for m:Dictionary in r.get("mouths",[]):
        if not bool(m.get("linked",false)):
            continue
        ms.append([m.get("id",""),m.get("scout_receiver",""),
            snappedf(float(m.get("rpl_head_above_sill_m",0)),0.0001),
            snappedf(float(m.get("pred_law_lps",0)),0.01),
            snappedf(float(m.get("pred_channel_lps",0)),0.01),
            snappedf(float(m.get("pred_rate_lps",0)),0.01),
            snappedf(float(m.get("transit_s",0)),0.01),
            m.get("law_kind",""),snappedf(float(m.get("law_area_m2",0)),0.0001),
            snappedf(float(m.get("law_coefficient",0)),0.0001),
            snappedf(float(m.get("law_max_lps",0)),0.1)])
    return JSON.stringify({"sim_s":snappedf(float(_snap().get("g20_simulated_seconds",0)),0.001),
        "ops":ops,"basins":bs,"mouths":ms})

const EXTRAP_AFTER_S:float=255.0

var _extrap_done:bool=false
func _maybe_extrap(sim_s:float) -> void:
    if _extrap_done or sim_s<EXTRAP_AFTER_S:
        return
    _extrap_done=true
    var e:Dictionary=runtime.session.scout_twin_extrapolate(runtime.world,300.0,20.0)
    var rows:Array=[]
    for r:Dictionary in e.get("rows",[]):
        var bs:Array=[]
        for b:Array in r.get("basins",[]):
            bs.append([b[0],b[1],int(b[2]),int(b[3]),snappedf(float(b[4]),0.0001)])
        rows.append({"t":r.get("t_s",0),"exact":r.get("ledger_exact",true),
            "dlv":int(r.get("delivered_total",0)),"sink":int(r.get("sink_received",0)),"transit":int(r.get("in_transit_total",0)),"basins":bs})
    print("SCOUT2_EXTRAP ",JSON.stringify({"ok":e.get("ok",false),"error":e.get("error",""),
        "rate_lps":e.get("rate_lps",{}),"rows":rows}))

func _snapshot_line() -> String:
    var sn:Dictionary=runtime.session.scout_snapshot(runtime.world)
    var ls:Array=[]
    for l:Dictionary in sn.get("links",[]):
        ls.append([l.get("mouth",""),l.get("receiver",""),int(l.get("state",-1)),
            snappedf(float(l.get("rate_lps",0)),0.1),int(l.get("in_transit",0)),
            snappedf(float(l.get("length_m",0)),0.01),(l.get("polyline",PackedVector3Array()) as PackedVector3Array).size(),
            snappedf(float(l.get("h_m",0)),0.001),snappedf(float(l.get("sill_y",0)),0.001),snappedf(float(l.get("src_y",0)),0.001),snappedf(float(l.get("recv_y",0)),0.001)])
    var bs:Array=[]
    for b:Dictionary in sn.get("basins",[]):
        bs.append([b.get("id",""),int(b.get("litres",0)),int(b.get("excess",0)),snappedf(float(b.get("surface_y",0)),0.0001)])
    return JSON.stringify({"ok":sn.get("ok",false),"error":sn.get("error",""),"flag":sn.get("substitute_flag",false),
        "shadow_only":sn.get("shadow_only",true),"exact":sn.get("ledger_exact",true),"sim_s":snappedf(float(sn.get("sim_s",0)),0.001),
        "sub":sn.get("sub",{}),"pits":sn.get("pits",[]),"pit_runs":sn.get("pit_runs",0),"merges":sn.get("merges",0),"pit_ms":snappedf(float(sn.get("pit_ms",0)),0.1),"basins":bs,"links":ls})

func _twin_line() -> String:
    var tw:Dictionary=runtime.session.scout_twin_step(runtime.world)
    var bs:Array=[]
    for b:Dictionary in tw.get("basins",[]):
        bs.append([b.get("id",""),b.get("headwater",false),int(b.get("twin_litres",0)),
            int(b.get("twin_excess",0)),snappedf(float(b.get("twin_surface_y",0)),0.0001),
            int(b.get("rpl_litres",0)),snappedf(float(b.get("rpl_surface_y",0)),0.0001)])
    var ls:Array=[]
    for l:Dictionary in tw.get("links",[]):
        ls.append([l.get("mouth",""),l.get("receiver",""),int(l.get("debited",0)),
            int(l.get("delivered",0)),int(l.get("in_transit",0))])
    return JSON.stringify({"ok":tw.get("ok",false),"error":tw.get("error",""),
        "sim_s":snappedf(float(tw.get("sim_s",0)),0.001),"twin_now_s":snappedf(float(tw.get("twin_now_s",0)),0.001),
        "rebuilt":tw.get("rebuilt",false),"why":tw.get("rebuild_reason",""),"mouths":tw.get("mouths_loaded",0),"pending":tw.get("pending",0),"openings":tw.get("openings_total",0),"ledger_exact":tw.get("ledger_exact",true),
        "injected":int(tw.get("injected_total",0)),"step_ms":snappedf(float(tw.get("step_ms",0)),0.01),
        "basins":bs,"links":ls})

func _record_sample() -> void:
    super._record_sample()
    _sample_count+=1
    if SHADOW_EVERY>1 and _sample_count%SHADOW_EVERY!=1:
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
    if _shadow.size()==1 or _shadow.size()%3==0:
        print("SCOUT2_RPL_TRUTH ",JSON.stringify(_rpl_truth()))
    print("SCOUT2_TWIN ",_twin_line())
    _maybe_extrap(float(_snap().get("g20_simulated_seconds",0)))
    if _sample_count%10==1:
        print("SCOUT2_SNAPSHOT ",_snapshot_line())
    print("SCOUT2_SERIES ",_series_line(r))
    if _sample_count%15==1:
        print("SCOUT2_SWEEP ",JSON.stringify(r.get("sweep",[])))
        print("SCOUT2_PARCELS ",JSON.stringify(_rpl_truth().get("parcel_groups",{})))
    print("SCOUT2_SHADOW_SAMPLE ",JSON.stringify(_shadow_summary(r))," wall_ms=",wall_ms)

# RPL observable truth for the same moment: where its own parcels and litres went.
func _rpl_truth() -> Dictionary:
    var s:Dictionary=_snap()
    var basins:Array=[]
    for b:Dictionary in s.get("basins",[]):
        basins.append({"id":b.get("id",""),"litres":b.get("litres",0),
            "received_litres":b.get("received_litres",0),"center":b.get("center",Vector3.ZERO),
            "bottom":b.get("bottom_m",0.0),"spill":b.get("spill_m",0.0)})
    var openings:Array=[]
    for o:Dictionary in s.get("openings",[]):
        openings.append({"id":o.get("id",""),"source":o.get("source",""),
            "downstream_owner":o.get("downstream_owner",""),
            "emitted_litres":o.get("emitted_litres",0),
            "transported_litres":o.get("transported_litres",0),
            "downstream_drowned":o.get("downstream_drowned",false)})
    var groups:Dictionary={}
    for p:Dictionary in s.get("parcels",[]):
        var key:String=String(p.get("source_opening",""))
        var g:Dictionary=groups.get(key,{"count":0,"litres":0,"min_y":1.0e9,"sum":Vector3.ZERO,
            "relay_owner":{}})
        g["count"]=int(g["count"])+1
        g["litres"]=int(g["litres"])+int(p.get("litres",0))
        var pos:Vector3=p.get("position",Vector3.ZERO)
        g["min_y"]=minf(float(g["min_y"]),pos.y)
        var spd:float=Vector3(p.get("velocity",Vector3.ZERO)).length()
        g["speed_sum"]=float(g.get("speed_sum",0.0))+spd*float(p.get("litres",0))
        g["speed_max"]=maxf(float(g.get("speed_max",0.0)),spd)
        g["sum"]=Vector3(g["sum"])+pos
        var ro:String=String(p.get("relay_origin_owner",""))
        var rd:Dictionary=g["relay_owner"]
        rd[ro]=int(rd.get(ro,0))+int(p.get("litres",0))
        groups[key]=g
    for k:String in groups.keys():
        var g:Dictionary=groups[k]
        g["mean_position"]=Vector3(g["sum"])/float(maxi(int(g["count"]),1))
        g.erase("sum")
        g["speed_mean_lw"]=float(g.get("speed_sum",0.0))/maxf(float(g.get("litres",1)),1.0)
        g.erase("speed_sum")
    return {"basins":basins,"openings":openings,"parcel_groups":groups,
        "reservoir_litres":s.get("reservoir_litres",0),"parcel_litres":s.get("parcel_litres",0)}
