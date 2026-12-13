extends "res://tests/rpl3_g21_human_rev37.gd"
# DIAGNOSTIC ONLY. Inherit official sample/gate/camera; exact original replay
# body below except wall-clock deadline. No fluid mutation after edit 37.
const SEARCH_END:float=882.95
const POST_SECONDS:float=60.0
const TARGET_XZ:=Vector2(113.9321,50.8474)
const PEER_XZ:=Vector2(104.2051,41.96794)
var peer_id:String=""
var pair_route_owners:Dictionary={}
var pair_seen_ids:Dictionary={}
var peer_provenance:Dictionary={}
const EPS:float=0.0001
var target_id:String=""
var prior_from:Dictionary={}
var source_history:Dictionary={}
var observed_mouth:Dictionary={}
var event_sim:float=-1.0
var series:FileAccess
var last_row:Dictionary={}
var start_row:Dictionary={}
var latest_search_sim:float=0.0
# R9-D: bounded observational footprint receipts, never hydraulic authority.
var r9d_surface_stamps:Dictionary={}
var r9f_series:FileAccess
var r9f_next_sim:float=0.0
var r9f_first_recovery:bool=false
# RF-C123: same historical schedule; one diagnostic session, never a qualification.
var rf_deadline:int=0
var rf_window:Array=[]
var rf_next_sample:float=0.0
var rf_peak_small:int=0
var rf_representative:bool=false
var rf_representative_window:Dictionary={}
var rf_budget_reason:String=""
func _rf_stop()->bool:
    if Time.get_ticks_msec()>=rf_deadline:
        rf_budget_reason="RF_WALL_LIMIT"
        return true
    if runtime!=null and runtime.session!=null:
        var st:Dictionary=runtime.session.rfc123_status(false)
        if not bool(st.get("enabled",false)) or bool(st.get("failed",false)):
            rf_budget_reason="RF_TRACE_INCOMPLETE"
            return true
    return false

func _rf_observe(s:Dictionary,owner:Dictionary)->void:
    var sim:float=float(s.get("g20_simulated_seconds",0.0))
    if sim+EPS<rf_next_sample:
        return
    rf_next_sample=floorf(sim)+1.0
    var n:int=0
    var small:int=0
    var small_relay:int=0
    var quiet:int=0
    var dest:Dictionary={}
    for p:Dictionary in s.get("parcels",[]):
        n+=1
        if int(p.get("litres",0))<=5:
            small+=1
            if int(p.get("relay_hops",0))>0:
                small_relay+=1
            var v:Vector3=p.get("velocity",Vector3.ZERO)
            if v.length()<=0.001:
                quiet+=1
    for basin:Dictionary in s.get("basins",[]):
        if int(basin.get("received_litres",0))>0:
            dest[String(basin.get("id",""))]=true
    rf_peak_small=maxi(rf_peak_small,small)
    var row:Dictionary={"sim_s":sim,"n":n,"small":small,"small_relay":small_relay,"quiet_small":quiet,"destinations":dest.size(),"owner":owner.get("id",""),"recovery":r9f_first_recovery}
    rf_window.append(row)
    while rf_window.size()>1 and sim-float(rf_window[1].get("sim_s",0))>=60.0:
        rf_window.pop_front()
    if not rf_representative and rf_window.size()>=48 and sim-float(rf_window[0].get("sim_s",sim))>=60.0 and r9f_first_recovery:
        var dense:int=0
        var distinct:Array=[]
        var relay_present:bool=false
        var direct_present:bool=false
        var multi:bool=false
        for x:Dictionary in rf_window:
            if int(x.n)>=500:
                dense+=1
            if int(x.small)>=150 and (distinct.is_empty() or float(x.sim_s)-float(distinct.back())>=10.0):
                distinct.append(x.sim_s)
            relay_present=relay_present or int(x.small_relay)>0
            direct_present=direct_present or int(x.small)>int(x.small_relay)
            multi=multi or int(x.destinations)>1
        if float(dense)/float(rf_window.size())>=0.8 and distinct.size()>=3 and relay_present and direct_present and multi:
            rf_representative=true
            rf_representative_window={"samples":rf_window.duplicate(true),"dense":dense,"small_censuses":distinct,"start":rf_window[0].sim_s,"end":sim}
            _write_json("rf-representative-window.json",rf_representative_window)


func _folder()->String:
    return OS.get_environment("RPL2_DIAGNOSTIC_ROOT")

func _write_json(name:String,value:Variant)->void:
    var f:=FileAccess.open(_folder().path_join(name),FileAccess.WRITE)
    if f!=null:
        f.store_string(JSON.stringify(value,"  "))
        f.close()

func _checkpoint(s:Dictionary,phase:String)->void:
    _write_json("checkpoint.json",{"phase":phase,"sim_s":s.get("g20_simulated_seconds",0),
        "revision":s.get("revision",0),"ledger_exact":s.get("ledger_exact",false),
        "original_gate":report.get("diagnostic_original_gate",{}),"event":observed_mouth,
        "event_sim_s":event_sim,"last_row":last_row,"start_row":start_row,
        "runtime_source_sha":OS.get_environment("RPL2_RUNTIME_SHA")})

func _xz(p:Vector3)->Vector2:
    return Vector2(p.x,p.z)

func _remember_sources(s:Dictionary)->void:
    for o:Dictionary in s.get("openings",[]):
        source_history[String(o.get("id",""))]=String(o.get("source",""))

func _select_target(s:Dictionary)->Dictionary:
    _remember_sources(s)
    var best:Dictionary={}
    var best_score:float=-INF
    var second:float=-INF
    for owner:Dictionary in s.get("basins",[]):
        var id:String=String(owner.get("id",""))
        var center:Vector3=owner.get("center",Vector3.ZERO)
        var cut:Dictionary=owner.get("g20_cut",{})
        var anchor:Vector3=cut.get("anchor",center)
        var distance:float=_xz(anchor).distance_to(TARGET_XZ)
        var provenance:Dictionary=owner.get("received_from_outlet_litres",{})
        var incoming:int=0
        var shared:int=0
        for mouth:Variant in provenance:
            if source_history.has(String(mouth)) and source_history[String(mouth)]!=id:
                incoming+=int(provenance[mouth])
            if prior_from.has(mouth):
                shared+=mini(int(prior_from[mouth]),int(provenance[mouth]))
        # Anchor and measured footprint proxy, not ID alone or nearest wet dot.
        # A retired ID may be replaced only by overlapping provenance.
        if distance>3.0 or _xz(center).distance_to(TARGET_XZ)>maxf(3.0,float(owner.get("radius",0))) or incoming<=0 or not bool(cut.get("initialized",false)):
            continue
        if id==target_id:
            prior_from=provenance.duplicate()
            return owner
        if not target_id.is_empty() and shared<=0:
            continue
        var score:float=-distance+minf(0.5,float(incoming)/200000.0)
        if score>best_score:
            second=best_score
            best_score=score
            best=owner
        else:
            second=maxf(second,score)
    if best.is_empty() or best_score-second<0.15:
        return {}
    var next_id:String=String(best["id"])
    if next_id!=target_id:
        var changes:Array=report.get("diagnostic_target_history",[])
        changes.append({"sim_s":s.get("g20_simulated_seconds",0),"old":target_id,"new":next_id,
            "center":best.get("center"),"anchor":best.get("g20_cut",{}).get("anchor"),
            "radius":best.get("radius"),"provenance":best.get("received_from_outlet_litres",{})})
        report["diagnostic_target_history"]=changes
        target_id=next_id
    prior_from=best.get("received_from_outlet_litres",{}).duplicate()
    return best

func _basin(s:Dictionary,id:String)->Dictionary:
    for b:Dictionary in s.get("basins",[]):
        if String(b.get("id",""))==id:
            return b
    return {}

func _external_receipt(s:Dictionary,owner:Dictionary,detailed:bool,excluded:Array[String]=[])->Dictionary:
    if owner.is_empty() or bool(owner.get("geometry_dirty",true)) or int(owner.get("revision",-1))!=37:
        return {}
    var id:String=String(owner["id"])
    var cut:Dictionary=owner.get("g20_cut",{})
    if not bool(cut.get("physical_sill",false)) or not bool(cut.get("bracket_refined",false)) or not owner.has("g21_effective_external_sill_m"):
        return {}
    var best:Dictionary={}
    for o:Dictionary in s.get("openings",[]):
        if String(o.get("source",""))!=id or int(o.get("revision",-1))!=37:
            continue
        var sill:float=float(o.get("sill_m",INF))
        if not is_finite(sill):
            continue
        if bool(o.get("r14_invalid_internal_mouth",true)) or int(o.get("r14_uncrossed_internal_litres",0))!=0 or String(o.get("reason","")) in ["SDF_SOLID_OR_SEALED","SDF_UNKNOWN_OR_REVISION"] or float(o.get("certified_area_m2",0))<=0:
            continue
        for proof:Dictionary in owner.get("r14_sill_candidates",[]):
            if not bool(proof.get("accepted",false)) or bool(proof.get("pending",true)) or not bool(proof.get("minimum_birth_certified",false)):
                continue
            if absf(float(proof.get("sill_m",INF))-sill)>EPS or float(proof.get("external_drop_m",0))<=0 or float(proof.get("flow_area_m2",0))<=0 or float(proof.get("flow_width_m",0))<=0:
                continue
            if absf(float(proof.get("flow_area_m2",0))-float(o.get("certified_area_m2",0)))>EPS or absf(float(proof.get("flow_y_m",INF))-float(o.get("physical_mouth_y",0)))>EPS:
                continue
            var receiver:String=String(proof.get("receiving_owner",""))
            if not excluded.is_empty() and (String(o.get("hydraulic_class",""))!="RESERVOIR_LINK" or String(o.get("downstream_owner",""))!=receiver):
                continue
            var downstream:Dictionary={}
            if receiver==id or (not excluded.is_empty() and (receiver.is_empty() or excluded.has(receiver))):
                continue
            if not receiver.is_empty():
                downstream=_basin(s,receiver)
                if downstream.is_empty() or bool(downstream.get("geometry_dirty",true)) or int(downstream.get("revision",-1))!=37 or int(proof.get("receiving_revision",-1))!=37 or float(downstream.get("head_m",INF))>=sill-EPS:
                    continue
            # Live opening receiver and backpressure must agree with the
            # certified exterior receipt. This is observation, not a gate
            # change to the original official replay.
            if o.has("downstream_drowned") and bool(o["downstream_drowned"]):
                continue
            if o.has("downstream_owner"):
                var live_receiver:String=String(o["downstream_owner"])
                if live_receiver==id or (not live_receiver.is_empty() and live_receiver!=receiver):
                    continue
            # Fail closed if a target-associated live physical link has drowned water.
            var submerged:bool=false
            for link:Dictionary in s.get("g21_physical_interfaces",[]):
                var other:String=""
                if String(link.get("owner_a",""))==id:
                    other=String(link.get("owner_b",""))
                elif String(link.get("owner_b",""))==id:
                    other=String(link.get("owner_a",""))
                if other.is_empty() or (not receiver.is_empty() and other!=receiver):
                    continue
                var peer:Dictionary=_basin(s,other)
                if not peer.is_empty() and float(peer.get("head_m",-INF))>=sill-EPS:
                    submerged=true
            if submerged:
                continue
            if detailed:
                var route:Array=o.get("certified_path",[])
                if route.size()<2 or not proof.has("crest_position"):
                    continue
                var crest:Vector3=proof["crest_position"]
                var throat:Vector3=o.get("throat",Vector3.ZERO)
                var exit:Vector3=o.get("exit",Vector3.ZERO)
                if minf(_xz(crest).distance_to(_xz(throat)),_xz(crest).distance_to(_xz(exit)))>0.4:
                    continue
                var proof_exit:Vector3=proof.get("exit",Vector3.ZERO)
                var path_match:bool=false
                for point:Vector3 in route:
                    if _xz(point).distance_to(_xz(proof_exit))<=0.4:
                        path_match=true
                if not path_match:
                    continue
            if best.is_empty() or sill<float(best["sill_m"]):
                best={"owner":id,"mouth":String(o["id"]),"sill_m":sill,"revision":37,
                    "proof":proof,"opening":o,"receiver":receiver,"receiver_head_m":downstream.get("head_m",null),
                    "receiver_receipt_at_detection":downstream.get("received_from_outlet_litres",{}).get(o["id"],0)}
    return best

# Observe both independently measured owners, including historic inlet
# provenance. A geometric neighbor alone is not enough to label the pair.
func _select_peer(s:Dictionary,target:Dictionary)->Dictionary:
    if target.is_empty():
        return {}
    var tid:String=String(target["id"])
    var intake:Dictionary=target.get("received_from_outlet_litres",{})
    var event_receiver:String=String(observed_mouth.get("receiver",""))
    var best:Dictionary={}
    var best_score:float=-INF
    var runner_up:float=-INF
    for candidate:Dictionary in s.get("basins",[]):
        var cid:String=String(candidate.get("id",""))
        if cid==tid:
            continue
        var center:Vector3=candidate.get("center",Vector3.ZERO)
        var cut:Dictionary=candidate.get("g20_cut",{})
        var anchor:Vector3=cut.get("anchor",center)
        var distance:float=_xz(anchor).distance_to(PEER_XZ)
        if distance>4.0 or not bool(cut.get("initialized",false)):
            continue
        var supplied:int=0
        for mouth:Variant in intake:
            if String(source_history.get(String(mouth),""))==cid:
                supplied+=int(intake[mouth])
        var named:bool=false
        for o:Dictionary in s.get("openings",[]):
            if String(o.get("source",""))==tid and String(o.get("downstream_owner",""))==cid:
                named=true
        var provenance:Dictionary=candidate.get("received_from_outlet_litres",{})
        var shared:int=0
        for mouth:Variant in provenance:
            shared+=mini(int(provenance[mouth]),int(peer_provenance.get(mouth,0)))
        # Initial identity requires inlet evidence or a named live outlet.
        # Replacement requires the same geometry and positive provenance.
        if supplied<=0 and not named and cid!=event_receiver and not (cid==peer_id and shared>0):
            continue
        if not peer_id.is_empty() and cid!=peer_id and shared<=0 and supplied<=0 and not named:
            continue
        var score:float=-distance+minf(2.0,float(supplied)/10000.0)
        if named or cid==event_receiver:
            score+=2.0
        if cid==peer_id:
            score+=4.0
        if score>best_score:
            runner_up=best_score
            best_score=score
            best=candidate
        else:
            runner_up=maxf(runner_up,score)
    if best.is_empty() or best_score-runner_up<0.15:
        return {}
    var next_id:String=String(best["id"])
    if next_id!=peer_id:
        var history:Array=report.get("diagnostic_peer_history",[])
        history.append({"sim_s":s.get("g20_simulated_seconds",0),"old":peer_id,"new":next_id,
            "center":best.get("center"),"anchor":best.get("g20_cut",{}).get("anchor"),
            "provenance":best.get("received_from_outlet_litres",{})})
        report["diagnostic_peer_history"]=history
        peer_id=next_id
    peer_provenance=best.get("received_from_outlet_litres",{}).duplicate()
    return best

# A peer-facing or unnamed drop cannot stop the outside-pair search.
# Require a separately measured third owner, not an endpoint guessed from XZ.
func _outside_pair_receipt(s:Dictionary,target:Dictionary,detailed:bool)->Dictionary:
    if target.is_empty():
        return {}
    var peer:Dictionary=_select_peer(s,target)
    if peer.is_empty():
        return {}
    var excluded:Array[String]=[String(target["id"]),String(peer["id"])]
    var best:Dictionary={}
    for candidate:Dictionary in [target,peer]:
        var receipt:Dictionary=_external_receipt(s,candidate,detailed,excluded)
        if receipt.is_empty():
            continue
        var opening:Dictionary=receipt.get("opening",{})
        if String(opening.get("hydraulic_class",""))!="RESERVOIR_LINK":
            continue
        if String(opening.get("downstream_owner",""))!=String(receipt.get("receiver","")):
            continue
        if best.is_empty() or float(receipt["sill_m"])<float(best["sill_m"]):
            best=receipt
    return best

func _pair_owner(b:Dictionary)->Dictionary:
    if b.is_empty():
        return {}
    return {"id":b.get("id"),"center":b.get("center"),"head_m":b.get("head_m"),
        "litres":b.get("litres"),"capacity_litres":b.get("capacity_litres"),
        "operational_litres":b.get("g20_capacity_operational_litres"),
        "investigated_litres":b.get("g20_capacity_investigated_litres"),
        "received_litres":b.get("received_litres"),
        "received_from":b.get("received_from_outlet_litres",{}),
        "relay_litres":b.get("relay_litres"),"retained_litres":b.get("relay_retained_litres"),
        "relay_attempts":b.get("relay_attempts"),"relay_sdf_queries":b.get("relay_sdf_queries"),
        "sill_m":b.get("g21_effective_external_sill_m"),"dirty":b.get("geometry_dirty"),
        "physical_sill_capacity_litres":b.get("g20_physical_sill_capacity_litres"),
        "above_crest_litres":b.get("g21_above_crest_litres"),"full_storage_reserved":b.get("g21_full_storage_reserved"),
        "operational_reached":b.get("g20_capacity_operational_reached"),"formation_sim_s":b.get("g20_formation_sim_s"),
        "revision":b.get("revision"),"generation":b.get("surface_generation"),
        "cut":b.get("g20_cut",{}),"independent_investigation":b.get("g21_independent_investigation",{}),
        "sill_candidates":b.get("r14_sill_candidates",[])}

func _pair_snapshot(s:Dictionary,target:Dictionary)->Dictionary:
    var peer:Dictionary=_select_peer(s,target)
    var tid:String=String(target.get("id",""))
    var pid:String=String(peer.get("id",""))
    if not tid.is_empty():
        pair_seen_ids[tid]="B"
    if not pid.is_empty():
        pair_seen_ids[pid]="C"
    # Preserve historical source identity even if the mouth retired before
    # the diagnostic boundary; absent counters remain absent.
    for route:Variant in source_history:
        var src:String=String(source_history[route])
        if pair_seen_ids.has(src):
            pair_route_owners[route]=src
    var mouths:Array=[]
    for o:Dictionary in s.get("openings",[]):
        var oid:String=String(o.get("id",""))
        var src:String=String(o.get("source",""))
        if pair_seen_ids.has(src):
            pair_route_owners[oid]=src
        if pair_route_owners.has(oid):
            mouths.append(o)
    var owners:Array=[]
    for b:Dictionary in s.get("basins",[]):
        var arrivals:Dictionary={}
        var from:Dictionary=b.get("received_from_outlet_litres",{})
        for route:Variant in pair_route_owners:
            if from.has(route):
                arrivals[route]=int(from[route])
        owners.append({"id":b.get("id"),"center":b.get("center"),"head_m":b.get("head_m"),
            "litres":b.get("litres"),"received_from_pair":arrivals,
            "formation_sim_s":b.get("g20_formation_sim_s"),"revision":b.get("revision"),
            "generation":b.get("surface_generation"),"dirty":b.get("geometry_dirty"),
            "floor_m":b.get("g20_cut",{}).get("floor_m")})
    var mobile:Dictionary={}
    for p:Dictionary in s.get("parcels",[]):
        var route:String=String(p.get("source_opening",""))
        if not pair_route_owners.has(route):
            continue
        var data:Dictionary=mobile.get(route,{"litres":0,"count":0,"positions":[],"phase_litres":{}})
        var amount:int=int(p.get("litres",0))
        data["litres"]=int(data["litres"])+amount
        data["count"]=int(data["count"])+1
        var phases:Dictionary=data["phase_litres"]
        var phase:String=String(p.get("phase",""))
        phases[phase]=int(phases.get(phase,0))+amount
        var positions:Array=data["positions"]
        if positions.size()<8:
            positions.append({"id":p.get("id"),"position":p.get("position"),"litres":amount,
                "phase":phase,"relay_origin_opening":p.get("relay_origin_opening","")})
        mobile[route]=data
    var reasons:Dictionary={}
    for key:Variant in s.get("survey_reasons",{}):
        for route:Variant in pair_route_owners:
            if String(key).ends_with(":"+String(route)):
                reasons[key]=s["survey_reasons"][key]
                break
    return {"resolved":not target.is_empty() and not peer.is_empty(),"B":_pair_owner(target),
        "C":_pair_owner(peer),"role_history":pair_seen_ids.duplicate(),
        "mouth_owners":pair_route_owners.duplicate(),"mouths":mouths,
        "owner_arrivals":owners,"mobile_routes":mobile,"relay_guards":reasons}

func _row(s:Dictionary,owner:Dictionary,phase:String)->Dictionary:
    var outgoing:Array=[]
    var feeder:Array=[]
    var destination:Array=[]
    var route_ids:Dictionary={}
    var id:String=String(owner.get("id",target_id))
    if not observed_mouth.is_empty():
        route_ids[String(observed_mouth["mouth"])]=true
    var intake:Dictionary=owner.get("received_from_outlet_litres",{})
    for o:Dictionary in s.get("openings",[]):
        var oid:String=String(o.get("id",""))
        if String(o.get("source",""))==id or route_ids.has(oid):
            outgoing.append(o)
            route_ids[oid]=true
        if String(o.get("source",""))==String(s.get("primary_owner","")) or intake.has(oid):
            feeder.append(o)
    var mobile_routes:Dictionary={}
    for parcel:Dictionary in s.get("parcels",[]):
        var route:String=String(parcel.get("source_opening",""))
        if route_ids.has(route) or intake.has(route):
            mobile_routes[route]=int(mobile_routes.get(route,0))+int(parcel.get("litres",0))
    for b:Dictionary in s.get("basins",[]):
        if String(b.get("id",""))==id:
            continue
        var arrivals:Dictionary={}
        var from:Dictionary=b.get("received_from_outlet_litres",{})
        for mouth:Variant in route_ids:
            if int(from.get(mouth,0))>0:
                arrivals[mouth]=from[mouth]
        if not arrivals.is_empty() or String(b.get("id",""))==String(observed_mouth.get("receiver","")):
            destination.append({"id":b.get("id"),"center":b.get("center"),"head_m":b.get("head_m"),
                "litres":b.get("litres"),"received_from_target":arrivals})
    var cut:Dictionary=owner.get("g20_cut",{})
    var compact_cut:Dictionary={}
    for key:String in ["state","capacity_limit_state","capacity_investigated_litres","capacity_operational_litres","investigated_top_m","certified_top_m","target_m","closed_cm","open_cm","attempts","trial_starts","visited_nodes","queued_nodes","work_pages","sdf_queries","cache_hits","work_ms","capacity_expansions","frontier_expansions","structural_limit","physical_sill","physical_sill_m","owner_contact_known","owner_witness_count","owner_witness_cursor"]:
        if cut.has(key):
            compact_cut[key]=cut[key]
    var row:Dictionary={"phase":phase,"sim_s":s.get("g20_simulated_seconds",0),"revision":s.get("revision",0),
        "target_id":id,"target_resolved":not owner.is_empty(),"center":owner.get("center"),
        "anchor":cut.get("anchor"),"radius":owner.get("radius"),"generation":owner.get("surface_generation"),
        "litres":owner.get("litres"),"head_m":owner.get("head_m"),"capacity_certified_litres":owner.get("capacity_litres"),
        "capacity_operational_litres":owner.get("g20_capacity_operational_litres"),
        "capacity_investigated_litres":owner.get("g20_capacity_investigated_litres"),
        "effective_external_sill_m":owner.get("g21_effective_external_sill_m"),
        "received_litres":owner.get("received_litres"),"received_from":intake,"relay_litres":owner.get("relay_litres"),
        "dirty":owner.get("geometry_dirty"),"blockers":owner.get("g20_publication_blockers",[]),
        "certification":compact_cut,"intake_attempts":owner.get("g20_intake_attempts",{}),
        "intake_sdf_queries":owner.get("g20_intake_sdf_queries",0),"relay_attempts":owner.get("relay_attempts",0),
        "relay_sdf_queries":owner.get("relay_sdf_queries",0),"sill_candidates":owner.get("r14_sill_candidates",[]),
        "source_emitted_litres":_source_emission(s),"primary_litres":s.get("primary_litres"),
        "primary_head_m":s.get("primary_head"),"feeders":feeder,"outgoing":outgoing,"destinations":destination,
        "mobile_by_route":mobile_routes,"mobile_litres":s.get("parcel_litres",0),
        "physical_interfaces":s.get("g21_physical_interfaces",[]),"direct_litres":s.get("g21_physical_direct_transfer_litres",0),
        "ledger_exact":s.get("ledger_exact",false),"balance_litres":int(s.get("initial_litres",baseline))+int(s.get("injected_litres",0))-int(s.get("reservoir_litres",0))-int(s.get("parcel_litres",0)),
        "fps":Engine.get_frames_per_second(),"step":runtime.last_rpl2_step,
        "survey_reasons":s.get("survey_reasons",{}),"last_survey_reason":s.get("last_survey_reason","")}
    row["pair"]=_pair_snapshot(s,owner)
    return row

# Post-original only. Sample direct parcels by immutable pose, not relay.
# Full counters cover all observed parcels; position list is bounded.
func _r9f_trace(s:Dictionary,owner:Dictionary,force:bool=false)->void:
    if r9f_series==null:
        return
    var sim:float=float(s.get("g20_simulated_seconds",0))
    var bid:String=String(owner.get("id",""))
    var mouths:Dictionary={}
    var active:bool=false
    for o:Dictionary in s.get("openings",[]):
        if bid.is_empty() or String(o.get("source",""))!=bid:
            continue
        var oid:String=String(o.get("id",""))
        var observed:Dictionary=o.duplicate()
        observed["r9f_upstream_proved"]=int(s.get("survey_reasons",{}).get("g21_r9e_upstream_proved:"+oid,0))
        mouths[oid]=observed
        if bool(o.get("r9f_adaptive_pose",false)) and int(observed["r9f_upstream_proved"])>0:
            active=true
    if not force and sim<r9f_next_sim and (not active or r9f_first_recovery):
        return
    r9f_next_sim=sim+(0.25 if active or r9f_first_recovery else 2.0)
    var aggregates:Dictionary={}
    for p:Dictionary in s.get("parcels",[]):
        var oid:String=String(p.get("source_opening",""))
        if not mouths.has(oid) or not p.has("r9f_pose_version") or int(p.get("relay_hops",0))!=0 or not String(p.get("relay_origin_opening","")).is_empty() or not String(p.get("relay_origin_owner","")).is_empty():
            continue
        var key:String=oid+"@"+str(p["r9f_pose_version"])
        var q:Dictionary=aggregates.get(key,{"mouth":oid,"pose_version":p["r9f_pose_version"],"count":0,"litres":0,"outside_litres":0,"terminal_litres":0,"confirmed_litres":0,"positions":[]})
        var amount:int=int(p.get("litres",0))
        q["count"]=int(q["count"])+1
        q["litres"]=int(q["litres"])+amount
        if bool(p.get("r9f_source_outside",false)):
            q["outside_litres"]=int(q["outside_litres"])+amount
        if bool(p.get("r9f_terminal_crossed",false)):
            q["terminal_litres"]=int(q["terminal_litres"])+amount
        if bool(p.get("r9f_confirmed_departure",false)):
            q["confirmed_litres"]=int(q["confirmed_litres"])+amount
        var positions:Array=q["positions"]
        if positions.size()<32:
            positions.append({"id":p.get("id"),"position":p.get("position"),"velocity":p.get("velocity"),"litres":amount,
                "phase":p.get("phase"),"outside":p.get("r9f_source_outside"),"terminal":p.get("r9f_terminal_crossed"),"confirmed":p.get("r9f_confirmed_departure")})
        aggregates[key]=q
    var receipts:Array=[]
    var destinations:Dictionary={}
    for b:Dictionary in s.get("basins",[]):
        destinations[String(b.get("id",""))]={"litres":b.get("litres"),"center":b.get("center"),"head_m":b.get("head_m"),"revision":b.get("revision"),"dirty":b.get("geometry_dirty"),"formation_sim_s":b.get("g20_formation_sim_s")}
    for rec:Dictionary in s.get("r9f_direct_retention",[]):
        if String(rec.get("source",""))==bid:
            receipts.append(rec)
    var peer:Dictionary=_select_peer(s,owner)
    var camera:Camera3D=root.get_camera_3d()
    var camera_receipt:Dictionary={}
    if camera!=null:
        camera_receipt={"position":camera.global_position,"transform":camera.global_transform,"fov":camera.fov}
    var row:Dictionary={"sim_s":sim,"revision":s.get("revision"),"ledger_exact":s.get("ledger_exact"),"B":bid,"C":peer.get("id",""),
        "B_litres":owner.get("litres"),"B_head_m":owner.get("head_m"),"B_received_litres":owner.get("received_litres"),
        "B_generation":owner.get("surface_generation"),"mouths":mouths,"mobile":aggregates,
        "receipts":receipts,"destinations":destinations,"truncated":s.get("r9f_receipts_truncated",false),
        "camera":camera_receipt}
    r9f_series.store_line(JSON.stringify(row))
    r9f_series.flush()
    if active and not r9f_first_recovery:
        r9f_first_recovery=true
        var detail:Dictionary=runtime.session.rpl2_snapshot(true)
        _write_json("r9f-first-recovery.json",{"row":row,"snapshot":detail})
        print("R9F_FIRST_RECOVERY sim=",sim," B=",bid)

func _sample(s:Dictionary,owner:Dictionary,phase:String)->void:
    last_row=_row(s,owner,phase)
    # Query only B/C and actual recipients, on sampled generation/head changes.
    # Native API caps the surface at 4096 cells; a truncated receipt is not a full domain proof.
    var pair:Dictionary=last_row.get("pair",{})
    var roles:Dictionary={}
    for role:String in ["B","C"]:
        var b:Dictionary=pair.get(role,{})
        if not b.is_empty():
            roles[String(b.get("id",""))]=role
    var receipts:Array=[]
    for b:Dictionary in pair.get("owner_arrivals",[]):
        var id:String=String(b.get("id",""))
        if id.is_empty() or (not roles.has(id) and b.get("received_from_pair",{}).is_empty()):
            continue
        var stamp:Array=[b.get("revision"),b.get("generation"),b.get("head_m"),b.get("dirty")]
        if r9d_surface_stamps.get(id,[])==stamp:
            continue
        r9d_surface_stamps[id]=stamp
        # Quantized generation changes are recorded without another simulation tick.
        var footprint:Dictionary=runtime.session.rpl3_surface_cells(id)
        receipts.append({"owner":id,"role":roles.get(id,"recipient"),"stamp":stamp,"footprint":footprint})
    last_row["r9d_surface_receipts"]=receipts
    if start_row.is_empty():
        start_row=last_row.duplicate(true)
    if series!=null:
        series.store_line(JSON.stringify(last_row))
        series.flush()
    _checkpoint(s,phase)

func _capture(label:String,s:Dictionary)->void:
    # Stable named F9 copy (original exporter uses second-resolution names).
    var path:String=runtime.export_rpl2_diagnostics()
    var copied:bool=false
    if not path.is_empty() and FileAccess.file_exists(path):
        copied=DirAccess.copy_absolute(path,_folder().path_join(label+"-F9.json"))==OK
    report[label+"_f9_copied"]=copied
    report[label+"_capture_sim_s"]=s.get("g20_simulated_seconds",0)
    await _human_shot(label+"-surface")
    var event:=InputEventKey.new()
    event.keycode=KEY_F10
    event.pressed=true
    runtime.call("_input",event)
    await _human_shot(label+"-F10")
    runtime.call("_input",event)

func _finish(reason:String,code:int)->void:
    # Freeze only at the endpoint, after the observation; no hidden extra ticks.
    if runtime!=null and runtime.session!=null and runtime.running:
        runtime.set_process(false)
        var detail:Dictionary=runtime.session.rpl2_snapshot(true)
        _write_json("rf-final-snapshot.json",detail)
        report["rf_trace_status"]=runtime.session.rfc123_status(true)
        report["rf_representative"]=rf_representative
        report["rf_representative_window"]=rf_representative_window
        report["rf_peak_small"]=rf_peak_small
        report["rf_budget_reason"]=rf_budget_reason
        report["rf_end_sim_s"]=detail.get("g20_simulated_seconds",0.0)
    # Separate diagnostic status, never an official Human37 PASS.
    report["diagnostic_only"]=true
    report["diagnostic_outcome"]=reason
    report["diagnostic_event"]=observed_mouth
    report["diagnostic_event_sim_s"]=event_sim
    report["diagnostic_last_row"]=last_row
    report["diagnostic_start_row"]=start_row
    if runtime!=null and runtime.session!=null and runtime.running:
        var s:Dictionary=runtime.session.rpl2_snapshot()
        report["diagnostic_last_sim_s"]=s.get("g20_simulated_seconds",0)
        _checkpoint(s,"finished:"+reason)
    if series!=null:
        series.close()
    if r9f_series!=null:
        r9f_series.close()
    super._finish(reason,code)

func _run()->void:
    if DisplayServer.get_name()=="headless":
        _finish("GPU_DESKTOP_REQUIRED",2)
        return
    DisplayServer.window_set_size(Vector2i(1280,720))
    root.size=Vector2i(1280,720)
    var fixture_path:String=OS.get_environment("G21_HUMAN_FIXTURE")
    if fixture_path.is_empty() or not FileAccess.file_exists(fixture_path):
        _finish("G21_HUMAN_FIXTURE_MISSING",3)
        return
    var fixture=JSON.parse_string(FileAccess.get_file_as_string(fixture_path))
    if not fixture is Dictionary or int(fixture.get("seed",0))!=20261119 or fixture.get("source_f9_sha256","")!="00fb06989689af8cbedc08cfbcfc38cf41658c2d293c246526b8dfd8a6aafaba":
        _finish("G21_HUMAN_FIXTURE_INVALID",3)
        return
    var edits:Array=fixture.get("edits",[])
    if edits.size()!=37 or absf(float(fixture.get("horizon_sim_s",0))-282.75)>0.001:
        _finish("G21_HUMAN_FIXTURE_CONTRACT",3)
        return
    var scene:PackedScene=load("res://scenes/v3_rpl2_main.tscn")
    if scene==null:
        _finish("G21_HUMAN_SCENE",4)
        return
    var start:int=Time.get_ticks_usec()
    rf_deadline=Time.get_ticks_msec()+2400000
    runtime=scene.instantiate()
    root.add_child(runtime)
    if not runtime.running or not runtime.session.rpl2_enabled():
        _finish("G21_HUMAN_RUNTIME",4)
        return
    if not bool(runtime.session.rfc123_status(false).get("enabled",false)):
        _finish("RF_TRACE_NOT_ENABLED",4)
        return
    _write_json("rf-initial-snapshot.json",runtime.session.rpl2_snapshot(true))
    player=runtime.world.get_node("Player")
    controller=runtime.world.get_node("EditController")
    player.set_process(false)
    player.set_physics_process(false)
    player.set_process_input(false)
    player.set_process_unhandled_input(false)
    controller.set_process(false)
    controller.set_process_unhandled_input(false)
    baseline=int(_snap().get("primary_litres",0))
    report["human_fixture"]=fixture
    report["human_timing"]=[]
    report["human_timing_limitation"]="Original monotonic edit schedule, deterministic camera; per-edit simulated times and camera not recorded."
    for i in range(edits.size()):
        var edit:Dictionary=edits[i]
        var point:Array=edit.get("center",[])
        if point.size()!=3 or int(edit.get("revision",0))!=i+1 or bool(edit.get("add",true)) or absf(float(edit.get("radius_m",0))-1.5)>0.0001:
            _finish("G21_HUMAN_INVALID_BRUSH",5)
            return
        var scheduled:int=int(edit.get("event_monotonic_usec",0))
        var where:=Vector3(float(point[0]),float(point[1]),float(point[2]))
        player.global_position=where+Vector3(0,11,7)
        while Time.get_ticks_usec()-start<scheduled:
            if _rf_stop():
                _finish(rf_budget_reason,0)
                return
            await process_frame
        var until:int=Time.get_ticks_msec()+20000
        var accepted:bool=false
        while Time.get_ticks_msec()<until:
            if _rf_stop():
                _finish(rf_budget_reason,0)
                return
            if runtime.world.can_edit_sphere(where,1.5):
                controller.call("_do_edit",where,false)
                var result:String=String(controller.get("last_edit_result"))
                if result=="accepted" and runtime.last_revision==i+1:
                    accepted=true
                    break
                if result!="deferred":
                    break
            await process_frame
        if not accepted:
            _finish("G21_HUMAN_EDIT_"+str(i+1),6)
            return
        var s:Dictionary=_snap()
        report["edits"].append({"p":where,"revision":runtime.last_revision,"radius_m":1.5,"add":false})
        report["human_timing"].append({"revision":i+1,"scheduled_usec":scheduled,
            "actual_usec":Time.get_ticks_usec()-start,"sim_s":s.get("g20_simulated_seconds",0)})
        _remember_sources(s)
        _human_sample(s,"original")
        if not bool(s.get("ledger_exact",false)):
            _finish("G21_HUMAN_LEDGER",7)
            return
    await _move(human_origin+Vector3(2,13,8),12)
    var next_sample:float=0.0
    var deadline:int=rf_deadline
    var original:Dictionary={}
    while Time.get_ticks_msec()<deadline:
        if _rf_stop():
            _finish(rf_budget_reason,0)
            return
        var s:Dictionary=_snap()
        var sim:float=float(s.get("g20_simulated_seconds",0))
        if not bool(s.get("ledger_exact",false)):
            _finish("G21_HUMAN_LEDGER",7)
            return
        if sim>=next_sample or sim>=282.75-0.0001:
            _remember_sources(s)
            original=_human_sample(s,"original")
            next_sample=sim+1.0
        if sim>=282.75-0.0001:
            break
        await process_frame
    if float(original.get("sim_s",0))<282.75-0.0001 or runtime.last_revision!=37:
        _finish("RF_ORIGINAL_HORIZON_NOT_REACHED",8)
        return
    report["human_original_final"]=original
    report["human_original_f9"]=runtime.export_rpl2_diagnostics()
    report["human_peak"]={"capacity":human_peak_capacity,"received":human_peak_received,
        "nodes":human_peak_nodes,"pages":human_peak_pages,"sill":human_peak_sill,"relay":human_peak_relay}
    # Independent full-limit causal diagnostic remains required in CI.
    var receipt:Dictionary=_human_progress(original)
    report["human_causal_receipt"]=receipt
    var progressed:bool=bool(receipt.get("accepted",false))
    report["human_causal_progress"]=progressed
    # Same official original-phase decision as the unchanged official test.
    var original_ok:bool=progressed and original.get("structural_limit_owners",[]).is_empty() and int(original.get("internal_return",1))==0 and int(original.get("false_sill",1))==0
    report["diagnostic_original_gate"]={"status":"PASS_ORIGINAL_PHASE" if original_ok else "FAIL",
        "reason":"ORIGINAL_CAUSAL_GATE_PASS" if original_ok else "G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN",
        "source_emitted_litres":original.get("source_emitted",0),"required_litres":193276,
        "sim_s":original.get("sim_s",0),"revision":37,"receipt":receipt}
    report["diagnostic_only"]=true
    report["diagnostic_target_rule"]="anchor/footprint proxy and live intake provenance; no hardcoded ID; ambiguous re-identification withheld"
    report["diagnostic_detection_limit"]="frame-observed outside-pair publication; named third owner with refined matching drop proof, detailed path and live classified receiver; unnamed cave drops remain unproven"
    report["diagnostic_pair_rule"]="B by region and intake; C near historical peer geometry with supplied or named receiver evidence; no fixed IDs; gross intake receipts not net storage"
    series=FileAccess.open(_folder().path_join("series.jsonl"),FileAccess.WRITE)
    if series==null:
        _finish("DIAGNOSTIC_SERIES_OPEN_FAILED",20)
        return
    r9f_series=FileAccess.open(_folder().path_join("r9f-trajectory.jsonl"),FileAccess.WRITE)
    if r9f_series==null:
        _finish("R9F_TRAJECTORY_OPEN_FAILED",20)
        return
    var boundary:Dictionary=_snap()
    var target:Dictionary=_select_target(boundary)
    _r9f_trace(boundary,target,true)
    _sample(boundary,target,"original_boundary")
    _write_json("original-gate.json",report["diagnostic_original_gate"])
    # Preserve original sample and gate before rendering additional frames.
    var already:Dictionary=_outside_pair_receipt(boundary,target,false)
    if not already.is_empty():
        var detail:Dictionary=runtime.session.rpl2_snapshot(true)
        observed_mouth=_outside_pair_receipt(detail,_basin(detail,String(target["id"])),true)
        if not observed_mouth.is_empty():
            event_sim=float(detail.get("g20_simulated_seconds",0))
            report["diagnostic_publication_before_or_at_boundary"]=true
            _sample(detail,_basin(detail,String(target["id"])),"sill_detected")
            _write_json("sill-event.json",{"sim_s":event_sim,"receipt":observed_mouth,"snapshot":detail})
    await _capture("original",boundary)
    if event_sim>=0:
        await _capture("sill",_snap())
    # No closing brushes, no source mutations, no reset, no camera relocation.
    deadline=rf_deadline
    next_sample=float(boundary.get("g20_simulated_seconds",0))
    while Time.get_ticks_msec()<deadline:
        if _rf_stop():
            _finish(rf_budget_reason,0)
            return
        var s:Dictionary=_snap()
        var sim:float=float(s.get("g20_simulated_seconds",0))
        var owner:Dictionary=_select_target(s)
        if not bool(s.get("ledger_exact",false)) or int(s.get("revision",-1))!=37:
            _sample(s,owner,"interrupted")
            await _capture("interrupted",s)
            _finish("DIAGNOSTIC_LEDGER_OR_REVISION",21)
            return
        _r9f_trace(s,owner)
        _rf_observe(s,owner)
        if event_sim<0 and sim<=SEARCH_END+EPS:
            var possible:Dictionary=_outside_pair_receipt(s,owner,false)
            if not possible.is_empty():
                var detail:Dictionary=runtime.session.rpl2_snapshot(true)
                var verified:Dictionary=_outside_pair_receipt(detail,_basin(detail,String(owner["id"])),true)
                if not verified.is_empty():
                    observed_mouth=verified
                    event_sim=float(detail.get("g20_simulated_seconds",0))
                    _sample(detail,_basin(detail,String(owner["id"])),"sill_detected")
                    _write_json("sill-event.json",{"sim_s":event_sim,"receipt":observed_mouth,"snapshot":detail})
                    print("G21_PROLONGED_SILL sim=",event_sim," owner=",target_id," mouth=",observed_mouth["mouth"]," sill=",observed_mouth["sill_m"])
                    await _capture("sill",detail)
                    # Re-snapshot after drawing, never use pre-capture time.
                    continue
        # Preserve the full R9-D comparison horizon even if an early named mouth appears.
        var end_sim:float=SEARCH_END
        if sim>=next_sample or sim>=end_sim-EPS:
            _sample(s,owner,"post_sill" if event_sim>=0 else "search")
            next_sample=sim+2.0
        # A complete representative window is necessary; observe at least 60s after named recovery.
        if sim>=end_sim-EPS or (rf_representative and event_sim>=0 and sim-event_sim>=POST_SECONDS):
            runtime.set_process(false)
            var conclusion:String="RF_REPRESENTATIVE_COLLECTION" if rf_representative else "RF_INSUFFICIENT_OPPORTUNITY"
            if owner.is_empty() or _select_peer(s,owner).is_empty():
                conclusion="RF_TARGET_UNRESOLVED"
            report["diagnostic_requested_end_sim_s"]=end_sim
            report["diagnostic_observed_end_sim_s"]=sim
            report["diagnostic_post_sill_sim_s"]=sim-event_sim if event_sim>=0 else 0.0
            _r9f_trace(s,owner,true)
            _write_json("end-snapshot.json",runtime.session.rpl2_snapshot(true))
            await _capture("end",s)
            _finish(conclusion,0)
            return
        await process_frame
    runtime.set_process(false)
    var s:Dictionary=_snap()
    _sample(s,_select_target(s),"timeout")
    rf_budget_reason="RF_WALL_LIMIT"
    _finish(rf_budget_reason,0)
