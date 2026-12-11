#!/usr/bin/env python3
"""R9-G2a opt-in differential gate; no speed claims without equal physical outputs."""
import csv, json, statistics, sys
from pathlib import Path
root=Path(sys.argv[1])
with (root/"differential.csv").open(newline="",encoding="utf-8") as f:
    rows=list(csv.DictReader(f))
assert len(rows)==108, f"expected 108 paired rows, observed {len(rows)}"
by_case={}
for r in rows:
    key=(r["case"],int(r["slots"]),int(r["rep"]))
    by_case.setdefault(key,{})[int(r["diagnostic_on"])]=r
assert len(by_case)==54
summary=[]
for (name,slots,rep),data in sorted(by_case.items()):
    assert set(data)=={0,1}
    a,b=data[0],data[1]
    # Only compare counters that are sampled identically in both modes.
    # Observational volume census is deliberately OFF=0 and ON=slots*12.
    for col in ("substeps","collisions","blocked","suspended","conflicts",
                "deferred","narrowing"):
        assert a[col]==b[col],(name,slots,rep,col)
    volume_cols=("vol_1_5_ticks","vol_6_20_ticks","vol_gt20_ticks")
    assert all(int(a[col])==0 for col in volume_cols),(name,slots,rep,"off_census")
    assert sum(int(b[col]) for col in volume_cols)==slots*12,(name,slots,rep,"on_census")
    assert int(a["fast_trials"])==int(a["fast_accepted"])==0
    assert int(b["fast_trials"])==int(b["fast_accepted"])+int(b["fast_fallbacks"])
    assert int(b["fast_saved_body_checks"])>=int(b["fast_accepted"])
    if name in {"free_fall","wide_cave","unknown_edit"}:
        assert int(b["fast_accepted"])>0,(name,slots,rep)
        assert int(b["sdf_misses"])<int(a["sdf_misses"]),(name,slots,rep)
    else:
        assert int(b["fast_accepted"])==0,(name,slots,rep)
        assert int(b["sdf_misses"])==int(a["sdf_misses"]),(name,slots,rep)
    summary.append({"case":name,"slots":slots,"rep":rep,
        "fast_trials":int(b["fast_trials"]),"fast_accepted":int(b["fast_accepted"]),
        "fast_fallbacks":int(b["fast_fallbacks"]),
        "saved_body_checks":int(b["fast_saved_body_checks"]),
        "off_sdf_misses":int(a["sdf_misses"]),
        "on_sdf_misses":int(b["sdf_misses"]),
        "off_median_ms":float(a["median_ms"]),
        "on_median_ms":float(b["median_ms"]),
        "off_p95_ms":float(a["p95_ms"]),
        "on_p95_ms":float(b["p95_ms"])})
assert (root/"differential-status.txt").read_text(encoding="utf-8").find("R9G_G2A_CERTIFIED_FAST_SWEEP_PASS")!=-1
assert all((root/f"{case}-regression.log").read_text(encoding="utf-8") for case in
           ("rpl1_motion","r14_channel","g21_relay","rpl2_basins"))
groups={}
for case in sorted({x["case"] for x in summary}):
    for slots in sorted({x["slots"] for x in summary if x["case"]==case}):
        rr=[x for x in summary if x["case"]==case and x["slots"]==slots]
        saved=sum(x["off_sdf_misses"]-x["on_sdf_misses"] for x in rr)
        baseline=sum(x["off_sdf_misses"] for x in rr)
        groups[f"{case}/{slots}"]={
            "reps":len(rr),
            "fast_accepted":sum(x["fast_accepted"] for x in rr),
            "fast_fallbacks":sum(x["fast_fallbacks"] for x in rr),
            "saved_body_checks":sum(x["saved_body_checks"] for x in rr),
            "sdf_miss_reduction_pct":round(100*saved/baseline,3) if baseline else 0,
            "baseline_median_of_medians_ms":statistics.median(x["off_median_ms"] for x in rr),
            "candidate_median_of_medians_ms":statistics.median(x["on_median_ms"] for x in rr),
            "baseline_median_p95_ms":statistics.median(x["off_p95_ms"] for x in rr),
            "candidate_median_p95_ms":statistics.median(x["on_p95_ms"] for x in rr)
        }
out={
    "schema":"r9-g2a-signed-certified-free-envelope-focal-v1",
    "status":"CPU_ANALYTIC_PROOF_FOCAL_PASS",
    "matched_scenarios":len(by_case),
    "source":"full Core RPL1 MotionCore and deterministic analytic SDF profile",
    "proof_contract":"Every point in swept full ellipsoid envelope is known free by conservative analytic bound; same terrain revision and resident domain, otherwise Unknown/fallback.",
    "default_runtime_mode":"OFF, because Voxel Tools adapter has no verified conservative tile residency/Lipschitz bound",
    "limitations":[
        "This test does not prove a Voxel Tools interpolated SDF is globally 1-Lipschitz.",
        "Native VoxelTool has a separate opt-in certificate; this CPU analytic run alone cannot qualify that integration.",
        "Analytic edit/UNKNOWN transitions are tested; Native tile residence and revisions require separate real VoxelTool evidence.",
        "OFF observational census disabled, ON enabled; volume tick counters are asymmetrical and only physical counters are comparable. Timings remain descriptive, not normative gates.",
        "Core test not an integrated R9-F Human37 replay; integrated hydraulic gates stay FAIL."
    ],
    "groups":groups
}
(root/"g2a-focal.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
print("R9G_G2A_DIFFERENTIAL_ANALYTIC_PASS",len(by_case),"cases","free_fall_512",groups["free_fall/512"])
