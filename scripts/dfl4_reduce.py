#!/usr/bin/env python3
"""DFL4-R: paired static/active full-no-fluid and incremental GPU performance."""
import argparse
import csv
import json
import math
from pathlib import Path

def percentile(vals,q):
    ordered=sorted(vals)
    return ordered[min(len(ordered)-1,max(0,math.ceil(q*len(ordered))-1))]

def read(root,scenario,mode):
    folder=root/scenario/mode
    with (folder/"frames.csv").open(encoding="utf-8-sig") as fp:
        rows=list(csv.DictReader(fp))
    values=[(float(x["t_s"]),float(x["interval_ms"])) for x in rows]
    assert len(values)>=1000,(scenario,mode,"insufficient real GPU frame samples")
    assert 11.9<=min(t for t,_ in values) and max(t for t,_ in values)<=46.2
    meta=json.loads((folder/"metadata.json").read_text(encoding="utf-8-sig"))
    edits=19 if scenario=="active" else 0
    assert meta["status"]=="PASS",(scenario,mode,"game did not pass")
    assert meta["benchmark_case"]==("basin" if edits else "static")
    assert meta["edits_accepted"]==meta["planned_strokes"]==edits
    assert meta["edits_actually_accepted"]+meta["edits_legitimate_no_effect"]==edits
    if edits:assert meta["edits_actually_accepted"]>0
    if mode=="dfl_off":
        assert meta["mode"]=="survey_off"
        assert not meta.get("native_snapshot",{}).get("routes",[])
    else:
        assert meta["mode"]=="survey_on"
        assert meta["native_snapshot"]["ledger_exact"]
    litres=max((int(b["litres"]) for b in meta.get("native_snapshot",{}).get("basins",[])
                if b.get("component")=="connected_receiver"),default=0)
    ms=[v for _,v in values]
    worst=sorted(ms,reverse=True)[:max(1,math.ceil(.01*len(ms)))]
    render=meta.get("dynamic_render",{})
    return {
        "frames":len(ms),"mean_fps":1000*len(ms)/sum(ms),
        "one_percent_low_fps":1000*len(worst)/sum(worst),
        "p95_ms":percentile(ms,.95),"p99_ms":percentile(ms,.99),
        "worst_frame_ms":max(ms),"over20_ms":sum(v>20 for v in ms),
        "over33_ms":sum(v>33 for v in ms),
        "solver_p95_ms":meta.get("solver_p95_ms",-1),
        "publication_p95_ms":render.get("publication_p95_ms",-1),
        "gpu":meta["gpu"],"renderer":meta["renderer"],
        "physical_b_litres":litres,"accepted":meta["edits_actually_accepted"],
        "no_effect":meta["edits_legitimate_no_effect"],"edits":edits
    }

def compare(baseline,on,limits,scenario,scope):
    loss=100*(baseline["mean_fps"]-on["mean_fps"])/baseline["mean_fps"]
    p95=on["p95_ms"]-baseline["p95_ms"]
    p99=on["p99_ms"]-baseline["p99_ms"]
    ok=(baseline["renderer"]==on["renderer"]=="gl_compatibility"
        and baseline["gpu"]==on["gpu"]
        and baseline["edits"]==on["edits"]
        and loss<=limits[0] and p95<=limits[1] and p99<=limits[2])
    if scenario=="active":
        ok &= (on["physical_b_litres"]>=1000 and on["solver_p95_ms"]<=2.0
               and on["publication_p95_ms"]<=2.0)
    return {"status":"PASS" if ok else "FAIL","scope":scope,
            "baseline":baseline,"on":on,"fps_loss_pct":loss,
            "delta_p95_ms":p95,"delta_p99_ms":p99,
            "thresholds":{"fps_loss_pct_max":limits[0],
                          "delta_p95_ms_max":limits[1],
                          "delta_p99_ms_max":limits[2],
                          "active_solver_p95_ms_max":2.0,
                          "publication_p95_ms_max":2.0}}

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--root",required=True,type=Path)
    root=ap.parse_args().root
    out={"schema":"dfl4r_r7_full_and_incremental_1","status":"FAIL",
         "resolution":"1920x1080","warmup_s":12,"measured_s":34,
         "method":"frame-start intervals; same native DLL, seed, SDF and brushes",
         "full_off_scope":"hydraulic engine and water meshes disabled; DFL terrain recipe still loaded",
         "comparisons":{}}
    passed=True
    for scenario in ("static","active"):
        dfloff=read(root,scenario,"dfl_off")
        dfl3=read(root,scenario,"dfl3")
        dfl4=read(root,scenario,"dfl4")
        full=compare(dfloff,dfl4,(10.0,4.0,8.0),scenario,"full DFL OFF vs DFL4 ON")
        incremental_limits=(5.0,2.0,4.0) if scenario=="static" else (10.0,4.0,8.0)
        incremental=compare(dfl3,dfl4,incremental_limits,scenario,"DFL3 ON vs DFL4 ON")
        passed &= full["status"]=="PASS" and incremental["status"]=="PASS"
        out["comparisons"][scenario]={"full":full,"incremental":incremental}
    out["status"]="PASS" if passed else "FAIL"
    (root/"paired.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
    print("DFL4R_R7_FULL_AND_INCREMENTAL",json.dumps(out))
    return 0 if passed else 1
if __name__=="__main__":
    raise SystemExit(main())
