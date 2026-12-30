extends SceneTree
# Read-only R14 gate on the natural replay's D/E/F continuation.
const NET=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const STORAGE=preload("res://scripts/hydraulics/hydraulic_storage_control.gd")
const WINDOW_TICKS=1000
const SAMPLE_TICKS=100
# One second of nominal source flow; distinguishes a small fixed
# tick/transport remainder from an observed receiver-cap backlog.
const MAX_WAIT_ML=1000000

func _fields(line: String) -> Dictionary:
    var d:={}
    for part in line.strip_edges().split(" ",false):
        var pos:=part.find("=")
        if pos>0:
            d[part.left(pos)]=part.substr(pos+1)
    return d

func _fail(reason: String) -> void:
    print("HYD R14 POST_OUTLET INCONCLUSIVE reason=",reason)
    quit(1)

func _window(samples: Dictionary,in_edge: int,out_edge: int,last: int) -> Dictionary:
    var first:=last-WINDOW_TICKS
    var start: Dictionary={}
    var prev: Dictionary={}
    var min_delivery:=INF
    var max_delivery:=0.0
    var max_wait:=0
    for tick in range(first,last+1,SAMPLE_TICKS):
        var row: Dictionary=samples.get(tick,{})
        var incoming: Dictionary=row.get(in_edge,{})
        var outlet: Dictionary=row.get(out_edge,{})
        if incoming.is_empty() or outlet.is_empty() or incoming.internal!="false" or outlet.internal!="false" or incoming.conserved!="true" or outlet.conserved!="true" or int(incoming.waiting_ml)>MAX_WAIT_ML:
            return {}
        max_wait=maxi(max_wait,int(incoming.waiting_ml))
        if not prev.is_empty():
            var delta:=int(incoming.delivered_total_ml)-int(prev[in_edge].delivered_total_ml)
            var out_delta:=int(outlet.delivered_total_ml)-int(prev[out_edge].delivered_total_ml)
            # Real delivered volume, not the theoretical Q. Do not
            # qualify a single queue-release burst as steady receiving.
            if delta<9000000 or delta>11000000 or out_delta<=0:
                return {}
            min_delivery=minf(min_delivery,float(delta)/10000.0)
            max_delivery=maxf(max_delivery,float(delta)/10000.0)
        else:
            start=row
        prev=row
    var delivered:=int(prev[in_edge].delivered_total_ml)-int(start[in_edge].delivered_total_ml)
    var outgoing:=int(prev[out_edge].delivered_total_ml)-int(start[out_edge].delivered_total_ml)
    var wait_change:=int(prev[in_edge].waiting_ml)-int(start[in_edge].waiting_ml)
    if delivered<95000000 or delivered>105000000 or wait_change>MAX_WAIT_ML or outgoing<=0:
        return {}
    return {"first_tick":first,"last_tick":last,"in_lps":float(delivered)/100000.0,"min_10s_lps":min_delivery,"max_10s_lps":max_delivery,"to_f_ml":outgoing,"to_f_lps":float(outgoing)/100000.0,"peak_wait_ml":max_wait,"wait_change_ml":wait_change}

func _self_test() -> void:
    var rows:={}
    for i in 11:
        rows[i*100]={3:{"internal":"false","conserved":"true","waiting_ml":100,"delivered_total_ml":i*10000000},5:{"internal":"false","conserved":"true","delivered_total_ml":i*4000000}}
    if _window(rows,3,5,1000).is_empty():
        _fail("FOCAL_REJECTED_BALANCED_WINDOW")
        return
    rows[400][3].waiting_ml=MAX_WAIT_ML+1
    if not _window(rows,3,5,1000).is_empty():
        _fail("FOCAL_BACKLOG_ACCEPTED")
        return
    rows[400][3].waiting_ml=100
    rows[500][3].delivered_total_ml+=5000000
    if not _window(rows,3,5,1000).is_empty():
        _fail("FOCAL_BURST_ACCEPTED")
        return
    rows[500][3].delivered_total_ml-=5000000
    rows.erase(600)
    if not _window(rows,3,5,1000).is_empty():
        _fail("FOCAL_GAP_ACCEPTED")
        return
    print("HYD R14 AUDIT FOCAL PASS steady=true backlog_rejected=true burst_rejected=true gap_rejected=true synthetic_only=true")
    quit(0)

func _initialize() -> void:
    var args:=OS.get_cmdline_user_args()
    if args.size()==1 and args[0]=="--self-test":
        _self_test()
        return
    if args.size()!=2:
        _fail("SUPPLY_ARCHIVE_AND_LOG")
        return
    var f:=FileAccess.open(args[0],FileAccess.READ)
    if f==null or not FileAccess.file_exists(args[1]):
        _fail("EVIDENCE_UNAVAILABLE")
        return
    var a: Dictionary=f.get_var(false)
    f.close()
    var n:=NET.new()
    n.profiles.assign(a.profiles)
    n.stocks=a.stocks
    n.links.assign(a.links)
    n.packets.assign(a.packets)
    n.flow_cache=a.flow_cache
    n.input_ml=a.input_ml
    n.tick=a.tick
    n.streaming_forward=a.streaming_forward
    if not a.conserved or not n.conserved():
        _fail("ARCHIVE_MASS_BALANCE")
        return
    var merges:=0
    var splits:=0
    for event in a.history:
        var total:=0
        for leaf in event.leaves:
            total+=int(leaf.stock_ml)
        if total!=int(event.stock_ml):
            _fail("HISTORY_MASS_BALANCE")
            return
        if event.kind=="MERGE":
            merges+=1
        elif event.kind=="SPLIT":
            splits+=1
    var inlet:=-1
    var outlet:=-1
    for i in n.links.size():
        var e:=n.links[i]
        if e.has("superseded_by") or e.reciprocal:
            continue
        if e.a==2 and e.b==3:
            inlet=i+1
        if e.a==3 and e.b==5:
            outlet=i+1
    print("HYD R14 LEDGER PASS basins=",n.profiles.size()," links=",n.links.size()," merges=",merges," splits=",splits," waiting_ml=",n.waiting_total_ml()," transit_ml=",n.transit_ml()," conserved=true")
    if inlet<0 or outlet<0 or n.links[outlet-1].delivered_ml<=0:
        _fail("REAL_D_TO_F_NOT_DELIVERED")
        return
    var d_cap:=STORAGE.cap_m(n.profiles[3])
    var e_cap:=STORAGE.cap_m(n.profiles[4])
    var peak_wait:=0
    var samples: Dictionary={}
    var latest:=-1
    var background:=false
    for line in FileAccess.get_file_as_string(args[1]).split("\n",false):
        if line.begins_with("HYD_LAB AUTO_BACKGROUND_CONTROL PASS "):
            var b:=_fields(line)
            if int(b.active_source)==4 and int(b.basin)==5 and b.conserved=="true":
                background=true
        if not line.begins_with("HYD_LAB AUTO_LINK_FLOW "):
            continue
        var c:=_fields(line)
        var edge:=int(c.edge)
        if edge!=inlet and edge!=outlet:
            continue
        var tick:=int(c.tick)
        if edge==inlet:
            peak_wait=maxi(peak_wait,int(c.waiting_ml))
        if not samples.has(tick):
            samples[tick]={}
        samples[tick][edge]=c
        if samples[tick].size()==2:
            latest=maxi(latest,tick)
    print("HYD R14 CONTINUATION d_cap_m=",d_cap," e_cap_m=",e_cap," f_delivered_ml=",n.links[outlet-1].delivered_ml," c_d_peak_wait_ml=",peak_wait," c_d_final_wait_ml=",n.links[inlet-1].waiting_ml," background_d_e=",background)
    if not background:
        _fail("D_DOM_E_CONTROL_INTERLEAVE_NOT_OBSERVED")
        return
    # This exact terrain previously stopped at these published ceilings.
    # Qualify only actual larger controls, never a pending request.
    if d_cap<=1.6875+0.00001 or e_cap<=1.5625+0.00001:
        _fail("PENDING_D_OR_E_EXPANSION_NOT_PUBLISHED")
        return
    if latest<0 or a.tick-latest>=SAMPLE_TICKS or int(n.links[inlet-1].waiting_ml)>MAX_WAIT_ML:
        _fail("FINAL_C_D_BACKLOG_OR_TELEMETRY")
        return
    var result:=_window(samples,inlet,outlet,latest)
    if result.is_empty():
        _fail("NO_FINAL_STEADY_100S_WINDOW")
        return
    print("HYD R14 POST_OUTLET PASS ",result," conserved=true no_authority=true")
    quit(0)
