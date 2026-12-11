#!/usr/bin/env python3
"""R9-G1 historical 512-slot causal census. Does not infer unknown Native birth ages."""
import collections, hashlib, json, math, statistics, sys, zipfile
from pathlib import Path

archive=Path(sys.argv[1])
dest=Path(sys.argv[2])
EXPECTED="e4b7dd03f7440ca10d6b9ca00a3d2bdf3f525b9d4e10261e6b049e476b3969d1"
actual=hashlib.sha256(archive.read_bytes()).hexdigest()
assert actual==EXPECTED, "R9-F ZIP SHA256 mismatch"
z=zipfile.ZipFile(archive)
assert z.testzip() is None, "R9-F ZIP CRC mismatch"
def member(suffix):
    names=[n for n in z.namelist() if n.endswith("/"+suffix)]
    assert len(names)==1,(suffix,names)
    return names[0]
def read_json(name):return json.loads(z.read(member(name)))
def jsonlines(name):
    return [json.loads(line) for line in z.read(member(name)).splitlines() if line.strip()]
end=read_json("end-snapshot.json")
series=jsonlines("series.jsonl")
traj=jsonlines("r9f-trajectory.jsonl")
assert len(end["parcels"])==512 and end["revision"]==37 and end["ledger_exact"]
assert len(series)==291 and len(traj)==1562
assert all(r.get("ledger_exact") and r.get("revision")==37 for r in traj)
assert all(r.get("ledger_exact") and r.get("revision")==37 and r.get("balance_litres")==0 for r in series)
p=end["parcels"]
def quantile(values,pct):
    v=sorted(values)
    return v[int((len(v)-1)*pct)] if v else None
def bin_name(l):
    return "1-5L" if l<=5 else ("6-20L" if l<=20 else ">20L")
by_bin={}
for b in ("1-5L","6-20L",">20L"):
    group=[x for x in p if bin_name(x["litres"])==b]
    by_bin[b]={
        "count":len(group),"litres":sum(x["litres"] for x in group),
        "blocked_contact_ticks_median":statistics.median(x["blocked_contact_ticks"] for x in group),
        "blocked_contact_ticks_p95":quantile([x["blocked_contact_ticks"] for x in group],.95),
        "retention_history_s_median_not_birth_age":statistics.median(x["g20_retention_s"] for x in group),
        "reset_count_median":statistics.median(x["g20_resets"] for x in group),
        "relay_hops_median":statistics.median(x["relay_hops"] for x in group)
    }
owners=end["basins"]
reason_counts=collections.Counter()
for b in owners:
    for reason,number in b.get("g20_intake_attempts",{}).items():
        reason_counts[reason]+=int(number)
headroom=sum(max(0,int(b["capacity_litres"])-int(b["litres"])) for b in owners)
full=[b for b in owners if int(b["capacity_litres"])==int(b["litres"])]
last=end
window=[s for s in series if 650<=float(s["sim_s"])<883]
plateau=[s for s in series if int(s.get("step",{}).get("parcel_count",0))>=500]
assert window and plateau, "Missing historic 512-slot saturation"
def median_step(rows,key):
    return statistics.median(float(x.get("step",{}).get(key,0)) for x in rows)
age=[]
seen={}
for line in traj:
    t=float(line["sim_s"])
    for cohort in (line.get("mobile") or {}).values():
        for q in cohort.get("positions",[]):
            pid=q["id"]
            if pid not in seen:seen[pid]=[t,t,0,q.get("litres")]
            seen[pid][1]=t;seen[pid][2]+=1
age=[v[1]-v[0] for v in seen.values() if v[2]>=2]
report={
    "schema":"r9g-g1-historical-512-v1",
    "source":{"run":48608249352,"artifact":16462147664,"sha256_zip":actual,
              "source_sha":"31f9c29ee7d364015e3baadf583bdc22ecad2033"},
    "guard":{"revision":37,"ledger_exact":True,"series_rows":len(series),
             "trajectory_rows":len(traj),"parcels":512,
             "volume_total_litres":sum(x["litres"] for x in p)},
    "terminal":{"phase_counts":dict(collections.Counter(x["phase"] for x in p)),
       "volume_bins":by_bin,
       "blocked_contact_ticks_median":statistics.median(x["blocked_contact_ticks"] for x in p),
       "blocked_contact_ticks_p95":quantile([x["blocked_contact_ticks"] for x in p],.95),
       "blocked_contact_ticks_max":max(x["blocked_contact_ticks"] for x in p),
       "retention_history_s_median_not_birth_age":statistics.median(x["g20_retention_s"] for x in p),
       "retention_history_s_p95_not_birth_age":quantile([x["g20_retention_s"] for x in p],.95),
       "coalesce_attempts_last_step":int(last["last_step_coalesce_attempts"]),
       "coalesced_last_step":int(last["last_step_coalesced"]),
       "blocked_contacts_last_step":int(last["last_step_blocked_contacts"]),
       "collisions_last_step":int(last["last_step_collisions"]),
       "motion_ms_last_step":float(last["last_step_motion_ms"]),
       "step_ms_last_step":float(last["last_step_total_ms"]),
       "intake_contact_ms_last_step":float(last["last_step_intake_contact_ms"]),
       "sdf_queries_last_step":int(last["last_step_sdf_queries"]),
       "relay_ms_last_step":float(last["last_step_relay_ms"]),
       "merge_trial_rejections_cumulative":last["r14_merge_rejections"],
       "intake_reason_attempts_cumulative":dict(reason_counts),
       "intake_reason_attempts_total":sum(reason_counts.values()),
       "survey_contact_rejections_cumulative":int(last["survey_reasons"].get("g20_intake_contact_rejected",0)),
       "owner_headroom_nominal_litres":headroom,
       "owners_count":len(owners),"full_owners":len(full),
       "full_owner_ids":[x["id"] for x in full]
    },
    "saturated_window":{
       "from_s":650,"to_s":883,"samples":len(window),"near_full_samples":len(plateau),
       "median_parcels":median_step(window,"parcel_count"),
       "median_motion_ms":median_step(window,"rpl3_motion_ms"),
       "median_step_ms":median_step(window,"rpl3_step_ms"),
       "median_sdf_queries":median_step(window,"sdf_queries"),
       "median_intake_contact_ms":median_step(window,"rpl3_intake_contact_ms"),
       "median_coalesce_ms":median_step(window,"rpl3_consolidate_ms"),
       "median_relay_ms":median_step(window,"rpl3_relay_ms"),
       "median_owners":median_step(window,"basin_count"),
       "relay_positive_samples":sum(x.get("step",{}).get("relay_litres",0)>0 for x in window),
       "median_fps":statistics.median(float(x["fps"]) for x in window)
    },
    "observed_spans_not_birth_age":{
       "unique_ids":len(seen),"repeat_ids":len(age),
       "median_s":statistics.median(age),"p95_s":quantile(age,.95),"max_s":max(age)
    },
    "limits":[
      "g20_retention_s is a retention-history timer, not parcel birth-to-removal age.",
      "Observed ID spans do not establish native physical birth or terminal absorption.",
      "Cumulative rejection counts are trial events, not distinct particles or time-per-attempt.",
      "Nominal owner headroom is not necessarily locally SDF-certified or spatially reachable.",
      "Frame SDF telemetry and step SDF counters are distinct; sampled steps cannot be summed into full-run throughput.",
      "R9-F original 47L and 5L internal-reentry gates remain FAIL."
    ]
}
dest.mkdir(parents=True,exist_ok=True)
(dest/"historical_512.json").write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding="utf-8")
print("R9G_G1_512_R9F_HISTORICAL_CERTIFIED",
      "slots",len(p),"intake_events",sum(reason_counts.values()),
      "contact_rejections",report["terminal"]["survey_contact_rejections_cumulative"],
      "owner_headroom",headroom,"motion_median_ms",report["saturated_window"]["median_motion_ms"])
