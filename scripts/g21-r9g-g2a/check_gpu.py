#!/usr/bin/env python3
"""R9-G2a short GPU physical focal: compare only matched inputs, not invented deterministic water states."""
import json,statistics,sys
from pathlib import Path
root=Path(sys.argv[1]);pairs=int(sys.argv[2])
entries=[]
for i in range(pairs):
    states={}
    for mode in ("OFF","ON"):
        p=root/f"p{i}-{mode}"/"metadata.json"
        if not p.is_file():raise SystemExit("No real GPU receipt: "+str(p))
        d=json.loads(p.read_text(encoding="utf-8-sig"))
        m=d.get("r6_metrics",{})
        if d.get("status")!="PASS" or d.get("reason")!="R9G_R6_REAL_NATIVE_TRACE_PASS" or d.get("g2a_mode")!=("1" if mode=="ON" else "0"):
            raise SystemExit("Focal physical gate failed "+str(p)+" "+str(d.get("reason")))
        if d.get("trace_mode")!="OFF" or not d.get("final",{}).get("ledger_exact"):
            raise SystemExit("Trace/ledger gate failed "+str(p))
        if int(m.get("edits_accepted",0))!=19 or int(m.get("source_emitted_litres",0))<=0 or int(m.get("peak_parcels",0))<=0:
            raise SystemExit("Real brushes / water flow absent "+str(p))
        if len(d.get("observations",[]))<8 or not all(r.get("ledger_exact") for r in d["observations"]):
            raise SystemExit("Per-step physical ledger absent "+str(p))
        if int(m.get("g2a_accepted_observed_frames_sum",0))==0 and mode=="ON":
            raise SystemExit("No positive VoxelTool envelope certificate in real ON "+str(p))
        if int(m.get("g2a_accepted_observed_frames_sum",0))!=0 and mode=="OFF":
            raise SystemExit("Disabled G2a unexpectedly bypassed SDF "+str(p))
        states[mode]=d
        entries.append({"pair":i,"mode":mode,
            "source_sha":d.get("source_sha"),"dll_sha256":d.get("dll_sha256"),
            "engine_sha256":d.get("engine_sha256"),
            "final_parcels":d["final"].get("parcels",[]).__len__(),
            "edits_accepted":m.get("edits_accepted"),
            "peak_parcels":m.get("peak_parcels"),"source_emitted_litres":m.get("source_emitted_litres"),
            "g2a_accepted_observed_frames_sum":m.get("g2a_accepted_observed_frames_sum"),
            "g2a_positive_frames":m.get("g2a_positive_frames"),
            "median_motion_ms":statistics.median(r["motion_ms"] for r in d["observations"]),
            "median_sdf_step":statistics.median(r["sdf_queries"] for r in d["observations"]),
            "median_step_ms":statistics.median(r["step_ms"] for r in d["observations"])})
    a,b=states["OFF"],states["ON"]
    for key in ("source_sha","dll_sha256","engine_sha256"):
        if not a.get(key) or a.get(key)!=b.get(key):
            raise SystemExit("Native identity mismatch in paired modes "+key)
    if [(e.get("n"),e.get("p")) for e in a["edits"]] != [(e.get("n"),e.get("p")) for e in b["edits"]]:
        raise SystemExit("Physical brush geometry mismatch")
    if abs(float(a["r6_metrics"]["end_sim_s"])-float(b["r6_metrics"]["end_sim_s"]))>.25:
        raise SystemExit("Hydraulic observation horizon mismatch")
out={
    "schema":"r9g-g2a-short-native-gpu-v1",
    "pairs":pairs,"measurements":entries,
    "status":"REAL_VOXEL_ENVELOPE_FOCAL_PASS",
    "limitations":["GPU frame timing can branch hydraulically despite identical seed, edits, Native DLL and tools.",
       "Positive G2a receipts show a real resident VoxelTool geometric certificate, but short test with <=49 parcels does not prove a 512-slot speedup.",
       "Actual R9-F failure in gate 47L, 5L return and 512 parcel slowdown remain unqualified; pin not changed."]
}
(root/"gpu_summary.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
print("R9G_G2A_GPU_VOXEL_CERTIFIED_PASS",len(entries),"paired sessions")
