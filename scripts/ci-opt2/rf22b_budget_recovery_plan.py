"""RF22B recovery: read-only CI-OPT-2 plan, original and incremental."""
from plan import make_plan,Snapshot
import rf2_bench as base
A="ed0021f880406dc5dfb0bdb35f8089de0cc69c1c"
AUTH="6e3663090e254c15c2d0ee49b0f835b3b748a8e2"
APPROVED={".github/workflows/g21-ci-opt2-gate.yml",".github/workflows/rpl3-g20-timer.yml",".github/workflows/g21-rf22b-functional.yml",".github/workflows/g21-rf22b-implementation.yml",".github/workflows/g21-rf22b-msvc-recovery.yml","native/src/v3_world_session.cpp","scripts/ci-opt2/rf22b_functional_focal.cpp","scripts/ci-opt2/rf22b_functional_focal.py","scripts/ci-opt2/rf22b_implementation.py","scripts/ci-opt2/rf22b_implementation_focal.cpp","scripts/ci-opt2/rf22b_implementation_plan.py","scripts/ci-opt2/rf22b_msvc_recovery.py",".github/workflows/g21-rf22b-budget-recovery.yml","scripts/ci-opt2/rf22b_budget_recovery.py","scripts/ci-opt2/rf22b_budget_recovery_focal.cpp","scripts/ci-opt2/rf22b_budget_recovery_plan.py"}
EXTRA=["tests/v3/test_rf_fix2_refinement.cpp","tests/v3/test_g21_r7_retention_relay_focal.cpp","scripts/ci-opt2/rf22a_focal.cpp","scripts/ci-opt2/rf22a_closure_focal.cpp"]
def run(out,head,result):
    for anchor,name in [(A,"affected-plan"),(AUTH,"incremental-plan")]:
        p=make_plan(anchor,head,approved_changes=APPROVED)
        base.req(not p["unknown_changes"],"unclassified changes: "+str(p["unknown_changes"]))
        a,b=Snapshot(anchor),Snapshot(head)
        p["extra_focals"]=[]
        for path in EXTRA:
            da,ua=a.closure(path);db,ub=b.closure(path)
            changed=sorted(x for x in da.keys()|db.keys() if da.get(x)!=db.get(x))
            p["extra_focals"].append({"path":path,"changed_dependencies":changed,"uncertain":sorted(set(ua+ub)),"disposition":"REQUIRED_REVIEW_AFTER_AUTHORIZATION" if changed or ua or ub else "NOT_AFFECTED_NOT_PASS"})
        p["authorization"]="PLAN_ONLY_NO_EXECUTION"
        p["functional_required"]=sum(x["disposition"]=="REQUIRED_EXECUTION" and "differential" not in x["group"] for x in p["cases"])
        p["historical_unchanged"]=sum(x["disposition"]=="NOT_AFFECTED" and "differential" not in x["group"] for x in p["cases"])
        p["temporal_blocked"]=[x for x in p["cases"] if "differential" in x["group"]]
        base.write(out/(name+".json"),p)
        result[name]={"cases":len(p["cases"]),"required":p["required"],"functional_required":p["functional_required"],"historical_unchanged":p["historical_unchanged"],"sha256":base.sha(out/(name+".json"))}
    result["status"]="RF22B_RECOVERY_PLAN_PASS"
