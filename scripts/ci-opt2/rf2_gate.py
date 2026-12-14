"""RF2 exact-source continuation. No generic anchor promotion or mutable-runner reuse."""
import hashlib,io,json,os,re,sys,zipfile
from pathlib import Path

BASE="65d46ba5a17711afdef4beb77dd478cb79e23d91"
AUTH="d5173b867d29099b40f06070111f99a1fc164211"
RF2_EXTENSION = 'b6b2597618bdaf6774714239f89bc9ddac68b329'
REPO="publiomcko-labs/sandbox_v2_mvp_godotVoxel"
WORKFLOW=".github/workflows/g21-ci-opt2-gate.yml"
SCRIPT="scripts/ci-opt2/rf2_gate.py"
MOTION="native/src/fluids/rpl1_motion.hpp"
HELPER="native/src/fluids/rf2_refinement.hpp"
FIXTURE="tests/v3/test_rf_fix2_refinement.cpp"
ALLOWED={WORKFLOW,SCRIPT,MOTION,HELPER,FIXTURE}
INFRA={WORKFLOW,SCRIPT}
STAGES=("focal","causal","structural","long")

def req(ok,message):
    if not ok:raise RuntimeError(message)
def cid(row):return row["group"]+":"+row["test"]
def sha(data):return hashlib.sha256(data).hexdigest()
def encoded(x):return (json.dumps(x,indent=2,sort_keys=True)+"\n").encode()
def save(directory,name,data):
    path=Path(directory);path.mkdir(exist_ok=True,parents=True)
    raw=encoded(data);(path/name).write_bytes(raw)
    (path/"SHA256SUMS").write_text(sha(raw)+"  "+name+"\n",encoding="ascii")

def partition(plan,original,verdict):
    # The caller first authenticates the immutable RF1 verdict and plan.
    old={cid(x):x for x in original["cases"]}
    prior={}
    for receipt in verdict["receipts"]:
        for c in receipt["cases"]:
            req(c["case"] not in prior and c["result"]=="PASS" and c["exit_code"]==0,"invalid prior case")
            prior[c["case"]]={"case":c,"artifact":receipt["artifact"],"digest":receipt["digest"],"job":receipt["job"]}
    req(len(old)==61 and len(prior)==57 and set(prior)<=set(old) and {cid(x) for x in plan["cases"]}==set(old) and len(plan["cases"])==61,"inventory mismatch")
    reused=[];unaffected=[]
    for x in plan["cases"]:
        k=cid(x);y=old[k]
        same=x["identity"]==y["identity"] and not x["uncertain"] and not y["uncertain"]
        eligible=x["disposition"]=="NOT_AFFECTED" or x["reasons"]==["causal prerequisite without authenticated receipt"]
        if eligible:
            req(same,"unproved unchanged inputs: "+k)
            if k in prior:
                x["disposition"]="AUTHENTICATED_PRIOR_EQUIVALENCE"
                x["prior_scope"]="EXACT_UNCHANGED_TEST_DEPENDENCIES_FLAGS_PROTOCOL"
                reused.append(prior[k])
            else:
                req(x["disposition"]==y["disposition"]=="NOT_AFFECTED","missing prerequisite proof: "+k)
                unaffected.append(k)
        else:req(x["disposition"]=="REQUIRED_EXECUTION","unknown disposition: "+k)
    plan["required"]=sum(x["disposition"]=="REQUIRED_EXECUTION" for x in plan["cases"])
    req(len(reused)==14 and len(unaffected)==2 and plan["required"]==45,"unexpected affected inventory; inspect rather than broaden execution")
    req(set(unaffected)=={"gcc:tests/v3/test_g20_vertical_search.cpp","msvc:tests/v3/test_g20_vertical_search.cpp"},"unexpected NOT_AFFECTED cases")
    return reused,unaffected

def verify_candidate():
    from plan import Snapshot
    from operational import ancestor,documentation,verify_rf1_extension
    head=os.environ["GITHUB_SHA"]
    req(os.environ["GITHUB_REPOSITORY"]==REPO and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","wrong branch/repository")
    req(RF2_EXTENSION is not None and ancestor(BASE,AUTH) and ancestor(AUTH,RF2_EXTENSION) and ancestor(RF2_EXTENSION,head),"RF2 ancestry")
    req(not verify_rf1_extension(BASE),"RF1 accepted base drift")
    a,b,e,c=map(Snapshot,(BASE,AUTH,RF2_EXTENSION,head))
    def delta(x,y):return {p for p in x.files.keys()|y.files.keys() if x.files.get(p)!=y.files.get(p) and not documentation(p)}
    req(not delta(a,b),"authorization base changed source")
    req(delta(b,e)==ALLOWED,"unexpected RF2 extension paths")
    req(delta(e,c)=={SCRIPT} and c.read(SCRIPT)==e.read(SCRIPT).replace("RF2_EXTENSION = None","RF2_EXTENSION = "+repr(RF2_EXTENSION),1),"RF2 exact activation drift")
    return head,c

def build_plan():
    from plan import make_plan,digest,INV
    from operational import route_compact,ACTIVATED_POLICY
    from rf1_native_only import validate,PINS
    from rest import gh
    head,snapshot=verify_candidate()
    cache={}
    def get(path):
        if path not in cache:cache[path]=gh(path)
        return cache[path]
    verdict=validate(get)
    i,d,_=PINS["plan"];raw=get(f"actions/artifacts/{i}/zip")
    req(sha(raw)==d,"prior plan digest")
    with zipfile.ZipFile(io.BytesIO(raw)) as z:original=json.loads(z.read("plan.json"))["original"]
    p=make_plan(BASE,head,approved_changes=INFRA)
    req(not p["unknown_changes"] and not p["checkpoint"],"unexpected plan scope")
    reused,unaffected=partition(p,original,verdict)
    p.update(anchor_source=BASE,anchor_policy=ACTIVATED_POLICY,qualified_base=BASE,authorization=AUTH,shadow=False,reused=reused,unaffected=unaffected,prior_verdict=PINS["verdict"][0])
    p=route_compact(p)
    req(sum(len(e["cases"]) for groups in p["routing"].values() for e in groups)==43 and len(p["blocked"])==2 and {x["group"] for x in p["blocked"]}=={"capacity-differential","integrated-differential"},"unexpected functional/temporal routing")
    planner=snapshot.files[SCRIPT][2]
    for groups in p["routing"].values():
        for e in groups:
            for row in e["cases"]:row["fingerprint"]=digest({"prior":row["fingerprint"],"head":head,"rf2_planner":planner})
    deps,uncertain=snapshot.closure(FIXTURE)
    req(not uncertain and MOTION in deps and HELPER in deps,"focal dependency closure")
    p["routing"]["focal"]=[]
    for compiler,name in (("ucrt64-gcc","gcc"),("msvc","msvc")):
        group="rf2-focal-"+name
        identity={"test":FIXTURE,"compiler":compiler,"flags":INV["flags"][compiler],"dependencies":deps,"head":head,"rf2_planner":planner,"protocol":"paired exact physics and raw SDF sequence; savings required"}
        p["routing"]["focal"].append({"id":group+"-local","compiler":compiler,"hosted":False,"runner":["sandbox-v3-cpu","cpu-only"],"cases":[{"group":group,"test":FIXTURE,"uncertain":False,"fingerprint":digest(identity),"baselines":[]}]})
    p["functional_required"]=57;p["focal_required"]=2;p["new_functional_executions"]=43
    p["native"]="PENDING_INCREMENTAL_R1_GPU_LOCAL_CONFIRMATION"
    return p

def plan_output(p):
    save("ci-opt2-plan","plan.json",p)
    with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:
        for k in STAGES:
            groups=p["routing"][k];f.write(k+"="+json.dumps(groups,separators=(",",":"))+"\n"+k+"_count="+str(len(groups))+"\n")
        f.write("required=47\nblocked=2\nshadow=false\nrecovery=false\n")
    print("RF2_PLAN prior=14 unaffected=2 affected=43 focal=2 temporal_blocked=2 native_pending",flush=True)

def focal_metrics(data):
    lines=data.decode("utf-8",errors="replace").splitlines()
    req("RF2_OBSERVATION_CONTRACT_PASS comparisons=70000" in lines,"observation contract absent")
    matches=[re.fullmatch(r"RF2_FOCAL_PASS quiet=(\d+) raw_sdf=(\d+) reference_hits=(\d+) candidate_hits=(\d+) saved=(\d+) ledger=exact physical=identical",x) for x in lines]
    matches=[x for x in matches if x]
    req(len(matches)==1 and not any(x.startswith("ERROR") for x in lines),"focal result absent/ambiguous/error")
    quiet,raw,reference,candidate,saved=map(int,matches[0].groups())
    req(quiet>=120 and raw>0 and saved>0 and reference==candidate+saved,"focal opportunity/counter failure")
    return dict(quiet=quiet,raw_sdf=raw,reference_hits=reference,candidate_hits=candidate,saved=saved)

def collect(p,stages):
    from coverage import authenticate_current
    from rf1_recovery import authenticate_toolchain
    from rest import gh
    def api(path):return json.loads(gh(path))
    rid=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    run=api(f"actions/runs/{rid}")
    req(run["head_sha"]==p["head"]==os.environ["GITHUB_SHA"] and run["run_attempt"]==attempt and run["path"]==WORKFLOW and run["repository"]["full_name"]==REPO,"current run identity")
    jobs=api(f"actions/runs/{rid}/attempts/{attempt}/jobs?per_page=100")["jobs"]
    arts=api(f"actions/runs/{rid}/artifacts?per_page=100")["artifacts"]
    receipts=[];missing=[]
    for stage in stages:
        for e in p["routing"][stage]:
            js=[j for j in jobs if j["name"]=="CI-OPT-2 "+e["id"]]
            aa=[a for a in arts if a["name"]==f"ci-opt2-{e['id']}-{attempt}" and not a["expired"]]
            if len(js)!=1 or len(aa)!=1 or js[0]["conclusion"]!="success":missing.append(e["id"]);continue
            j,a=js[0],aa[0];raw=gh(f"actions/artifacts/{a['id']}/zip")
            q=authenticate_current(raw,a,j,run,e,WORKFLOW)
            if e["compiler"]=="ucrt64-gcc":
                tool=[a for a in arts if a["name"]==f"ci-opt2-toolchain-{e['id']}-{attempt}" and not a["expired"]]
                req(len(tool)==1,"toolchain receipt missing/ambiguous")
                q["toolchain"]=authenticate_toolchain(tool[0],j,run,e)
            q["stage"]=stage
            if stage=="focal":
                c=q["cases"][0]
                with zipfile.ZipFile(io.BytesIO(raw)) as z:q["metrics"]=focal_metrics(z.read("logs/"+sha(c["case"].encode())+".txt"))
            receipts.append(q)
    return receipts,missing

def consume(p,mode):
    stages=("focal",) if mode=="focal" else STAGES
    receipts,missing=collect(p,stages)
    rows=[c["case"] for q in receipts for c in q["cases"]]
    expected={cid(x) for k in stages for e in p["routing"][k] for x in e["cases"]}
    req(len(rows)==len(set(rows)) and set(rows)<=expected,"unexpected/duplicate new execution")
    complete=set(rows)==expected and not missing
    verdict={"head":p["head"],"run":int(os.environ["GITHUB_RUN_ID"]),"attempt":int(os.environ["GITHUB_RUN_ATTEMPT"]),"qualified_base":BASE,"prior_verdict":p["prior_verdict"],"new_receipts":receipts,"missing":missing,"result":"BLOCKED"}
    if mode=="focal":
        if complete:verdict["result"]="RF2_FOCAL_CAUSAL_PASS"
        save("ci-opt2-focal-verdict","receipt.json",verdict)
    else:
        reused={q["case"]["case"] for q in p["reused"]}
        functional={c["case"] for q in receipts if q["stage"]!="focal" for c in q["cases"]}
        req(not (reused&functional),"duplicate prior/new qualification")
        verdict.update(covered_functional=len(reused|functional),functional_required=57,focal_covered=sum(len(q["cases"]) for q in receipts if q["stage"]=="focal"),reused=p["reused"],unaffected=p["unaffected"],blocked=p["blocked"],native=p["native"])
        if complete:
            req(verdict["covered_functional"]==57 and verdict["focal_covered"]==2,"functional or focal coverage")
            verdict["result"]="RF2_CORE_FUNCTIONAL_COMPLETE_NATIVE_TEMPORAL_PENDING"
        save("ci-opt2-verdict","receipt.json",verdict)
    print(verdict["result"],"new",len(rows),"missing",missing,flush=True)
    req(complete,"RF2 material coverage incomplete")

def main():
    mode=sys.argv[1];req(mode in ("plan","focal","consume"),"invalid RF2 mode")
    p=build_plan()
    if mode=="plan":plan_output(p)
    else:consume(p,mode)
if __name__=="__main__":main()
