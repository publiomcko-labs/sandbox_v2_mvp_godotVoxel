#!/usr/bin/env python3
"""DFL3.2 paired real-GPU ON/OFF gameplay gate; frame-start intervals, not PresentMon."""
import argparse
import json
import math
import pathlib
import statistics
import sys

def percentile(samples, fraction):
    sorted_samples=sorted(samples)
    return sorted_samples[min(len(sorted_samples)-1,math.ceil(len(sorted_samples)*fraction)-1)]

def stats(samples):
    if len(samples)<1000 or not all(math.isfinite(x) and x>0 for x in samples):
        raise ValueError("Insufficient/invalid 12s warmup +34s frame intervals")
    total=sum(samples)/1000.0
    return {"frames":len(samples),"mean_fps":len(samples)/total,
            "p95_ms":percentile(samples,.95),"p99_ms":percentile(samples,.99),
            "max_ms":max(samples),"spikes_over_20ms":sum(x>20 for x in samples),
            "spikes_over_33ms":sum(x>33 for x in samples)}

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--root",required=True,type=pathlib.Path)
    args=p.parse_args()
    root=args.root
    off=json.loads((root/"open_sky_off"/"metadata.json").read_text(encoding="utf-8-sig"))
    on=json.loads((root/"open_sky"/"metadata.json").read_text(encoding="utf-8-sig"))
    if off["planned_strokes"]!=on["planned_strokes"]:
        raise AssertionError("ON/OFF different terrain workload")
    if any(x["controller_accepted"]+x.get("controller_no_effect",0)!=x["planned_strokes"] or
           x.get("controller_rejected",0)!=0 or
           x.get("controller_attempted",0)!=x["planned_strokes"] for x in (off,on)):
        raise AssertionError("ON/OFF rejected or unattempted normal player brush")
    off_stats=stats(off["frames_ms"])
    on_stats=stats(on["frames_ms"])
    loss=100*(off_stats["mean_fps"]-on_stats["mean_fps"])/off_stats["mean_fps"]
    p95_delta=on_stats["p95_ms"]-off_stats["p95_ms"]
    p99_delta=on_stats["p99_ms"]-off_stats["p99_ms"]
    report={"schema":"dfl32_real_gameplay_paired_1","status":"PENDING",
            "off":off_stats,"on":on_stats,"fps_loss_pct":loss,
            "p95_delta_ms":p95_delta,"p99_delta_ms":p99_delta,
            "solver_p95_ms":on.get("solver_p95_ms",-1),
            "publication_p95_ms":on.get("dynamic_render",{}).get("publication_p95_ms",-1),
            "first_transfer_ms":on.get("first_transfer_ms",-1),
            "first_visual_publication_ms":on.get("first_visual_ms",-1),
            "active_frames":on.get("active_frames",0),
            "active_window_admitted_litres":on.get("window_admitted_litres",0),
            "radius_m":on.get("radius_m"),"stroke_count":on.get("planned_strokes"),
            "methodology":"identical real EditController 1.5m roof-open terrain edits; 12s warmup/34s measured GPU GL Compatibility 1920x1080; frame-start intervals, not screen-present timings"}
    passing=(
        off.get("status")=="PASS" and on.get("status")=="PASS"
        and on_stats["frames"]>=1000 and on.get("active_frames",0)>=1000
        and on.get("window_admitted_litres",0)>0
        and loss<=10.0 and p95_delta<=4.0 and p99_delta<=8.0
        and 0<on.get("solver_p95_ms",-1)<=2
        and 0<report["publication_p95_ms"]<=2
        and 0<report["first_transfer_ms"]<=250
        and 0<report["first_visual_publication_ms"]<=500
        and on.get("receiver_litres",0)>0)
    report["status"]="PASS" if passing else "FAIL"
    (root/"paired.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
    print("DFL32_GAMEPLAY_PAIRED",json.dumps(report))
    if not passing:
        raise RuntimeError("DFL32 real GPU paired gate failed")

if __name__=="__main__":
    try:main()
    except Exception as exc:
        print("DFL32_GAMEPLAY_PAIRED_FAIL",repr(exc),file=sys.stderr)
        sys.exit(1)
