"""Validate an independently pinned artifact; never derive expected identity from ZIP."""
import hashlib
import io
import json
import re
import zipfile

def unique_json(data):
    def pairs(items):
        out={}
        for k,v in items:
            if k in out:
                raise ValueError("duplicate JSON key")
            out[k]=v
        return out
    return json.loads(data,object_pairs_hook=pairs)

def authenticate(blob, artifact, run, job, expected):
    """Metadata MUST be fetched from authenticated GitHub API, not the artifact.
    Expected producer identifiers, digest, workflow, case and complete environment
    identity MUST come from an independent trusted pin. No metadata-only reuse."""
    if not isinstance(expected.get("environment"),str) or not re.fullmatch("[0-9a-f]{64}",expected["environment"]):
        raise ValueError("complete environment fingerprint absent")
    for key in ("artifact_id","run_id","job_id","producer_sha","workflow","repository","digest","case","input_fingerprint","environment"):
        if not expected.get(key):
            raise ValueError("missing independent pin: "+key)
    if (artifact.get("id")!=expected["artifact_id"] or artifact.get("expired") is not False
        or artifact.get("workflow_run",{}).get("id")!=expected["run_id"]
        or artifact.get("digest")!="sha256:"+expected["digest"]):
        raise ValueError("artifact identity/expiry")
    if (run.get("id")!=expected["run_id"] or run.get("head_sha")!=expected["producer_sha"]
        or run.get("path")!=expected["workflow"] or run.get("conclusion")!="success"
        or run.get("status")!="completed" or run.get("repository",{}).get("full_name")!=expected["repository"]):
        raise ValueError("producer run identity/status")
    if (job.get("id")!=expected["job_id"] or job.get("run_id")!=expected["run_id"]
        or job.get("head_sha")!=expected["producer_sha"] or job.get("conclusion")!="success"
        or job.get("status")!="completed" or job.get("run_attempt")!=run.get("run_attempt")):
        raise ValueError("producer job identity/status")
    if hashlib.sha256(blob).hexdigest()!=expected["digest"]:
        raise ValueError("ZIP SHA256")
    with zipfile.ZipFile(io.BytesIO(blob)) as z:
        if z.namelist()!=["receipt.json"] or z.testzip() is not None:
            raise ValueError("ZIP member ambiguity or CRC")
        receipt=unique_json(z.read("receipt.json"))
    for k in ("run_id","job_id","producer_sha","workflow","repository","case","input_fingerprint","environment"):
        if receipt.get(k)!=expected[k]:
            raise ValueError("receipt mismatch: "+k)
    if receipt.get("result")!="PASS" or receipt.get("exit_code")!=0:
        raise ValueError("individual result not PASS")
    return {"disposition":"AUTHENTICATED_REUSE","receipt":receipt,"artifact_id":expected["artifact_id"],"digest":expected["digest"]}
