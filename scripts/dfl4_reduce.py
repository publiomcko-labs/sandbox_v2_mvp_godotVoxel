#!/usr/bin/env python3
"""DFL4 domain-only matched ON/OFF, 12s warmup then 34s measured at 1080p."""
import argparse
import csv
import json
import math
from pathlib import Path

def percentile(v, q):
    a=sorted(v)
    return a[min(len(a)-1,max(0,math.ceil(q*len(a))-1))]

def load(root, name):
    directory=root/name
    with (directory/"frames.csv").open(encoding="utf-8-sig") as fp:
        rows=list(csv.DictReader(fp))
    pairs=[(float(r["t_s"]),float(r["interval_ms"])) for r in rows]
    assert len(pairs)>=1000,f"{name}: too few frame samples"
    assert min(t for t,_ in pairs)>=11.9 and max(t for t,_ in pairs)<=46.2
    intervals=[ms for _,ms in pairs]
    meta=json.loads((directory/"metadata.json").read_text(encoding="utf-8-sig"))
    expected=13 if meta.get("brush_radius_m")==1.5 else 4
    assert meta["status"]=="PASS" and meta["edits_accepted"]==expected
    assert meta.get("edits_actually_accepted",0)>0
    assert meta.get("edits_actually_accepted",0)+meta.get("edits_legitimate_no_effect",0)==expected
    assert meta["native_snapshot"]["ledger_exact"],f"{name}: mass ledger"
    assert meta["receiver_certified"] and meta["max_receiver_litres"]>0
    worst_1pct=sorted(intervals,reverse=True)[:max(1,math.ceil(.01*len(intervals)))]
    return {
      "brush_radius_m":meta.get("brush_radius_m"),
      "edits_actually_accepted":meta.get("edits_actually_accepted"),
      "edits_legitimate_no_effect":meta.get("edits_legitimate_no_effect"),
      "frames":len(intervals),
      "mean_fps":1000*len(intervals)/sum(intervals),
      "one_percent_low_fps":1000*len(worst_1pct)/sum(worst_1pct),
      "p95_ms":percentile(intervals,.95),
      "p99_ms":percentile(intervals,.99),
      "maximum_frame_ms":max(intervals),
      "over20_ms_frames":sum(ms>20 for ms in intervals),
      "over33_ms_frames":sum(ms>33 for ms in intervals),
      "over50_ms_frames":sum(ms>50 for ms in intervals),
      "solver_p95_ms":meta["solver_p95_ms"],
      "acquisition_p95_ms":meta["acquisition_p95_ms"],
      "discovery_p95_ms":meta["discovery_cpu_p95_ms"],
      "render_publication_p95_ms":meta["dynamic_render"]["publication_p95_ms"],
      "renderer":meta["renderer"],
      "gpu":meta["gpu"],
      "certified_basin_litres":meta["max_receiver_litres"],
    }

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--root",required=True,type=Path)
    root=parser.parse_args().root
    off=load(root,"off")
    on=load(root,"on")
    loss=100*(off["mean_fps"]-on["mean_fps"])/off["mean_fps"]
    delta95=on["p95_ms"]-off["p95_ms"]
    delta99=on["p99_ms"]-off["p99_ms"]
    passed=(
      off["renderer"]==on["renderer"]=="gl_compatibility"
      and off["gpu"]==on["gpu"]
      and off["brush_radius_m"]==on["brush_radius_m"]
      and loss<=10.0
      and delta95<=4.0 and delta99<=8.0
      and on["render_publication_p95_ms"]<=2.0
    )
    result={
       "schema":"dfl4_matched_domain_pair_1",
       "status":"PASS" if passed else "FAIL",
       "off":off,"on":on,
       "fps_loss_pct":loss,
       "delta_p95_ms":delta95,
       "delta_p99_ms":delta99,
       "thresholds":{"fps_loss_pct_max":10,
                     "p95_delta_ms_max":4,
                     "p99_delta_ms_max":8,
                     "publication_p95_ms_max":2},
       "limitations":["Frame-start timing, not DXGI present intervals","ON/OFF isolates DFL4 domain classifier with DFL3 active in both"],
    }
    (root/"paired.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
    print("DFL4_DOMAIN_PAIRED_BENCHMARK",json.dumps(result))
    return 0 if passed else 1
if __name__=="__main__":
    raise SystemExit(main())
