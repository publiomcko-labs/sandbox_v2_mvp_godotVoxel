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

def verify_producer(blob, artifact, run, job, expected):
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

def authenticate(blob, artifact, run, job, expected):
    verify_producer(blob, artifact, run, job, expected)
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

def authenticate_group(blob,artifact,run,job,expected):
    verify_producer(blob,artifact,run,job,expected)
    with zipfile.ZipFile(io.BytesIO(blob)) as z:
        names=z.namelist()
        if len(names)!=len(set(names)) or z.testzip() is not None or "receipt.json" not in names:
            raise ValueError("ZIP ambiguity/CRC")
        manifest=unique_json(z.read("receipt.json"))
        for k in ("run_id","job_id","producer_sha","workflow","repository"):
            if manifest.get(k)!=expected[k]:raise ValueError("manifest mismatch:"+k)
        cases=manifest["cases"];keys=[c["case"] for c in cases]
        if len(keys)!=len(set(keys)):raise ValueError("duplicate case")
        found=[c for c in cases if c["case"]==expected["case"]]
        if len(found)!=1:raise ValueError("case missing")
        c=found[0]
        for k in ("input_fingerprint","environment"):
            if c.get(k)!=expected[k]:raise ValueError("case mismatch:"+k)
        if c["result"]!="PASS" or c["exit_code"]!=0:raise ValueError("not original PASS")
        member="logs/"+hashlib.sha256(c["case"].encode()).hexdigest()+".txt"
        if names.count(member)!=1 or hashlib.sha256(z.read(member)).hexdigest()!=c.get("log_sha256"):
            raise ValueError("case log identity")
        if any(n!="receipt.json" and not re.fullmatch(r"logs/[0-9a-f]{64}\.txt",n) for n in names):raise ValueError("unexpected member")
        return {"disposition":"AUTHENTICATED_REUSE","receipt":c,"artifact_id":expected["artifact_id"],"digest":expected["digest"]}
