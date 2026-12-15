"""RF22A exact-source functional closure; never release a temporal or Native job."""
import hashlib,io,json,os,re,sys,zipfile,copy
from pathlib import Path
from plan import Snapshot,make_plan,digest,workflow_contract
from operational import ancestor,documentation,route_compact,ACTIVATED_POLICY,SOURCE as LEGACY_SOURCE,verify_history
from rf1_native_only import validate as validate_rf1,QUALIFIED as RF1_QUALIFIED,PINS as RF1_PINS
import rf1_recovery as rf1
import rf2_native_only as rf2
import rf2_recovery as rec
from coverage import authenticate_current
from rest import gh
from reuse import unique_json
from rf2_gate import save
REPO="publiomcko-labs/sandbox_v2_mvp_godotVoxel"
AUTH="5dd4ee193ca9d97161dcc12245daaecfe5ae91c6"
BASE="c273ae83ea79c7099a393ac357cd28a9b6aae1c4"
WORKFLOW=".github/workflows/g21-rf22a-closure-core.yml"
FOCAL_WF=".github/workflows/g21-rf22a-closure-focal.yml"
SCRIPT="scripts/ci-opt2/rf22a_closure_core.py"
EXEC="scripts/ci-opt2/execute.py"
INFRA={".github/workflows/g21-rf22a.yml","native/src/v3_world_session.cpp","scripts/ci-opt2/rf22a_focal.cpp","scripts/ci-opt2/rf22a_focal.py",FOCAL_WF,"scripts/ci-opt2/rf22a_closure_focal.cpp","scripts/ci-opt2/rf22a_closure_focal.py",WORKFLOW,SCRIPT,"scripts/ci-opt2/rf22a_closure_job.py",EXEC}
NEW_INFRA=INFRA- {".github/workflows/g21-rf22a.yml","native/src/v3_world_session.cpp","scripts/ci-opt2/rf22a_focal.cpp","scripts/ci-opt2/rf22a_focal.py"}
FOCAL_PINS=[
 (49556181830,152583243439,16886636775,"e10868adc25d8e084c95c3ae8980c77be4b366616b1693f91d150a23aa89239c","5a3abfcbf7151872d6cbe82fc9e8aaff0b391dfc","gcc","failure"),
 (49556181830,152583242932,16885893365,"2e9214ec709689e0cb5eeece88a6ed8645b7aa0990d05301a92c9f821ae8a337","5a3abfcbf7151872d6cbe82fc9e8aaff0b391dfc","msvc","failure"),
 (49556707073,152585104496,16887242000,"45083d40a0bee0d1b9ceadbf3978ea37509762d9dc947f1c0467e001802fede3","8c8cf68a1fa36c4c49c7e6f4ff7191837a30060d","gcc","success"),
 (49556707073,152585105470,16888295645,"5c80f18be7513cf2da3c36552c0dbdccb5b5d963654d910d6c5b4f6cbdda722b","8c8cf68a1fa36c4c49c7e6f4ff7191837a30060d","msvc","success")]
R2=(16884564185,"64f9225670bcf7e15bb192a3751fec22118e8d737fd58d134490c33692a1dab9")
R2_PLAN="bf0ed86419e3591df523abdde28630e396a1aebd4f4c5e35ef544436372649f8"
CACHE={}
def req(ok,m):
    if not ok:raise RuntimeError(m)
def sha(x):return hashlib.sha256(x).hexdigest()
def cid(x):return x["group"]+":"+x["test"]
def get(p):
    if p not in CACHE:CACHE[p]=gh(p)
    return CACHE[p]
def api(p):return unique_json(get(p))
def run_job(rid,jid,head,workflow,status):
    run=api(f"actions/runs/{rid}")
    job=api(f"actions/jobs/{jid}")
    req(run["id"]==rid and run["head_sha"]==head and run["path"]==workflow and run["repository"]["full_name"]==REPO and run["run_attempt"]==1,"producer run")
    req(job["id"]==jid and job["head_sha"]==head and job["run_id"]==rid and job["run_attempt"]==1 and job["status"]=="completed" and job["conclusion"]==status,"producer job")
    return run,job
def archive(i,d,rid):
    a=api(f"actions/artifacts/{i}")
    req(a["id"]==i and a["workflow_run"]["id"]==rid and a["digest"]=="sha256:"+d and not a["expired"],"artifact identity "+str(i))
    raw=get(f"actions/artifacts/{i}/zip")
    req(sha(raw)==d,"ZIP SHA "+str(i))
    z=zipfile.ZipFile(io.BytesIO(raw));req(len(z.namelist())==len(set(z.namelist())) and z.testzip() is None,"ZIP CRC/members")
    return a,raw,z
def manifest(z):
    names=set(z.namelist());req("SHA256SUMS" in names,"manifest missing")
    entries={}
    for line in z.read("SHA256SUMS").decode("utf-8").splitlines():
        d,p=line.split("  ",1);req(p not in entries and re.fullmatch("[a-f0-9]{64}",d) is not None,"manifest ambiguity")
        entries[p]=d
    req(set(entries)==names-{"SHA256SUMS"} and all(sha(z.read(p))==d for p,d in entries.items()),"manifest mismatch")
    return sha(z.read("SHA256SUMS"))
def source(head):
    req(os.environ["GITHUB_REPOSITORY"]==REPO and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels" and ancestor(AUTH,head),"source authorization")
    old,new=Snapshot(AUTH),Snapshot(head)
    delta={p for p in old.files.keys()|new.files.keys() if old.files.get(p)!=new.files.get(p) and not documentation(p)}
    req(delta==NEW_INFRA,"unexpected non-document delta "+str(sorted(delta)))
    # Only explicit extra workflow admission; original CI-OPT2 execution
    # commands, protocol and timeouts remain bit-for-bit unchanged.
    old_line='".github/workflows/g21-ci-opt2-failure-contract.yml"):'
    new_line='".github/workflows/g21-ci-opt2-failure-contract.yml",'+repr(WORKFLOW)+'):'
    req(old.read(EXEC).count(old_line)==1 and new.read(EXEC)==old.read(EXEC).replace(old_line,new_line,1),"executor policy drift")
    return new
def exact_dep(row,head):
    s=Snapshot(head);deps,unknown=s.closure(row["test"])
    wf=".github/workflows/"+next(g["workflow"] for g in __import__("plan").INV["groups"] if g["id"]==row["group"])
    return not unknown and deps==row["identity"]["dependencies"] and workflow_contract(s,wf)==row["identity"]["workflow"]
def verify_focals(head):
    receipts=[]
    current=Snapshot(head);auth=Snapshot(AUTH)
    for rid,jid,i,d,producer,compiler,status in FOCAL_PINS:
        run,j=run_job(rid,jid,producer,FOCAL_WF,status)
        req(j["name"]=="RF22A closure "+compiler and run["status"]=="completed" and run["conclusion"]==status,"focal status")
        a,raw,z=archive(i,d,rid);man=manifest(z)
        q=unique_json(z.read("result.json"));commands=unique_json(z.read("commands.json"))
        req(q["head"]==producer and q["run"]==str(rid) and q["attempt"]=="1" and q["compiler"]==compiler and q["runner"]==j["runner_name"],"focal result identity")
        s=Snapshot(producer)
        req(all(s.files.get(p)==auth.files.get(p)==current.files.get(p) for p in set(auth.files)|set(current.files) if p.startswith(("native/","tests/","godot/")) or p=="third_party.lock"),"focal runtime drift")
        for name in ("rf22a_closure_focal.cpp",)+( ("rf22a_focal.cpp",) if rid==49556181830 and compiler=="msvc" else ()):
            req(z.read(name)==s.read("scripts/ci-opt2/"+name).encode(),"focal source bytes")
        by={x["label"]:x for x in commands};req(len(by)==len(commands),"duplicate command")
        for x in commands:
            req(x["log_sha256"]==sha(z.read(x["label"]+".log")) and x["monitor"]["samples"]>=4 and "TELEMETRY_INCOMPLETE" not in x["monitor"]["reasons"],"focal log/monitor")
        log=z.read("controls-run.log").decode().splitlines()
        req(by["controls-compile"]["exit_code"]==0,"controls compile")
        if status=="failure":
            req(q["status"]=="FAIL" and by["controls-run"]["exit_code"]!=0 and len([l for l in log if l.startswith("RF22A_CLOSURE incline ")])==2 and any("dense0.distance==0&&dense1.accepts>0" in l for l in log),"accepted prefix / expected fixture failure")
            req("accepted=1 collisions=0" in log[1] and "ledger=exact" in log[0] and "ledger=exact" in log[1],"inclination material")
            if compiler=="msvc":
                legacy=z.read("legacy-run.log").decode().splitlines()
                req(by["legacy-compile"]["exit_code"]==by["legacy-run"]["exit_code"]==0 and legacy[-1]=="RF22A_FOCAL_PASS" and len([l for l in legacy if l.startswith("RF22A ")])==26 and all("ledger=exact" in l for l in legacy[:-1]),"MSVC original 13 pairs")
        else:
            req(q["status"]=="RF22A_FUNCTIONAL_FOCALS_PASS" and q["remaining"] is True and by["controls-run"]["exit_code"]==0 and log[-1]=="RF22A_FUNCTIONAL_CONTROLS_PASS" and len(log)==9,"remaining controls")
            req(all("ledger=exact" in l for l in log[:-1]) and "collective=1" in log[3] and "accepted=2 collisions=1" in log[3] and "energy_limited=1" in log[5] and "distance=0" in log[7] and "proofs=0" in log[7],"remaining material")
        if compiler=="gcc":
            t=unique_json(z.read("toolchain/receipt.json"));req(t["result"]=="PASS" and t["gcc_version"]=="16.2.0" and sha(z.read("toolchain/package-integrity.txt"))==t["integrity_sha256"] and t["probe"]["result"]=="PASS","GCC focal toolchain")
        else:
            t=unique_json(z.read("msvc-toolchain.json"));req(set(t["files"])=={"cl.exe","link.exe","c1xx.dll","c2.dll"} and all(re.fullmatch("[a-f0-9]{64}",v["sha256"]) for v in t["files"].values()) and t["environment"]["VCToolsVersion"] and t["environment"]["WindowsSDKVersion"],"MSVC focal toolchain")
        receipts.append({"run":rid,"job":jid,"artifact":i,"sha256":d,"manifest":man,"compiler":compiler,"job_status":status,"scope":"LEGACY_AND_INCLINE_PREFIX" if status=="failure" else "REMAINING_CONTROLS","toolchain":t})
    # New GCC/MSVC controls must be identical including their numeric results.
    x=archive(FOCAL_PINS[2][2],FOCAL_PINS[2][3],FOCAL_PINS[2][0])[2].read("controls-run.log")
    y=archive(FOCAL_PINS[3][2],FOCAL_PINS[3][3],FOCAL_PINS[3][0])[2].read("controls-run.log")
    req(x.splitlines()==y.splitlines(),"new controls compiler divergence")
    return receipts
def history_toolchain(jid,compiler):
    raw=get(f"actions/jobs/{jid}/logs")
    text=raw.decode("utf-8",errors="replace")
    if compiler=="msvc":
        vc=set(re.findall(r"VCToolsVersion:\s*([0-9.]+)",text))
        sdk=set(re.findall(r"WindowsSDKVersion:\s*([0-9.]+)",text))
        req(vc=={"14.44.35207"} and sdk=={"10.0.26100.0"} and "msvc-dev-cmd" in text,"MSVC historical toolchain identity")
        return {"kind":"ORIGINAL_JOB_LOG_VERSION_SDK","vc":sorted(vc),"sdk":sorted(sdk),"job_log_sha256":sha(raw),"binary_hashes":"NOT_RECORDED_BY_ORIGINAL_PROTOCOL"}
    req("mingw-w64-ucrt-x86_64-gcc-16.2.0-7" in text and "UCRT64" in text,"historical UCRT64 package identity")
    return {"kind":"ORIGINAL_JOB_LOG_PACKAGE","gcc":"16.2.0-7","target":"UCRT64","job_log_sha256":sha(raw),"binary_hashes":"NOT_RECORDED_BY_ORIGINAL_PROTOCOL"}
def verify_case_log(z,case,row,compiler):
    name="logs/"+sha(case["case"].encode())+".txt";raw=z.read(name)
    req(sha(raw)==case["log_sha256"] and case["result"]=="PASS" and case["exit_code"]==0,"case receipt/log")
    lines=raw.decode("utf-8",errors="replace").splitlines()
    commands=[json.loads(l.removeprefix("COMMAND ")) for l in lines if l.startswith("COMMAND ")]
    phases=[json.loads(l.removeprefix("CI_OPT2_COMMAND_RESULT ")) for l in lines if l.startswith("CI_OPT2_COMMAND_RESULT ")]
    prefix=["cl","/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX","/I","native/src",row["test"]] if compiler=="msvc" else ["g++","-Wa,-mbig-obj","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic","-I","native/src",row["test"]]
    req(len(commands)==2 and commands[0][:len(prefix)]==prefix and len(phases)==2 and [(p["phase"],p["exit_code"]) for p in phases]==[("compile",0),("run",0)] and not any("error" in p for p in phases) and not any(l.startswith("ERROR ") for l in lines),"original compile/run protocol")
def prior_evidence(rows):
    # RF1 exact verdict/plan and RF2 sealed continuation receipt. Reopen the
    # original execution artifacts of the exact 14 unchanged cases, never
    # assume a transitive verdict is an execution receipt.
    v=validate_rf1(get)
    _,_,z=archive(RF1_PINS["plan"][0],RF1_PINS["plan"][1],49345677096)
    p=unique_json(z.read("plan.json"))
    old={cid(x):x for x in p["original"]["cases"]}
    _,_,z=archive(rec.PINS["ci-opt2-plan-1"][0],rec.PINS["ci-opt2-plan-1"][1],rec.RUN)
    rf2plan=unique_json(z.read("plan.json"))
    old2={cid(x):x for x in rf2plan["cases"]}
    _,_,z=archive(rf2.PINS["ci-opt2-verdict-1"][0],rf2.PINS["ci-opt2-verdict-1"][1],rf2.RUN)
    final=unique_json(z.read("receipt.json"));manifest(z)
    req(final["result"]=="RF2_CORE_FUNCTIONAL_COMPLETE_NATIVE_TEMPORAL_PENDING" and final["covered_functional"]==57 and final["reused"]==rf2plan["reused"] and len(final["reused"])==14,"RF2 reuse anchor")
    prior={x["case"]["case"]:x for x in final["reused"]}
    recorded={c["case"]:(q,c) for q in v["receipts"] for c in q["cases"]}
    _,_,z=archive(rf1.PINS["r3-plan"][0],rf1.PINS["r3-plan"][1],rf1.R3_RUN)
    r3=unique_json(z.read("plan.json"))
    req(r3["original"]==p["original"],"R3/R4 plan origin")
    entries={e["id"]:e for gg in p["original"]["routing"].values() for e in gg}
    r3entries={e["id"]:e for gg in r3["routing"].values() for e in gg}
    rf1.gh=get
    groups={}
    # Each group authenticated once; exact original source and toolchain.
    def group(i):
        if i in groups:return groups[i]
        if i in (16776242229,16778325989):
            key="causal-gcc-local" if i==16776242229 else "gcc-local"
            rid=rf1.R3_RUN;jid=151780349223 if i==16776242229 else 151794113361;prod=rf1.R3_SHA
            pin=rf1.PINS["r3-"+key];toolpin=rf1.PINS["r3-toolchain-"+key];entry=r3entries[key]
            run,j=run_job(rid,jid,prod,rec.WORKFLOW,"success")
            a,raw,z=archive(i,pin[1],rid);q=authenticate_current(raw,a,j,run,entry,rec.WORKFLOW)
            ta=api(f"actions/artifacts/{toolpin[0]}");req(ta["digest"]=="sha256:"+toolpin[1],"pinned GCC toolchain")
            t=rf1.authenticate_toolchain(ta,j,run,entry)
        elif i==16754268915:
            key="causal-msvc-local";rid=rf1.RUN;jid=rf1.JOBS[key];prod=__import__("operational").RF1_SOURCE;entry=entries[key]
            run,j=run_job(rid,jid,prod,rec.WORKFLOW,"success")
            a,raw,z=archive(i,rf1.PINS[key][1],rid);q=authenticate_current(raw,a,j,run,entry,rec.WORKFLOW)
            t=history_toolchain(jid,"msvc")
        elif i==16775558431:
            key="msvc-local";rid=rf1.R3_RUN;jid=151794113545;prod=rf1.R3_SHA;entry=r3entries[key]
            run,j=run_job(rid,jid,prod,rec.WORKFLOW,"failure")
            a,raw,z=archive(i,rf1.PINS["r3-msvc-local"][1],rid)
            q=rf1.partial_msvc(entry,run);t=history_toolchain(jid,"msvc")
        elif i==16788299249:
            rid=49345677096;jid=151854398974;prod=RF1_QUALIFIED
            run,j=run_job(rid,jid,prod,rec.WORKFLOW,"success")
            a,raw,z=archive(i,RF1_PINS["msvc"][1],rid)
            q=next(x for x in v["receipts"] if x["artifact"]==i)
            t=history_toolchain(jid,"msvc")
        else:raise RuntimeError("unapproved prior artifact "+str(i))
        groups[i]=(q,z,t,prod,rid,jid)
        return groups[i]
    reused=[];fallback=[]
    for row in rows:
        k=cid(row)
        req(row["identity"]==old[k]["identity"]==old2[k]["identity"] and not row["uncertain"] and not old[k]["uncertain"] and not old2[k]["uncertain"],"unchanged dependency/protocol not proved "+k)
        try:
            if k in prior:
                ref=prior[k];record,c=recorded[k]
                req(record["artifact"]==ref["artifact"] and record["digest"]==ref["digest"] and record["job"]==ref["job"] and c==ref["case"],"original receipt anchor")
                q,z,t,prod,rid,jid=group(ref["artifact"])
                req(q["artifact"]==ref["artifact"] and q["digest"]==ref["digest"] and q["job"]==ref["job"] and c in q["cases"],"material original case")
                req(exact_dep(row,prod),"producer dependency identity")
                verify_case_log(z,c,row,row["identity"]["compiler"])
                if row["identity"]["compiler"]=="ucrt64-gcc":
                    req(record["toolchain"]==t,"original GCC toolchain binding")
                reused.append({"case":k,"result":"PASS","disposition":"AUTHENTICATED_ORIGINAL_EXECUTION","producer":prod,"run":rid,"job":jid,"artifact":q["artifact"],"digest":q["digest"],"log_sha256":c["log_sha256"],"toolchain":t,"identity":row["identity"]})
            else:
                # These two legacy cases were NOT_AFFECTED, not counted in
                # RF2's 57; only an original individual marker qualifies them.
                req(k in final["unaffected"] and row["test"]=="tests/v3/test_g20_vertical_search.cpp","unproved historical case")
                rid=49262792503;jid=151574147830 if row["group"]=="gcc" else 151574147881
                run,j=run_job(rid,jid,LEGACY_SOURCE,".github/workflows/g21-relay-core.yml","success")
                req(run["status"]==run["conclusion"]=="completed" or run["status"]=="completed" and run["conclusion"]=="success","legacy producer status")
                req(j["name"]==row["group"] and exact_dep(row,LEGACY_SOURCE),"legacy dependency/protocol")
                raw=get(f"actions/jobs/{jid}/logs")
                marker="G20_2_VERTICAL_POLICY_PASS shallow=6:7 high=520:521 max_step=100"
                req(raw.decode("utf-8",errors="replace").count(marker)==1,"legacy individual marker")
                t=history_toolchain(jid,row["identity"]["compiler"])
                reused.append({"case":k,"result":"PASS","disposition":"AUTHENTICATED_ORIGINAL_LEGACY_EXECUTION","producer":LEGACY_SOURCE,"run":rid,"job":jid,"log_sha256":sha(raw),"marker":marker,"toolchain":t,"identity":row["identity"]})
        except (RuntimeError,KeyError,ValueError,OSError) as e:
            fallback.append({"case":k,"reason":str(e)[:300]})
    req(len(reused)+len(fallback)==16,"reuse partition")
    return reused,fallback
def build():
    head=os.environ["GITHUB_SHA"];s=source(head)
    focals=verify_focals(head)
    a,raw,z=archive(*R2,49554061350);manifest(z);req(sha(z.read("regression-plan.json"))==R2_PLAN,"authorized plan")
    original=unique_json(z.read("regression-plan.json"));old={cid(x):x for x in original["cases"]}
    p=make_plan(BASE,head,approved_changes=INFRA)
    req(not p["unknown_changes"] and not p["checkpoint"] and len(p["cases"])==61,"closure plan scope")
    for row in p["cases"]:
        k=cid(row);req(row["identity"]==old[k]["identity"] and row["changed_dependencies"]==old[k]["changed_dependencies"],"plan identity drift "+k)
    unchanged=[x for x in p["cases"] if not x["changed_dependencies"]]
    affected=[x for x in p["cases"] if x["changed_dependencies"] and x["group"] not in ("capacity-differential","integrated-differential")]
    req(len(unchanged)==16 and len(affected)==43,"authorized counts")
    reused,fallback=prior_evidence(unchanged)
    done={x["case"] for x in reused}
    for row in p["cases"]:
        row["disposition"]="AUTHENTICATED_PRIOR_EQUIVALENCE" if cid(row) in done else "REQUIRED_EXECUTION"
    p["required"]=61-len(done)
    p.update(anchor_policy=ACTIVATED_POLICY,qualified_base=BASE,authorization=AUTH,accepted_focals=focals,reused=reused,reuse_fallback=fallback,authorized_affected=43,required_functional=59,temporal="BLOCKED",native="BLOCKED",shadow=False)
    p=route_compact(p)
    policy={x:s.files[x][2] for x in NEW_INFRA}
    for stage,gg in p["routing"].items():
        split=[]
        for e in gg:
            for row in e["cases"]:
                row["fingerprint"]=digest({"compact":row["fingerprint"],"head":head,"closure_policy":policy})
            # Preserve the original group/protocol. Shard long compile groups
            # across available CPU runners, bounded by three local workers.
            n=5 if stage=="long" and e["id"] in ("gcc-local","msvc-local") else len(e["cases"])
            for i in range(0,len(e["cases"]),n):
                split.append(dict(e,id=e["id"]+(("-"+str(i//n+1)) if len(e["cases"])>n else ""),cases=e["cases"][i:i+n]))
        p["routing"][stage]=split
    expected={cid(x) for gg in p["routing"].values() for e in gg for x in e["cases"]}
    req(len(expected)==43+len(fallback) and len(p["blocked"])==2 and not expected&done,"functional routing")
    req({x["group"] for x in p["blocked"]}=={"capacity-differential","integrated-differential"},"temporal blocks")
    return p
def output():
    p=build()
    save("ci-opt2-plan","plan.json",p)
    with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:
        for stage,gg in p["routing"].items():
            f.write(stage+"="+json.dumps(gg,separators=(",",":"))+"\n"+stage+"_count="+str(len(gg))+"\n")
        f.write("reused="+str(len(p["reused"]))+"\nfunctional="+str(59-len(p["reused"]))+"\n")
    print("RF22A_FUNCTIONAL_PLAN",len(p["reused"]),59-len(p["reused"]),"fallback",p["reuse_fallback"],"temporal_blocked=2",flush=True)
def current_art(arts,run,name):
    a=[a for a in arts if a["name"]==name and not a["expired"]]
    req(len(a)==1,"missing/ambiguous "+name)
    a=a[0];raw=get(f"actions/artifacts/{a['id']}/zip")
    req(a["workflow_run"]["id"]==run["id"] and a["digest"]=="sha256:"+sha(raw),"current ZIP digest")
    z=zipfile.ZipFile(io.BytesIO(raw));req(len(z.namelist())==len(set(z.namelist())) and z.testzip() is None,"current ZIP")
    return a,raw,z
def consume():
    head=os.environ["GITHUB_SHA"];source(head)
    rid=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    run=api(f"actions/runs/{rid}");req(run["head_sha"]==head and run["run_attempt"]==attempt and run["path"]==WORKFLOW and run["repository"]["full_name"]==REPO,"consumer run")
    jobs=api(f"actions/runs/{rid}/attempts/{attempt}/jobs?per_page=100")["jobs"]
    arts=api(f"actions/runs/{rid}/artifacts?per_page=100")["artifacts"]
    planjob=[j for j in jobs if j["name"]=="plan"]
    req(len(planjob)==1 and planjob[0]["conclusion"]=="success","preflight job")
    pa,pr,pz=current_art(arts,run,f"ci-opt2-plan-{attempt}");manifest(pz);p=unique_json(pz.read("plan.json"))
    req(p["head"]==head and p["authorization"]==AUTH and p["required_functional"]==59 and p["temporal"]==p["native"]=="BLOCKED","plan identity")
    reused={x["case"] for x in p["reused"]};req(len(reused)==len(p["reused"]),"duplicate reuse")
    receipts=[];missing=[];rf1.gh=get
    for stage,gg in p["routing"].items():
        for e in gg:
            js=[j for j in jobs if j["name"]=="CI-OPT-2 "+e["id"]]
            if len(js)!=1 or js[0]["conclusion"]!="success":
                missing.append({"entry":e["id"],"job":js[0]["id"] if len(js)==1 else None,"conclusion":js[0]["conclusion"] if len(js)==1 else "MISSING","cases":[cid(x) for x in e["cases"]]});continue
            j=js[0]
            try:
                a,raw,z=current_art(arts,run,f"ci-opt2-{e['id']}-{attempt}")
                q=authenticate_current(raw,a,j,run,e,WORKFLOW)
                if e["compiler"]=="ucrt64-gcc":
                    ta,_,tz=current_art(arts,run,f"ci-opt2-toolchain-{e['id']}-{attempt}")
                    q["toolchain"]=rf1.authenticate_toolchain(ta,j,run,e)
                else:
                    ta,_,tz=current_art(arts,run,f"ci-opt2-msvc-toolchain-{e['id']}-{attempt}")
                    t=unique_json(tz.read("receipt.json"))
                    req(t["head"]==head and t["run"]==str(rid) and t["attempt"]==str(attempt) and t["runner"]==j["runner_name"] and t["job_name"]==j["name"] and t["result"]=="PASS" and t["environment"]["VCToolsVersion"] and t["environment"]["WindowsSDKVersion"] and set(t["files"])=={"cl.exe","link.exe","c1xx.dll","c2.dll"},"MSVC receipt")
                    q["toolchain"]={"artifact":ta["id"],"digest":ta["digest"],**t}
                ma,mr,mz=current_art(arts,run,f"ci-opt2-monitor-{e['id']}-{attempt}")
                manifest(mz);m=unique_json(mz.read("result.json"))
                req(m["head"]==head and m["run"]==str(rid) and m["attempt"]==str(attempt) and m["runner"]==j["runner_name"] and m["job_name"]==j["name"] and m["exit_code"]==0 and not m["errors"] and m["samples"]>=2,"parallel monitor")
                q["monitor"]={"artifact":ma["id"],"digest":ma["digest"],"summary":m}
                receipts.append(q)
            except (RuntimeError,KeyError,ValueError,OSError) as exc:
                missing.append({"entry":e["id"],"job":j["id"],"error":str(exc)[:500],"cases":[cid(x) for x in e["cases"]]})
    actual=[c["case"] for q in receipts for c in q["cases"]]
    expected={cid(x) for x in p["cases"] if x["group"] not in ("capacity-differential","integrated-differential")}
    req(len(expected)==59 and len(actual)==len(set(actual)) and not reused&set(actual) and reused|set(actual)<=expected,"functional coverage identity")
    complete=reused|set(actual)==expected and not missing
    verdict={"head":head,"run":rid,"attempt":attempt,"plan_artifact":pa["id"],"plan_digest":pa["digest"],"result":"RF22A_FUNCTIONAL_COMPLETE_NATIVE_TEMPORAL_PENDING" if complete else "RF22A_FUNCTIONAL_BLOCKED","functional_required":59,"covered_functional":len(reused|set(actual)),"reused":p["reused"],"new_receipts":receipts,"missing":missing,"focals":p["accepted_focals"],"blocked":p["blocked"],"native":"NOT_AUTHORIZED","benchmarks":"NOT_AUTHORIZED","rf22bcd_rf3":"NOT_AUTHORIZED"}
    save("ci-opt2-verdict","receipt.json",verdict)
    print(verdict["result"],verdict["covered_functional"],"/59",flush=True)
    req(complete,"functional coverage incomplete")
if __name__=="__main__":
    req(sys.argv[1] in ("plan","consume"),"mode")
    (output if sys.argv[1]=="plan" else consume)()
