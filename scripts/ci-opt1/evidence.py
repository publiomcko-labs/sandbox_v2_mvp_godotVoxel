"""Exact GitHub artifact verification and independent G2e3 archival evaluation."""
import argparse
import hashlib
import io
import json
import os
import re
import time
from pathlib import Path, PurePosixPath
import subprocess
import sys
import zipfile
from native import ENGINE, DLL, SCHEMA, digest, file_map, source_files, sha, require, write_json

REPOSITORY = "publiomcko-labs/sandbox_v2_mvp_godotVoxel"

# Retry only transport failures. Never retry a SHA/CRC/schema/identity mismatch.
# Do not expose gh stderr (redirects can contain short-lived signed URLs).
def gh(path):
    transient = re.compile(r"(?i)(?:\bHTTP (?:429|500|502|503|504)\b|rate limit|"
                           r"timed? ?out|timeout|connection reset|connection refused|"
                           r"temporary failure|unexpected EOF|TLS handshake|"
                           r"network is unreachable|no such host|server misbehaving)")
    for attempt in range(1, 4):
        try:
            p = subprocess.run(["gh", "api", path], stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE, timeout=90)
            if p.returncode == 0:
                return p.stdout
            retry = bool(transient.search(p.stderr.decode("utf-8", errors="replace")))
            reason = "transient network/API error" if retry else "non-retryable GitHub API error"
        except subprocess.TimeoutExpired:
            retry, reason = True, "client timeout"
        if not retry or attempt == 3:
            raise RuntimeError(f"GitHub API failed: {reason}; attempt {attempt}/3")
        print(f"CI_OPT1_API_RETRY attempt={attempt} reason={reason}", flush=True)
        time.sleep(2 ** attempt)
    raise RuntimeError("unreachable retry state")

def archive(artifact, run, revision, expected, conclusion=None, *, authenticated_container_bytes=None):
    require(str(artifact).isdigit() and str(run).isdigit(), "invalid artifact/run ID")
    require(len(expected) == 64 and all(c in "0123456789abcdef" for c in expected), "invalid archive digest")
    # Local-first execution has no Actions identity. Bind directly to this
    # repository unless GitHub Actions supplied the same verified repository.
    repo = os.environ.get("GITHUB_REPOSITORY", REPOSITORY)
    require(repo.lower() == REPOSITORY.lower(), "wrong repository")
    prefix = "/repos/" + repo + "/actions/"
    a = json.loads(gh(prefix + "artifacts/" + str(artifact)))
    w = json.loads(gh(prefix + "runs/" + str(run)))
    require(not a["expired"] and a["workflow_run"]["id"] == int(run), "artifact origin/expiry")
    require(w["head_sha"] == revision, "artifact producer workflow SHA")
    require(conclusion is None or w["conclusion"] == conclusion, "original run disposition mismatch")
    require(a["digest"] == "sha256:" + expected, "GitHub artifact digest mismatch")
    raw = (gh(prefix + "artifacts/" + str(artifact) + "/zip")
           if authenticated_container_bytes is None else authenticated_container_bytes)
    require(hashlib.sha256(raw).hexdigest() == expected, "archive bytes mismatch")
    z = zipfile.ZipFile(io.BytesIO(raw))
    require(z.testzip() is None, "ZIP CRC mismatch")
    names = z.namelist()
    require(len(names) == len(set(names)), "duplicate ZIP members")
    for n in names:
        p = PurePosixPath(n)
        require(not p.is_absolute() and ".." not in p.parts and "\\" not in n and ":" not in n,
                "unsafe ZIP member")
    return z

def read_one(z, name):
    matches = [x for x in z.namelist() if x == name or x.endswith("/" + name)]
    require(len(matches) == 1, "missing/ambiguous ZIP member " + name)
    return z.read(matches[0])

def candidate(args):
    z = archive(args.artifact, args.run, args.publisher, args.digest)
    return candidate_from_archive(args, z)

def candidate_from_archive(args, z):
    """Use an already authenticated archive from archive(); no network calls here."""
    root = Path.cwd()
    consumer = os.environ["GITHUB_SHA"]
    require(os.environ["GITHUB_REF"] == "refs/heads/exp/v3-reservoir-parcels", "wrong branch")
    m = json.loads(read_one(z, "candidate.json"))
    require(m["schema"] == SCHEMA and m["publisher_sha"] == args.publisher
            and m["source_sha"] == m["producer_sha"] and m["consumer_sha"] == args.publisher
            and m["target"] == "template_debug" and m["godot_sha256"] == ENGINE
            and m["performance"] == "NOT_TESTED" and m["pin_promoted"] is False, "candidate manifest")
    require(m["native_inputs"] == file_map(source_files(root, m["producer_sha"])), "producer inputs differ")
    require(m["native_inputs"] == file_map(source_files(root, consumer)), "consumer Native inputs differ")
    require(m["build_base"]["build_driver"] == sha(Path(__file__).with_name("native.py")), "build driver drift")
    require(m["fingerprint"] == digest({"source": m["native_inputs"], "base": m["build_base"],
                                        "api_sha256": m["api_sha256"]}), "fingerprint mismatch")
    members = {}
    for name, h in ((DLL, m["dll_sha256"]), ("extension_api.json", m["api_sha256"])):
        data = read_one(z, name)
        require(hashlib.sha256(data).hexdigest() == h, "candidate member mismatch: " + name)
        members[name] = data
    for name, data in members.items():
        p = root / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    result = {"schema": SCHEMA, "status": "PASS_REUSED", "artifact_id": int(args.artifact),
              "run_id": int(args.run), "archive_sha256": args.digest, "producer_sha": m["producer_sha"],
              "publisher_sha": args.publisher, "consumer_sha": consumer, "fingerprint": m["fingerprint"],
              "dll_sha256": m["dll_sha256"], "api_sha256": m["api_sha256"], "godot_sha256": ENGINE,
              "parser": "NOT_RUN", "physics": "NOT_RUN"}
    write_json(root / "ci-opt1-reuse.json", result)
    print("CI_OPT1_DLL_AUTHENTICATED", json.dumps(result))

def historical():
    revision = "376990e93f67b3db49f525d21582ca6b19198f1a"
    run = 49003086886
    build_digest = "0a6817c3a7478674ef9c8d1ab3ec82f7efde27abf02b9a01d347005edfab6789"
    data_digest = "8f0d4a9b0c71647c04b207fa73debc753b8965d37a31eaa423da5c84c71f92eb"
    build = archive(16630223058, run, revision, build_digest, "failure")
    evidence = archive(16630004993, run, revision, data_digest, "failure")
    raw = read_one(build, "g2e3-native-candidate.json")
    m = json.loads(raw)
    require(m["schema"] == "g2e3_native_unqualified_v1" and m["source_sha"] == revision
            and m["godot_sha256"].lower() == ENGINE
            and m["dll_sha256"].lower() == hashlib.sha256(read_one(build, DLL)).hexdigest(),
            "historical build identity mismatch")
    out = Path("reports/generated/ci-opt1-archival")
    out.mkdir(parents=True, exist_ok=True)
    (out / "manifest.json").write_bytes(raw)
    (out / "OFF").mkdir(exist_ok=True)
    (out / "OFF/metadata.json").write_bytes(read_one(evidence, "OFF/metadata.json"))
    original = json.loads(read_one(evidence, "baseline_screen.json"))
    require(original["status"] == "INSUFFICIENT_BASELINE_OPPORTUNITY", "unexpected original gate")
    checker = subprocess.check_output(["git", "show", revision + ":scripts/g21-r9g-g2e3/check.py"])
    script = out / "original_checker.py"
    script.write_bytes(checker)
    for flag, filename in ((["--screen"], "baseline_screen.json"), ([], "gpu_summary.json")):
        p = subprocess.run([sys.executable, str(script), str(out), str(out / "manifest.json"), *flag])
        require(p.returncode == 2, "historical FAIL disposition changed")
        result = json.loads((out / filename).read_bytes())
        require(result == original, "archival checker result differs from original")
    write_json(out / "reuse-receipt.json", {
        "schema": SCHEMA, "verification": "PASS_REUSED", "physical_result": original["status"],
        "original_action_conclusion": "failure", "original_run_id": run,
        "source_sha": revision, "consumer_sha": os.environ["GITHUB_SHA"],
        "build_artifact_id": 16630223058, "build_archive_sha256": build_digest,
        "evidence_artifact_id": 16630004993, "evidence_archive_sha256": data_digest,
        "checker_sha256": sha(script), "build": "NOT_RUN", "simulation": "NOT_RUN", "checker": "PASS_EXECUTED",
        "pin_promoted": False})
    print("CI_OPT1_ARCHIVAL_CHECKER_PASS_ORIGINAL_FAIL_PRESERVED")

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="mode", required=True)
    c = sub.add_parser("candidate")
    for name in ("artifact", "run", "publisher", "digest"):
        c.add_argument("--" + name, required=True)
    sub.add_parser("historical")
    args = p.parse_args()
    candidate(args) if args.mode == "candidate" else historical()
