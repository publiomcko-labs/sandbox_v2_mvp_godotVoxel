#!/usr/bin/env python3
"""DFL3 same-generator, same-edit workload OFF/ON paired frame-start gate."""
import argparse
import csv
import json
import math
from pathlib import Path

def percentile(v, q):
    v=sorted(v)
    return v[max(0,min(len(v)-1, math.ceil(q*len(v))-1))]

def collect(base, name):
    path=base/name
    rows=list(csv.DictReader((path/"frames.csv").open(encoding="utf-8-sig")))
    ms=[float(x["interval_ms"]) for x in rows]
    assert len(ms)>=1000, f"{name}: insufficient frames: {len(ms)}"
    summary={
        "samples":len(ms),
        "mean_fps":1000.0*len(ms)/sum(ms),
        "frame_p95_ms":percentile(ms,0.95),
        "frame_p99_ms":percentile(ms,0.99),
        "max_interval_ms":max(ms),
        "over_20ms":sum(x>20 for x in ms),
    }
    return summary,json.loads((path/"metadata.json").read_text(encoding="utf-8-sig"))

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--root",required=True,type=Path)
    root=parser.parse_args().root
    off,off_meta=collect(root,"survey_off")
    on,on_meta=collect(root,"survey_on")
    gate=json.loads((root/"gate"/"metadata.json").read_text(encoding="utf-8-sig"))
    loss=(off["mean_fps"]-on["mean_fps"])/off["mean_fps"]*100.0
    d95=on["frame_p95_ms"]-off["frame_p95_ms"]
    d99=on["frame_p99_ms"]-off["frame_p99_ms"]
    publication=float(gate["dynamic_render"]["publication_p95_ms"])
    passed=(
        loss<=10 and d95<=4 and d99<=8 and publication<=2 and
        0<float(gate["first_transfer_ms"])<=250 and
        0<float(gate["first_visual_ms"])<=500 and
        bool(gate["receiver_certified"]) and int(gate["max_receiver_litres"])>0 and
        bool(gate["upstream_dried"]) and int(gate["source_current_litres"])<int(gate["source_initial_litres"]) and
        bool(gate["native_snapshot"]["ledger_exact"]) and
        int(off_meta["edits_accepted"])==int(on_meta["edits_accepted"])==4 and
        int(on_meta["survey_active_frames"])>=1000 and
        int(on_meta["survey_window_admitted_litres"])>0 and
        int(gate["focused_capture_litres"])>0 and
        int(on_meta["focused_capture_litres"])>int(gate["focused_capture_litres"]))
    out={
        "schema":"dfl3_active_pair_1","status":"PASS" if passed else "FAIL",
        "off":off,"on":on,"off_workload_edits":off_meta["edits_accepted"],
        "on_workload_edits":on_meta["edits_accepted"],
        "active_survey_frames":on_meta["survey_active_frames"],
        "active_window_admitted_litres":on_meta["survey_window_admitted_litres"],
        "fps_loss_pct":loss,"frame_p95_delta_ms":d95,"frame_p99_delta_ms":d99,
        "dynamic_publication_p95_ms":publication,
        "dynamic_packing_p95_ms":gate["dynamic_render"].get("packing_p95_ms"),
        "acquisition_p95_ms":gate["acquisition_p95_ms"],
        "discovery_cpu_p95_ms":gate["discovery_cpu_p95_ms"],
        "solver_runtime_p95_ms":gate["solver_p95_ms"],
        "preflight_ms":gate["preflight_ms"],
        "preflight_acquisition_ms":gate["preflight_acquisition_ms"],
        "first_transfer_ms":gate["first_transfer_ms"],
        "first_visual_ms":gate["first_visual_ms"],
        "receiver_litres":gate["max_receiver_litres"],
        "receiver_focused_early_litres":gate["focused_capture_litres"],
        "receiver_focused_late_litres":on_meta["focused_capture_litres"],
        "source_delta_litres":int(gate["source_current_litres"])-int(gate["source_initial_litres"]),
        "upstream_dried":gate["upstream_dried"],
        "limitations":["Frame-start interval proxies, not GPU-present timestamps.",
          "Geometry sampling/acquisition and render packing are separate from publication.",
          "DFL3 hydraulic data volatile; DFL5 will provide persistence."]
    }
    (root/"paired.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
    print("DFL3_STATIC_ACTIVE_PAIR",json.dumps(out))
    return 0 if passed else 1

if __name__=="__main__":
    raise SystemExit(main())
