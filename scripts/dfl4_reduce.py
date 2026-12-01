#!/usr/bin/env python3
"""DFL4-R R7 incremental DFL4-versus-DFL3 static and active matched GPU benchmarks."""
import argparse
import csv
import json
import math
from pathlib import Path

def percentile(vals, q):
    ordered = sorted(vals)
    return ordered[min(len(ordered)-1,max(0,math.ceil(q*len(ordered))-1))]

def read(root, scenario, mode):
    folder=root/scenario/mode
    with (folder/"frames.csv").open(encoding="utf-8-sig") as f:
        rows=list(csv.DictReader(f))
    values=[(float(x["t_s"]),float(x["interval_ms"])) for x in rows]
    assert len(values)>=1000, (scenario,mode,"insufficient GPU frames")
    assert 11.9<=min(t for t,_ in values) and max(t for t,_ in values)<=46.2
    meta=json.loads((folder/"metadata.json").read_text(encoding="utf-8-sig"))
    edits=19 if scenario=="active" else 0
    assert meta["status"]=="PASS"
    assert meta["benchmark_case"]==("basin" if scenario=="active" else "static")
    assert meta["edits_accepted"]==meta["planned_strokes"]==edits
    assert meta["edits_actually_accepted"]+meta["edits_legitimate_no_effect"]==edits
    if edits:assert meta["edits_actually_accepted"]>0
    assert meta["native_snapshot"]["ledger_exact"]
    physical_litres=0
    for basin in meta["native_snapshot"].get("basins",[]):
        if basin.get("component")=="connected_receiver" and int(basin.get("capacity_litres",0))>0:
            physical_litres=max(physical_litres,int(basin.get("litres",0)))
    ms=[v for _,v in values]
    worst=sorted(ms,reverse=True)[:max(1,math.ceil(.01*len(ms)))]
    return {
        "frames":len(ms),"mean_fps":1000*len(ms)/sum(ms),
        "one_percent_low_fps":1000*len(worst)/sum(worst),
        "p95_ms":percentile(ms,.95),"p99_ms":percentile(ms,.99),
        "worst_frame_ms":max(ms),"over20_ms":sum(x>20 for x in ms),
        "over33_ms":sum(x>33 for x in ms),
        "solver_p95_ms":meta["solver_p95_ms"],
        "publication_p95_ms":meta["dynamic_render"]["publication_p95_ms"],
        "gpu":meta["gpu"],"renderer":meta["renderer"],
        "physical_b_litres":physical_litres,
        "edits":edits
    }

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--root",required=True,type=Path)
    root=parser.parse_args().root
    result={"schema":"dfl4r_r7_incremental_pairs_1","status":"FAIL",
            "resolution":"1920x1080","warmup_s":12,"measured_s":34,
            "baseline_scope":"DFL4 classifier ON vs OFF; DFL3 flow ON in both",
            "full_dfl_off_baseline":"NOT_MEASURED",
            "pairs":{}}
    passed=True
    limits={"static":(5.0,2.0,4.0),"active":(10.0,4.0,8.0)}
    for scenario,(max_loss,max_p95,max_p99) in limits.items():
        off=read(root,scenario,"off")
        on=read(root,scenario,"on")
        loss=100*(off["mean_fps"]-on["mean_fps"])/off["mean_fps"]
        p95=on["p95_ms"]-off["p95_ms"]
        p99=on["p99_ms"]-off["p99_ms"]
        ok=(off["renderer"]==on["renderer"]=="gl_compatibility"
            and off["gpu"]==on["gpu"]
            and loss<=max_loss and p95<=max_p95 and p99<=max_p99)
        if scenario=="active":
            ok=ok and (on["physical_b_litres"]>=1000
                    and on["solver_p95_ms"]<=2.0
                    and on["publication_p95_ms"]<=2.0)
        passed &= ok
        result["pairs"][scenario]={"status":"PASS" if ok else "FAIL",
            "off":off,"on":on,"fps_loss_pct":loss,
            "delta_p95_ms":p95,"delta_p99_ms":p99,
            "max_fps_loss_pct":max_loss,"max_p95_delta_ms":max_p95,
            "max_p99_delta_ms":max_p99}
    result["status"]="PASS" if passed else "FAIL"
    (root/"paired.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
    print("DFL4R_R7_INCREMENTAL_PAIRED",json.dumps(result))
    return 0 if passed else 1
if __name__=="__main__":
    raise SystemExit(main())
