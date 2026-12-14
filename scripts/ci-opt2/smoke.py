"""Short operational test; never grants qualification of the general inventory."""
import argparse,hashlib,io,json,os,platform,subprocess,sys,time,zipfile
from pathlib import Path
from plan import digest,Snapshot
from reuse import unique_json
def require(c,m):
    if not c:raise RuntimeError(m)
def gh(p):return subprocess.check_output(["gh","api","repos/"+os.environ["GITHUB_REPOSITORY"]+"/"+p],timeout=60)
def api(p):return json.loads(gh(p))
def entries():
    s=Snapshot(os.environ["GITHUB_SHA"])
    cases={"gcc":["tests/v3/test_rpl0_core.cpp","scripts/ci-opt2/smoke_a.cpp"],
           "msvc":["tests/v3/test_g20_cut_geometry.cpp","scripts/ci-opt2/smoke_b.cpp"],
           "contract":["scripts/ci-opt2/smoke_a.cpp","scripts/ci-opt2/smoke_b.cpp"]}
    result={}
    for lane,paths in cases.items():
        compiler="ucrt64-gcc" if lane=="gcc" else "msvc"
        rows=[]
        for p in paths:
            deps,unknown=s.closure(p)
            rows.append({"group":"smoke-"+lane,"test":p,"fingerprint":digest({"deps":deps,"compiler":compiler,"sha":s.sha,"scope":"SMOKE_ONLY"}),"uncertain":bool(unknown),"baselines":[]})
        result[lane]={"id":lane,"compiler":compiler,"hosted":False,"cases":rows}
    return result
def producer(lane):
    start=time.time()
    name=os.environ["RUNNER_NAME"]
    require(name.startswith("DESKTOP-SAFGO15-cpu-"),"unexpected runner "+name)
    require(os.environ.get("COMPUTERNAME","").upper()=="DESKTOP-SAFGO15","unexpected host")
    info={"lane":lane,"runner":name,"host":os.environ["COMPUTERNAME"],"account":subprocess.check_output(["whoami"],text=True).strip(),
          "temp":os.environ["RUNNER_TEMP"],"workspace":os.environ["GITHUB_WORKSPACE"],"start":start}
    for cmd in (["git","--version"],["gh","--version"],[sys.executable,"--version"],["g++","--version"] if lane=="gcc" else ["cl"]):
        p=subprocess.run(cmd,capture_output=True,text=True,errors="replace",timeout=30)
        print("TOOL",cmd[0],(p.stdout+p.stderr).strip().splitlines()[:3],flush=True)
        if cmd[0]!="cl":require(p.returncode==0,"tool unavailable")
    require(api("actions/runs/"+os.environ["GITHUB_RUN_ID"])["head_sha"]==os.environ["GITHUB_SHA"],"REST SHA")
    # Common dwell ensures overlapping work; not a benchmark.
    time.sleep(25)
    env=dict(os.environ,CI_OPT2_ENTRY=json.dumps(entries()[lane]),CI_OPT2_JOB_NAME="CI-OPT-2 smoke "+lane,CI_OPT2_REUSE_PINS="[]")
    subprocess.run([sys.executable,"scripts/ci-opt2/execute.py"],env=env,check=True)
    info["end"]=time.time()
    Path("ci-opt2-evidence/smoke.json").write_text(json.dumps(info,indent=2))
def consume():
    run=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    r=api(f"actions/runs/{run}");require(r["head_sha"]==os.environ["GITHUB_SHA"] and r["run_attempt"]==attempt,"run identity")
    jobs=api(f"actions/runs/{run}/attempts/{attempt}/jobs?per_page=100")["jobs"]
    arts=api(f"actions/runs/{run}/artifacts?per_page=100")["artifacts"]
    evidence=[]
    for lane,entry in entries().items():
        j=[j for j in jobs if j["name"]=="CI-OPT-2 smoke "+lane]
        a=[a for a in arts if a["name"]==f"ci-opt2-smoke-{lane}-{attempt}" and not a["expired"]]
        require(len(j)==len(a)==1,"missing/ambiguous producer")
        j,a=j[0],a[0]
        require(j["conclusion"]=="success" and j["head_sha"]==r["head_sha"] and j["run_attempt"]==attempt and a["workflow_run"]["id"]==run,"producer status/identity")
        raw=gh(f"actions/artifacts/{a['id']}/zip");sha=hashlib.sha256(raw).hexdigest()
        require(a["digest"]=="sha256:"+sha,"artifact SHA")
        with zipfile.ZipFile(io.BytesIO(raw)) as z:
            names=z.namelist();require(len(names)==len(set(names)) and z.testzip() is None,"ZIP CRC/ambiguity")
            m=unique_json(z.read("receipt.json"));s=unique_json(z.read("smoke.json"))
            require(m["run_id"]==run and m["run_attempt"]==attempt and m["job_id"]==j["id"] and m["producer_sha"]==r["head_sha"] and m["runner"]==j["runner_name"]==s["runner"],"manifest binding")
            require(m["repository"]==os.environ["GITHUB_REPOSITORY"] and m["workflow"]==".github/workflows/g21-ci-opt2-smoke.yml","manifest scope")
            expected={x["group"]+":"+x["test"]:x["fingerprint"] for x in entry["cases"]}
            def verify(cases):
                require(len(cases)==len(expected) and len({c["case"] for c in cases})==len(expected),"missing/duplicate cases")
                for c in cases:
                    require(expected.get(c["case"])==c["input_fingerprint"] and c["result"]=="PASS" and c["exit_code"]==0,"case result/identity")
                    p="logs/"+hashlib.sha256(c["case"].encode()).hexdigest()+".txt"
                    require(hashlib.sha256(z.read(p)).hexdigest()==c["log_sha256"],"case log SHA")
            verify(m["cases"])
            for bad in (m["cases"][:-1],m["cases"]+[m["cases"][0]], [dict(m["cases"][0],result="FAIL")]+m["cases"][1:]):
                try:verify(bad)
                except RuntimeError:pass
                else:raise RuntimeError("invalid coverage accepted")
            expected_names={"receipt.json","smoke.json"}|{"logs/"+hashlib.sha256(c.encode()).hexdigest()+".txt" for c in expected}
            require(set(names)==expected_names,"unexpected member")
            evidence.append(dict(s,artifact=a["id"],digest=sha,job=j["id"],cases=m["cases"]))
    require(len({x["runner"] for x in evidence})==3 and len({x["workspace"].lower() for x in evidence})==3 and len({x["temp"].lower() for x in evidence})==3 and len({x["account"].lower() for x in evidence})==3,"runner isolation not proved")
    overlap=min(x["end"] for x in evidence)-max(x["start"] for x in evidence)
    require(overlap>0,"no three-way overlap")
    Path("smoke-verdict").mkdir(exist_ok=True)
    Path("smoke-verdict/result.json").write_text(json.dumps({"scope":"SMOKE_ONLY","run":run,"overlap_s":overlap,"evidence":evidence},indent=2))
    print("CI_OPT2_SMOKE_AUTHENTICATED",len(evidence),round(overlap,3),"seconds overlap",flush=True)
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("lane",choices=["gcc","msvc","contract","consume"]);a=p.parse_args()
    consume() if a.lane=="consume" else producer(a.lane)
