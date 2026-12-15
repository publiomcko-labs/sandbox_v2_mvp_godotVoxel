"""Recover only RF22B relay focal, exact historical evidence with EOL-aware source auth."""
import hashlib,json,os,re,sys,tempfile,subprocess,zipfile,shutil
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
from rf22a_closure_focal import msvc_identity
from rf22a_closure_core import archive,manifest,api,get,req,sha,cid,current_art
from plan import Snapshot,digest
from reuse import unique_json
from coverage import authenticate_current
from rf2_gate import save
ROOT=base.ROOT
AUTH="367dcfb2b485ce4d2a23e82e2d60655e9d6af9b1"
A="dbe441a34210302fc637f30cf15f7b57429bfbec"
B="0052631a5733fff591c834237df249f750acc4e9"
PRODUCER="c6b370ee6d5dee09fd072f14be006f2bbafbb07d"
RUN=49644246227
WF=".github/workflows/g21-rf22b-closure-core.yml"
NEW_WF=".github/workflows/g21-rf22b-relay-recovery.yml"
PATH="tests/v3/test_g21_r7_retention_relay_focal.cpp"
NEW="scripts/ci-opt2/rf22b_relay_recovery.cpp"
REQUEST="docs/diagnostics/evidence/RF22B_RELAY_RECOVERY_REQUEST.json"
PINS={"plan":(16927799186,"f6aa2449c61a958ff897c0b34c9075072e0ec4a3095546848ff74143a893c9fa"),"verdict":(16932202312,"093f98c99ce1a3465747ae86e37c357dcf1eb4c8af62187dfd8b2eefbee38117"),"gcc":(16928604565,"4e36634c528ca855e983ffa810e2437fc3fa886eea845a1f0c4819245f766115"),"msvc":(16928519803,"0fd34229a30f30520b9ac043c427f53db45c94ba38743ef82b9adebb3c54b8a4")}
from source_auth import blob_bytes,blob_id,canonical,authenticate_source,contracts
def source():
    head=os.environ["GITHUB_SHA"]
    req(base.git("rev-parse","HEAD")==head and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","checkout")
    req(json.loads((ROOT/REQUEST).read_bytes())=={"authorization":AUTH,"candidate":B,"baseline":A,"verdict":PINS["verdict"][0]},"request")
    req(base.git("merge-base","--is-ancestor",AUTH,head)=="" and base.git("diff","--name-only",B,head,"--","native","tests","godot","third_party.lock")=="","runtime/test drift")
    req(base.git("diff","--name-only",PRODUCER,head,"--","scripts/ci-opt2/rf22a_focal.cpp","scripts/ci-opt2/rf22a_closure_focal.cpp","scripts/ci-opt2/inventory.json")=="","approved extra drift")
    return head
def preflight_original():
    head=source();contracts()
    run=api(f"actions/runs/{RUN}")
    req(run["head_sha"]==PRODUCER and run["path"]==WF and run["status"]=="completed" and run["conclusion"]=="failure" and run["run_attempt"]==1,"original run")
    _,_,pz=archive(*PINS["plan"],RUN);pm=manifest(pz);p=unique_json(pz.read("plan.json"))
    _,_,vz=archive(*PINS["verdict"],RUN);vm=manifest(vz);v=unique_json(vz.read("receipt.json"))
    req(v["head"]==p["head"]==PRODUCER and v["runtime"]==p["runtime"]==B and v["covered_functional"]==59 and v["result"]=="RF22B_FUNCTIONAL_BLOCKED" and v["plan_artifact"]==PINS["plan"][0] and v["plan_digest"]=="sha256:"+PINS["plan"][1],"verdict binding")
    req(len(v["individual"])==59 and len({x["case"] for x in v["individual"]})==59 and sum(x["status"]=="PASS" for x in v["individual"])==51 and sum(x["status"]=="AUTHENTICATED_HISTORICAL_PASS" for x in v["individual"])==8 and len(v["new_receipts"])==15,"accepted functional coverage")
    # Accepted 59 remain immutable; reopen original execution artifacts
    # and validate logs/fingerprints, never rerun them.
    entries={e["id"]:e for gg in p["routing"].values() for e in gg}
    fresh={}
    for q in v["new_receipts"]:
        job=api(f"actions/jobs/{q['job']}");entry=entries[job["name"].removeprefix("CI-OPT-2 ")]
        a,raw,z=archive(q["artifact"],q["digest"].removeprefix("sha256:"),RUN)
        actual=authenticate_current(raw,a,job,run,entry,WF)
        req(actual["cases"]==q["cases"],"regression case drift")
        for c in q["cases"]:req(c["case"] not in fresh,"duplicate regression");fresh[c["case"]]=c
    req(len(fresh)==51 and all(x["log_sha256"]==fresh[x["case"]]["log_sha256"] and x["execution_fingerprint"]==fresh[x["case"]]["input_fingerprint"] for x in v["individual"] if x["status"]=="PASS"),"verdict case binding")
    prior={x["case"]:x for x in p["reused"]}
    req(len(prior)==8 and all(x["evidence"]==prior[x["case"]] for x in v["individual"] if x["status"]=="AUTHENTICATED_HISTORICAL_PASS"),"historical chain")
    snap=Snapshot(head);old=Snapshot(PRODUCER);reused=[];failed=[]
    jobs=api(f"actions/runs/{RUN}/jobs?per_page=100")["jobs"]
    for compiler in ("gcc","msvc"):
        a,_,z=archive(*PINS[compiler],RUN);m=manifest(z);q=unique_json(z.read("result.json"));commands=unique_json(z.read("commands.json"));by={x["label"]:x for x in commands}
        js=[j for j in jobs if j["name"]=="RF22B additional "+compiler];req(len(js)==1,"original focal job")
        job=js[0]
        req(job["conclusion"]=="failure" and job["head_sha"]==PRODUCER and job["run_attempt"]==1 and q["head"]==PRODUCER and q["runtime"]==B and q["run"]==str(RUN) and q["attempt"]=="1" and q["compiler"]==compiler and q["runner"]==job["runner_name"],"original focal producer")
        req(len(by)==len(commands) and len(q["cases"])==4 and len({c["path"] for c in q["cases"]})==4,"unique commands/cases")
        for row in (x for x in p["extra"] if x["compiler"]==compiler):
            c=next(c for c in q["cases"] if c["path"]==row["path"]);path=c["path"]
            deps,unknown=snap.closure(path);req(deps==row["dependencies"] and unknown==row["uncertain"] and deps==old.closure(path)[0],"focal dependency drift")
            raw=z.read("sources/"+path);original=blob_bytes(PRODUCER,path)
            identity=authenticate_source(raw,original,c["source_sha256"],deps[path])
            for label,d in c["logs"].items():
                cmd=by[label];req(sha(z.read(label+".log"))==d==cmd["log_sha256"] and cmd["monitor"]["samples"]>=4 and "TELEMETRY_INCOMPLETE" not in cmd["monitor"]["reasons"],"focal log/monitor")
            item={**row,**c,"source_identity":identity,"artifact":a["id"],"digest":a["digest"],"manifest":m,"job":job["id"],"run":RUN}
            if path==PATH:
                req(c["status"]=="FAIL" and by["focal-1-candidate-compile"]["exit_code"]==0 and by["focal-1-candidate-run"]["exit_code"]!=0 and b"g21_remap_queue_.size()==1" in z.read("focal-1-candidate-run.log"),"original material failure")
                failed.append(item)
            else:
                req(c["status"]=="PASS" and all(by[l]["exit_code"]==0 for l in c["logs"]),"material pass")
                for arm in c["arms"]:
                    label=next(l for l in c["logs"] if l.endswith(arm["label"]+"-run"))
                    req(sum(s.startswith(arm["marker"]) for s in z.read(label+".log").decode().splitlines())==1,"pass marker")
                req(len(c["arms"])==(2 if path.endswith("/rf22a_focal.cpp") else 1),"arm count")
                item["status"]="AUTHENTICATED_ORIGINAL_FOCAL_PASS";reused.append(item)
    req(len(reused)==6 and len(failed)==2,"focal partition")
    receipt={"head":head,"authorization":AUTH,"runtime":B,"baseline":A,"original_verdict":PINS["verdict"][0],"original_verdict_manifest":vm,"original_plan_manifest":pm,"functional":v["individual"],"historical":v["reused"],"original_new_receipts":v["new_receipts"],"reused_focals":reused,"original_failures":failed,"temporal":v["blocked"],"integrated_C_D":"TRANSFERRED_NOT_PASSED"}
    save("rf22b-relay-preflight","receipt.json",receipt)
    print("RF22B_RELAY_PREFLIGHT 59/59 + 6/8 reused, 2 original FAIL preserved",flush=True)
R1_RUN=49657844374
R1_HEAD="c31c9e88435d25825fe8fce69cbc5b6fbc41db86"
R1_PREFLIGHT=(16934168699,"6040c51630d04a933ea0ccf5e9d28022dd170973d983b492207f82b867a25142")
R1_FOCALS={"gcc":(16933779266,"8e69b0e3cd5b5a278bc82383b1362562c8c0c3fd28b1c652e8c186ddec0794a6"),"msvc":(16935575795,"40c7ddbc1d57951383a9ce0fcf66a8420f9e0c20aabcb3f9c340c52546d0c053")}
def preflight():
    head=source();contracts()
    run=api(f"actions/runs/{R1_RUN}")
    req(run["head_sha"]==R1_HEAD and run["path"]==NEW_WF and run["status"]=="completed" and run["conclusion"]=="failure","R1 run")
    jobs=api(f"actions/runs/{R1_RUN}/jobs?per_page=100")["jobs"]
    req(len([j for j in jobs if j["name"]=="preflight" and j["conclusion"]=="success"])==1,"R1 preflight")
    _,_,z=archive(*R1_PREFLIGHT,R1_RUN);m=manifest(z);p=unique_json(z.read("receipt.json"))
    req(m=="65f3fd3dad89261e9077156231a51a38f78aa25c5e36ea20c194ff307bd26006" and p["head"]==R1_HEAD and p["runtime"]==B and len(p["functional"])==59 and len(p["reused_focals"])==6 and len(p["original_failures"])==2,"R1 preflight binding")
    old=blob_bytes(R1_HEAD,NEW);new=blob_bytes(head,NEW)
    anchor=b"wet.centers_xz={{b.anchor.x,b.anchor.z}};g.slices.push_back(wet);"
    replacement=b"// Keep the wet column outside BOTH wide and narrow B footprints.\n            wet.centers_xz={{b.anchor.x-16*.375,b.anchor.z-16*.375}};g.slices.push_back(wet);"
    req(old.count(anchor)==1 and old.replace(anchor,replacement)==new,"R2 fixture delta beyond wet column")
    snap=Snapshot(head);prior=Snapshot(R1_HEAD)
    for row in p["reused_focals"]+p["original_failures"]:
        req(snap.closure(row["path"])==prior.closure(row["path"]),"approved closure drift")
    previous=[]
    for compiler,pin in R1_FOCALS.items():
        a,_,z=archive(*pin,R1_RUN);m=manifest(z);q=unique_json(z.read("result.json"));c=unique_json(z.read("commands.json"))
        j=[j for j in jobs if j["name"]=="RF22B relay recovery "+compiler];req(len(j)==1 and j[0]["conclusion"]=="failure" and j[0]["runner_name"]==q["runner"] and q["head"]==R1_HEAD and q["compiler"]==compiler,"R1 job")
        req(q["status"]=="FAIL" and len(q["arms"])==1 and q["arms"][0]["legacy"]=="EXPECTED_ASSERTION_FAILURE","R1 partial identity")
        auth=authenticate_source(z.read("focal.cpp"),old,q["source_sha256"],blob_id(old))
        for x in c:req(sha(z.read(x["label"]+".log"))==x["log_sha256"],"R1 log")
        legacy=z.read("A-legacy.log").decode();control=z.read("A-corrected.log").decode()
        req("g21_remap_queue_.size()==1" in legacy and "retention=109027 storage=120810 stored=120810 queue=0" in legacy,"R1 old failure")
        req("wide=1 visits=0 attempts=9 SDF=0" in control and "wide=0 visits=0 attempts=9 SDF=9" in control and "queue=1 ready=1" in control and "!g20_domains_overlap" in control,"R1 fixture overlap control")
        previous.append({"compiler":compiler,"artifact":a["id"],"digest":a["digest"],"manifest":m,"job":j[0]["id"],"legacy":"EXPECTED_ASSERTION_FAILURE","exclusive_prefix":"PASS","nonexclusive":"FAIL_WET_COLUMN_OVERLAP","source_identity":auth})
    p.update(head=head,previous_preflight={"artifact":R1_PREFLIGHT[0],"sha256":R1_PREFLIGHT[1]},previous_diagnostics=previous)
    save("rf22b-relay-preflight","receipt.json",p)
    print("RF22B_RELAY_R2_PREFLIGHT 59/59 + 6/8 reused; only wet column moved",flush=True)
def run_focal(compiler):
    head=source();out=ROOT/"rf22b-relay-recovery";out.mkdir(exist_ok=False)
    result={"head":head,"authorization":AUTH,"baseline":A,"runtime":B,"compiler":compiler,"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"status":"FAIL","arms":[]}
    try:
        req(compiler in ("gcc","msvc"),"compiler")
        mon0=mon.Monitor(out,base.process_snapshot)
        if compiler=="gcc":
            env,flags=base.toolchain(out,"diagnostic");rec=unique_json((out/"toolchain/receipt.json").read_bytes());tool=Path(rec["files"]["g++"]["path"]);req(base.sha(tool)==rec["files"]["g++"]["sha256"],"GCC identity")
        else:
            env=dict(os.environ);flags=["/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX"];rec=msvc_identity();base.write(out/"msvc-toolchain.json",rec);tool=Path(rec["files"]["cl.exe"]["path"])
        runner=base.Executor(out,env,mon0);src=ROOT/NEW;shutil.copyfile(src,out/"focal.cpp");result["source_sha256"]=base.sha(src)
        req(canonical(blob_bytes(A,PATH))==canonical(blob_bytes(B,PATH)),"legacy fixture drift")
        (out/"original.cpp").write_bytes(blob_bytes(B,PATH))
        with tempfile.TemporaryDirectory(prefix="rf22b-relay-") as d:
            work=Path(d)
            for label,rev in (("A",A),("B",B)):
                arm=work/label;arm.mkdir();arc=arm/"runtime.zip"
                base.git("archive","--format=zip","--output="+str(arc),rev,"native/src")
                with zipfile.ZipFile(arc) as z:
                    req(all(n.startswith("native/src/") or n in ("native/","native/src/") for n in z.namelist()),"archive scope");z.extractall(arm)
                inc=arm/"native/src";exe=arm/"relay.exe"
                cmd=[tool,*flags,"-I",inc,src,"-o",exe] if compiler=="gcc" else [tool,*flags,"/I",inc,src,"/Fe:"+str(exe),"/Fo:"+str(arm/"relay.obj")]
                runner.run(label+"-compile",cmd,"monitor-probe",1800)
                # Original assertion is deliberately executed, not suppressed.
                if label=="B":
                    try:runner.run(label+"-legacy",[exe,"legacy"],"monitor-probe",120)
                    except RuntimeError:
                        q=runner.rows[-1];log=(out/(label+"-legacy.log")).read_text(encoding="utf-8",errors="replace")
                        req(q["exit_code"]!=0 and "g21_remap_queue_.size()==1" in log and "full_reserved=1 overlap=0" in log and "retention=109027 storage=120810 stored=120810 queue=0" in log,"wrong legacy failure")
                    else:raise RuntimeError("legacy unexpectedly passes")
                result["arms"].append({"label":label,"revision":rev,"exe_sha256":base.sha(exe),"archive_sha256":base.sha(arc),"legacy":"EXPECTED_ASSERTION_FAILURE" if label=="B" else "AUTHENTICATED_R1_EXPECTED_ASSERTION_FAILURE"})
                log=runner.run(label+"-corrected",[exe],"monitor-probe",120)
                req(log.splitlines()[-1]=="G21_R7_SYNTHETIC_DISCRIMINANT_PASS (not Human37 replay)" and log.count("RF22B_RELAY_GATE ")==4,"corrected marker")
                result["arms"][-1]["corrected"]="PASS"
            result["status"]="PASS"
    finally:
        for p in sorted(out.glob("*.log")):
            if not p.name.endswith("-compile.log"):
                for l in p.read_text(encoding="utf-8",errors="replace").splitlines():
                    if l.startswith(("RF22B_RELAY_GATE","SYNTHETIC_NATIVE","G21_R7_SYNTHETIC")):print(p.name,l,flush=True)
        base.write(out/"result.json",result);base.seal(out)
    req(result["status"]=="PASS","focal failed")
def consume():
    head=source();rid=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"]);run=api(f"actions/runs/{rid}")
    req(run["head_sha"]==head and run["path"]==NEW_WF and run["run_attempt"]==attempt,"consumer binding")
    arts=api(f"actions/runs/{rid}/artifacts?per_page=100")["artifacts"];jobs=api(f"actions/runs/{rid}/jobs?per_page=100")["jobs"]
    pa,_,pz=current_art(arts,run,f"rf22b-relay-preflight-{attempt}");manifest(pz);p=unique_json(pz.read("receipt.json"))
    req(p["head"]==head and p["runtime"]==B and len(p["functional"])==59 and len(p["reused_focals"])==6,"preflight binding")
    rows=[];missing=[]
    for compiler in ("gcc","msvc"):
        original=next(x for x in p["original_failures"] if x["compiler"]==compiler)
        row={"path":PATH,"compiler":compiler,"original":original,"status":"NOT_QUALIFIED"}
        try:
            j=[j for j in jobs if j["name"]=="RF22B relay recovery "+compiler];req(len(j)==1,"job")
            a,_,z=current_art(arts,run,f"rf22b-relay-recovery-{compiler}-{attempt}");m=manifest(z);q=unique_json(z.read("result.json"));commands=unique_json(z.read("commands.json"))
            req(q["head"]==head and q["runtime"]==B and q["baseline"]==A and q["compiler"]==compiler and q["runner"]==j[0]["runner_name"] and q["run"]==str(rid) and q["attempt"]==str(attempt),"result binding")
            identity=authenticate_source(z.read("focal.cpp"),blob_bytes(head,NEW),q["source_sha256"],base.git("rev-parse",head+":"+NEW))
            for c in commands:req(sha(z.read(c["label"]+".log"))==c["log_sha256"] and c["monitor"]["samples"]>=4 and "TELEMETRY_INCOMPLETE" not in c["monitor"]["reasons"],"recovery log/monitor")
            row.update(artifact=a["id"],digest=a["digest"],manifest=m,job=j[0]["id"],evidence=q,source_identity=identity)
            req(j[0]["conclusion"]=="success" and q["status"]=="PASS" and len(q["arms"])==2 and q["arms"][0]["legacy"]=="AUTHENTICATED_R1_EXPECTED_ASSERTION_FAILURE" and q["arms"][1]["legacy"]=="EXPECTED_ASSERTION_FAILURE" and all(a["corrected"]=="PASS" for a in q["arms"]),"differential not passed")
            row["status"]="PASS_CORRECTED_FIXTURE"
        except (RuntimeError,KeyError,ValueError,OSError) as e:missing.append({"compiler":compiler,"error":str(e)})
        rows.append(row)
    complete=not missing and all(x["status"]=="PASS_CORRECTED_FIXTURE" for x in rows)
    v={**p,"run":rid,"attempt":attempt,"preflight_artifact":pa["id"],"additional_focals":p["reused_focals"]+rows,"missing":missing,"result":"RF22B_FOCAL_FIXTURE_RECOVERED_AWAITING_INDEPENDENT_EVALUATION" if complete else "RF22B_FOCAL_RECOVERY_BLOCKED","covered_functional":59,"native":"NOT_AUTHORIZED","benchmarks":"NOT_AUTHORIZED","C_D_E":"NOT_AUTHORIZED"}
    save("rf22b-relay-verdict","receipt.json",v);print(v["result"],flush=True);req(complete,"focal recovery blocked")
if __name__=="__main__":
    mode=sys.argv[1]
    if mode=="preflight":preflight()
    elif mode=="consume":consume()
    else:run_focal(mode)
