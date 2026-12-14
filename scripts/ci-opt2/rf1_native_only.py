"""Exact RF1 Native-only continuation; no new Core qualification."""
import hashlib,io,json,os,subprocess,sys,zipfile
from pathlib import Path

QUALIFIED="bd469f858ab567b29e95d635b54717c7bc16ff8f"
SOURCE="ae87e7dcccd9db7ba50242e9d234e7f2f6affc6a"
RUN=49345677096
WORKFLOW=".github/workflows/g21-ci-opt2-gate.yml"
REPO="publiomcko-labs/sandbox_v2_mvp_godotVoxel"
ALLOWED={WORKFLOW,"scripts/ci-opt2/rf1_native_only.py","scripts/ci-opt2/operational.py"}
PINS={
 "plan":(16788147106,"9cc68ddc87709df3e4c32c3f0d26abfc1b0f18bb257e6c1b37e46c4d1437d57c","ci-opt2-plan-1"),
 "verdict":(16789237906,"145dc0fd95953cbdd025e434f71c3064c90cf74fb5887651af8535620c0ca174","ci-opt2-verdict-1"),
 "msvc":(16788299249,"93099de69315a4959a9529220d5b08a3a80039477046ec11c395102236500f4a","ci-opt2-msvc-local-1"),
 "historical":(16786113319,"37c2c452d8d082b973da9d11b292639864081b3c83de2461d6a0f2cae9e5f481","ci-opt2-previous-support-local-1"),
 "toolchain":(16786437942,"a983a0ed465cc5cbe9d80dd29d49458b7b876f9d97087ac9b40297df6a064ac5","ci-opt2-toolchain-previous-support-local-1")}
JOBS={"plan":(151852699279,"plan"),"verdict":(151862010405,"disposition"),"msvc":(151854398974,"CI-OPT-2 msvc-local"),"historical":(151854399065,"CI-OPT-2 previous-support-local")}

def req(ok,message):
    if not ok:raise RuntimeError(message)
def unique_json(data):
    def pairs(items):
        result={}
        for k,v in items:
            req(k not in result,"duplicate JSON key: "+k);result[k]=v
        return result
    return json.loads(data,object_pairs_hook=pairs)
def cid(row):return row["group"]+":"+row["test"]
def case_set(rows):
    result={x["case"] for x in rows}
    req(len(result)==len(rows) and all(x["result"]=="PASS" and x["exit_code"]==0 for x in rows),"non-PASS/duplicate cases")
    return result

def validate(get):
    def api(path):return unique_json(get(path))
    run=api(f"actions/runs/{RUN}")
    req(run["id"]==RUN and run["head_sha"]==QUALIFIED and run["path"]==WORKFLOW and run["repository"]["full_name"]==REPO and run["run_attempt"]==1 and run["status"]=="completed" and run["conclusion"]=="success","Core producer identity")
    jobs=api(f"actions/runs/{RUN}/attempts/1/jobs?per_page=100")["jobs"]
    bound={}
    for key,(i,name) in JOBS.items():
        found=[j for j in jobs if j["id"]==i and j["name"]==name]
        req(len(found)==1,"Core job identity "+key);j=found[0]
        req(j["run_id"]==RUN and j["head_sha"]==QUALIFIED and j["run_attempt"]==1 and j["status"]=="completed" and j["conclusion"]=="success","Core job status "+key);bound[key]=j
    req(any(j["id"]==151864443911 and j["name"]=="rf1-native" and j["conclusion"]=="skipped" for j in jobs),"original Native was not skipped")
    def archive(key):
        i,d,name=PINS[key];a=api(f"actions/artifacts/{i}")
        req(a["id"]==i and a["name"]==name and not a["expired"] and a["workflow_run"]["id"]==RUN and a["digest"]=="sha256:"+d,"artifact metadata "+key)
        raw=get(f"actions/artifacts/{i}/zip")
        req(hashlib.sha256(raw).hexdigest()==d,"ZIP SHA "+key)
        z=zipfile.ZipFile(io.BytesIO(raw));req(len(z.namelist())==len(set(z.namelist())) and z.testzip() is None,"ZIP CRC/ambiguity "+key)
        return z
    with archive("plan") as z:
        req(z.namelist()==["plan.json"],"plan layout");p=unique_json(z.read("plan.json"))
    with archive("verdict") as z:
        req(z.namelist()==["receipt.json"],"verdict layout");v=unique_json(z.read("receipt.json"))
    req(v["head"]==v["qualified_source"]==QUALIFIED and v["source"]==SOURCE and v["run"]==RUN and v["attempt"]==1 and v["result"]=="CORE_FUNCTIONAL_COMPLETE_BENCHMARKS_BLOCKED" and (v["covered"],v["functional_required"],v["required"],v["reused"],v["executed"])==(57,57,59,39,18) and v["missing"]==[],"Core verdict")
    original=p["original"]
    req(original["head"]==SOURCE and original["required"]==59 and len(original["cases"])==61 and v["blocked"]==original["blocked"] and {x["group"] for x in v["blocked"]}=={"capacity-differential","integrated-differential"} and len(v["blocked"])==2,"original plan/temporal blocks")
    expected=[cid(x) for groups in original["routing"].values() for e in groups for x in e["cases"]]
    accepted=[x for q in v["receipts"] for x in q["cases"]]
    req(len(expected)==57 and case_set(accepted)==set(expected),"exact coverage")
    req(v["receipts"][:-2]==p["reused"] and len(case_set([x for q in p["reused"] for x in q["cases"]]))==39,"authenticated reuse binding")
    groups={e["id"]:e for g in p["routing"].values() for e in g}
    req(set(groups)=={"msvc-local","previous-support-local"} and [len(groups[k]["cases"]) for k in ("msvc-local","previous-support-local")]==[17,1],"remaining group inventory")
    fresh=set()
    for key,group in (("msvc","msvc-local"),("historical","previous-support-local")):
        i,d,_=PINS[key];j=bound[key];q=[q for q in v["receipts"] if q["artifact"]==i]
        req(len(q)==1,"new receipt identity");q=q[0]
        req(q["digest"]=="sha256:"+d and q["job"]==j["id"] and q["runner"]==j["runner_name"] and q["scope"]=="RECOVERY_EXECUTION","new receipt binding")
        with archive(key) as z:
            m=unique_json(z.read("receipt.json"));rows=m["cases"]
            req(m["producer_sha"]==QUALIFIED and m["job_id"]==j["id"] and m["run_id"]==RUN and m["run_attempt"]==1 and m["runner"]==j["runner_name"] and m["repository"]==REPO and m["workflow"]==WORKFLOW and rows==q["cases"],"execution manifest")
            fingerprints={cid(x):x["fingerprint"] for x in groups[group]["cases"]}
            req(case_set(rows)==set(fingerprints),"execution coverage")
            logs=set()
            for x in rows:
                name="logs/"+hashlib.sha256(x["case"].encode()).hexdigest()+".txt";logs.add(name)
                req(x["input_fingerprint"]==fingerprints[x["case"]] and hashlib.sha256(z.read(name)).hexdigest()==x["log_sha256"],"execution fingerprint/log")
            req(set(z.namelist())==logs|{"receipt.json"},"execution members")
            fresh.update(case_set(rows))
    req(len(fresh)==18 and fresh.isdisjoint(case_set([x for q in p["reused"] for x in q["cases"]])),"new/reused partition")
    with archive("toolchain") as z:
        t=unique_json(z.read("receipt.json"));j=bound["historical"]
        req(set(z.namelist())=={"receipt.json","package-integrity.txt"} and t["result"]=="PASS" and t["network_install"] is False and t["head"]==QUALIFIED and t["run"]==str(RUN) and t["attempt"]=="1" and t["runner"]==j["runner_name"] and t["job_name"]==j["name"] and t["gcc_version"]=="16.2.0" and t["target"]=="x86_64-w64-mingw32" and t["probe"]["result"]=="PASS" and hashlib.sha256(z.read("package-integrity.txt")).hexdigest()==t["integrity_sha256"],"historical toolchain evidence")
        q=next(q for q in v["receipts"] if q["artifact"]==PINS["historical"][0])["toolchain"]
        req(q["artifact"]==PINS["toolchain"][0] and q["digest"]=="sha256:"+PINS["toolchain"][1] and q["files"]==t["files"] and q["packages"]==t["packages"],"toolchain verdict binding")
    return v

def native_route():
    from plan import Snapshot
    from operational import ancestor,documentation,verify_rf1_extension
    head=os.environ["GITHUB_SHA"]
    a,b=Snapshot(QUALIFIED),Snapshot(head)
    changed={p for p in a.files.keys()|b.files.keys() if a.files.get(p)!=b.files.get(p) and not documentation(p)}
    if changed!=ALLOWED:return False
    req(os.environ["GITHUB_REPOSITORY"]==REPO and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels" and ancestor(QUALIFIED,head),"Native-only ancestry/branch")
    req(not verify_rf1_extension(head),"Native-only source changed")
    return True

def main(mode):
    req(mode in ("plan","consume"),"invalid mode")
    if not native_route():
        raise SystemExit(subprocess.call([sys.executable,"scripts/ci-opt2/rf1_recovery.py",mode]))
    from rest import gh
    v=validate(gh)
    receipt={"result":"AUTHENTICATED_PRIOR_CORE_NATIVE_ONLY","qualified_source":QUALIFIED,"head":os.environ["GITHUB_SHA"],"source_run":RUN,"verdict_artifact":PINS["verdict"][0],"verdict_sha256":PINS["verdict"][1],"covered":57,"executed_now":0,"blocked":v["blocked"],"native":"AUTHORIZED_NOT_EXECUTED"}
    if mode=="plan":
        path=Path("ci-opt2-plan/plan.json")
        with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:
            for k in ("causal","structural","long"):f.write(k+"=[]\n"+k+"_count=0\n")
            f.write("required=59\nblocked=2\nshadow=false\nrecovery=true\n")
    else:path=Path("ci-opt2-verdict/receipt.json")
    path.parent.mkdir(exist_ok=True);path.write_text(json.dumps(receipt,indent=2),encoding="utf-8")
    print("RF1_NATIVE_ONLY_AUTHENTICATED",RUN,"57/57; zero new regressions",mode,flush=True)
if __name__=="__main__":main(sys.argv[1])
