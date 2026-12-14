"""Production planner: trust only reviewed anchors, never arbitrary base/head inputs."""
import argparse,hashlib,json,os,subprocess
from pathlib import Path
from plan import Snapshot,make_plan,INV,digest,workflow_contract
from routing import route
from rest import gh
SOURCE="068bb5d55dd29fe7489de0c6dfa09ffe4ada1714"
REVIEW="914fe89da9229986440314e957c0651c4dd60cbd"
ROOT=Path(__file__).resolve().parent
ACTIVATED_POLICY = 'be7830d6c678761233915d7bfa18f8e4b25928db'
RF1_EXTENSION = '39622a827bb9b40960e2e9f0b7369b3b38b673dc'
HISTORICAL={
  49262792503: {"workflow":".github/workflows/g21-relay-core.yml",
                "jobs":{"causal-gcc":151560779466,"causal-msvc":151560780055,"gcc":151574147830,"msvc":151574147881,"capacity-differential":151574147918,"integrated-differential":151574147866,"previous-support":151574147944}},
  49262792228: {"workflow":".github/workflows/g21-existing-owner-diagnostic.yml",
                "jobs":{"real-limit-gcc":151560779145,"real-limit-msvc":151560778626}}
}
POLICY_FILES=("inventory.json","plan.py","routing.py","execute.py","reuse.py","rest.py","bootstrap.ps1","contracts.py","operational.py","coverage.py")
ALLOWED_POLICY={f"scripts/ci-opt2/{p}" for p in POLICY_FILES}|{
"scripts/ci-opt2/recover_smoke.py","scripts/ci-opt2/historical.py","scripts/ci-opt2/smoke.py","scripts/ci-opt2/smoke_a.cpp","scripts/ci-opt2/smoke_b.cpp",
"scripts/ci-opt2/anchor.json","scripts/ci-opt2/benchmark_window.ps1","scripts/ci-opt2/decision.py","scripts/ci-opt2/failure_contract.py","scripts/ci-opt2/smoke_fail.cpp",
".github/workflows/g21-ci-opt2-failure-contract.yml",
".github/workflows/g21-ci-opt2-contract.yml",".github/workflows/g21-ci-opt2-execution.yml",
".github/workflows/g21-ci-opt2-smoke-recovery.yml",".github/workflows/g21-ci-opt2-smoke.yml",".github/workflows/g21-ci-opt2-gate.yml"}
LEGACY={".github/workflows/g21-relay-core.yml",".github/workflows/g21-existing-owner-diagnostic.yml"}
def req(c,m):
    if not c:raise RuntimeError(m)
def api(p):return json.loads(gh(p))
def ancestor(a,b):return subprocess.run([os.environ.get("CI_OPT2_GIT","git"),"merge-base","--is-ancestor",a,b],capture_output=True).returncode==0
RF1_SOURCE="ae87e7dcccd9db7ba50242e9d234e7f2f6affc6a"
RF1_EXTENSION_PATHS=set([".github/workflows/rpl0-core.yml",".github/workflows/rpl1-core.yml",".github/workflows/rpl3-r14-channel-motion.yml",".github/workflows/rpl3-g20-virtual-flow.yml",".github/workflows/g21-r9g-g2a-certified-sweep.yml","scripts/ci-opt2/execute.py","scripts/ci-opt2/operational.py","scripts/ci-opt2/rf1_recovery.py","scripts/ci-opt2/ucrt64.py","scripts/ci-opt2/rest.py","scripts/ci-opt2/rf1_r3_contracts.py","scripts/ci-opt2/rf1_r4_equivalence.py","scripts/ci-opt2/rf1_native_only.py",".github/workflows/g21-ci-opt2-gate.yml"])
RF1_LEGACY=set([".github/workflows/rpl0-core.yml",".github/workflows/rpl1-core.yml",".github/workflows/rpl3-r14-channel-motion.yml",".github/workflows/rpl3-g20-virtual-flow.yml",".github/workflows/g21-r9g-g2a-certified-sweep.yml"])
def documentation(p):
    return p.startswith("docs/") and p.endswith((".md",".json"))
def verify_rf1_extension(head):
    req(RF1_EXTENSION is not None and ancestor(RF1_SOURCE,RF1_EXTENSION) and ancestor(RF1_EXTENSION,head),"RF1 extension ancestry")
    original,ext,current=Snapshot(RF1_SOURCE),Snapshot(RF1_EXTENSION),Snapshot(head)
    delta={p for p in original.files.keys()|ext.files.keys() if original.files.get(p)!=ext.files.get(p)}
    from rf1_r4_equivalence import TRANSFORMS,verify_compatibility
    req({p for p in delta if not documentation(p)}==RF1_EXTENSION_PATHS|set(TRANSFORMS),"RF1 extension outside authorized infrastructure/compatibility")
    verify_compatibility(original,ext)
    import re
    for p in RF1_LEGACY:
        expected=re.sub(r"(?m)^  push:\n(?:    [^\n]*\n|      [^\n]*\n)*","",original.read(p),count=1)
        req(expected==ext.read(p) and "  workflow_dispatch:" in expected,"legacy checkpoint semantics changed")
    for p in RF1_EXTENSION_PATHS:
        if p=="scripts/ci-opt2/operational.py":
            expected=ext.read(p).replace("RF1_EXTENSION = None","RF1_EXTENSION = "+repr(RF1_EXTENSION),1)
            req(current.read(p)==expected,"RF1 extension activation mismatch")
        else:req(ext.files.get(p)==current.files.get(p),"RF1 extension modified: "+p)
    # Only these exact two compatibility transformations may carry prior evidence.
    # A later modification of either file is a new source change, not reuse.
    return {p for p in original.files.keys()|current.files.keys() if original.files.get(p)!=current.files.get(p) and p not in RF1_EXTENSION_PATHS and not documentation(p) and not (p in TRANSFORMS and ext.files.get(p)==current.files.get(p))}

def verify_history():
    for run,pin in HISTORICAL.items():
        r=api(f"actions/runs/{run}")
        req(r["head_sha"]==SOURCE and r["path"]==pin["workflow"] and r["status"]=="completed" and r["conclusion"]=="success" and r["run_attempt"]==1,"historical anchor invalid")
        jobs=api(f"actions/runs/{run}/attempts/1/jobs?per_page=100")["jobs"]
        req({j["name"]:j["id"] for j in jobs}==pin["jobs"],"historical job inventory mismatch")
        req(all(j["head_sha"]==SOURCE and j["run_attempt"]==1 and j["conclusion"]=="success" and j["status"]=="completed" for j in jobs),"historical job missing/FAIL")
def make_operational(head,anchor,checkpoint=False,verify=True):
    req(set(anchor)=={"source","review","policy"} and anchor["source"]==SOURCE and anchor["review"]==REVIEW,"unapproved source anchor")
    policy=anchor["policy"]
    req(ACTIVATED_POLICY is not None and policy==ACTIVATED_POLICY,"policy SHA not explicitly activated")
    req(ancestor(SOURCE,REVIEW) and ancestor(REVIEW,policy) and ancestor(policy,head),"nonancestor or invalid policy")
    if verify:verify_history()
    # Verify policy anchor did not change any old test's semantic inputs. Only
    # this exact reviewed policy tree can introduce CI scripts without rerunning tests.
    comparison=make_plan(SOURCE,policy,approved_changes=ALLOWED_POLICY)
    req(not comparison["unknown_changes"],"unreviewed anchor inputs")
    req(comparison["required"]==0,"historical anchor has unproved dependencies or changed gate semantics")
    a,b=Snapshot(policy),Snapshot(head)
    # Only the anchor record itself is allowed after the policy anchor. All
    # subsequent changes to CI implementation invalidate affected execution.
    verify_rf1_extension(head)
    plan=make_plan(policy,head,checkpoint,approved_changes={"scripts/ci-opt2/anchor.json","scripts/ci-opt2/operational.py"}|RF1_EXTENSION_PATHS)
    for path in ALLOWED_POLICY-{"scripts/ci-opt2/anchor.json"}-RF1_EXTENSION_PATHS:
        if a.files.get(path)==b.files.get(path):continue
        if path=="scripts/ci-opt2/operational.py" and a.read(path).replace("ACTIVATED_POLICY = None","ACTIVATED_POLICY = "+repr(policy),1)==b.read(path):continue
        raise RuntimeError("CI policy changed after reviewed anchor: "+path)
    # Source acceptance does not grant PASS for uncertain dependencies.
    plan["anchor_source"]=SOURCE;plan["anchor_policy"]=policy
    plan["historical_scope"]="previously evaluated legacy gates; NOT_AFFECTED is not a fresh PASS"
    return plan
def route_compact(plan):
    stages,blocked=route(plan,"sandbox-v3-cpu")
    policy={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in POLICY_FILES}
    policy["gate"]=hashlib.sha256((ROOT.parent.parent/".github/workflows/g21-ci-opt2-gate.yml").read_bytes()).hexdigest()
    seen=set()
    for v in stages.values():
        for entry in v:
            compact=[]
            for x in entry["cases"]:
                case=x["group"]+":"+x["test"]
                req(case not in seen,"duplicate planned identity");seen.add(case)
                compact.append({"group":x["group"],"test":x["test"],"uncertain":bool(x["uncertain"]),
                  "fingerprint":digest({"inputs":x["input_fingerprint"],"policy":policy}),"baselines":x["identity"]["baselines"]})
            entry["cases"]=compact
    req(len(seen)+len(blocked)==plan["required"],"incomplete routing")
    plan["routing"]=stages;plan["blocked"]=blocked
    plan["decision_key"]=digest({"anchor":plan["anchor_policy"],"checkpoint":plan["checkpoint"],"cases":[(x["group"],x["test"],x["input_fingerprint"],x["disposition"]) for x in plan["cases"]],"policy":policy})
    return plan
def main():
    p=argparse.ArgumentParser();p.add_argument("--out",required=True);p.add_argument("--checkpoint",action="store_true");p.add_argument("--shadow",action="store_true");a=p.parse_args()
    head=os.environ["GITHUB_SHA"]
    if a.shadow:
        # No qualification: prove inventory/anchor scope, no test release.
        verify_history()
        plan=make_plan(SOURCE,head,approved_changes=ALLOWED_POLICY)
        print("CI_OPT2_OPERATIONAL_SHADOW",plan["required"],"not evaluated")
        print("CI_OPT2_SHADOW_REASONS",json.dumps({r:sum(r in x["reasons"] for x in plan["cases"]) for r in sorted({r for x in plan["cases"] for r in x["reasons"]})}),flush=True)
        plan["routing"]={k:[] for k in ("causal","structural","long")};plan["blocked"]=[]
        plan["shadow"]=True
    else:
        anchor=json.loads((ROOT/"anchor.json").read_text())
        plan=route_compact(make_operational(head,anchor,a.checkpoint))
        plan["shadow"]=False
    Path(a.out).parent.mkdir(exist_ok=True,parents=True);Path(a.out).write_text(json.dumps(plan,indent=2))
    with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:
        for k,v in plan["routing"].items():
            f.write(k+"="+json.dumps(v,separators=(",",":"))+"\n"+k+"_count="+str(len(v))+"\n")
        f.write("blocked="+str(len(plan["blocked"]))+"\nrequired="+str(plan["required"])+"\n")
        f.write("shadow="+str(plan["shadow"]).lower()+"\n")
    print("CI_OPT2_OPER_PLAN",plan["required"],len(plan["blocked"]),plan["shadow"])
if __name__=="__main__":main()
