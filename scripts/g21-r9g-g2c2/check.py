#!/usr/bin/env python3
import json, math, statistics, sys
from pathlib import Path
root=Path(sys.argv[1])
manifest=json.loads(Path(sys.argv[2]).read_text(encoding="utf-8-sig"))
keys=["g2c_attempts_total","g2c_merges_total","g2c_bridge_attempts_total","g2c_bridge_reads_total","g2c_sdf_reads_total","g2c_skips_total","g2c_skipped_bridge_reads_upper_total","g2c_ticks_total","g2c_scheduled_total","g2c_scheduler_attempts_total","g2c_scheduler_merges_total","g2c_splits_total","g2c_consolidate_ms_total"]
out={"schema":"r9g-g2c2-native-pair-v1","status":"FAIL","sessions":{}}
def req(x,why):
    if not x: raise ValueError(why)
def read(p): return json.loads(p.read_text(encoding="utf-8-sig"))
def p95(xs): return sorted(xs)[math.ceil(.95*len(xs))-1]
try:
    d={}; samples={}
    for mode in ("OFF","ON"):
        x=read(root/mode/"metadata.json");d[mode]=x
        req(x["status"]=="PASS" and x["final"]["ledger_exact"],mode+" physical failure")
        req(x["source_sha"]==manifest["source_sha"] and x["dll_sha256"]==manifest["dll_sha256"] and x["engine_sha256"]==manifest["godot_sha256"],mode+" identity")
        req(x["g2c_mode"]==str(int(mode=="ON")) and x["g2a_mode"]==x["g2d_mode"]=="0",mode+" flags")
        z=x["density"]
        req(len(x["edits"])==x["edit_plan_count"]==143 and z["original_accepted_edits"]>=80 and z["north_accepted_edits"]>=16 and z["south_accepted_edits"]>=16,mode+" brush plan")
        req(z["physical_source_outlets_peak"]>=3 and z["end_sim_s"]-z["start_sim_s"]>=29.9 and z["observations"]>=10,mode+" flow/horizon")
        rows=[r for r in x["benchmark_steps"] if "g2c_ticks_total" in r and r["g2c_ticks_total"]>0]
        req(len(rows)>=20 and all(r["ledger_exact"] for r in x["benchmark_steps"]),mode+" sample/ledger")
        prev={k:0 for k in keys}
        for r in rows:
            req(r["g2c_enabled"]==(mode=="ON") and r["g2c_profile_enabled"] and not r["g2a_fast_sweep_enabled"] and not r["g2d_cache_requested"],mode+" runtime flags")
            req(all(k in r and isinstance(r[k],(int,float)) and math.isfinite(r[k]) and r[k]>=prev[k] for k in keys),mode+" cumulative counter integrity")
            req(r["g2c_attempts_total"]==r["g2c_scheduler_attempts_total"] and r["g2c_merges_total"]==r["g2c_scheduler_merges_total"],mode+" scheduler accounting")
            req(r["g2c_bridge_reads_total"]<=r["g2c_sdf_reads_total"] and r["g2c_bridge_attempts_total"]+r["g2c_skips_total"]<=r["g2c_attempts_total"] and r["g2c_merges_total"]<=r["g2c_bridge_attempts_total"] and r["g2c_skips_total"]<=r["g2c_skipped_bridge_reads_upper_total"],mode+" bridge accounting")
            req(mode=="ON" or r["g2c_skips_total"]==r["g2c_skipped_bridge_reads_upper_total"]==0,mode+" bypass")
            prev={k:r[k] for k in keys}
        last=rows[-1]; t={k:last[k] for k in keys}
        req(t["g2c_attempts_total"]>0 and t["g2c_scheduled_total"]>0,mode+" no real attempts")
        req(x["initial_source_litres"]==x["final"]["reservoir_litres"]+x["final"]["parcel_litres"],mode+" total water")
        hist=x["g2c_rejection_histogram"]
        # Histogram is a snapshot near last sampled step, not a delta.
        t.update({"peak_parcels":z["peak_parcels"],"dense_window":z["density_window_eligible"],"accepted_edits":z["accepted_edits"],"attempts_per_tick":t["g2c_attempts_total"]/t["g2c_ticks_total"],"sdf_reads_per_attempt":t["g2c_sdf_reads_total"]/t["g2c_attempts_total"],"bridge_reads_per_attempt":t["g2c_bridge_reads_total"]/t["g2c_attempts_total"],"consolidate_ms_per_scheduled":t["g2c_consolidate_ms_total"]/t["g2c_scheduled_total"],"consolidate_ms_per_tick":t["g2c_consolidate_ms_total"]/t["g2c_ticks_total"],"rejection_histogram":hist,"final":{k:x["final"][k] for k in ("revision","source_litres","reservoir_litres","parcel_litres","basin_count")}})
        out["sessions"][mode]=t
        samples[mode]={(r["phase"],r["index"]):r for r in rows if r["parcels"]>=128}
    def edits(x): return [(e["n"],e["p"],e.get("result"),e.get("revision")) for e in x["edits"]]
    req(edits(d["OFF"])==edits(d["ON"]),"brush/revision mismatch")
    req(d["OFF"]["initial_source_litres"]==d["ON"]["initial_source_litres"],"initial mass mismatch")
    matched=sorted(set(samples["OFF"])&set(samples["ON"]))
    req(len(matched)>=6 and all(out["sessions"][m]["dense_window"] for m in ("OFF","ON")),"INSUFFICIENT_DENSE_OVERLAP")
    out["matched_dense_samples"]=len(matched)
    for mode in ("OFF","ON"):
        for field in ("rpl3_consolidate_ms","rpl3_step_ms","rpl3_motion_ms"):
            values=[samples[mode][k][field] for k in matched]
            req(all(math.isfinite(v) and v>=0 for v in values),mode+" invalid sample")
            out["sessions"][mode][field+"_median"]=statistics.median(values)
            out["sessions"][mode][field+"_p95"]=p95(values)
    a=out["sessions"]["OFF"];b=out["sessions"]["ON"]
    out["physical_gate"]="PASS"
    out["skip_fraction"]=b["g2c_skips_total"]/b["g2c_attempts_total"]
    out["guaranteed_bridge_reads_avoided_lower"]=b["g2c_skips_total"]
    out["bridge_reads_avoided_upper"]=b["g2c_skipped_bridge_reads_upper_total"]
    out["positive_opportunity"]=b["g2c_skips_total"]>0
    out["normalized_reads_reduced"]=b["sdf_reads_per_attempt"]<a["sdf_reads_per_attempt"]
    out["normalized_consolidate_time_reduced"]=b["consolidate_ms_per_scheduled"]<a["consolidate_ms_per_scheduled"]
    out["limitations"]=["One physical OFF/ON pair, scheduling and parcel distribution not identical; cumulative counters end at last recorded observation.","Lower/upper bounds of skipped bridge queries are counterfactual on ON workload, not measured OFF deltas.","SDF reads are logical coalescence sampler calls, not raw voxel reads.","No statistical speedup, 512-real validation or full hydraulic equivalence; final volumes and basins descriptive."]
    req(out["positive_opportunity"] and out["normalized_reads_reduced"] and out["normalized_consolidate_time_reduced"],"G2C_REAL_NET_GAIN_NOT_PROVEN")
    out["status"]="G2C2_NATIVE_FOCAL_PASS_WITH_LIMITATIONS"
except (ValueError,KeyError,TypeError,FileNotFoundError,ZeroDivisionError) as e:
    out["reason"]=str(e)
finally:
    (root/"gpu_summary.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
    print(json.dumps(out,indent=2))
sys.exit(0 if out["status"].endswith("PASS_WITH_LIMITATIONS") else 1)
