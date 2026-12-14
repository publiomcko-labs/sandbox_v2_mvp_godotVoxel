"""Dedupe decisions, not mutable-local toolchain test results.
Persistent artifact + REST producer binding. Absence, failure or expiry => evaluate.
"""
import hashlib,io,json,os,zipfile
from rest import gh
from reuse import unique_json
def api(p):return json.loads(gh(p))
def find_prior(plan,run):
    if plan["required"]!=0:return None # no generic local environment reuse
    runs=api("actions/workflows/g21-ci-opt2-gate.yml/runs?branch=exp%2Fv3-reservoir-parcels&status=success&per_page=12")["workflow_runs"]
    for r in runs:
        if r["id"]==run["id"] or r["path"]!=".github/workflows/g21-ci-opt2-gate.yml" or r["conclusion"]!="success" or r["status"]!="completed":continue
        try:
            arts=api(f"actions/runs/{r['id']}/artifacts?per_page=100")["artifacts"]
            a=[a for a in arts if a["name"]==f"ci-opt2-verdict-{r['run_attempt']}" and not a["expired"]]
            if len(a)!=1:continue
            a=a[0]
            if a["workflow_run"]["id"]!=r["id"]:continue
            raw=gh(f"actions/artifacts/{a['id']}/zip")
            if a["digest"]!="sha256:"+hashlib.sha256(raw).hexdigest():continue
            with zipfile.ZipFile(io.BytesIO(raw)) as z:
                if z.namelist()!=["receipt.json"] or z.testzip() is not None:continue
                v=unique_json(z.read("receipt.json"))
            if (v.get("run"),v.get("attempt"),v.get("head"),v.get("anchor"),v.get("decision_key"),v.get("required"),v.get("covered"),v.get("result"))!=(r["id"],r["run_attempt"],r["head_sha"],plan["anchor_policy"],plan["decision_key"],0,0,"COMPLETE"):continue
            if v.get("blocked") or v.get("missing") or v.get("receipts"):continue
            jobs=api(f"actions/runs/{r['id']}/attempts/{r['run_attempt']}/jobs?per_page=100")["jobs"]
            matches=[j for j in jobs if j["name"]=="disposition" and j["conclusion"]=="success" and j["status"]=="completed" and j["head_sha"]==r["head_sha"]]
            if len(matches)!=1:continue
            return {"producer_run":r["id"],"producer_attempt":r["run_attempt"],"producer_job":matches[0]["id"],"producer_sha":r["head_sha"],"artifact":a["id"],"digest":a["digest"],"scope":"NOT_AFFECTED_DECISION_ONLY"}
        except (OSError,ValueError,KeyError,RuntimeError,zipfile.BadZipFile):
            continue
    return None
