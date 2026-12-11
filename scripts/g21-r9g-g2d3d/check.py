#!/usr/bin/env python3
"""G2d-3d: matched dense last-step samples, not cumulative tick totals."""
import json, math, statistics, sys
from pathlib import Path
root=Path(sys.argv[1])
modes=("OFF","G2A","G2D")
fields=["rpl3_step_ms","rpl3_motion_ms","sdf_queries","g2a_fast_sweep_trials","g2a_fast_sweep_accepted","g2a_proof_interpolations","g2d_cache_requested","g2d_cache_enabled","g2d_cache_lookups","g2d_cache_hits","g2d_cache_misses","g2d_cache_stale","g2d_residency_checks","g2d_residency_ns","g2d_cell_attempts","g2d_cell_proved","g2d_cell_rejected","g2d_cell_raw_corners","g2d_cell_budget_skips"]
source="722b12c5f9874ba87f19ec15a1e12eef0cfb8464"
dll="20633FBB363D078ABBD699F5D374ACBC6D9A12810C6EB38931B45767CC950A2F"
engine="4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3"
def require(ok, message):
    if not ok: raise ValueError(message)
def read(p): return json.loads(p.read_text(encoding="utf-8-sig"))
def q95(x): return sorted(x)[math.ceil(.95*len(x))-1]
def total(rows,k): return sum(x[k] for x in rows)
out={"schema":"g2d3d-native-triplet-v1","status":"FAIL","sessions":{}}
try:
    recs={}; maps={}
    for mode in modes:
        d=read(root/mode/"metadata.json"); recs[mode]=d
        require(d["status"]=="PASS" and d["final"]["ledger_exact"], mode+" physical ledger")
        require((d["source_sha"],d["dll_sha256"],d["engine_sha256"])==(source,dll,engine),mode+" runtime identity")
        require((d["g2a_mode"],d["g2d_mode"])==("0" if mode=="OFF" else "1","1" if mode=="G2D" else "0"),mode+" flags")
        z=d["density"]
        require(d["edit_plan_count"]==143 and len(d["edits"])==143 and z["original_accepted_edits"]>=80 and z["north_accepted_edits"]>=16 and z["south_accepted_edits"]>=16,mode+" edits")
        require(z["physical_source_outlets_peak"]>=3 and z["observations"]>=10 and z["end_sim_s"]-z["start_sim_s"]>=29.9,mode+" physical horizon")
        require(z["density_window_eligible"] and z["peak_parcels"]>=128,mode+" INSUFFICIENT_REAL_DENSITY")
        require(d["initial_source_litres"]>0 and all(x["ledger_exact"] for x in d["benchmark_steps"]),mode+" water ledger")
        rows=[x for x in d["benchmark_steps"] if x["parcels"]>=128]
        require(len(rows)>=6,mode+" insufficient dense samples")
        seen=set(); unique={}
        for x in rows:
            require(all(k in x for k in fields),mode+" missing native telemetry: "+str([k for k in fields if k not in x]))
            require(all(isinstance(x[k],(int,float)) and math.isfinite(x[k]) and x[k]>=0 for k in fields),mode+" invalid telemetry")
            require(not x["g2d_cache_stale"],mode+" stale witness")
            require(bool(x["g2d_cache_requested"])==(mode=="G2D"),mode+" request mismatch")
            require(x["g2d_cache_hits"]<=min(x["g2d_cache_lookups"],x["g2d_residency_checks"]),mode+" unguarded cache hit")
            if mode!="G2D" or not x["g2d_cache_enabled"]:
                require(not any(x[k] for k in ("g2d_cache_hits","g2d_cache_lookups","g2d_cell_attempts","g2d_cell_raw_corners")),mode+" disabled cache work")
            if mode=="OFF": require(not x["g2a_fast_sweep_accepted"],"OFF bypass")
            if x["sim_s"] not in seen:
                seen.add(x["sim_s"]); unique[(x["phase"],x["index"])]=x
        maps[mode]=unique
        out["sessions"][mode]={"peak_parcels":z["peak_parcels"],"dense_samples":len(unique),"accepted_edits":z["accepted_edits"],"final":{k:d["final"][k] for k in ("revision","source_litres","reservoir_litres","parcel_litres","basin_count")}}
    def edits(d): return [(e["n"],e["p"],e.get("result"),e.get("revision")) for e in d["edits"]]
    require(all(edits(recs[m])==edits(recs["OFF"]) for m in modes),"physical brush/revision mismatch")
    require(len({recs[m]["initial_source_litres"] for m in modes})==1,"initial water mismatch")
    keys=sorted(set.intersection(*(set(maps[m]) for m in modes)))
    require(len(keys)>=6,"INSUFFICIENT_MATCHED_DENSE_SAMPLES")
    for mode in modes:
        rows=[maps[mode][k] for k in keys]
        trials=total(rows,"g2a_fast_sweep_trials")
        reads=total(rows,"g2a_proof_interpolations")
        corners=total(rows,"g2d_cell_raw_corners")
        checks=total(rows,"g2d_residency_checks")
        ns=total(rows,"g2d_residency_ns")
        require(mode=="OFF" or trials>0 and total(rows,"g2a_fast_sweep_accepted")>0,mode+" no positive G2a")
        motion=[x["rpl3_motion_ms"] for x in rows]
        step=[x["rpl3_step_ms"] for x in rows]
        out["sessions"][mode].update({"matched_samples":len(rows),"trials":trials,"proof_interpolations":reads,"extra_raw_corners":corners,"residency_checks":checks,"residency_ns":ns,"hits":total(rows,"g2d_cache_hits"),"misses":total(rows,"g2d_cache_misses"),"cell_attempts":total(rows,"g2d_cell_attempts"),"cell_proved":total(rows,"g2d_cell_proved"),"cell_rejected":total(rows,"g2d_cell_rejected"),"sdf_queries":total(rows,"sdf_queries"),"median_motion_ms":statistics.median(motion),"p95_motion_ms":q95(motion),"median_step_ms":statistics.median(step),"p95_step_ms":q95(step),"motion_ms_per_parcel":sum(motion)/total(rows,"parcels"),"proof_work_proxy_per_trial":(reads+corners+checks)/trials if trials else None})
    a=out["sessions"]["G2A"]; d=out["sessions"]["G2D"]
    out["matched_keys"]=keys
    out["physical_gate"]="PASS"
    out["limitations"]=["One GPU triplet; last-step samples, not cumulative totals or statistically controlled speedup.","Proof work proxy counts interpolation, raw vertex read and residency check as one operation each; actual time assessed independently by motion_ms, including residency.","Matched phase/edit indexes and >=128 parcels do not guarantee identical scheduling or parcel shapes; final physical volumes are reported, not forced equal.","No forced same-tick unload/reload or 512-real qualification."]
    out["positive_hits"]=d["hits"]>0
    out["net_proof_proxy_reduction"]=d["proof_work_proxy_per_trial"]<a["proof_work_proxy_per_trial"]
    out["motion_reduction"]=d["motion_ms_per_parcel"]<a["motion_ms_per_parcel"]
    require(out["positive_hits"] and out["net_proof_proxy_reduction"] and out["motion_reduction"],"CACHE_PERFORMANCE_NOT_PROVEN")
    out["status"]="G2D3D_FOCAL_POSITIVE_REUSE_PASS_WITH_LIMITATIONS"
except (ValueError,KeyError,TypeError,FileNotFoundError,ZeroDivisionError) as e:
    out["reason"]=str(e)
finally:
    (root/"gpu_summary.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
    print(json.dumps(out,indent=2))
sys.exit(0 if out["status"].endswith("PASS_WITH_LIMITATIONS") else 1)
