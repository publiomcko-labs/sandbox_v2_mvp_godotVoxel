"""RF22B functional closure: pinned CI-OPT-2 evidence, no Native/temporal."""
import os,json,sys,hashlib,copy,re
from plan import Snapshot,digest,workflow_contract,INV,source as test_source
from operational import ancestor,documentation,route_compact,ACTIVATED_POLICY
from rf22a_closure_core import req,sha,cid,archive,manifest,api,get,run_job,verify_case_log,exact_dep,current_art,history_toolchain
from rf2_gate import save
from reuse import unique_json
from source_auth import authenticate_source,blob_bytes
import rf1_recovery as rf1
from coverage import authenticate_current
AUTH="8c6b0aa02c79a38988dd1a5a347fb9d4cb424ae6"
CANDIDATE="0052631a5733fff591c834237df249f750acc4e9"
PLAN_PRODUCER="94743d1b8d2071b62778cdd91dc5ff082f88b95a"
REPO="publiomcko-labs/sandbox_v2_mvp_godotVoxel"
WORKFLOW=".github/workflows/g21-rf22b-closure-core.yml"
SCRIPT="scripts/ci-opt2/rf22b_closure_core.py"
EXTRA="scripts/ci-opt2/rf22b_closure_extra.py"
EXEC="scripts/ci-opt2/execute.py"
REQUEST="docs/diagnostics/evidence/RF22B_CLOSURE_CORE_REQUEST.json"
NEW={WORKFLOW,SCRIPT,EXTRA,EXEC}
AFTER_PLAN={".github/workflows/g21-rf22b-budget-remaining.yml",".github/workflows/g21-rf22b-frontier.yml","scripts/ci-opt2/rf22b_budget_remaining.py","scripts/ci-opt2/rf22b_budget_remaining_focal.cpp","scripts/ci-opt2/rf22b_frontier_diagnostic.cpp","scripts/ci-opt2/rf22b_frontier_diagnostic.py","scripts/ci-opt2/rf22b_frontier_replay.py"}
EXTRA_PATHS=["tests/v3/test_rf_fix2_refinement.cpp","tests/v3/test_g21_r7_retention_relay_focal.cpp","scripts/ci-opt2/rf22a_focal.cpp","scripts/ci-opt2/rf22a_closure_focal.cpp"]
TEMPORAL={"capacity-differential","integrated-differential"}
PLAN_PIN=(16925103033,"1a03dd3128ddd204916cc43a5868e10d1c93812d18706ab2389f896e02d0ecb7")
PLAN_A=(16886248268,"9b16b9272d53969e018fec3705302e705c7ec19e13ce71401f96501e05b96488")
VERDICT_A=(16893875018,"f7dffcbff538bc8e5e0d51a12e34c4626c93ea42fdf313c418080ac392418876")
A_RUN=49557756539
ORIGINAL_PINS={16778325989:"644e6cb775d89486ad16c04a01e1fc69a6dde4a238b5130092c798e187b8e4c0",16775558431:"4e06e427bfc024c6106624d988819cd620dddc6230cd7075bf87e213abab4c5d",16788299249:"93099de69315a4959a9529220d5b08a3a80039477046ec11c395102236500f4a"}
def source(head):
    req(os.environ["GITHUB_REPOSITORY"]==REPO and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels" and ancestor(AUTH,head),"source authorization")
    req(json.load(open(REQUEST,encoding="utf-8"))=={"authorization":AUTH,"runtime":CANDIDATE,"plan":PLAN_PIN[0],"mode":"functional-only"},"request")
    old,new,prod,run=map(Snapshot,(AUTH,head,PLAN_PRODUCER,CANDIDATE))
    delta=lambda a,b:{p for p in a.files.keys()|b.files.keys() if a.files.get(p)!=b.files.get(p) and not documentation(p)}
    req(delta(old,new)==NEW,"unexpected authorization delta "+str(sorted(delta(old,new))))
    req(delta(prod,old)==AFTER_PLAN,"unexpected post-plan delta "+str(sorted(delta(prod,old))))
    req(all(run.files.get(p)==new.files.get(p) for p in run.files.keys()|new.files.keys() if p.startswith(("native/","tests/","godot/")) or p=="third_party.lock"),"runtime drift")
    line="'.github/workflows/g21-rf22a-closure-core.yml'):"
    req(old.read(EXEC).count(line)==1 and new.read(EXEC)==old.read(EXEC).replace(line,"'.github/workflows/g21-rf22a-closure-core.yml',"+repr(WORKFLOW)+"):",1),"executor protocol drift")
    return new,prod
def check_rows(p,s,prod):
    inventory={(g["id"],test_source(t)):g for g in INV["groups"] for t in g["tests"]}
    req(len(p["cases"])==len(inventory)==61 and {(x["group"],x["test"]) for x in p["cases"]}==set(inventory),"inventory mismatch")
    for row in p["cases"]:
        g=inventory[row["group"],row["test"]];ident=row["identity"]
        deps,unknown=s.closure(row["test"]);olddeps,oldunknown=prod.closure(row["test"])
        req(deps==olddeps==ident["dependencies"] and unknown==oldunknown,"dependency drift "+cid(row))
        req(workflow_contract(s,".github/workflows/"+g["workflow"])==ident["workflow"] and ident["flags"]==INV["flags"][g["compiler"]] and ident["compiler"]==g["compiler"] and ident["baselines"]==g.get("baselines",[]) and ident["protocol"]==g.get("protocol","compile and run; exit zero") and digest(ident)==row["input_fingerprint"],"case protocol "+cid(row))
    req(p["known_failure"]==INV["known_failure"],"known failure drift")
def reuse_history(rows):
    _,_,az=archive(*PLAN_A,A_RUN);manifest(az);ap=unique_json(az.read("plan.json"))
    _,_,vz=archive(*VERDICT_A,A_RUN);manifest(vz);av=unique_json(vz.read("receipt.json"))
    req(av["result"]=="RF22A_FUNCTIONAL_COMPLETE_NATIVE_TEMPORAL_PENDING" and av["covered_functional"]==59 and av["plan_artifact"]==PLAN_A[0] and av["plan_digest"]=="sha256:"+PLAN_A[1] and av["reused"]==ap["reused"],"A verdict")
    old={cid(x):x for x in ap["cases"]}; prior={x["case"]:x for x in av["reused"]}
    b=unique_json(open("docs/diagnostics/evidence/RF22B_FUNCTIONAL_CLOSURE_RECEIPT.json","rb").read())
    br={cid(x):x for x in b["cases"] if x["status"]=="REAUTHENTICATED_HISTORICAL_PASS_UNCHANGED"}
    req(len(br)==8 and len(rows)==8,"historical count")
    accepted=[];fallback=[]
    for row in rows:
        k=cid(row);a=prior[k];bb=br[k]
        req(row["identity"]==old[k]["identity"]==a["identity"] and not row["uncertain"],"historical input drift "+k)
        try:
            req(a["result"]=="PASS" and exact_dep(row,a["producer"]) and a["run"]==bb["original_run"] and a["job"]==bb["original_job"] and a.get("artifact")==bb["original_artifact"] and a["log_sha256"]==bb["original_log_sha256"],"prior binding "+k)
            run=api(f"actions/runs/{a['run']}");job=api(f"actions/jobs/{a['job']}")
            req(run["head_sha"]==job["head_sha"]==a["producer"] and job["run_id"]==a["run"] and job["status"]=="completed" and job["run_attempt"]==run["run_attempt"]==1,"original job")
            if a.get("artifact"):
                i=a["artifact"];req(a["digest"]=="sha256:"+ORIGINAL_PINS[i],"original pin")
                _,_,z=archive(i,ORIGINAL_PINS[i],a["run"])
                m=unique_json(z.read("receipt.json"))
                req(m["job_id"]==a["job"] and m["run_id"]==a["run"] and m["producer_sha"]==a["producer"],"original receipt")
                cases=[c for c in m["cases"] if c["case"]==k];req(len(cases)==1 and cases[0]["log_sha256"]==a["log_sha256"],"original log")
                verify_case_log(z,cases[0],row,row["identity"]["compiler"])
                if row["identity"]["compiler"]=="ucrt64-gcc":
                    t=a["toolchain"];ta=api(f"actions/artifacts/{t['artifact']}");req(t["artifact"]==16776924083 and t["digest"]=="sha256:33f4d03dd5eecf34b7028d5f34d672ca374867153d2482345ae4f6d441b93bd7" and ta["digest"]==t["digest"],"historical GCC pin")
                    rf1.gh=get;req(rf1.authenticate_toolchain(ta,job,run,{})==t,"historical GCC identity")
                else:req(history_toolchain(a["job"],"msvc")==a["toolchain"],"historical MSVC identity")
            else:
                raw=get(f"actions/jobs/{a['job']}/logs")
                req(job["conclusion"]=="success" and sha(raw)==a["log_sha256"] and raw.decode(errors="replace").count(a["marker"])==1 and history_toolchain(a["job"],row["identity"]["compiler"])==a["toolchain"],"legacy marker")
            accepted.append(a)
        except (RuntimeError,ValueError,KeyError,OSError) as e:fallback.append({"case":k,"reason":str(e)[:500]})
    return accepted,fallback
def build():
    head=os.environ["GITHUB_SHA"];s,prod=source(head)
    _,_,z=archive(*PLAN_PIN,49636458825);manifest(z)
    req(sha(z.read("affected-plan.json"))=="a04585f996e1f470e487298868546e9e9fc53f8013d75585a7941ec5752ac600" and sha(z.read("incremental-plan.json"))=="5ff239556fe81eff04710242972be5a372be0cdedb66066dbe08a28955742ff1","plan hashes")
    p=unique_json(z.read("affected-plan.json"));inc=unique_json(z.read("incremental-plan.json"))
    req(p["head"]==inc["head"]==PLAN_PRODUCER and not p["unknown_changes"] and not p["checkpoint"] and p["functional_required"]==51 and inc["functional_required"]==45,"plan scope")
    check_rows(p,s,prod);check_rows(inc,s,prod)
    unaffected=[x for x in p["cases"] if x["disposition"]=="NOT_AFFECTED" and x["group"] not in TEMPORAL]
    required=[x for x in p["cases"] if x["disposition"]=="REQUIRED_EXECUTION" and x["group"] not in TEMPORAL]
    req(len(required)==51 and len(unaffected)==8 and len(p["temporal_blocked"])==2,"functional partition")
    reused,fallback=reuse_history(unaffected);done={x["case"] for x in reused}
    for row in p["cases"]:row["disposition"]="AUTHENTICATED_PRIOR_EQUIVALENCE" if cid(row) in done else "REQUIRED_EXECUTION"
    req({x["path"] for x in p["extra_focals"]}==set(EXTRA_PATHS),"extra scope")
    extra=[]
    for path in EXTRA_PATHS:
        deps,unknown=s.closure(path);d0,u0=prod.closure(path)
        req(deps==d0 and unknown==u0,"extra dependency drift")
        for compiler in ("gcc","msvc"):
            extra.append({"path":path,"compiler":compiler,"dependencies":deps,"uncertain":unknown,"fingerprint":digest({"path":path,"compiler":compiler,"dependencies":deps,"head":head,"policy":s.files[EXTRA][2]})})
    p.update(head=head,source_plan=PLAN_PIN[0],source_plan_producer=PLAN_PRODUCER,authorization=AUTH,runtime=CANDIDATE,anchor_policy=ACTIVATED_POLICY,qualified_base=p["base"],reused=reused,reuse_fallback=fallback,authorized_affected=51,required_functional=59,required=61-len(reused),temporal="BLOCKED",native="BLOCKED",shadow=False,extra=extra)
    p=route_compact(p)
    policy={x:s.files[x][2] for x in NEW}
    for stage,gg in p["routing"].items():
        split=[]
        for e in gg:
            for row in e["cases"]:row["fingerprint"]=digest({"compact":row["fingerprint"],"head":head,"closure_policy":policy})
            n=4 if e["id"] in ("gcc-local","msvc-local","causal-gcc-local","causal-msvc-local") else len(e["cases"])
            for i in range(0,len(e["cases"]),n):split.append(dict(e,id=e["id"]+(("-"+str(i//n+1)) if len(e["cases"])>n else ""),cases=e["cases"][i:i+n]))
        p["routing"][stage]=split
    expected={cid(x) for gg in p["routing"].values() for e in gg for x in e["cases"]}
    req(len(expected)==51+len(fallback) and len(p["blocked"])==2 and not expected&done,"routing coverage")
    return p
def output():
    p=build();save("ci-opt2-plan","plan.json",p)
    with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:
        for stage,gg in p["routing"].items():f.write(stage+"="+json.dumps(gg,separators=(",",":"))+"\n"+stage+"_count="+str(len(gg))+"\n")
        f.write("reused="+str(len(p["reused"]))+"\nfunctional="+str(59-len(p["reused"]))+"\n")
    print("RF22B_FUNCTIONAL_PLAN",len(p["reused"]),59-len(p["reused"]),"fallback",p["reuse_fallback"],flush=True)
def consume():
    head=os.environ["GITHUB_SHA"];source(head)
    rid=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    run=api(f"actions/runs/{rid}");req(run["head_sha"]==head and run["run_attempt"]==attempt and run["path"]==WORKFLOW,"consumer run")
    jobs=api(f"actions/runs/{rid}/attempts/{attempt}/jobs?per_page=100")["jobs"]
    arts=api(f"actions/runs/{rid}/artifacts?per_page=100")["artifacts"]
    pa,_,pz=current_art(arts,run,f"ci-opt2-plan-{attempt}");manifest(pz);p=unique_json(pz.read("plan.json"))
    req(p["head"]==head and p["authorization"]==AUTH and p["required_functional"]==59 and p["runtime"]==CANDIDATE,"plan identity")
    individual={cid(x):{"case":cid(x),"input_fingerprint":x["input_fingerprint"],"status":"NOT_EXECUTED"} for x in p["cases"] if x["group"] not in TEMPORAL}
    for x in p["reused"]:individual[x["case"]].update(status="AUTHENTICATED_HISTORICAL_PASS",evidence=x)
    receipts=[];missing=[];rf1.gh=get
    for gg in p["routing"].values():
        for e in gg:
            js=[j for j in jobs if j["name"]=="CI-OPT-2 "+e["id"]]
            try:
                req(len(js)==1 and js[0]["conclusion"]=="success","job not successful")
                j=js[0];a,raw,z=current_art(arts,run,f"ci-opt2-{e['id']}-{attempt}")
                q=authenticate_current(raw,a,j,run,e,WORKFLOW)
                if e["compiler"]=="ucrt64-gcc":
                    ta,_,_=current_art(arts,run,f"ci-opt2-toolchain-{e['id']}-{attempt}");q["toolchain"]=rf1.authenticate_toolchain(ta,j,run,e)
                else:
                    ta,_,tz=current_art(arts,run,f"ci-opt2-msvc-toolchain-{e['id']}-{attempt}");t=unique_json(tz.read("receipt.json"))
                    req(t["head"]==head and t["run"]==str(rid) and t["attempt"]==str(attempt) and t["runner"]==j["runner_name"] and t["job_name"]==j["name"] and t["result"]=="PASS" and set(t["files"])=={"cl.exe","link.exe","c1xx.dll","c2.dll"},"MSVC toolchain")
                    q["toolchain"]={"artifact":ta["id"],"digest":ta["digest"],**t}
                ma,_,mz=current_art(arts,run,f"ci-opt2-monitor-{e['id']}-{attempt}");manifest(mz);m=unique_json(mz.read("result.json"))
                req(m["head"]==head and m["run"]==str(rid) and m["attempt"]==str(attempt) and m["runner"]==j["runner_name"] and m["job_name"]==j["name"] and m["exit_code"]==0 and not m["errors"] and m["samples"]>=2,"monitor")
                q["monitor"]={"artifact":ma["id"],"digest":ma["digest"],"summary":m}
                for c in q["cases"]:individual[c["case"]].update(status="PASS",job=j["id"],artifact=a["id"],log_sha256=c["log_sha256"],execution_fingerprint=c["input_fingerprint"])
                receipts.append(q)
            except (RuntimeError,KeyError,ValueError,OSError) as exc:
                detail={"entry":e["id"],"job":js[0]["id"] if len(js)==1 else None,"conclusion":js[0]["conclusion"] if len(js)==1 else "MISSING","error":str(exc)[:500]}
                missing.append(detail)
                # Preserve raw partial/failing outcomes without qualifying them.
                try:
                    j=js[0];a,_,z=current_art(arts,run,f"ci-opt2-{e['id']}-{attempt}");m=unique_json(z.read("receipt.json"))
                    req(m["job_id"]==j["id"] and m["run_id"]==rid and m["producer_sha"]==head,"partial binding")
                    expected={cid(c):c["fingerprint"] for c in e["cases"]}
                    for c in m["cases"]:
                        req(expected[c["case"]]==c["input_fingerprint"] and sha(z.read("logs/"+sha(c["case"].encode())+".txt"))==c["log_sha256"],"partial log")
                        individual[c["case"]].update(status="FAIL" if c["result"]=="FAIL" else "EXECUTED_PASS_UNQUALIFIED_GROUP",job=j["id"],artifact=a["id"],log_sha256=c["log_sha256"])
                except (RuntimeError,KeyError,ValueError,OSError,IndexError):pass
    extras=[]
    for compiler in ("gcc","msvc"):
        expected=[x for x in p["extra"] if x["compiler"]==compiler]
        try:
            j=[j for j in jobs if j["name"]=="RF22B additional "+compiler];req(len(j)==1,"extra job")
            a,_,z=current_art(arts,run,f"rf22b-extra-{compiler}-{attempt}");manifest(z);q=unique_json(z.read("result.json"))
            req(q["head"]==head and q["run"]==str(rid) and q["attempt"]==str(attempt) and q["runner"]==j[0]["runner_name"] and q["compiler"]==compiler,"extra binding")
            for row in expected:
                hits=[c for c in q["cases"] if c["path"]==row["path"]];req(len(hits)==1,"extra individual")
                c=hits[0];req(c["source_sha256"]==sha(z.read("sources/"+row["path"])),"extra source hash")
                c["source_identity"]=authenticate_source(z.read("sources/"+row["path"]),blob_bytes(head,row["path"]),c["source_sha256"],row["dependencies"][row["path"]])
                for label,d in c["logs"].items():req(sha(z.read(label+".log"))==d,"extra log hash")
                extras.append({**row,**c,"artifact":a["id"],"job":j[0]["id"]})
            if j[0]["conclusion"]!="success" or q["status"]!="PASS":missing.append({"extra":compiler,"error":"additional focal failed"})
        except (RuntimeError,KeyError,ValueError,OSError) as exc:
            missing.append({"extra":compiler,"error":str(exc)[:500]})
            for row in expected:
                if not any(x["path"]==row["path"] and x["compiler"]==compiler for x in extras):extras.append({**row,"status":"NOT_QUALIFIED"})
    covered=sum(x["status"] in ("PASS","AUTHENTICATED_HISTORICAL_PASS") for x in individual.values())
    complete=covered==59 and len(extras)==8 and all(x["status"]=="PASS" for x in extras) and not missing
    v={"head":head,"runtime":CANDIDATE,"authorization":AUTH,"run":rid,"attempt":attempt,"plan_artifact":pa["id"],"plan_digest":pa["digest"],"result":"RF22B_FUNCTIONAL_COMPLETE_NATIVE_TEMPORAL_PENDING" if complete else "RF22B_FUNCTIONAL_BLOCKED","functional_required":59,"covered_functional":covered,"individual":list(individual.values()),"additional_focals":extras,"reused":p["reused"],"new_receipts":receipts,"missing":missing,"blocked":p["blocked"],"integrated_C_D":"TRANSFERRED_NOT_PASSED","native":"NOT_AUTHORIZED","benchmarks":"NOT_AUTHORIZED","C_D_E":"NOT_AUTHORIZED"}
    save("ci-opt2-verdict","receipt.json",v);print(v["result"],covered,"/59",flush=True);req(complete,"functional closure incomplete")
if __name__=="__main__":
    req(sys.argv[1] in ("plan","consume"),"mode")
    (output if sys.argv[1]=="plan" else consume)()
