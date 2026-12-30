extends SceneTree
# Read-only audit of a LIVE natural replay. Never advance the archived ledger.
const NET=preload("res://scripts/hydraulics/hydraulic_auto_network.gd")
const WINDOW_TICKS=1000

func _fields(line: String) -> Dictionary:
    var d := {}
    for part in line.split(" ",false):
        var pos := part.find("=")
        if pos>0:
            d[part.left(pos)]=part.substr(pos+1)
    return d

func _fail(reason: String) -> void:
    print("HYD R13 POST_MERGE_GROWTH INCONCLUSIVE reason=",reason)
    quit(1)

func _prefix(old: Dictionary, current: Dictionary) -> bool:
    if old.floor_ticks!=current.floor_ticks or old.revision!=current.revision:
        return false
    var before: PackedInt64Array=old.capacity_samples_ml
    var after: PackedInt64Array=current.capacity_samples_ml
    if before.size()>after.size():
        return false
    for i in before.size():
        if before[i]!=after[i]:
            return false
    return true

func _window(samples: Dictionary, pair_edge: int, inbound: int, old_cap: float, merge_tick: int) -> Dictionary:
    var ticks:=samples.keys()
    ticks.sort()
    for t: int in ticks:
        if t<=merge_tick:
            continue
        var start: Dictionary={}
        var last: Dictionary={}
        var ok:=true
        for offset in range(0,WINDOW_TICKS+1,100):
            var row: Dictionary=samples.get(t+offset,{})
            var p: Dictionary=row.get(pair_edge,{})
            var incoming: Dictionary=row.get(inbound,{})
            if p.is_empty() or incoming.is_empty() or int(p.from)!=4 or int(p.to)!=5 or int(incoming.from)!=3 or int(incoming.to)!=4 or incoming.internal!="false" or p.internal!="true" or p.conserved!="true" or incoming.conserved!="true" or float(p.common_cap_m)<=old_cap+0.00001 or absf(float(p.head_m)-float(p.receiver_head_m))>0.00001:
                ok=false
                break
            # This replay qualifies a terminal pair. Do not count a newly
            # active crossing link as water retained inside that pair.
            for edge in row:
                if edge==pair_edge or edge==inbound:
                    continue
                var x: Dictionary=row[edge]
                if int(x.from) in [int(p.from),int(p.to)] or int(x.to) in [int(p.from),int(p.to)]:
                    ok=false
                    break
            if not ok:
                break
            if offset==0:
                start=row
            last=row
        if not ok:
            continue
        var a: Dictionary=start[pair_edge]
        var b: Dictionary=last[pair_edge]
        var c: Dictionary=start[inbound]
        var d: Dictionary=last[inbound]
        var delivered:=int(d.delivered_total_ml)-int(c.delivered_total_ml)
        var stock_delta:=int(b.source_stock_ml)+int(b.receiver_stock_ml)-int(a.source_stock_ml)-int(a.receiver_stock_ml)
        var wait_delta:=int(d.waiting_ml)-int(c.waiting_ml)
        if delivered<95000000 or absi(stock_delta-delivered)>maxi(100000,delivered/1000) or wait_delta>5000000 or float(b.head_m)<=float(a.head_m) or int(b.receiver_stock_ml)<=int(a.receiver_stock_ml) or a.sent_total_ml!=b.sent_total_ml or a.delivered_total_ml!=b.delivered_total_ml:
            continue
        return {"first_tick":t,"last_tick":t+WINDOW_TICKS,"common_cap_m":float(b.common_cap_m),"first_head_m":float(a.head_m),"last_head_m":float(b.head_m),"delivered_ml":delivered,"stock_delta_ml":stock_delta,"waiting_delta_ml":wait_delta,"internal_sent_ml":0}
    return {}

func _initialize() -> void:
    var args:=OS.get_cmdline_user_args()
    if args.size()!=2:
        _fail("SUPPLY_ARCHIVE_AND_RUNTIME_LOG")
        return
    var f:=FileAccess.open(args[0],FileAccess.READ)
    if f==null or not FileAccess.file_exists(args[1]):
        _fail("MISSING_EVIDENCE")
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
    var merge: Dictionary={}
    var splits:=0
    for event in a.history:
        var before:=0
        for leaf in event.leaves:
            before+=int(leaf.stock_ml)
        if before!=int(event.stock_ml):
            _fail("HISTORY_MASS_BALANCE")
            return
        if event.kind=="MERGE" and Array(event.members)==[3,4] and event.interface.has("dynamic_merge") and merge.is_empty():
            merge=event
        if event.kind=="SPLIT":
            splits+=1
    if merge.is_empty():
        _fail("LIVE_DYNAMIC_MERGE_NOT_REPRODUCED")
        return
    for leaf in merge.leaves:
        if not _prefix(leaf.profile,a.profiles[int(leaf.id)]):
            _fail("ORIGINAL_LEAF_CURVE_NOT_RETAINED")
            return
    var old_cap:=float(merge.interface.receipt.shared_section.level_m)
    var pair_edge:=int(merge.edge)+1
    var published:=false
    var refreshed:=false
    var after_merge:=false
    var samples: Dictionary={}
    var outlets:=0
    var candidates:=0
    for line in FileAccess.get_file_as_string(args[1]).split("\n",false):
        if line.begins_with("HYD_LAB AUTO_MERGE PASS event=%d " % int(merge.id)):
            after_merge=true
        if not after_merge:
            continue
        if line.begins_with("HYD_LAB AUTO_CONTROL PASS "):
            var c:=_fields(line)
            if int(c.basin) in [4,5] and float(c.cap_m)>old_cap+0.00001:
                published=true
        if line.begins_with("HYD_LAB AUTO_RECIPROCAL_REFRESH PASS "):
            var c:=_fields(line)
            if int(c.edge)==pair_edge and float(c.common_cap_m)>old_cap+0.00001 and float(c.common_area_m2)>0.0 and c.conserved.strip_edges()=="true":
                refreshed=true
        if line.begins_with("HYD_LAB AUTO_DISCOVERY_QUEUED "):
            if int(_fields(line).basin) in [4,5]:
                candidates+=1
        if line.begins_with("HYD_LAB AUTO_LINK PASS "):
            var c:=_fields(line)
            if int(c.from) in [4,5] and int(c.to) not in [4,5]:
                outlets+=1
        if published and refreshed and line.begins_with("HYD_LAB AUTO_LINK_FLOW "):
            var c:=_fields(line.strip_edges())
            var tick:=int(c.tick)
            if not samples.has(tick):
                samples[tick]={}
            samples[tick][int(c.edge)]=c
    print("HYD R13 HISTORY PASS merge_tick=",merge.tick," original_leaves=",merge.members," old_cap_m=",old_cap," events=",a.history.size()," final_stocks_ml=",a.stocks," conserved=true")
    print("HYD R13 GEOMETRY published=",published," refreshed=",refreshed," outlet_candidates=",candidates," new_outlets=",outlets," splits=",splits)
    if not published or not refreshed:
        _fail("POST_MERGE_NATIVE_PUBLICATION_NOT_OBSERVED")
        return
    var result:=_window(samples,pair_edge,3,old_cap,int(merge.tick))
    if result.is_empty():
        _fail("NO_SUSTAINED_TERMINAL_PAIR_WINDOW")
        return
    print("HYD R13 POST_MERGE_GROWTH PASS ",result," conserved=true no_authority=true")
    quit(0)
