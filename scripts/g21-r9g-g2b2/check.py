#!/usr/bin/env python3
"""G2b-2: actual fixed-step cohort exposure; paired physical screen, not statistical proof."""
import json, math, statistics, sys
from pathlib import Path
KEYS=["g2b_ticks_total","g2b_scheduled_total","g2b_priority_turns_total","g2b_normal_turns_total","g2b_parcel_ticks_total","g2b_small_ticks_total","g2b_medium_ticks_total","g2b_large_ticks_total","g2b_small_litre_ticks_total","g2b_medium_litre_ticks_total","g2b_large_litre_ticks_total","g2b_relay_parcel_ticks_total","g2b_relay_small_ticks_total","g2b_eligible_small_ticks_total","g2b_direct_births_total","g2b_emitted_litres_total","g2b_grown_litres_total","g2b_relay_events_total","g2b_relay_litres_total","g2b_remap_litres_total","g2b_absorbed_litres_total","g2b_attempts_total","g2b_merges_total","g2b_splits_total","g2b_small_pair_merges_total","g2b_volume_rejected_total","g2b_provenance_rejected_total","g2b_motion_ms_total","g2b_consolidate_ms_total","g2b_step_ms_total"]
TIMES=["g2b_motion_ms_total","g2b_consolidate_ms_total","g2b_step_ms_total"]
def req(ok,why):
    if not ok: raise ValueError(why)
def read(p): return json.loads(p.read_text(encoding="utf-8-sig"))
def short(k): return "g2b_"+k+"_total"
def metric(rows,begin=None):
    end=rows[-1]
    t={k:end[k]-(begin[k] if begin is not None else 0) for k in KEYS}
    n=t[short("ticks")]
    req(n>0,"empty observation interval")
    for k in ("parcel_ticks","small_ticks","medium_ticks","large_ticks","small_litre_ticks","medium_litre_ticks","large_litre_ticks","relay_parcel_ticks","relay_small_ticks","eligible_small_ticks","direct_births","emitted_litres","grown_litres","relay_events","relay_litres","remap_litres","absorbed_litres","attempts","merges","splits","motion_ms","consolidate_ms","step_ms"):
        t[k+"_per_tick"]=t[short(k)]/n
    t["mobile_litres_per_tick"]=sum(t[k+"_per_tick"] for k in ("small_litre_ticks","medium_litre_ticks","large_litre_ticks"))
    return t
def validate_counters(r,prev,mode):
    req(r["g2b_enabled"]==(mode=="ON") and r["g2b_profile_enabled"] and not any(r[k] for k in ("g2a_fast_sweep_enabled","g2d_cache_requested","g2c_enabled","g2c_profile_enabled")),mode+" runtime flags")
    req(all(k in r and isinstance(r[k],(int,float)) and not isinstance(r[k],bool) and math.isfinite(r[k]) and r[k]>=prev[k] and (k in TIMES or isinstance(r[k],int)) for k in KEYS),mode+" monotonic counters")
    d={k:r[short(k)] for k in ["ticks","scheduled","priority_turns","normal_turns","parcel_ticks","small_ticks","medium_ticks","large_ticks","small_litre_ticks","medium_litre_ticks","large_litre_ticks","relay_parcel_ticks","relay_small_ticks","eligible_small_ticks","direct_births","emitted_litres","grown_litres","relay_events","relay_litres","remap_litres","absorbed_litres","attempts","merges","splits","small_pair_merges","volume_rejected","provenance_rejected"]}
    req(d["small_ticks"]+d["medium_ticks"]+d["large_ticks"]==d["parcel_ticks"],mode+" cohort accounting")
    req(d["small_ticks"]<=d["small_litre_ticks"]<=5*d["small_ticks"] and 6*d["medium_ticks"]<=d["medium_litre_ticks"]<=20*d["medium_ticks"] and d["large_litre_ticks"]>=21*d["large_ticks"],mode+" cohort volume")
    req(d["relay_small_ticks"]<=min(d["relay_parcel_ticks"],d["small_ticks"]) and d["relay_parcel_ticks"]<=d["parcel_ticks"] and d["eligible_small_ticks"]<=d["small_ticks"],mode+" cohort bounds")
    req(d["priority_turns"]+d["normal_turns"]==d["scheduled"]<=d["ticks"] and d["small_pair_merges"]<=d["merges"]<=d["attempts"] and d["grown_litres"]<=d["emitted_litres"],mode+" scheduler accounting")
    if mode=="OFF":
        req(d["priority_turns"]==d["volume_rejected"]==d["provenance_rejected"]==0,"OFF bypass")
    else:
        req(abs(d["priority_turns"]-d["normal_turns"])<=1 and d["attempts"]<=88*d["scheduled"] and d["merges"]<=20*d["scheduled"],"ON bounded alternating schedule")
def evaluate(root,manifest):
    out={"schema":"r9g-g2b2-native-pair-v1","status":"FAIL","sessions":{}}
    try:
        req(manifest["schema"]=="g2b2_native_unqualified_v1","manifest schema")
        x={};rows={}
        for mode in ("OFF","ON"):
            v=read(root/mode/"metadata.json");x[mode]=v
            req(v["status"]=="PASS" and v["final"]["ledger_exact"],mode+" physical failure")
            req(v["source_sha"]==manifest["source_sha"] and v["candidate_sha"]==manifest["source_sha"] and v["dll_sha256"]==manifest["dll_sha256"] and v["engine_sha256"]==manifest["godot_sha256"],mode+" identity")
            req(v["g2b_mode"]==str(int(mode=="ON")) and v["g2a_mode"]==v["g2c_mode"]==v["g2d_mode"]=="0",mode+" flags")
            z=v["density"]
            req(len(v["edits"])==v["edit_plan_count"]==143 and z["original_accepted_edits"]>=80 and z["north_accepted_edits"]>=16 and z["south_accepted_edits"]>=16,mode+" brush plan")
            req(z["physical_source_outlets_peak"]>=3 and z["end_sim_s"]-z["start_sim_s"]>=29.9 and z["observations"]>=10,mode+" flow/horizon")
            raw=v["benchmark_steps"]
            req(all(r["ledger_exact"] for r in raw),mode+" ledger")
            rr=[r for r in raw if r.get(short("ticks"),0)>0];rows[mode]=rr
            req(len(rr)>=20 and len({(r["phase"],r["index"]) for r in rr})==len(rr),mode+" sample coverage")
            prev={k:0 for k in KEYS}
            for r in rr:
                validate_counters(r,prev,mode)
                prev={k:r[k] for k in KEYS}
            req(v["initial_source_litres"]==v["final"]["reservoir_litres"]+v["final"]["parcel_litres"],mode+" water sum")
            post=[r for r in rr if r["phase"]=="post"]
            req(len(post)>=10 and post[-1][short("ticks")]-post[0][short("ticks")]>=500,mode+" insufficient post interval")
            allm=metric(rr);postm=metric(post,post[0])
            req(allm[short("attempts")]>0 and allm[short("emitted_litres")]>0 and allm[short("absorbed_litres")]>0,mode+" no physical opportunity")
            out["sessions"][mode]={"all":allm,"post":postm,"peak_parcels":z["peak_parcels"],"dense_window":z["density_window_eligible"],"final":v["final"],"rejection_histogram":v["g2b_rejection_histogram"]}
        def edits(v): return [(e["n"],e["p"],e.get("result"),e.get("revision")) for e in v["edits"]]
        req(edits(x["OFF"])==edits(x["ON"]),"brush/revision mismatch")
        req(x["OFF"]["initial_source_litres"]==x["ON"]["initial_source_litres"],"initial mass mismatch")
        req(x["OFF"]["density"]["density_window_eligible"] and x["OFF"]["density"]["peak_parcels"]>=128,"baseline density insufficient")
        # Do not demand >=128 parcels in ON: the target is fewer parcels.
        off={ (r["phase"],r["index"]):r for r in rows["OFF"] if r["parcels"]>=128 }
        on={ (r["phase"],r["index"]):r for r in rows["ON"] }
        matched=sorted(set(off)&set(on))
        req(len(matched)>=6,"matched baseline dense positions insufficient")
        out["matched_baseline_dense_samples"]=len(matched)
        for mode,rr in (("OFF",off),("ON",on)):
            s=out["sessions"][mode]
            for k in ("rpl3_motion_ms","rpl3_step_ms","rpl3_consolidate_ms"):
                vals=[rr[j][k] for j in matched]
                req(all(math.isfinite(v) and v>=0 for v in vals),mode+" sample times")
                s[k+"_median"]=statistics.median(vals)
                s[k+"_p95"]=sorted(vals)[math.ceil(.95*len(vals))-1]
        out["physical_gate"]="PASS"
        a=out["sessions"]["OFF"];b=out["sessions"]["ON"]
        gates={}
        for interval in ("all","post"):
            p,q=a[interval],b[interval]
            gates[interval+"_small_reduced"]=q["small_ticks_per_tick"]<p["small_ticks_per_tick"]
            gates[interval+"_total_reduced"]=q["parcel_ticks_per_tick"]<p["parcel_ticks_per_tick"]
            # Strict no-regression rate gate; no lower emission mistaken for optimization.
            for name in ("emitted_litres","absorbed_litres"):
                gates[interval+"_"+name+"_not_reduced"]=q[name+"_per_tick"]>=p[name+"_per_tick"] and p[name+"_per_tick"]>0
            gates[interval+"_step_reduced"]=q["step_ms_per_tick"]<p["step_ms_per_tick"]
            gates[interval+"_motion_reduced"]=q["motion_ms_per_tick"]<p["motion_ms_per_tick"]
        gates["actual_small_merge"]=b["all"][short("small_pair_merges")]>0
        gates["actual_priority_opportunity"]=b["all"][short("eligible_small_ticks")]>0 and b["all"][short("priority_turns")]>0
        gates["actual_prefilter"]=b["all"][short("volume_rejected")]>0
        out["gates"]=gates
        out["limitations"]=["One real OFF/ON pair; stochastic streaming and tick counts differ. No causal/statistical speedup or 512-real qualification.","Tick-integrated parcel counts and volumes measure occupancy exposure, not individual birth-to-terminal age.","Relay events count operations, not unique new IDs. Direct births are RPL0 spawned IDs; split counts are successful scheduler splits, remap litres separate. No complete birth/terminal reconciliation.","Absorption/relay rates count physical transactions, not unique litres arriving at a final destination. Final states descriptive; no Human37 hydraulic qualification.","Post interval is first to last recorded post observation, not arbitrary equal wall time."]
        req(all(gates.values()),"G2B_REAL_NET_REDUCTION_NOT_PROVEN")
        out["status"]="G2B2_NATIVE_FOCAL_PASS_WITH_LIMITATIONS"
    except (ValueError,KeyError,TypeError,FileNotFoundError,ZeroDivisionError) as e:
        out["reason"]=str(e)
    return out
if __name__=="__main__":
    root=Path(sys.argv[1]);out=evaluate(root,read(Path(sys.argv[2])))
    (root/"gpu_summary.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
    print(json.dumps(out,indent=2))
    sys.exit(0 if out["status"].endswith("PASS_WITH_LIMITATIONS") else 1)
