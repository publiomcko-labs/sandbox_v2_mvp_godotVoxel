#!/usr/bin/env python3
"""DFL3.1 paired gameplay-radius controller edit ON/OFF gate, no virtual brush."""
import argparse
import csv
import json
import math
from pathlib import Path

def pct(v, q):
    a=sorted(v)
    return a[max(0,min(len(a)-1,math.ceil(q*len(a))-1))]

def case(base,name):
    meta=json.loads((base/name/"metadata.json").read_text(encoding="utf-8-sig"))
    rows=list(csv.DictReader((base/name/"frames.csv").open(encoding="utf-8-sig")))
    ms=[float(x["interval_ms"]) for x in rows]
    if len(ms)<1000:raise ValueError(f"{name}: only {len(ms)} frames")
    summary={
        "frames":len(ms),
        "mean_fps":1000*len(ms)/sum(ms),
        "p95_ms":pct(ms,0.95),
        "p99_ms":pct(ms,0.99),
        "spikes_over_20ms":sum(x>20 for x in ms),
        "max_ms":max(ms),
    }
    return summary,meta

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--root",type=Path,required=True)
    root=ap.parse_args().root
    off,offmeta=case(root,"survey_off")
    on,onmeta=case(root,"survey_on")
    gate=json.loads((root/"gate"/"metadata.json").read_text(encoding="utf-8-sig"))
    loss=(off["mean_fps"]-on["mean_fps"])/off["mean_fps"]*100
    delta95=on["p95_ms"]-off["p95_ms"]
    delta99=on["p99_ms"]-off["p99_ms"]
    passed=all((
        gate["status"]=="PASS",offmeta["status"]=="PASS",
        onmeta["status"]=="PASS",
        gate["radius_m"]==onmeta["radius_m"]==offmeta["radius_m"]==1.5,
        gate["controller_deferred"]==onmeta["controller_deferred"]==
            offmeta["controller_deferred"]==0,
        gate["controller_accepted"]>=12,
        offmeta["controller_accepted"]==onmeta["controller_accepted"],
        onmeta["active_frames"]>=1000,
        onmeta["window_admitted_litres"]>0,
        onmeta["max_receiver_litres"]>0,
        gate["max_receiver_litres"]>0,
        gate["dry_until_open"] and gate["upstream_dry"],
        gate["first_transfer_ms"]<=250,
        gate["first_visual_ms"]<=500,
        gate["solver_p95_ms"]<=2,
        gate["dynamic_render"]["publication_p95_ms"]<=2,
        loss<=10,delta95<=4,delta99<=8
    ))
    result={
        "schema":"dfl31_gameplay_small_brush_1",
        "status":"PASS" if passed else "FAIL",
        "off":off,"on":on,
        "fps_loss_pct":loss,"frame_p95_delta_ms":delta95,
        "frame_p99_delta_ms":delta99,
        "first_transfer_ms":gate["first_transfer_ms"],
        "first_visual_ms":gate["first_visual_ms"],
        "solver_p95_ms":gate["solver_p95_ms"],
        "publication_p95_ms":gate["dynamic_render"]["publication_p95_ms"],
        "controller_edits":gate["controller_accepted"],
        "deferred":gate["controller_deferred"],
        "receiver_litres":gate["max_receiver_litres"],
        "active_frames":onmeta["active_frames"],
        "active_window_admitted_litres":onmeta["window_admitted_litres"],
        "portal_area_before_m2":gate["portal_area_before"],
        "portal_area_after_m2":gate["portal_area_after"],
        "portal_sill_before_m":gate["portal_sill_before"],
        "portal_sill_after_m":gate["portal_sill_after"],
        "methodology":"V3EditController._do_edit fixed brush1.5m, authored positions along a manually carvable descending shoreline; 12s warmup,34s paired active frames; no direct WorldCore/VoxelTool terrain mutation",
    }
    (root/"paired.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
    print("DFL31_GAMEPLAY_PAIRED",json.dumps(result))
    return 0 if passed else 1
if __name__=="__main__":raise SystemExit(main())
