"""Independent consumer for exact current-run material coverage.
Local environment is mutable: authenticate evidence, not generic cross-run reuse.
"""
import hashlib,io,json,os,zipfile
from pathlib import Path
from rest import gh
from reuse import unique_json
from decision import find_prior
def req(c,m):
    if not c:raise RuntimeError(m)
def api(p):return json.loads(gh(p))
def authenticate_current(raw,artifact,job,run,entry,workflow):
    req(not artifact["expired"] and artifact["workflow_run"]["id"]==run["id"],"artifact origin")
    req(hashlib.sha256(raw).hexdigest()==artifact["digest"].removeprefix("sha256:"),"artifact digest")
    req(job["run_id"]==run["id"] and job["head_sha"]==run["head_sha"] and job["run_attempt"]==run["run_attempt"] and job["status"]=="completed" and job["conclusion"]=="success","job identity/status")
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        names=z.namelist();req(len(names)==len(set(names)) and z.testzip() is None,"ZIP ambiguity/CRC")
        m=unique_json(z.read("receipt.json"))
        req(m["run_id"]==run["id"] and m["run_attempt"]==run["run_attempt"] and m["job_id"]==job["id"] and m["producer_sha"]==run["head_sha"] and m["workflow"]==workflow and m["repository"]==os.environ["GITHUB_REPOSITORY"] and m["runner"]==job["runner_name"],"manifest binding")
        expected={x["group"]+":"+x["test"]:x["fingerprint"] for x in entry["cases"]}
        cases=m["cases"];req(len(cases)==len(expected) and len({c["case"] for c in cases})==len(expected),"incomplete/duplicate cases")
        logs=set()
        for c in cases:
            req(expected.get(c["case"])==c["input_fingerprint"] and c["result"]=="PASS" and c["exit_code"]==0,"not original case PASS")
            name="logs/"+hashlib.sha256(c["case"].encode()).hexdigest()+".txt";logs.add(name)
            req(hashlib.sha256(z.read(name)).hexdigest()==c["log_sha256"],"log SHA")
        req(set(names)==logs|{"receipt.json"},"unexpected ZIP members")
    return {"artifact":artifact["id"],"digest":artifact["digest"],"job":job["id"],"runner":job["runner_name"],"cases":cases}
def main():
    from operational import make_operational,route_compact,ROOT
    run_id=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    run=api(f"actions/runs/{run_id}")
    req(run["head_sha"]==os.environ["GITHUB_SHA"] and run["run_attempt"]==attempt,"consumer SHA")
    if not (ROOT/"anchor.json").exists():
        print("CI_OPT2_SHADOW_NOT_EVALUATED");return
    plan=route_compact(make_operational(run["head_sha"],json.loads((ROOT/"anchor.json").read_text())))
    jobs=api(f"actions/runs/{run_id}/attempts/{attempt}/jobs?per_page=100")["jobs"]
    arts=api(f"actions/runs/{run_id}/artifacts?per_page=100")["artifacts"]
    all_receipts=[];missing=[]
    for v in plan["routing"].values():
        for entry in v:
            j=[j for j in jobs if j["name"]=="CI-OPT-2 "+entry["id"]]
            a=[a for a in arts if a["name"]==f"ci-opt2-{entry['id']}-{attempt}" and not a["expired"]]
            if len(j)!=1 or len(a)!=1 or j[0]["conclusion"]!="success":
                missing.append(entry["id"]);continue
            all_receipts.append(authenticate_current(gh(f"actions/artifacts/{a[0]['id']}/zip"),a[0],j[0],run,entry,".github/workflows/g21-ci-opt2-gate.yml"))
    covered=sum(len(r["cases"]) for r in all_receipts)
    verdict={"run":run_id,"attempt":attempt,"head":run["head_sha"],"anchor":plan["anchor_policy"],"required":plan["required"],
             "decision_key":plan["decision_key"],"covered":covered,"blocked":plan["blocked"],"missing":missing,"receipts":all_receipts,
             "result":"COMPLETE" if covered==plan["required"] and not missing and not plan["blocked"] else "BLOCKED"}
    prior=find_prior(plan,run) if verdict["result"]=="COMPLETE" else None
    if prior:
        verdict["authenticated_duplicate_decision"]=prior
        print("CI_OPT2_DUPLICATE_DECISION_AUTHENTICATED",prior["producer_run"],flush=True)
    Path("ci-opt2-verdict").mkdir(exist_ok=True);Path("ci-opt2-verdict/receipt.json").write_text(json.dumps(verdict,indent=2))
    print("CI_OPT2_MATERIAL_COVERAGE",covered,plan["required"],verdict["result"],flush=True)
    req(verdict["result"]=="COMPLETE","required cases missing/blocked")
    if not covered:print("CI_OPT2_NOT_AFFECTED_NOT_A_PASS")
if __name__=="__main__":main()
