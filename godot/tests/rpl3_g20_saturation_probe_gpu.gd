extends "res://tests/rpl3_g20_target_chain_gpu.gd"
# Diagnostic only: preserve the original geographic gate and failure code.
# Observe continued real inflow at unchanged terrain revision; then compare
# SDF residency at two camera locations, without injecting water or edits.
func _witness()->Dictionary:
    var rows:Array=[]
    for ix in range(121,150,2):
        for y in [-0.8,0.0,0.8,1.4,2.0,2.8]:
            var at:Vector3=Vector3(float(ix),float(y),27.0)
            var q:Dictionary=_probe(at)
            rows.append({"at":at,"sdf":q.get("sdf",null),"known":not q.is_empty(),"revision":q.get("revision",null)})
    return {"camera":player.global_position,"samples":rows}
func _finish(reason:String,code:int)->void:
    if code!=0 and reason in ["NO_EFFECTIVE_B_OUTFLOW","NO_POSITIVE_B_TO_C_TRANSFER"] and runtime!=null and runtime.running:
        var initial:Dictionary=_snap()
        report["original_geographic_gate"]={"status":"FAIL","reason":reason,"sim_s":initial.get("g20_simulated_seconds",0.0),"basins":initial.get("basins",[]),"mobile_litres":initial.get("parcel_litres",0)}
        var revision:int=runtime.last_revision
        await _move(Vector3(107,18,35),120)
        report["original_camera_sdf"]=_witness()
        var start:float=float(_snap().get("g20_simulated_seconds",0.0))
        var deadline:int=Time.get_ticks_msec()+120000
        while Time.get_ticks_msec()<deadline:
            var s:Dictionary=_snap()
            if runtime.last_revision!=revision or not bool(s.get("ledger_exact",false)):
                super._finish("EXTENDED_DIAGNOSTIC_LEDGER_OR_REVISION",30)
                return
            _inspect(s)
            if bool(report["chain_seen"]) or float(s.get("g20_simulated_seconds",0.0))-start>=120.0:
                break
            await create_timer(0.35).timeout
        report["extended_original_camera"]={"chain_seen":report["chain_seen"],"spill_seen":report["spill_seen"],"sim_s":report["sim_s"],"b":report["target_B"],"c":report["target_C"],"sdf":_witness()}
        # This is a controlled residency diagnostic, NOT a halo or a pass
        # of the original camera/time gate.
        if not bool(report["chain_seen"]):
            await _move(Vector3(135,18,35),120)
            report["shifted_camera_sdf"]=_witness()
            var after:Dictionary=_snap()
            if runtime.last_revision!=revision or not bool(after.get("ledger_exact",false)):
                super._finish("EXTENDED_DIAGNOSTIC_LEDGER_OR_REVISION",30)
                return
            _inspect(after)
    super._finish(reason,code)
