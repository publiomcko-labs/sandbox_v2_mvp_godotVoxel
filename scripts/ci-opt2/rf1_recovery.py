"""Exact-source RF-FIX-1 continuation. No generic local reuse."""
import hashlib,io,json,os,sys,zipfile
from pathlib import Path
from plan import Snapshot,git,digest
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
def prepare_r3_inputs():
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
R3_RUN=49325341233
R3_SHA="b5bad00865bf58f286e3520d5eb8e239b2277ba1"
R3_PINS={
 "r3-plan":(16773099718,"3d2cf78a0e2e5ce00ae2dae5ecf12b5859ac1253625cf4bdfbc6b8701c38aadf"),
 "r3-verdict":(16776899156,"14743c58205b140538c6f488742afc0f3a940201b1713e8b92786841cde2a529"),
 "r3-causal-gcc-local":(16776242229,"ff65390db592edb9ca236f8dbdd115f6d80a4c441e90003beb0052c805a0f8bf"),
 "r3-gcc-local":(16778325989,"644e6cb775d89486ad16c04a01e1fc69a6dde4a238b5130092c798e187b8e4c0"),
 "r3-toolchain-causal-gcc-local":(16775128275,"d4132c68374cc176b875a12747b470d87fc0a15a592c94d2b82c9febd7252a06"),
 "r3-toolchain-gcc-local":(16776924083,"33f4d03dd5eecf34b7028d5f34d672ca374867153d2482345ae4f6d441b93bd7"),
 "r3-msvc-local":(16775558431,"4e06e427bfc024c6106624d988819cd620dddc6230cd7075bf87e213abab4c5d"),
 "r3-previous-support-local":(16777331564,"45ac65b47c2fa52ead2047e0e91d6d49d1471ff29e3ff4b0b49b6f806e4567dc")
}
PINS.update(R3_PINS)
def r4_equivalence():
    from rf1_r4_equivalence import verify_compatibility
    return verify_compatibility(Snapshot(RF1_SOURCE),Snapshot(os.environ["GITHUB_SHA"]))
def r3_job(id,name,status,run):
    j=api(f"actions/jobs/{id}")
    req(j["id"]==id and j["name"]=="CI-OPT-2 "+name and j["run_id"]==R3_RUN and j["head_sha"]==R3_SHA and j["run_attempt"]==1 and j["status"]=="completed" and j["conclusion"]==status and run["head_sha"]==R3_SHA,"R3 job identity")
    return j
def partial_pass_marker(lines,marker):
    # Match only stdout/stderr in the recorded run phase, never a command,
    # compiler output, metadata or a substring of a diagnostic.
    start=[i for i,l in enumerate(lines) if l=="PHASE run TIMEOUT_S 600"]
    end=[i for i,l in enumerate(lines) if l.startswith('CI_OPT2_COMMAND_RESULT {"phase":"run",')]
    if len(start)!=1 or len(end)!=1 or start[0]>=end[0]:return False
    output=lines[start[0]+1:end[0]]
    if any(l.startswith("ERROR") for l in output):return False
    # Exact original relay log: preceding test printed a literal backslash-n.
    # Do not normalize arbitrary escape sequences or alter hashed bytes.
    joined=r"G21_RUNTIME_MERGE_REDUCED_GEOMETRY_PASS displaced=2\nG21_RELAY_CORE_PASS"
    return marker in output or (marker=="G21_RELAY_CORE_PASS" and joined in output)

def partial_msvc(entry,run):
    # Exact failed producer only. Accept two original completed PASS cases,
    # not a successful group, and never treat the failing third as PASS.
    a,raw,z=zip_pin("r3-msvc-local",R3_RUN)
    j=r3_job(151794113545,"msvc-local","failure",run)
    req(any(s["name"]=="Selected MSVC" and s["conclusion"]=="failure" for s in j["steps"]) and any(s["name"]=="Run actions/upload-artifact@v4" and s["conclusion"]=="success" for s in j["steps"]),"partial group steps")
    m=unique_json(z.read("receipt.json"))
    req(m["run_id"]==R3_RUN and m["job_id"]==j["id"] and m["producer_sha"]==R3_SHA and m["run_attempt"]==1 and m["workflow"]==WORKFLOW and m["repository"]==os.environ["GITHUB_REPOSITORY"] and m["runner"]==j["runner_name"],"partial receipt binding")
    expected=entry["cases"][:3];rows=m["cases"]
    req(len(rows)==3 and [c["case"] for c in rows]==[case_id(x) for x in expected] and [c["case"] for c in rows]==["msvc:tests/v3/test_g21_relay.cpp","msvc:tests/v3/test_rpl0_core.cpp","msvc:tests/v3/test_rpl1_motion.cpp"],"partial ordered prefix")
    logs=set()
    for i,(c,x) in enumerate(zip(rows,expected)):
        req(c["input_fingerprint"]==x["fingerprint"] and c["environment"] is None,"partial input binding")
        name="logs/"+hashlib.sha256(c["case"].encode()).hexdigest()+".txt";logs.add(name)
        data=z.read(name);req(hashlib.sha256(data).hexdigest()==c["log_sha256"],"partial log SHA")
        lines=data.decode("utf-8",errors="replace").splitlines()
        commands=[json.loads(l.removeprefix("COMMAND ")) for l in lines if l.startswith("COMMAND ")]
        phases=[json.loads(l.removeprefix("CI_OPT2_COMMAND_RESULT ")) for l in lines if l.startswith("CI_OPT2_COMMAND_RESULT ")]
        prefix=["cl","/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX","/I","native/src",x["test"]]
        req(commands and commands[0][:len(prefix)]==prefix and len(commands[0])==len(prefix)+2 and commands[0][-2].startswith("/Fe:") and commands[0][-1].startswith("/Fo:"),"partial MSVC original flags")
        if i<2:
            marker=("G21_RELAY_CORE_PASS","RPL0_CORE_GCC_MSVC_FOCAL_PASS")[i]
            req(c["result"]=="PASS" and c["exit_code"]==0 and len(commands)==2 and commands[1]==[commands[0][-2][4:]] and [(p["phase"],p["exit_code"],p["timeout_s"]) for p in phases]==[("compile",0,600),("run",0,600)] and all("error" not in p for p in phases) and partial_pass_marker(lines,marker) and not any(l.startswith("ERROR ") for l in lines),"partial original PASS execution")
        else:
            req(c["result"]=="FAIL" and c["exit_code"]==1 and len(commands)==1 and [(p["phase"],p["exit_code"]) for p in phases]==[("compile",2)] and b"C4127" in data and b"C2220" in data and b"rpl1_motion.hpp(1135)" in data,"preserve specific MSVC failure")
    req(set(z.namelist())==logs|{"receipt.json"},"partial unexpected ZIP members")
    return {"artifact":a["id"],"digest":a["digest"],"job":j["id"],"runner":j["runner_name"],"scope":"R3_AUTHENTICATED_PARTIAL_PASS_ONLY","cases":rows[:2],"preserved_failure":rows[2]}
def prepare():
    plan,old_remaining,accepted=prepare_r3_inputs()
    eq=r4_equivalence()
    run=api(f"actions/runs/{R3_RUN}")
    req(run["id"]==R3_RUN and run["head_sha"]==R3_SHA and run["path"]==WORKFLOW and run["run_attempt"]==1 and run["status"]=="completed" and run["conclusion"]=="failure" and run["repository"]["full_name"]==os.environ["GITHUB_REPOSITORY"],"R3 run binding")
    _,_,z=zip_pin("r3-plan",R3_RUN);previous=unique_json(z.read("plan.json"))
    req(previous["original"]==plan and previous["routing"]==old_remaining and previous["reused"]==accepted,"R3 plan identity")
    _,_,z=zip_pin("r3-verdict",R3_RUN);verdict=unique_json(z.read("receipt.json"))
    req(verdict["head"]==R3_SHA and verdict["source"]==RF1_SOURCE and verdict["covered"]==37 and verdict["functional_required"]==57 and verdict["required"]==59 and verdict["result"]=="BLOCKED" and set(verdict["missing"])=={"msvc-local","previous-support-local"},"R3 verdict")
    entries={e["id"]:e for groups in old_remaining.values() for e in groups}
    for key,jobid in (("causal-gcc-local",151780349223),("gcc-local",151794113361)):
        a,raw,_=zip_pin("r3-"+key,R3_RUN);j=r3_job(jobid,key,"success",run)
        q=authenticate_current(raw,a,j,run,entries[key],WORKFLOW)
        tid,td=PINS["r3-toolchain-"+key];t=api(f"actions/artifacts/{tid}")
        req(t["id"]==tid and t["digest"]=="sha256:"+td,"pinned R3 toolchain")
        q["toolchain"]=authenticate_toolchain(t,j,run,entries[key])
        q["scope"]="R3_AUTHENTICATED_ORIGINAL_EXECUTION";accepted.append(q)
    req(sum(len(x["cases"]) for x in accepted)==37,"R3 coverage")
    accepted.append(partial_msvc(entries["msvc-local"],run))
    # Authenticate the original historical compile failure, not a test result.
    a,_,z=zip_pin("r3-previous-support-local",R3_RUN)
    j=r3_job(151794113678,"previous-support-local","failure",run)
    m=unique_json(z.read("receipt.json"));rows=m["cases"]
    req(m["job_id"]==j["id"] and m["run_id"]==R3_RUN and m["producer_sha"]==R3_SHA and len(rows)==1 and rows[0]["case"]==case_id(entries["previous-support-local"]["cases"][0]) and rows[0]["input_fingerprint"]==entries["previous-support-local"]["cases"][0]["fingerprint"] and rows[0]["result"]=="FAIL","historical failure binding")
    c=rows[0];log=z.read("logs/"+hashlib.sha256(c["case"].encode()).hexdigest()+".txt")
    req(hashlib.sha256(log).hexdigest()==c["log_sha256"] and b"emission_witness" in log and b"relay_hops" in log and b"Wtemplate-body" in log and b"2ca0704d1d5b95e4eb1db03227b28348e75b482a" in log,"historical failure cause")
    done={c["case"] for q in accepted for c in q["cases"]}
    req(len(done)==39 and sum(len(q["cases"]) for q in accepted)==39,"duplicate prior coverage")
    for q in accepted:q["r4_equivalence"]=eq
    remaining={k:[] for k in ("causal","structural","long")}
    for stage,groups in plan["routing"].items():
        for entry in groups:
            rows=[]
            for x in entry["cases"]:
                if case_id(x) in done:continue
                # New execution has new identity, not the old source fingerprint.
                rows.append(dict(x,fingerprint=digest({"original":x["fingerprint"],"r4_compatibility":eq,"head":os.environ["GITHUB_SHA"]})))
            if rows:remaining[stage].append(dict(entry,cases=rows))
    req(not remaining["causal"] and not remaining["structural"] and {e["id"]:len(e["cases"]) for e in remaining["long"]}=={"msvc-local":17,"previous-support-local":1},"R4 remaining inventory")
    return plan,remaining,accepted

def output_plan():
    plan,remaining,accepted=prepare()
    Path("ci-opt2-plan").mkdir(exist_ok=True)
    Path("ci-opt2-plan/plan.json").write_text(json.dumps({"original":plan,"routing":remaining,"reused":accepted},indent=2))
    with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:
        for k,v in remaining.items():
            f.write(k+"="+json.dumps(v,separators=(",",":"))+"\n"+k+"_count="+str(len(v))+"\n")
        f.write("required=59\nblocked=2\nshadow=false\nrecovery=true\n")
    print("RF1_R4_RECOVERY_PLAN original_required=59 authenticated=39 execute=18 benchmark_blocked=2",flush=True)
def authenticate_toolchain(a,j,run,e):
    req(not a["expired"] and a["workflow_run"]["id"]==run["id"],"toolchain artifact origin")
    raw=gh(f"actions/artifacts/{a['id']}/zip")
    req(hashlib.sha256(raw).hexdigest()==a["digest"].removeprefix("sha256:"),"toolchain ZIP digest")
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        req(set(z.namelist())=={"receipt.json","package-integrity.txt"} and len(z.namelist())==2 and z.testzip() is None,"toolchain members")
        m=unique_json(z.read("receipt.json"))
        req(m["result"]=="PASS" and m["network_install"] is False and m["runner"]==j["runner_name"] and m["head"]==run["head_sha"] and m["run"]==str(run["id"]) and m["attempt"]==str(run["run_attempt"]) and m["job_name"]==j["name"],"toolchain receipt binding")
        from ucrt64 import validate_packages,FLAGS
        validate_packages(m["packages"])
        req(m["gcc_version"]=="16.2.0" and m["target"]=="x86_64-w64-mingw32","toolchain version")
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
    result={"source":RF1_SOURCE,"head":run["head_sha"],"run":rid,"attempt":attempt,"required":59,"functional_required":57,"covered":len(cases),"reused":39,"executed":len(cases)-39,"qualified_source":run["head_sha"],"r4_equivalence":r4_equivalence(),"r3_run":R3_RUN,"r3_verdict_artifact":PINS["r3-verdict"],"r3_historical_failure_artifact":PINS["r3-previous-support-local"],"missing":missing,"blocked":plan["blocked"],"receipts":accepted+new,"original_failure_artifact":PINS["failed-gcc"],"result":"CORE_FUNCTIONAL_COMPLETE_BENCHMARKS_BLOCKED" if complete else "BLOCKED"}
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
