#!/usr/bin/env python3
"""Require exact 512 Core lifecycle receipts and original integrated R9-F evidence."""
import csv,json,statistics,sys
from pathlib import Path
work=Path(sys.argv[1])
with (work/"lifecycle.csv").open(encoding="utf-8",newline="") as f:
    rows=list(csv.DictReader(f))
assert len(rows)==6,(len(rows),"3 paired reps ON/OFF required")
for rep in range(3):
    pair=[r for r in rows if int(r["rep"])==rep]
    assert len(pair)==2 and {int(r["diagnostic_on"]) for r in pair}=={0,1}
    a,b=pair
    for row in pair:
        assert int(row["born"])==512 and int(row["full_512_ticks"])==12
        assert int(row["absorbed"])>=16
        assert int(row["censored"])+int(row["absorbed"])==512
        assert int(row["born_litres"])>=int(row["accepted_litres"])>0
        assert float(row["median_512_motion_ms"])>0
        assert float(row["p95_512_motion_ms"])>0
    for key in ("born","absorbed","censored","full_512_ticks","born_litres",
                "accepted_litres","sdf_misses","sdf_hits","blocked","collisions",
                "no_support_trials","contact_not_certified_trials","capacity_refused_trials"):
        assert a[key]==b[key],(rep,key,a[key],b[key])
events=[]
for line in (work/"lifecycle-events.log").read_text(encoding="utf-8").splitlines():
    if line.startswith("R9G_LIFECYCLE_EVENT "):
        _,pid,volume,age,status=line.split()
        events.append({"id":int(pid),"litres":int(volume),"age_s":float(age),"outcome":status})
assert len(events)==512 and len({x["id"] for x in events})==512
assert {x["outcome"] for x in events}<={"accepted","censored"}
assert all(x["age_s"]>=0 and x["litres"]>0 for x in events)
accepted=[x for x in events if x["outcome"]=="accepted"]
assert len(accepted)==int(rows[1]["absorbed"])
assert sum(x["litres"] for x in accepted)==int(rows[1]["accepted_litres"])
assert sum(x["litres"] for x in events)==int(rows[1]["born_litres"])
assert "R9G_G1_512_LIFECYCLE_FOCAL_PASS" in (work/"lifecycle-events.log").read_text(encoding="utf-8")
historical=json.loads((work/"historical_512.json").read_text(encoding="utf-8"))
assert historical["guard"]["parcels"]==512 and historical["guard"]["ledger_exact"]
assert historical["terminal"]["blocked_contacts_last_step"]>400
assert historical["terminal"]["intake_reason_attempts_total"]>0
assert historical["terminal"]["owner_headroom_nominal_litres"]>0
def q(values,p):return sorted(values)[int((len(values)-1)*p)]
motion_512_off=[float(x["median_512_motion_ms"]) for x in rows if x["diagnostic_on"]=="0"]
motion_512_on=[float(x["median_512_motion_ms"]) for x in rows if x["diagnostic_on"]=="1"]
out={
  "schema":"r9g-g1-final-diagnostic-v1",
  "status":"G1_COMPLETE_WITH_LIMITATIONS",
  "synthetic_512":{"rows":len(rows),"birth_count":512,
     "full_512_sampled_ticks_per_run":12,
     "absorbed_by_controlled_core_debit":len(accepted),
     "censored_at_end":512-len(accepted),
     "birth_litres":sum(x["litres"] for x in events),
     "accepted_litres":sum(x["litres"] for x in accepted),
     "median_known_birth_to_accepted_age_s":statistics.median(x["age_s"] for x in accepted),
     "p95_known_birth_to_accepted_age_s":q([x["age_s"] for x in accepted],.95),
     "median_512_motion_ms_off":statistics.median(motion_512_off),
     "median_512_motion_ms_on":statistics.median(motion_512_on),
     "controls":"same exact Core physical trajectory and ledger, analytic floor, 3 OFF/ON pairs; intentionally manual SDF-contact-certified RPL0 debit in fixture."},
  "historical_r9f":{
    "actual_final_parcels":historical["guard"]["parcels"],
    "actual_last_blocked_contacts":historical["terminal"]["blocked_contacts_last_step"],
    "actual_contact_rejection_attempts_cumulative":historical["terminal"]["survey_contact_rejections_cumulative"],
    "actual_motion_median_ms_saturated":historical["saturated_window"]["median_motion_ms"],
    "actual_nominal_owner_headroom_litres":historical["terminal"]["owner_headroom_nominal_litres"],
    "last_step_failed_coalescences":historical["terminal"]["coalesce_attempts_last_step"],
    "last_step_accepted_coalescences":historical["terminal"]["coalesced_last_step"]},
  "decision":"G2 priority: high frequency contact + costly motion/SDF -> G2a+G2d proof re-use, G2c coalescence rejection suppression, then G2e/G2f certified admission. Prevent 512-slot pressure, preserve exact ledger.",
  "open_evidence_limits":[
     "Actual R9-F birth-to-absorption ages cannot be reconstructed from available Native snapshots; synthetic controlled event ages are not substitutes.",
     "R9-F integrated FAIL gates and human cave slowdown not resolved; no performance optimization implemented.",
     "Historical cumulative contact attempts do not map to unique parcels or per-trial time.",
     "Only a new bounded Native capture with event receipts would prove integrated birth-to-absorption ages if needed during G2 validation."
  ]}
(work/"g1-final-summary.json").write_text(json.dumps(out,indent=2,ensure_ascii=False),encoding="utf-8")
print("R9G_G1_R7_DIAGNOSTIC_CONSOLIDATED_PASS",out["status"],
      "absorbed",len(accepted),"censored",512-len(accepted),
      "r9f_contact_attempts",out["historical_r9f"]["actual_contact_rejection_attempts_cumulative"])
