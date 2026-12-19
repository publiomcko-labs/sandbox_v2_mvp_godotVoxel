extends "res://tests/rpl3_g21_human_rev37.gd"
# DIAGNOSTIC ONLY: prints why the causal-progress gate fails. No gate change,
# no simulation change; it only reads the receipt the parent already computes.
func _human_progress(original:Dictionary)->Dictionary:
    var r:Dictionary=super._human_progress(original)
    var rows:Array=[]
    for x:Dictionary in r.get("receipts",[]):
        var f:Dictionary=x.get("final",{})
        var cut:Dictionary=f.get("cut",{})
        rows.append({"owner":x.get("owner",""),"growth":x.get("growth",false),
            "physical":x.get("physical",false),"clean":x.get("clean",false),
            "accepted":x.get("accepted",false),"proof_mouths":x.get("proof_mouths",[]),
            "relay_windows":x.get("relay_windows",[]),
            "received":f.get("received",0),"capacity":f.get("capacity",0),
            "litres":f.get("litres",0),"retention":f.get("retention",0),
            "dirty":f.get("dirty",null),"blockers":f.get("blockers",[]),
            "revision":f.get("revision",0),"sill":f.get("sill",0),
            "physical_sill":cut.get("physical_sill",null),
            "bracket_refined":cut.get("bracket_refined",null),
            "structural_limit":cut.get("structural_limit",null)})
    print("DIAG37_GATE ",JSON.stringify({"accepted":r.get("accepted",false),
        "load":r.get("load",0),"prior_load":r.get("prior_load",0),
        "load_at_least_prior":r.get("load_at_least_prior",false),
        "historical_numeric_gate":r.get("historical_numeric_gate",false),
        "structural_limit_owners":original.get("structural_limit_owners",[]),
        "internal_return":original.get("internal_return",null),
        "false_sill":original.get("false_sill",null),
        "sim_s":original.get("sim_s",0),"receipts":rows}))
    print("DIAG37_PEAKS ",JSON.stringify({"capacity":human_peak_capacity,"received":human_peak_received,
        "nodes":human_peak_nodes,"pages":human_peak_pages}))
    return r
