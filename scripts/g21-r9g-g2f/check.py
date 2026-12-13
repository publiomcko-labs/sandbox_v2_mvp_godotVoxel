"""Independent G2f phase 1 evaluation; no build or replay."""
import json, math, sys
from pathlib import Path

COUNT=("candidates","dirty_or_material","internal_excluded","legacy_rejected","legacy_accepted",
       "limit_evaluations","limit_avoidable","probes","repeat_opportunities","reused_probes",
       "contact_limited","residual_litres","zero_headroom","accepted_events","accepted_litres",
       "height","footprint","solid","unknown","invalid","accepted")
TICKS=("ticks","suspended","parcel_ticks","mobile_litre_ticks","emitted_litres","absorbed_litres","relay_litres")
TIMES=("contact_ms","absorb_ms","total_contact_ms","step_ms","absorber_ms")
KEYS=COUNT+TICKS+TIMES
REASONS=("height","footprint","solid","unknown","invalid","accepted")

def require(ok,message):
    if not ok: raise ValueError(message)
def read(path):return json.loads(Path(path).read_text(encoding="utf-8-sig"))
def bounds(p,on):
    contacts=sum(p[k] for k in REASONS)
    rejects=contacts-p["accepted"]+p["legacy_rejected"]
    valid=p["accepted"]+p["legacy_accepted"]
    require(p["candidates"]==p["dirty_or_material"]+p["internal_excluded"]+rejects+valid,"candidate reconciliation")
    require(p["limit_avoidable"]==rejects and p["limit_evaluations"]==(valid if on else valid+rejects),"limit gate")
    require(p["reused_probes"]==(p["repeat_opportunities"] if on else 0),"adjacent proof gate")
    require(p["zero_headroom"]<=p["contact_limited"]<=valid and p["accepted_events"]<=valid,"admission counts")
    require(p["accepted_litres"]>=p["accepted_events"],"intake mass/event")
def rate(end,begin=None):
    delta={k:end[k]-(begin[k] if begin else 0) for k in KEYS}
    require(delta["ticks"]>0 and all(v>=-1e-9 for v in delta.values()),"invalid interval")
    delta["per_tick"]={k:v/delta["ticks"] for k,v in delta.items() if k!="ticks"}
    delta["intake_ms_per_candidate"]=delta["absorber_ms"]/max(1,delta["candidates"])
    delta["limit_calls_per_candidate"]=delta["limit_evaluations"]/max(1,delta["candidates"])
    delta["contact_ms_per_proof"]=delta["contact_ms"]/max(1,sum(delta[k] for k in REASONS))
    return delta
def session(root,m,mode):
    x=read(root/mode/"metadata.json")
    on=mode=="ON"
    require(x["schema"]=="r9g-g2f-phase1-native-v1" and x["status"]=="PASS" and x["reason"]=="G2F_REAL_INTAKE_COMPLETE",mode+" physical disposition")
    require(x["source_sha"]==m["source_sha"] and x["dll_sha256"].lower()==m["dll_sha256"].lower() and
            x["engine_sha256"].lower()==m["godot_sha256"].lower(),mode+" binary identity")
    require(x["g2f_mode"]==str(int(on)),mode+" flag")
    c=x["coverage"]
    require(len(x["edits"])==95 and c["accepted_edits"]>=80 and c["observations"]>=30 and c["end_sim_s"]-c["start_sim_s"]>=59.95,mode+" coverage")
    require(x["emission_seen"] and x["basin_seen"] and x["source_outlet_count"]>=2,mode+" physical flow")
    require(x["final"]["ledger_exact"] and x["initial_source_litres"]==x["final"]["reservoir_litres"]+x["final"]["parcel_litres"],mode+" mass")
    require(x["visual"]["physical_head_owner"]=="native_RPL" and x["visual"]["visual_head_samples"]>0 and
            x["visual"]["visual_head_max_error_m"]<=1e-5,mode+" visual head alignment")
    raw=x["samples"]
    require(all(r["ledger_exact"] for r in raw),mode+" sample ledger")
    rows=[r for r in raw if r["profile"].get("ticks",0)>0]
    require(len(rows)>=50 and len({(r["phase"],r["index"]) for r in rows})==len(rows),mode+" profile samples")
    prev={k:0 for k in KEYS}
    for row in rows:
        require(row["profile_enabled"] and row["enabled"]==on and not any(row["other_flags"]),mode+" runtime flags")
        p=row["profile"]
        require(all(isinstance(p[k],(int,float)) and not isinstance(p[k],bool) and math.isfinite(p[k]) and p[k]>=prev[k] and
                    (k in TIMES or isinstance(p[k],int)) for k in KEYS),mode+" cumulative counters")
        bounds(p,on)
        for owner in p["owners"].values():bounds(owner,on)
        require(all(sum(v[k] for v in p["owners"].values())==p[k] for k in COUNT),mode+" owner totals")
        require(p["accepted_litres"]<=p["absorbed_litres"],mode+" existing intake subset")
        require(all(math.isfinite(float(b["physical_head_m"])) for b in row["physical_heads"]),mode+" head")
        prev={k:p[k] for k in KEYS}
    post=[r["profile"] for r in rows if r["phase"]=="post"]
    require(len(post)>=30 and post[-1]["ticks"]-post[0]["ticks"]>=1180,mode+" simulated horizon")
    allm=rate(rows[-1]["profile"]);postm=rate(post[-1],post[0])
    require(allm["accepted_events"]>0 and allm["absorbed_litres"]>0 and allm["emitted_litres"]>0,mode+" intake observed")
    return x,{"all":allm,"post":postm,"owners":rows[-1]["profile"]["owners"],
              "visual":x["visual"],"final":{k:x["final"][k] for k in ("reservoir_litres","parcel_litres","basin_count","ledger_exact")}}
def evaluate(root,m,screen=False):
    out={"schema":"r9g-g2f-phase1-evaluation-v1","status":"FAIL","sessions":{}}
    try:
        a,off=session(root,m,"OFF");out["sessions"]["OFF"]=off
        opportunity=off["all"]["limit_avoidable"]>0 and off["all"]["accepted_events"]>0
        out["baseline_opportunity"]=opportunity
        if not opportunity:
            out["status"]="INSUFFICIENT_BASELINE_OPPORTUNITY";return out
        if screen:
            out["status"]="BASELINE_OPPORTUNITY_PASS";return out
        b,on=session(root,m,"ON");out["sessions"]["ON"]=on
        require(a["edits"]==b["edits"] and a["initial_source_litres"]==b["initial_source_litres"],"pair edit identity")
        gates={"real_limit_work_avoided":on["all"]["limit_avoidable"]>0,
               "actual_reuse_if_opportunity":on["all"]["reused_probes"]==on["all"]["repeat_opportunities"]}
        for interval in ("all","post"):
            p,q=off[interval],on[interval]
            gates[interval+"_limit_calls_per_candidate_reduced"]=q["limit_calls_per_candidate"]<p["limit_calls_per_candidate"]
            gates[interval+"_absorber_ms_per_candidate_not_increased"]=q["intake_ms_per_candidate"]<=p["intake_ms_per_candidate"]
            for metric in ("step_ms","parcel_ticks","mobile_litre_ticks","contact_limited","residual_litres"):
                gates[interval+"_"+metric+"_not_increased"]=q["per_tick"][metric]<=p["per_tick"][metric]
            for metric in ("emitted_litres","absorbed_litres"):
                gates[interval+"_"+metric+"_not_reduced"]=q["per_tick"][metric]>=p["per_tick"][metric]
        out["gates"]=gates
        out["status"]="G2F_PHASE1_NATIVE_FOCAL_PASS_WITH_LIMITATIONS" if all(gates.values()) else "G2F_PHASE1_NET_BENEFIT_NOT_PROVEN"
    except (ValueError,KeyError,TypeError,FileNotFoundError,ZeroDivisionError) as exc:out["reason"]=str(exc)
    out["limitations"]=["One real OFF/ON pair; streaming and simulated trajectories may diverge. No full Human37 qualification.",
                        "Residual litres are repeated attempts, not missing water. Contact/absorb timings per owner are work latency, not individual parcel age.",
                        "Existing-owner intake only for cause counters; total absorbed includes formation. No buffer, delayed head, or cross-call SDF cache.",
                        "Presentation diagnostic compares mesh reference+translation to physical head, not pixel coverage or interpolated geometry."]
    return out
if __name__=="__main__":
    root=Path(sys.argv[1]);m=read(sys.argv[2]);screen="--screen" in sys.argv
    result=evaluate(root,m,screen)
    (root/("baseline_screen.json" if screen else "evaluation.json")).write_text(json.dumps(result,indent=2),encoding="utf-8")
    print(json.dumps({k:v for k,v in result.items() if k!="sessions"},indent=2))
    for mode,s in result["sessions"].items():
        print("G2F_SESSION",mode,json.dumps({k:v for k,v in s.items() if k!="owners"}),flush=True)
    sys.exit(0 if result["status"] in ("BASELINE_OPPORTUNITY_PASS","G2F_PHASE1_NATIVE_FOCAL_PASS_WITH_LIMITATIONS") else 2 if result["status"]=="INSUFFICIENT_BASELINE_OPPORTUNITY" else 1)
