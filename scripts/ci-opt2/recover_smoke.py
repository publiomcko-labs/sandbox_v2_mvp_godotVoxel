"""Recover only the GCC smoke lane. Prior MSVC results remain original evidence."""
import hashlib,io,json,os,zipfile
from datetime import datetime
from pathlib import Path
from plan import Snapshot
from smoke import entries,api,gh,require
from reuse import unique_json
OLD_RUN=49287308335
OLD_SHA="e321a9137576c2878d7b69eecf1772b50be2ecf3"
PINS={
"msvc":(151645296515,16751378509,"fb56ca28c25d8fcd945ea5bc5ee0f09e14cdcec24e7969c4a8b1b5b79737f900"),
"contract":(151645297017,16750244218,"32cf3eb7356448412c804fb0cceaf8647668b77d61b36283a168df8a1e2ca43b")}
def timestamp(s):return datetime.fromisoformat(s.replace("Z","+00:00")).timestamp()
def consume():
    current=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    old=api(f"actions/runs/{OLD_RUN}");new=api(f"actions/runs/{current}")
    require(old["head_sha"]==OLD_SHA and old["conclusion"]=="failure" and new["head_sha"]==os.environ["GITHUB_SHA"],"run identity")
    oldjobs=api(f"actions/runs/{OLD_RUN}/attempts/1/jobs?per_page=100")["jobs"]
    routed=[j for j in oldjobs if j["name"].startswith("CI-OPT-2 smoke ")]
    require(len(routed)==3 and len({j["runner_name"] for j in routed})==3 and all(j["runner_name"].startswith("DESKTOP-SAFGO15-cpu-") for j in routed),"three runners not proven")
    overlap=min(timestamp(j["completed_at"]) for j in routed)-max(timestamp(j["started_at"]) for j in routed)
    require(overlap>0,"no simultaneous job interval")
    results=[]
    for lane in ("msvc","contract","gcc"):
        prior=lane!="gcc";run=old if prior else new;rid=run["id"];sha=run["head_sha"]
        if prior:
            job_id,artifact_id,pin=PINS[lane]
            j=api(f"actions/jobs/{job_id}");a=api(f"actions/artifacts/{artifact_id}")
            require(a["digest"]=="sha256:"+pin,"independent pin mismatch")
        else:
            jobs=api(f"actions/runs/{rid}/attempts/{attempt}/jobs?per_page=100")["jobs"]
            arts=api(f"actions/runs/{rid}/artifacts?per_page=100")["artifacts"]
            j=[j for j in jobs if j["name"]=="CI-OPT-2 smoke gcc"]
            a=[a for a in arts if a["name"]==f"ci-opt2-smoke-gcc-{attempt}" and not a["expired"]]
            require(len(j)==len(a)==1,"missing/ambiguous GCC evidence");j,a=j[0],a[0]
        require(j["run_id"]==rid and j["head_sha"]==sha and j["status"]=="completed" and j["conclusion"]=="success" and j["run_attempt"]==run["run_attempt"],"job binding/status")
        require(not a["expired"] and a["workflow_run"]["id"]==rid,"artifact binding")
        raw=gh(f"actions/artifacts/{a['id']}/zip");d=hashlib.sha256(raw).hexdigest()
        require(a["digest"]=="sha256:"+d,"ZIP digest")
        entry=entries(sha)[lane]
        if prior:
            x,y=Snapshot(sha),Snapshot(new["head_sha"])
            for row in entry["cases"]:
                require(x.closure(row["test"])==y.closure(row["test"]),"prior smoke source changed")
        with zipfile.ZipFile(io.BytesIO(raw)) as z:
            names=z.namelist();require(len(names)==len(set(names)) and z.testzip() is None,"CRC/ambiguity")
            m=unique_json(z.read("receipt.json"));s=unique_json(z.read("smoke.json"))
            wf=".github/workflows/g21-ci-opt2-smoke.yml" if prior else ".github/workflows/g21-ci-opt2-smoke-recovery.yml"
            require(m["run_id"]==rid and m["run_attempt"]==run["run_attempt"] and m["job_id"]==j["id"] and m["producer_sha"]==sha and m["workflow"]==wf and m["repository"]==os.environ["GITHUB_REPOSITORY"] and m["runner"]==j["runner_name"]==s["runner"],"manifest binding")
            expected={x["group"]+":"+x["test"]:x["fingerprint"] for x in entry["cases"]}
            def verify(rows):
                require(len(rows)==len(expected) and len({x["case"] for x in rows})==len(expected),"coverage missing/duplicate")
                for c in rows:
                    require(expected.get(c["case"])==c["input_fingerprint"] and c["result"]=="PASS" and c["exit_code"]==0,"case identity/status")
                    p="logs/"+hashlib.sha256(c["case"].encode()).hexdigest()+".txt"
                    require(hashlib.sha256(z.read(p)).hexdigest()==c["log_sha256"],"log hash")
            verify(m["cases"])
            for bad in (m["cases"][:-1],m["cases"]+[m["cases"][0]], [dict(m["cases"][0],result="FAIL")]+m["cases"][1:]):
                try:verify(bad)
                except RuntimeError:pass
                else:raise RuntimeError("invalid coverage accepted")
            require(set(names)=={"receipt.json","smoke.json"}|{"logs/"+hashlib.sha256(c.encode()).hexdigest()+".txt" for c in expected},"unexpected ZIP members")
            results.append(dict(s,artifact=a["id"],digest=d,run=rid,job=j["id"],cases=m["cases"],source=sha,scope="SMOKE_ONLY"))
    require(results[0]["account"].lower()!=results[1]["account"].lower() and results[0]["temp"].lower()!=results[1]["temp"].lower() and results[0]["workspace"].lower()!=results[1]["workspace"].lower(),"prior MSVC isolation")
    Path("smoke-verdict").mkdir(exist_ok=True)
    Path("smoke-verdict/result.json").write_text(json.dumps({"scope":"SMOKE_ONLY","original_run":OLD_RUN,"consumer_run":current,"three_job_overlap_s":overlap,"original_gcc_failure_preserved":True,"evidence":results},indent=2))
    print("CI_OPT2_RECOVERY_AUTHENTICATED",len(results),"original three-job overlap",overlap,"seconds; no generic PASS",flush=True)
if __name__=="__main__":consume()
