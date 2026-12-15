"""RF22B read-only evidence reauthentication and affected-test planning."""
import hashlib,io,json,zipfile
import rf2_bench as base
from plan import make_plan,Snapshot
from rest import gh
ANCHOR="ed0021f880406dc5dfb0bdb35f8089de0cc69c1c"
PRIOR_RUN=49601161304
PRIOR_JOB=152744544790
PRIOR_ART=16910300108
PRIOR_SHA="49e40793a71d3ca7bbe02462ac18adef4a1ef9a2"
PRIOR_ZIP="0bb0ee51d148fc05e46ca8425f74e48aa1e50beaf52e512b416c234befc052ae"
PRIOR_MANIFEST="e58977145ee805ea61f5d77caec228b30a68cc357bd691fb34a9b9d82fa68744"
def sha(raw):return hashlib.sha256(raw).hexdigest()
def authenticate_prior():
    run=json.loads(gh(f"actions/runs/{PRIOR_RUN}"))
    base.req(run["id"]==PRIOR_RUN and run["head_sha"]==PRIOR_SHA and run["run_attempt"]==1 and run["status"]=="completed" and run["conclusion"]=="success" and run["path"]==".github/workflows/g21-rf22b-diagnostic.yml","prior run identity")
    jobs=json.loads(gh(f"actions/runs/{PRIOR_RUN}/attempts/1/jobs?per_page=100"))["jobs"]
    base.req(len(jobs)==1 and jobs[0]["id"]==PRIOR_JOB and jobs[0]["status"]=="completed" and jobs[0]["conclusion"]=="success","prior job identity")
    artifacts=json.loads(gh(f"actions/runs/{PRIOR_RUN}/artifacts?per_page=100"))["artifacts"]
    matches=[a for a in artifacts if a["id"]==PRIOR_ART]
    base.req(len(matches)==1 and not matches[0]["expired"] and matches[0]["name"]=="rf22b-causal-49601161304-1" and matches[0]["digest"]=="sha256:"+PRIOR_ZIP,"prior artifact identity")
    raw=gh(f"actions/artifacts/{PRIOR_ART}/zip")
    base.req(sha(raw)==PRIOR_ZIP,"prior ZIP SHA256")
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        names=z.namelist();base.req(z.testzip() is None and len(names)==len(set(names)),"prior ZIP CRC/layout")
        manifest=z.read("SHA256SUMS")
        base.req(sha(manifest)==PRIOR_MANIFEST,"prior manifest SHA256")
        entries=[x.split("  ",1) for x in manifest.decode().splitlines() if x]
        base.req(len(entries)==8 and len({n for _,n in entries})==8 and {n for _,n in entries}==set(names)-{"SHA256SUMS"},"prior manifest layout")
        for digest,name in entries:base.req(sha(z.read(name))==digest,"prior member "+name)
        result=json.loads(z.read("result.json"))
        base.req(result["head"]==PRIOR_SHA and result["status"]=="RF22B_CAUSAL_FOCALS_PASS" and result["regressions"]==result["native"]==result["benchmarks"]==0,"prior result")
    return {"run":PRIOR_RUN,"job":PRIOR_JOB,"artifact":PRIOR_ART,"sha256":PRIOR_ZIP,"manifest_sha256":PRIOR_MANIFEST,"members":8,"status":"REAUTHENTICATED_NOT_RERUN"}
def plan_only(out,head,result):
    result["prior"]=authenticate_prior()
    # These exact new harness files and Native-only TU are not Core inputs.
    # All actual header dependencies remain in the transitive comparison.
    approved={".github/workflows/g21-rf22b-implementation.yml","scripts/ci-opt2/rf22b_implementation.py","scripts/ci-opt2/rf22b_implementation_plan.py","scripts/ci-opt2/rf22b_implementation_focal.cpp","native/src/v3_world_session.cpp"}
    p=make_plan(ANCHOR,head,approved_changes=approved)
    base.req(not p["unknown_changes"],"unexpected unclassified Core input")
    a,b=Snapshot(ANCHOR),Snapshot(head)
    p["extra_focals"]=[]
    for path in ["tests/v3/test_rf_fix2_refinement.cpp","tests/v3/test_g21_r7_retention_relay_focal.cpp","scripts/ci-opt2/rf22a_focal.cpp","scripts/ci-opt2/rf22a_closure_focal.cpp"]:
        da,ua=a.closure(path);db,ub=b.closure(path)
        changed=sorted(x for x in da.keys()|db.keys() if da.get(x)!=db.get(x))
        p["extra_focals"].append({"path":path,"changed_dependencies":changed,"uncertain":sorted(set(ua+ub)),"disposition":"REVIEW_REQUIRED_AFTER_AUTHORIZATION" if changed or ua or ub else "NOT_AFFECTED_NOT_PASS"})
    p["authorization"]="PLAN_ONLY_NO_REGRESSIONS_NATIVE_BENCHMARKS"
    p["historical_prior"]=result["prior"]
    p["native_candidate_tu"]="native/src/v3_world_session.cpp"
    p["reuse_rule"]="NOT_AFFECTED is not a new PASS; require exact authenticated inputs before any later reuse. A Native/functional and RF2.1 remain historical baseline only."
    base.write(out/"affected-plan.json",p)
    result.update(status="RF22B_PLAN_ONLY_PASS",cases=len(p["cases"]),required=p["required"],plan_sha256=base.sha(out/"affected-plan.json"))
    print("RF22B_PLAN_ONLY",len(p["cases"]),p["required"],flush=True)
