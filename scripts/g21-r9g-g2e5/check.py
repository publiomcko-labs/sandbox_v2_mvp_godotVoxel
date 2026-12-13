#!/usr/bin/env python3
import json, math, sys
from pathlib import Path
KEYS=["g2e_ticks_total","g2e_parcel_ticks_total","g2e_mobile_litre_ticks_total","g2e_emitted_litres_total","g2e_absorbed_litres_total","g2e_relay_litres_total","g2e_contact_limited_events_total","g2e_contact_residual_litres_total","g2e_target_limited_events_total","g2e_target_residual_litres_total","g2e_ready_owner_ticks_total","g2e_idle_owner_ticks_total","g2e_idle_arrival_owner_ticks_total","g2e_matched_owner_revisions_total","g2e_predictive_turns_total","g2e_private_bands_total","g2e_early_eligible_total","g2e_early_deferred_total","g2e_early_publications_total","g2e_added_capacity_litres_total","g2e_prior_headroom_litres_total","g2e_owner_sdf_calls_total","g2e_native_sdf_calls_total","g2e_motion_ms_total","g2e_step_ms_total","g2e_owner_turn_ms_total","g2e_intake_ms_total"]
KEYS+=["g2e_fair_matched_owner_revisions_total","g2e_loan_possible_ticks_total","g2e_loan_turns_total","g2e_ordinary_demand_turns_total","g2e_loan_credit_violations_total","g2e_ready_current_arrival_ticks_total","g2e_veto_idle_cadence_total","g2e_veto_idle_full_total","g2e_veto_idle_demand_total","g2e_veto_idle_region_total","g2e_veto_loan_mobile_total","g2e_veto_loan_protected_total","g2e_veto_loan_credit_total"]
TIMES=["g2e_motion_ms_total","g2e_step_ms_total","g2e_owner_turn_ms_total","g2e_intake_ms_total"]
def req(ok,why):
    if not ok: raise ValueError(why)
def read(p): return json.loads(p.read_text(encoding="utf-8-sig"))
def k(name): return "g2e_"+name+"_total"
def rates(end,begin=None):
    t={key:end[key]-(begin[key] if begin is not None else 0) for key in KEYS}
    n=t[k("ticks")]
    req(n>0,"empty interval")
    t["per_tick"]={key[4:-6]:val/n for key,val in t.items() if key!=k("ticks")}
    return t
def session(root,manifest,mode):
    x=read(root/mode/"metadata.json")
    req(x["status"]=="PASS" and x["final"]["ledger_exact"],mode+" physical failure")
    req(x["source_sha"]==x["candidate_sha"]==manifest["source_sha"] and x["dll_sha256"]==manifest["dll_sha256"] and x["engine_sha256"]==manifest["godot_sha256"],mode+" identity")
    req(x["scenario"]=="interleaved_radial_feed_pauses_v1" and x["g2e_mode"]==x["g2e_early_mode"]=="1" and x["g2e_fair_mode"]==str(int(mode=="ON")) and all(x[f"g2{i}_mode"]=="0" for i in "abcd"),mode+" flags")
    req([v["before_edit"] for v in x["feed_pauses"]]==[95,119] and all(v["end_sim_s"]-v["start_sim_s"]>=15 for v in x["feed_pauses"]),mode+" feed pauses")
    z=x["density"]
    req(len(x["edits"])==x["edit_plan_count"]==143 and z["original_accepted_edits"]>=80 and z["north_accepted_edits"]>=16 and z["south_accepted_edits"]>=16,mode+" edits")
    req(z["physical_source_outlets_peak"]>=3 and z["end_sim_s"]-z["start_sim_s"]>=89.9 and z["observations"]>=40,mode+" horizon/flow")
    raw=x["benchmark_steps"];req(all(r["ledger_exact"] for r in raw),mode+" sample ledger")
    rows=[r for r in raw if r.get(k("ticks"),0)>0]
    req(len(rows)>=50 and len({(r["phase"],r["index"]) for r in rows})==len(rows),mode+" coverage")
    prev={key:0 for key in KEYS}
    for r in rows:
        req(r["g2e_enabled"]==r["g2e_early_enabled"]==True and r["g2e_fair_enabled"]==(mode=="ON") and r["g2e_profile_enabled"] and not any(r[v] for v in ("g2a_fast_sweep_enabled","g2d_cache_requested","g2c_enabled","g2c_profile_enabled","g2b_enabled","g2b_profile_enabled")),mode+" runtime flags")
        req(all(key in r and isinstance(r[key],(int,float)) and not isinstance(r[key],bool) and math.isfinite(r[key]) and r[key]>=prev[key] and (key in TIMES or isinstance(r[key],int)) for key in KEYS),mode+" counters")
        req(r[k("target_limited_events")]<=r[k("contact_limited_events")] and r[k("target_residual_litres")]<=r[k("contact_residual_litres")] and r[k("idle_arrival_owner_ticks")]<=r[k("idle_owner_ticks")]<=r[k("ready_owner_ticks")] and r[k("matched_owner_revisions")]<=min(r[k("target_limited_events")],r[k("idle_arrival_owner_ticks")]),mode+" counter bounds")
        req(r[k("early_publications")]<=r[k("early_eligible")]<=r[k("predictive_turns")]<=r[k("idle_owner_ticks")]+r[k("loan_turns")],mode+" publication bounds")
        req(r[k("loan_credit_violations")]==0 and 7*r[k("loan_turns")]<=r[k("ordinary_demand_turns")] and r[k("loan_turns")]<=r[k("loan_possible_ticks")]<=r[k("ticks")],mode+" fair credit")
        req(r[k("ordinary_demand_turns")]+r[k("predictive_turns")]<=r[k("ticks")],mode+" owner budget")
        if mode=="OFF": req(r[k("loan_turns")]==0,"fair OFF bypass")
        owner_keys=set()
        for o in r["g2e_owners"]:
            ident=(o["id"],o["revision"])
            req(ident not in owner_keys,mode+" owner duplicate")
            owner_keys.add(ident)
            req(all(isinstance(o[f],int) and o[f]>=0 for f in ["ready_ticks","arrival_ticks","loan_possible_ticks","demand_ticks","ordinary_turns","loan_turns","wait_ticks","max_wait_ticks","pressure_events","residual_litres","publications"]),mode+" owner counters")
            req(o["loan_possible_ticks"]<=o["arrival_ticks"]<=o["ready_ticks"] and o["loan_turns"]<=o["loan_possible_ticks"] and o["ordinary_turns"]<=o["demand_ticks"] and o["wait_ticks"]<=o["max_wait_ticks"]<=o["demand_ticks"],mode+" owner bounds")
        req(sum(o["loan_turns"] for o in r["g2e_owners"])==r[k("loan_turns")] and sum(o["ordinary_turns"] for o in r["g2e_owners"])==r[k("ordinary_demand_turns")] and sum(o["pressure_events"] for o in r["g2e_owners"])==r[k("target_limited_events")] and sum(o["residual_litres"] for o in r["g2e_owners"])==r[k("target_residual_litres")],mode+" owner reconciliation")
        prev={key:r[key] for key in KEYS}
    req(x["initial_source_litres"]==x["final"]["reservoir_litres"]+x["final"]["parcel_litres"],mode+" mass")
    post=[r for r in rows if r["phase"]=="post"]
    req(len(post)>=40 and post[-1][k("ticks")]-post[0][k("ticks")]>=1700,mode+" post interval")
    allm=rates(rows[-1]);postm=rates(post[-1],post[0])
    req(allm[k("emitted_litres")]>0 and allm[k("absorbed_litres")]>0,mode+" real water flow")
    return x,{"all":allm,"post":postm,"owners":rows[-1]["g2e_owners"],"max_peer_wait_ticks":max((o["max_wait_ticks"] for o in rows[-1]["g2e_owners"]),default=0),"peak_parcels":z["peak_parcels"],"final_mass":{"reservoir":x["final"]["reservoir_litres"],"mobile":x["final"]["parcel_litres"],"basins":x["final"]["basin_count"]}}
def evaluate(root,manifest,screen):
    out={"schema":"r9g-g2e5-native-fair-capacity-v1","status":"FAIL","sessions":{}}
    try:
        req(manifest["schema"]=="g2e5_native_unqualified_v1","manifest schema")
        a,off=session(root,manifest,"OFF");out["sessions"]["OFF"]=off
        # Same owner/revision match may occur in either order. Not proof
        # that its future band would pass every strict publication guard.
        opportunity=off["all"][k("fair_matched_owner_revisions")]>0 and off["all"][k("loan_possible_ticks")]>=2 and off["post"][k("target_limited_events")]>0
        out["baseline_opportunity"]=opportunity
        if not opportunity:
            out["status"]="INSUFFICIENT_BASELINE_OPPORTUNITY"
            out["reason"]="no material matched fair-loan opportunity (>=2 possible ticks, same owner/revision pressure, post-edit target pressure)"
            return out
        if screen:
            out["status"]="BASELINE_OPPORTUNITY_PASS"
            return out
        b,on=session(root,manifest,"ON");out["sessions"]["ON"]=on
        def edits(x): return [(e["n"],e["p"],e.get("result"),e.get("revision")) for e in x["edits"]]
        req(edits(a)==edits(b) and a["initial_source_litres"]==b["initial_source_litres"],"pair identity")
        out["physical_gate"]="PASS"
        gates={"actual_loan":on["all"][k("loan_turns")]>0,
               "actual_publication":on["all"][k("early_publications")]>0 and on["all"][k("added_capacity_litres")]>0,
               "peer_wait_not_regressed":on["max_peer_wait_ticks"]<=off["max_peer_wait_ticks"]}
        for interval in ("all","post"):
            p,q=off[interval]["per_tick"],on[interval]["per_tick"]
            for metric in ("target_limited_events","target_residual_litres","parcel_ticks","mobile_litre_ticks","step_ms"):
                gates[interval+"_"+metric+"_reduced"]=q[metric]<p[metric]
            for metric in ("owner_sdf_calls","native_sdf_calls"):
                gates[interval+"_"+metric+"_not_increased"]=q[metric]<=p[metric]
            for metric in ("emitted_litres","absorbed_litres"):
                gates[interval+"_"+metric+"_not_reduced"]=p[metric]>0 and q[metric]>=p[metric]
        out["gates"]=gates
        req(all(gates.values()),"G2E5_REAL_NET_BENEFIT_NOT_PROVEN")
        out["status"]="G2E5_NATIVE_FOCAL_PASS_WITH_LIMITATIONS"
    except (ValueError,KeyError,TypeError,FileNotFoundError,ZeroDivisionError) as e:
        out["reason"]=str(e)
    finally:
        out["limitations"]=["Actual contact-limited owner/parcel attempts and residual litres before relay; repeated attempts, not unique IDs or permanently refused water.","Matched fair-loan owner/revision opportunity is a shadow scheduler signal, not proof of a publishable band; may occur in either temporal order. Wait counts consecutive demanded ticks without ordinary service, not particle age; peer max is a conservative aggregate, not identity alignment across divergent trajectories.","Owner SDF calls count only tracked ordinary owner survey cache queries; Native SDF calls count samples during physical ticks; not identical units.","One physical pair, different streaming/ticks; no statistical speedup or full Human37 equivalence. Post-edit interval extends to 90 simulated seconds, not full R9-F."]
    return out
if __name__=="__main__":
    root=Path(sys.argv[1]);screen="--screen" in sys.argv
    out=evaluate(root,read(Path(sys.argv[2])),screen)
    (root/("baseline_screen.json" if screen else "gpu_summary.json")).write_text(json.dumps(out,indent=2),encoding="utf-8")
    print(json.dumps(out,indent=2))
    status=out["status"]
    sys.exit(0 if status in ("BASELINE_OPPORTUNITY_PASS","G2E5_NATIVE_FOCAL_PASS_WITH_LIMITATIONS") else 2 if status=="INSUFFICIENT_BASELINE_OPPORTUNITY" else 1)
