"""Stage transport for the unchanged G2e3 scenario. No physics in this module."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
from native import ENGINE, DLL, SCHEMA, digest, file_map, git, require, sha, source_files, write_json
from evidence import archive, read_one, gh

CHECKER = "scripts/g21-r9g-g2e3/check.py"
HARNESS = "scripts/g21-r9g-g2e3/native_pair.gd"
FILES = ("g2e3-native-candidate.json", "ci-opt1-reuse.json", "baseline_screen.json",
         "OFF/metadata.json", "OFF/stdout.txt", "OFF/stderr.txt")
ON = ("ON/metadata.json", "ON/stdout.txt", "ON/stderr.txt")

def seal(root):
    m = json.loads((root / FILES[0]).read_bytes())
    build = json.loads((root / FILES[1]).read_bytes())
    screen = json.loads((root / FILES[2]).read_bytes())
    rev = os.environ["GITHUB_SHA"]
    require(m["source_sha"] == build["producer_sha"] == build["consumer_sha"] == rev, "G2e3 requires exact source")
    require(screen["status"] in ("BASELINE_OPPORTUNITY_PASS", "INSUFFICIENT_BASELINE_OPPORTUNITY"), "invalid baseline")
    names = FILES + (ON if screen["status"] == "BASELINE_OPPORTUNITY_PASS" else ())
    require(all((root / n).is_file() for n in names), "incomplete collection")
    write_json(root / "collection-receipt.json", {
        "schema": "ci-opt1-g2e3-collection-v1", "source_sha": rev,
        "checker_sha256": sha(CHECKER), "harness_sha256": sha(HARNESS),
        "baseline": screen["status"], "files": {n: sha(root / n) for n in names},
        "native": build, "physical_qualification": "NOT_RUN"})
    print("CI_OPT1_COLLECTION_SEALED", screen["status"])

def evaluate(args):
    z = archive(args.artifact, args.run, args.publisher, args.digest)
    jobs = json.loads(gh("/repos/" + os.environ["GITHUB_REPOSITORY"] + "/actions/runs/" + str(args.run) + "/jobs"))["jobs"]
    for required in ("core-preflight", "collect"):
        require(any(j["name"].split(" / ")[-1] == required and j["conclusion"] == "success" for j in jobs), "missing successful " + required)
    rec = json.loads(read_one(z, "collection-receipt.json"))
    require(rec["schema"] == "ci-opt1-g2e3-collection-v1" and rec["source_sha"] == args.publisher,
            "collection source mismatch")
    require(rec["baseline"] in ("BASELINE_OPPORTUNITY_PASS", "INSUFFICIENT_BASELINE_OPPORTUNITY"),
            "collection baseline status")
    names = FILES + (ON if rec["baseline"] == "BASELINE_OPPORTUNITY_PASS" else ())
    require(set(rec["files"]) == set(names), "collection file contract mismatch")
    out = Path("reports/generated/ci-opt1-g2e3-evaluation")
    out.mkdir(parents=True, exist_ok=True)
    for n in names:
        data = read_one(z, n)
        require(hashlib.sha256(data).hexdigest() == rec["files"][n], "collection member mismatch")
        p = out / n
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    b = rec["native"]
    require(b == json.loads((out / FILES[1]).read_bytes()), "build receipt mismatch")
    require(b["producer_sha"] == b["consumer_sha"] == b["publisher_sha"] == rec["source_sha"], "G2e3 source identity")
    build = archive(b["artifact_id"], b["run_id"], b["publisher_sha"], b["archive_sha256"], "success")
    m = json.loads(read_one(build, "candidate.json"))
    require(m["schema"] == SCHEMA and m["source_sha"] == rec["source_sha"]
            and m["native_inputs"] == file_map(source_files(Path.cwd(), rec["source_sha"]))
            and m["fingerprint"] == b["fingerprint"]
            and m["fingerprint"] == digest({"source": m["native_inputs"], "base": m["build_base"],
                                           "api_sha256": m["api_sha256"]}), "build fingerprint mismatch")
    require(hashlib.sha256(read_one(build, DLL)).hexdigest() == m["dll_sha256"] == b["dll_sha256"]
            and hashlib.sha256(read_one(build, "extension_api.json")).hexdigest() == m["api_sha256"]
            and m["godot_sha256"] == ENGINE, "build bytes mismatch")
    original = json.loads((out / FILES[0]).read_bytes())
    require(original["source_sha"] == rec["source_sha"] and original["dll_sha256"].lower() == m["dll_sha256"]
            and original["godot_sha256"].lower() == ENGINE, "original gate manifest mismatch")
    for name, expected in ((CHECKER, rec["checker_sha256"]), (HARNESS, rec["harness_sha256"])):
        raw = git(Path.cwd(), "show", rec["source_sha"] + ":" + name)
        require(hashlib.sha256(raw).hexdigest() == expected.lower(), "scenario/checker drift")
        if name == CHECKER:
            (out / "original_checker.py").write_bytes(raw)
    p = subprocess.run([sys.executable, str(out / "original_checker.py"), str(out), str(out / FILES[0])])
    result = json.loads((out / "gpu_summary.json").read_bytes())
    write_json(out / "evaluation-receipt.json", {
        "schema": "ci-opt1-g2e3-evaluation-v1", "collection_artifact_id": int(args.artifact),
        "collection_run_id": int(args.run), "collection_archive_sha256": args.digest,
        "source_sha": rec["source_sha"], "consumer_sha": os.environ["GITHUB_SHA"],
        "native": b, "checker_sha256": rec["checker_sha256"], "build": "NOT_RUN",
        "simulation": "NOT_RUN", "checker": "PASS_EXECUTED" if p.returncode == 0 else "FAIL",
        "physical_result": result["status"], "original_exit_code": p.returncode})
    return p.returncode

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="mode", required=True)
    s = sub.add_parser("seal")
    s.add_argument("root", type=Path)
    e = sub.add_parser("evaluate")
    for name in ("artifact", "run", "publisher", "digest"):
        e.add_argument("--" + name, required=True)
    a = p.parse_args()
    if a.mode == "seal":
        seal(a.root)
    else:
        sys.exit(evaluate(a))
