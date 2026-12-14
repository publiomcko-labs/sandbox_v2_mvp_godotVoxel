"""Exact-source RF-FIX-1 continuation. No generic local reuse."""
import hashlib,io,json,os,sys,zipfile
from pathlib import Path
from plan import Snapshot,git
from operational import RF1_SOURCE,verify_rf1_extension,verify_history
from coverage import authenticate_current
from reuse import unique_json
from rest import gh
RUN=49293383849
WORKFLOW=".github/workflows/g21-ci-opt2-gate.yml"
G2A_RUN=49293383939
PINS={
    "plan":(16753004760,"0cbac4f7b603c8f6c3129cf13c3aa606c1d4ea5e7db2cad0bd3aa8bac0c7320a"),
    "verdict":(16755122741,"6a13163bd847f55429072f065ef76942e94eabd65498c7b128d4fadd7df41e7e"),
    "causal-msvc-local":(16754268915,"9f58ebf4867e7b7cc470f2af8e6f4fe34988fe8d805bf58e846815f37fc971ff"),
    "real-limit-msvc-local":(16754236909,"043148d306e9e866f6d4e038726557bfe91d3cc52e5165dd1fedcccf0531ad60"),
    "real-limit-gcc-local":(16755680784,"8845e0306a90ea40485ee7b9bae4b374540f79137f5ec729c8ef17b2ea7e77a3"),
    "failed-gcc":(16754184700,"9fa85755a1530775d7e02c76c2586b94c58e70b04127c4fea1ef2a27cb86423f"),
    "g2a":(16756136857,"9de18dce87464ceb70c987230c31f0773f8185ec1af1931ec3df99c04fe24d68")
}
JOBS={"causal-msvc-local":151667692743,"real-limit-msvc-local":151667692717,"real-limit-gcc-local":151667692882}
G2A_CASES={"test_rpl1_motion.cpp":("rpl1_motion","RPL1_MOTION_GCC_MSVC_FOCAL_PASS"),
           "test_rpl3_r14_channel_motion.cpp":("r14_channel","RPL3_R14_NARROW_FLOW_PASS"),
           "test_g21_relay.cpp":("g21_relay","G21_RELAY_CORE_PASS"),
           "test_rpl2_basins.cpp":("rpl2_basins","RPL2_BASINS_GCC_MSVC_FOCAL_PASS")}
def req(c,m):
    if not c:raise RuntimeError(m)
def api(p):return json.loads(gh(p))
def zip_pin(key,run):
    i,d=PINS[key];a=api(f"actions/artifacts/{i}")
    req(a["id"]==i and not a["expired"] and a["workflow_run"]["id"]==run and a["digest"]=="sha256:"+d,"pinned artifact identity "+key)
    raw=gh(f"actions/artifacts/{i}/zip")
    req(hashlib.sha256(raw).hexdigest()==d,"pinned ZIP SHA "+key)
    z=zipfile.ZipFile(io.BytesIO(raw));req(len(z.namelist())==len(set(z.namelist())) and z.testzip() is None,"ZIP CRC/ambiguity")
    return a,raw,z
def verify_run(run,path,conclusion):
    a=api(f"actions/runs/{run}")
    req(a["id"]==run and a["path"]==path and a["head_sha"]==RF1_SOURCE and a["run_attempt"]==1 and a["status"]=="completed" and a["conclusion"]==conclusion and a["repository"]["full_name"]==os.environ["GITHUB_REPOSITORY"],"producer run binding")
    return a
def case_id(x):return x["group"]+":"+x["test"]
def prepare():
    req(not verify_rf1_extension(os.environ["GITHUB_SHA"]),"RF1 source changed")
    verify_history()
    old=verify_run(RUN,WORKFLOW,"failure")
    _,_,z=zip_pin("plan",RUN)
    req(z.namelist()==["plan.json"],"plan member")
    plan=unique_json(z.read("plan.json"))
    req(plan["head"]==RF1_SOURCE and plan["required"]==59 and len(plan["cases"])==61 and len(plan["blocked"])==2 and plan["anchor_policy"]=="be7830d6c678761233915d7bfa18f8e4b25928db" and plan["shadow"] is False,"original plan")
    entries={e["id"]:e for v in plan["routing"].values() for e in v}
    _,_,z=zip_pin("verdict",RUN);verdict=unique_json(z.read("receipt.json"))
    req(verdict["head"]==RF1_SOURCE and verdict["covered"]==10 and verdict["required"]==59 and verdict["result"]=="BLOCKED","original disposition")
    accepted=[]
    for key,jobid in JOBS.items():
        a,raw,_=zip_pin(key,RUN);j=api(f"actions/jobs/{jobid}")
        req(j["id"]==jobid and j["name"]=="CI-OPT-2 "+key,"pinned job")
        receipt=authenticate_current(raw,a,j,old,entries[key],WORKFLOW)
        receipt["scope"]="ORIGINAL_SAME_SOURCE_QUALIFICATION";accepted.append(receipt)
    req(sum(len(x["cases"]) for x in accepted)==10,"original coverage count")
    _,_,z=zip_pin("failed-gcc",RUN);f=unique_json(z.read("receipt.json"))
    req(f["job_id"]==151667692841 and f["producer_sha"]==RF1_SOURCE and len(f["cases"])==1 and f["cases"][0]["result"]=="FAIL","original failure preserved")
    c=f["cases"][0];log=z.read("logs/"+hashlib.sha256(c["case"].encode()).hexdigest()+".txt")
    req(hashlib.sha256(log).hexdigest()==c["log_sha256"] and b"timed out after 600 seconds" in log and b'COMMAND ["g++"' in log,"timeout cause")
    # Same-source original execution evidence, not generic cache reuse.
    path=".github/workflows/g21-r9g-g2a-certified-sweep.yml"
    g=verify_run(G2A_RUN,path,"success");j=api("actions/jobs/151666341604")
    req(j["id"]==151666341604 and j["run_id"]==G2A_RUN and j["head_sha"]==RF1_SOURCE and j["run_attempt"]==1 and j["conclusion"]=="success" and j["runner_name"]=="DESKTOP-SAFGO15","G2a job")
    req(any(s["name"]=="Differential 512/128/64/1 CPU plus four unchanged Core regressions" and s["conclusion"]=="success" for s in j["steps"]),"G2a execution step")
    a,raw,z=zip_pin("g2a",G2A_RUN)
    script=Snapshot(RF1_SOURCE).read("scripts/g21-r9g-g2a/run.sh")
    req("set -euo pipefail" in script and 'g++ -Wa,-mbig-obj -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -I native/src' in script and '"tests/v3/'+chr(36)+'{source}" -o "g2a-evidence/'+chr(36)+'{name}.exe"' in script and '"g2a-evidence/'+chr(36)+'{name}.exe" > "g2a-evidence/'+chr(36)+'{name}-regression.log"' in script and 'grep -Fq "$expected"' in script,"G2a execution equivalence")
    req(b"16.2.0" in z.read("toolchain.txt"),"G2a compiler identity")
    manifest=z.read("source-executables.sha256").decode()
    motion=git("show",RF1_SOURCE+":native/src/fluids/rpl1_motion.hpp")
    req(hashlib.sha256(motion).hexdigest()+" *native/src/fluids/rpl1_motion.hpp" in manifest,"G2a source hash")
    rows=[]
    for row in entries["gcc-local"]["cases"]:
        test=Path(row["test"]).name
        if test not in G2A_CASES:continue
        name,marker=G2A_CASES[test]
        req(f"'{name}:{test}:{marker}'" in script,"G2a case mapping")
        data=z.read(name+"-regression.log")
        stderr=z.read(name+"-stderr.log")
        prefixes={"rpl1_motion":("G14_DUCT_BIRTHS ","R14_TANGENT_DIAG "),
                  "r14_channel":("R14_FRONT_DIAG ","R14_DENSE_HEAD_DIAG ")}
        allowed=prefixes.get(name,())
        req(marker.encode() in data and all(line.startswith(allowed) for line in stderr.decode().splitlines() if line.strip()),"G2a case marker/stderr")
        req("*g2a-evidence/"+name+".exe" in manifest,"G2a executable manifest")
        rows.append({"case":case_id(row),"input_fingerprint":row["fingerprint"],"result":"PASS","exit_code":0,"log_sha256":hashlib.sha256(data).hexdigest(),"stderr_sha256":hashlib.sha256(stderr).hexdigest(),"original_run":G2A_RUN})
    req(len(rows)==4,"G2a coverage")
    accepted.append({"artifact":a["id"],"digest":a["digest"],"job":j["id"],"runner":j["runner_name"],"scope":"ORIGINAL_G2A_FUNCTIONAL_ONLY_NOT_TIMING","cases":rows})
    done={c["case"] for q in accepted for c in q["cases"]}
    req(len(done)==14,"duplicate prior case")
    remaining={k:[] for k in ("causal","structural","long")}
    for stage,groups in plan["routing"].items():
        for entry in groups:
            rows=[x for x in entry["cases"] if case_id(x) not in done]
            if rows:remaining[stage].append(dict(entry,cases=rows))
    req(len(remaining["causal"])==1 and len(remaining["causal"][0]["cases"])==8 and not remaining["structural"],"causal remaining")
    req(sum(len(e["cases"]) for v in remaining.values() for e in v)==43,"remaining inventory")
    return plan,remaining,accepted
def output_plan():
    plan,remaining,accepted=prepare()
    Path("ci-opt2-plan").mkdir(exist_ok=True)
    Path("ci-opt2-plan/plan.json").write_text(json.dumps({"original":plan,"routing":remaining,"reused":accepted},indent=2))
    with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:
        for k,v in remaining.items():
            f.write(k+"="+json.dumps(v,separators=(",",":"))+"\n"+k+"_count="+str(len(v))+"\n")
        f.write("required=59\nblocked=2\nshadow=false\nrecovery=true\n")
    print("RF1_RECOVERY_PLAN original_required=59 authenticated=14 execute=43 benchmark_blocked=2",flush=True)
def authenticate_toolchain(a,j,run,e):
    req(not a["expired"] and a["workflow_run"]["id"]==run["id"],"toolchain artifact origin")
    raw=gh(f"actions/artifacts/{a['id']}/zip")
    req(hashlib.sha256(raw).hexdigest()==a["digest"].removeprefix("sha256:"),"toolchain ZIP digest")
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        req(set(z.namelist())=={"receipt.json","package-integrity.txt"} and len(z.namelist())==2 and z.testzip() is None,"toolchain members")
        m=unique_json(z.read("receipt.json"))
        req(m["result"]=="PASS" and m["network_install"] is False and m["runner"]==j["runner_name"] and m["head"]==run["head_sha"] and m["run"]==str(run["id"]) and m["attempt"]==str(run["run_attempt"]) and m["job_name"]==j["name"],"toolchain receipt binding")
        from ucrt64 import PINS,PREFIX,REQUIRED,FLAGS
        req(m["gcc_version"]=="16.2.0" and m["target"]=="x86_64-w64-mingw32" and set(m["packages"])=={PREFIX+x for x in REQUIRED} and all(m["packages"][PREFIX+k]==v for k,v in PINS.items()),"toolchain version")
        req(m["probe"]["result"]=="PASS" and m["probe"]["flags"]==FLAGS and hashlib.sha256(z.read("package-integrity.txt")).hexdigest()==m["integrity_sha256"],"toolchain integrity/probe")
        req(any(s["name"]=="Selected persistent UCRT64" and s["conclusion"]=="success" for s in j["steps"]),"persistent compile step not successful")
    return {"artifact":a["id"],"digest":a["digest"],"root":m["root"],"runner":m["runner"],"version":m["gcc_version"],"duration_s":m["duration_s"],"files":m["files"],"packages":m["packages"]}

def consume():
    plan,remaining,accepted=prepare()
    rid=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    run=api(f"actions/runs/{rid}");req(run["head_sha"]==os.environ["GITHUB_SHA"] and run["run_attempt"]==attempt and run["path"]==WORKFLOW,"recovery consumer identity")
    jobs=api(f"actions/runs/{rid}/attempts/{attempt}/jobs?per_page=100")["jobs"]
    arts=api(f"actions/runs/{rid}/artifacts?per_page=100")["artifacts"]
    new=[];missing=[]
    for groups in remaining.values():
        for e in groups:
            j=[j for j in jobs if j["name"]=="CI-OPT-2 "+e["id"]]
            a=[a for a in arts if a["name"]==f"ci-opt2-{e['id']}-{attempt}" and not a["expired"]]
            if len(j)!=1 or len(a)!=1 or j[0]["conclusion"]!="success":
                missing.append(e["id"]);continue
            q=authenticate_current(gh(f"actions/artifacts/{a[0]['id']}/zip"),a[0],j[0],run,e,WORKFLOW)
            if e["compiler"]=="ucrt64-gcc":
                t=[x for x in arts if x["name"]==f"ci-opt2-toolchain-{e['id']}-{attempt}" and not x["expired"]]
                req(len(t)==1,"missing/ambiguous persistent toolchain receipt")
                q["toolchain"]=authenticate_toolchain(t[0],j[0],run,e)
            q["scope"]="RECOVERY_EXECUTION";new.append(q)
    cases=[c["case"] for q in accepted+new for c in q["cases"]]
    expected={case_id(x) for v in plan["routing"].values() for e in v for x in e["cases"]}
    req(len(cases)==len(set(cases)) and set(cases)<=expected,"duplicate/unexpected covered case")
    complete=set(cases)==expected and not missing
    result={"source":RF1_SOURCE,"head":run["head_sha"],"run":rid,"attempt":attempt,"required":59,"functional_required":57,"covered":len(cases),"reused":14,"executed":len(cases)-14,"missing":missing,"blocked":plan["blocked"],"receipts":accepted+new,"original_failure_artifact":PINS["failed-gcc"],"result":"CORE_FUNCTIONAL_COMPLETE_BENCHMARKS_BLOCKED" if complete else "BLOCKED"}
    Path("ci-opt2-verdict").mkdir(exist_ok=True);Path("ci-opt2-verdict/receipt.json").write_text(json.dumps(result,indent=2))
    print("RF1_RECOVERY_COVERAGE",len(cases),"/57",result["result"],flush=True)
    req(complete,"functional coverage incomplete")
if __name__=="__main__":
    mode=sys.argv[1]
    if verify_rf1_extension(os.environ["GITHUB_SHA"]):
        if mode=="plan":
            with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:f.write("recovery=false\n")
            from operational import main
            sys.argv=[sys.argv[0],"--out","ci-opt2-plan/plan.json"];main()
        elif mode=="consume":
            from coverage import main
            main()
        else:raise RuntimeError("unknown mode")
    elif mode=="plan":output_plan()
    elif mode=="consume":consume()
    else:raise RuntimeError("unknown mode")
