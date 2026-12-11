#!/usr/bin/env python3
"""R9-F observed parcel spans, not exact birth-to-absorption physical age."""
import json,zipfile,statistics,sys
from pathlib import Path
z=zipfile.ZipFile(Path(sys.argv[1]))
def stream(suffix):
    paths=[p for p in z.namelist() if p.endswith(suffix)]
    if len(paths)!=1:raise ValueError("expected exactly one "+suffix)
    for line in z.open(paths[0]):yield json.loads(line)
series=list(stream("/series.jsonl"))
windows=[]
for lo,hi in [(282,436),(438,480),(480,650),(650,883)]:
    samples=[r for r in series if lo<=float(r.get("sim_s",-1))<hi]
    if not samples:continue
    windows.append({
      "from_s":lo,"to_s":hi,"sample_count":len(samples),
      "relay_positive_samples":sum(int(r.get("step",{}).get("relay_litres",0))>0 for r in samples),
      "relay_attempt_positive_samples":sum(int(r.get("step",{}).get("relay_attempts",0))>0 for r in samples),
      "median_sample_relay_litres":statistics.median(int(r.get("step",{}).get("relay_litres",0)) for r in samples),
      "median_parcels":statistics.median(int(r.get("step",{}).get("parcel_count",0)) for r in samples)
    })
seen={}
trajectory_rows=truncated=0
for row in stream("/r9f-trajectory.jsonl"):
    trajectory_rows+=1;truncated+=bool(row.get("truncated"));t=float(row["sim_s"])
    for cohort in (row.get("mobile") or {}).values():
        for particle in cohort.get("positions",[]):
            pid=particle["id"]
            if pid not in seen:seen[pid]=[t,t,0]
            seen[pid][1]=t;seen[pid][2]+=1
spans=sorted(v[1]-v[0] for v in seen.values() if v[2]>=2)
report={
 "schema":"r9g-r5-historical-observation-v1",
 "warning":"Observed span is not physical age; sampled steps are not cumulative flow.",
 "series_rows":len(series),"trajectory_rows":trajectory_rows,"trajectory_truncated_rows":truncated,
 "tracked_unique_ids":len(seen),"multi_observed_ids":len(spans),
 "median_observed_span_s":statistics.median(spans) if spans else None,
 "p95_observed_span_s":spans[int(.95*(len(spans)-1))] if spans else None,
 "max_observed_span_s":max(spans) if spans else None,"windows":windows
}
print(json.dumps(report,indent=2,ensure_ascii=False))
