#!/usr/bin/env python3
"""Validate paired Native source/geometry without pretending identical GPU wall scheduling."""
import csv,json,statistics,sys
from pathlib import Path
root=Path(sys.argv[1]); repeats=int(sys.argv[2])
out=[]
for i in range(repeats):
    rows={}
    for mode in ("OFF","ON"):
        p=root/f"p{i}-{mode}"/"metadata.json"
        if not p.is_file():raise SystemExit("MISSING "+str(p))
        data=json.loads(p.read_text(encoding="utf-8-sig"))
        m=data.get("r6_metrics",{})
        if data.get("status")!="PASS" or data.get("reason")!="R9G_R6_REAL_NATIVE_TRACE_PASS" or data.get("trace_mode")!=mode:
            raise SystemExit("INVALID_GATE "+str(p)+" "+str(data.get("reason")))
        if not data.get("final",{}).get("ledger_exact") or len(data.get("observations",[]))<8 or m.get("peak_parcels",0)<=0 or m.get("source_emitted_litres",0)<=0:
            raise SystemExit("HYDRAULIC_GATE "+str(p))
        if len(data.get("edits",[]))!=19 or m.get("edits_accepted",0)<12:
            raise SystemExit("EDIT_GATE "+str(p))
        if any(not s.get("ledger_exact") for s in data["observations"]):
            raise SystemExit("SAMPLED_LEDGER_FAIL "+str(p))
        rows[mode]=data
        out.append({"pair":i,"mode":mode,"source_sha":data.get("source_sha"),"dll_sha256":data.get("dll_sha256"),"engine_sha256":data.get("engine_sha256"),
            **m,"median_motion_ms":statistics.median([s["motion_ms"] for s in data["observations"]]),
            "median_step_ms":statistics.median([s["step_ms"] for s in data["observations"]]),
            "median_fps":statistics.median([s["fps"] for s in data["observations"]])})
    a,b=rows["OFF"],rows["ON"]
    for key in ("source_sha","dll_sha256","engine_sha256"):
        if a.get(key)!=b.get(key) or not a.get(key):raise SystemExit("IDENTITY_MISMATCH "+key)
    if [(e.get("n"),e.get("p")) for e in a["edits"]] != [(e.get("n"),e.get("p")) for e in b["edits"]]:
        raise SystemExit("GEOMETRIC_EDIT_ORDER_MISMATCH")
    if abs(float(a["r6_metrics"]["end_sim_s"])-float(b["r6_metrics"]["end_sim_s"]))>0.25:
        raise SystemExit("COMPARISON_TIME_WINDOW_MISMATCH")
    print("R9G_R6_PAIRED_INPUT_AND_LEDGER_PASS pair",i,"baseline",a["r6_metrics"]["peak_parcels"],"trace",b["r6_metrics"]["peak_parcels"])
with (root/"summary.csv").open("w",encoding="utf-8",newline="") as f:
    keys=list(out[0]);w=csv.DictWriter(f,fieldnames=keys);w.writeheader();w.writerows(out)
(root/"summary.json").write_text(json.dumps({"schema":"r9g-g1-r6-native-paired-v1","paired_runs":repeats,"measurements":out,
"limitation":"same source and physical edits, stochastic GPU scheduling; trace ON adds full snapshot export and per-parcel aggregation. Observed first appearance is not exact birth. No R9-F 512-parcel replay."},indent=2),encoding="utf-8")
print("R9G_R6_NATIVE_PAIRED_FOCAL_PASS",len(out),"observations")
