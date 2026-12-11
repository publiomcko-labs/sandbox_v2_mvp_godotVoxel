#!/usr/bin/env python3
"""Same-tick Native snapshot(true/false) diagnostic-only differential validation."""
import json,statistics,sys
from pathlib import Path
root=Path(sys.argv[1]);p=root/"p0-PAIR"/"metadata.json"
if not p.is_file():raise SystemExit("Native same-tick metadata missing")
d=json.loads(p.read_text(encoding="utf-8-sig"))
r=d.get("r6_metrics",{});pairs=d.get("paired_snapshots",[])
if d.get("status")!="PASS" or d.get("reason")!="R9G_R6_REAL_NATIVE_TRACE_PASS":
    raise SystemExit("Original physical emission/ledger gate failed")
if not d.get("final",{}).get("ledger_exact") or r.get("peak_parcels",0)<=0 or r.get("source_emitted_litres",0)<=0 or r.get("edits_accepted",0)!=19:
    raise SystemExit("Physical source, edits, particles or conservation invalid")
if len(pairs)<16 or len(pairs)!=r.get("paired_same_tick_samples") or not all(s.get("same_tick_state") for s in pairs):
    raise SystemExit("Missing or unequal Native snapshot states")
if set(s.get("order") for s in pairs)!={"ON_OFF","OFF_ON"}:
    raise SystemExit("Missing alternate snapshot order")
if len({d.get("source_sha"),d.get("dll_sha256"),d.get("engine_sha256")})!=3:
    raise SystemExit("Missing exact independent Native identity")
off=[int(x["off_snapshot_us"]) for x in pairs]
on=[int(x["on_snapshot_us"]) for x in pairs]
if not all(x>0 for x in off+on):raise SystemExit("Invalid stopwatch receipts")
ratio=statistics.median(on)/statistics.median(off)
result={
 "schema":"r9g-r6b-native-same-tick-v1",
 "valid_state_pairs":len(pairs),"both_orders":True,
 "median_off_snapshot_us":statistics.median(off),
 "median_on_snapshot_us":statistics.median(on),
 "median_relative_detailed_snapshot_cost":ratio,
 "median_detailed_minus_basic_us":statistics.median(b-a for a,b in zip(off,on)),
 "off_p95_snapshot_us":sorted(off)[int(.95*(len(off)-1))],
 "on_p95_snapshot_us":sorted(on)[int(.95*(len(on)-1))],
 "physical_flow":r,
 "limitation":"Only exact same-tick export/aggregation instrumentation cost. Does not quantify total R9-F event-loop/trace overhead, 512-slot slowdown, or true parcel birth age."
}
(root/"same_tick_result.json").write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding="utf-8")
print("R9G_R6B_SAME_TICK_IDENTICAL_STATE_PASS samples",len(pairs),"off_us",result["median_off_snapshot_us"],"on_us",result["median_on_snapshot_us"],"ratio",round(ratio,3))
