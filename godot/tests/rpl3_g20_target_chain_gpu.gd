extends "res://tests/rpl2_gpu_smoke.gd"
# The original generic provenance gate remains intact in its own Action.
# This additional gate demands the actual excavated B and C locations.
# Same fixture, wall-clock deadlines, terrain, runtime and ledger checks.
func _inspect(s:Dictionary)->void:
    var old_spill:bool=bool(report.get("spill_seen",false))
    var old_chain:bool=bool(report.get("chain_seen",false))
    var old_b:String=String(report.get("b_basin_id",""))
    var old_c:String=String(report.get("c_basin_id",""))
    var old_emitted:int=int(report.get("b_emitted_litres",0))
    var old_arrived:int=int(report.get("c_received_litres",0))
    super._inspect(s)
    if bool(report["chain_seen"]) and not old_chain:
        report["generic_chain_observed"]={"b":report["b_basin_id"],"c":report["c_basin_id"],"litres":report["c_received_litres"]}
    report["spill_seen"]=old_spill
    report["chain_seen"]=old_chain
    report["b_basin_id"]=old_b
    report["c_basin_id"]=old_c
    report["b_emitted_litres"]=old_emitted
    report["c_received_litres"]=old_arrived
    var b_ids:Dictionary={}
    var c_ids:Dictionary={}
    for basin in s.get("basins",[]):
        var at:Vector3=basin.get("center",Vector3.ZERO)
        var id:String=String(basin.get("id",""))
        if Vector2(at.x-123.0,at.z-27.0).length()<=4.0:
            b_ids[id]=basin
        if Vector2(at.x-147.0,at.z-27.0).length()<=4.0:
            c_ids[id]=basin
    for o in s.get("openings",[]):
        var bid:String=String(o.get("source",""))
        var amount:int=int(o.get("emitted_litres",0))
        if not b_ids.has(bid) or amount<=0:
            continue
        report["spill_seen"]=true
        if amount>int(report["b_emitted_litres"]):
            report["b_emitted_litres"]=amount
            report["b_basin_id"]=bid
        for rid in c_ids:
            var intake:Dictionary=c_ids[rid].get("received_from_outlet_litres",{})
            var arrived:int=int(intake.get(o.get("id",""),0))
            if arrived>0 and rid!=bid:
                report["chain_seen"]=true
                report["b_basin_id"]=bid
                report["c_basin_id"]=rid
                report["c_received_litres"]=maxi(int(report["c_received_litres"]),arrived)
    var sim:float=float(s.get("g20_simulated_seconds",0.0))
    report["target_B"]=b_ids
    report["target_C"]=c_ids
    report["sim_s"]=sim
    var bucket:int=int(floor(sim/5.0))
    if not report.has("target_timeline"):
        report["target_timeline"]={}
    if not report["target_timeline"].has(str(bucket)):
        var blocked:int=0
        for parcel in s.get("parcels",[]):
            if int(parcel.get("blocked_ticks",parcel.get("blocked_contact_ticks",0)))>=100:
                blocked+=int(parcel.get("litres",0))
        report["target_timeline"][str(bucket)]={"sim_s":sim,"b":b_ids,"c":c_ids,"mobile_litres":s.get("parcel_litres",0),"blocked100":blocked,"ledger_exact":s.get("ledger_exact",false),"motion_ms":s.get("last_step_motion_ms",0),"offcentre":s.get("last_step_offcentre_supports",0)}
