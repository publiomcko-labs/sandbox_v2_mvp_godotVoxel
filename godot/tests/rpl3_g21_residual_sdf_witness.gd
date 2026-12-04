extends "res://tests/rpl3_g21_relay_focal.gd"
# Diagnostic only: inherited fixture, same edits, scale, timers and gates.
# Capture after the ordinary 240s drain and drained screenshot.
# No solver state change, no terrain edit, no change to the focal result.
func _grid(origin:Vector3, dims:Vector3i, spacing:float, rev:int)->Dictionary:
    var values:Array=[]
    var unknown:int=0
    var wrong_revision:int=0
    for iy in range(dims.y):
        for iz in range(dims.z):
            for ix in range(dims.x):
                var p:Vector3=origin+Vector3(ix,iy,iz)*spacing
                var v:Dictionary=runtime.session.rpl2_sdf_probe(runtime.world,p)
                if int(v.get("revision",-1))!=rev:
                    wrong_revision+=1
                if not bool(v.get("known",false)) or int(v.get("revision",-1))!=rev:
                    values.append(null)
                    unknown+=1
                else:
                    values.append(float(v["sdf"]))
    return {"origin":[origin.x,origin.y,origin.z],"dimensions":[dims.x,dims.y,dims.z],
        "spacing_m":spacing,"order":"y,z,x","values":values,"unknown":unknown,
        "wrong_revision":wrong_revision}

func _shot(name:String)->void:
    await super._shot(name)
    if name!="g21-drained-surface":
        return
    var s:Dictionary=runtime.session.rpl2_snapshot()
    var rev:int=int(s.get("revision",-1))
    var footprints:Array=[]
    for b:Dictionary in s.get("basins",[]):
        var center:Vector3=b.get("center",Vector3.ZERO)
        if Vector2(center.x-103.0,center.z-30.0).length()>5:
            continue
        footprints.append(runtime.session.rpl3_surface_cells(String(b["id"])))
    var receipt:Dictionary={"schema":"g21_residual_sdf_witness_v1",
        "revision":rev,"sim_s":s.get("g20_simulated_seconds",0.0),
        "runtime":OS.get_environment("RPL2_RUNTIME_SHA"),
        "native":OS.get_environment("RPL2_NATIVE_SHA256"),
        "engine":OS.get_environment("RPL2_GODOT_SHA256"),
        "parcels":s.get("parcels",[]),"basins":s.get("basins",[]),
        "conflicts":s.get("g21_formation_conflicts",[]),"footprints":footprints,
        "ledger_exact":s.get("ledger_exact",false)}
    var coarse:Dictionary=_grid(Vector3(101.0,1.45,28.0),Vector3i(73,21,73),0.0625,rev)
    var fine:Dictionary=_grid(Vector3(102.3976,1.60,29.4024),Vector3i(49,31,49),0.025,rev)
    receipt["grids"]=[coarse,fine]
    var after:Dictionary=runtime.session.rpl2_snapshot()
    receipt["same_snapshot"]=int(after.get("revision",-2))==rev and int(after.get("parcel_litres",-1))==int(s.get("parcel_litres",-2)) and float(after.get("g20_simulated_seconds",-1.0))==float(s.get("g20_simulated_seconds",-2.0)) and bool(after.get("ledger_exact",false))
    var dest:String=OS.get_environment("RPL2_DIAGNOSTIC_ROOT").path_join("g21-residual-sdf-witness.json")
    var f:=FileAccess.open(dest,FileAccess.WRITE)
    if f!=null:
        f.store_string(JSON.stringify(receipt))
        f.close()
        report["g21_residual_witness"]={"written":true,"revision":rev,"same_snapshot":receipt["same_snapshot"],
            "unknown":[coarse["unknown"],fine["unknown"]]}
    print("G21_RESIDUAL_SDF_WITNESS revision=",rev," unknown=",coarse["unknown"],"/",fine["unknown"]," unchanged=",receipt["same_snapshot"])
