"""Recover CI-OPT-1 receipts and unfinished negatives; no build/runner cache access."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time
import types
from unittest.mock import patch

import native as n
import evidence as e
from closure import expect_rejected, synthetic_commit

FIRST = (16641407128, 49031057972, "7bc38bb3cb02d4ff3d6e410b3302d7d060ad8bcc",
         "692a75fb6ff879f0d8289cce0ae272fd507a3561751a8bb53bb2e2d8a5f83618", "success")
PARTIAL = (16641606876, 49031080073, "f6ff98c4b4a92c2571bfb0de91c2017538c40007",
           "e0a0417fe2d06977a8d9e63df2f2c692df6303481b95edec64e555e4dd865f03", "failure")

ENVELOPE = (16648209792, 49049506555, "73e9ca8fc5619d6f52e3d6932c8e69fd6f4a495c",
            "f04b0a97bf508d4371c48f0102503c1a461e7565b45cbcf195bb68707ef710ca", "failure")

def read(z, name):
    return json.loads(e.read_one(z, name).decode("utf-8-sig"))

def check_retry_contract():
    good = subprocess.CompletedProcess([], 0, b"valid bytes", b"")
    transient = subprocess.CompletedProcess([], 1, b"", b"dial tcp: i/o timeout")
    fatal = subprocess.CompletedProcess([], 1, b"", b"HTTP 404: Not Found")
    with patch.object(e.subprocess, "run", side_effect=[transient, good]) as run, patch.object(e.time, "sleep"):
        n.require(e.gh("/fixture") == b"valid bytes" and run.call_count == 2, "transient retry contract")
    for failure, count in ((fatal, 1), (transient, 3)):
        with patch.object(e.subprocess, "run", return_value=failure) as run, patch.object(e.time, "sleep"):
            try:
                e.gh("/fixture")
            except RuntimeError:
                n.require(run.call_count == count, "retry bound violated")
            else:
                raise RuntimeError("network failure accepted")
    # Digest errors remain outside the transport retry. A bad ZIP must fail, not fetch again.
    a = {"expired": False, "workflow_run": {"id": 2}, "digest": "sha256:" + "a"*64}
    w = {"head_sha": "b"*40, "conclusion": "success"}
    with patch.object(e, "gh", side_effect=[json.dumps(a).encode(), json.dumps(w).encode(), b"corrupt"]) as gh:
        try:
            e.archive(1, 2, "b"*40, "a"*64, "success")
        except RuntimeError as ex:
            n.require(str(ex) == "archive bytes mismatch" and gh.call_count == 3, "integrity retry contract")
        else:
            raise RuntimeError("corrupt archive accepted")
    print("CI_OPT1_RETRY_CONTRACT_PASS")
    return "PASS_EXECUTED"

def log_evidence():
    repo = os.environ["GITHUB_REPOSITORY"]
    prefix = "/repos/" + repo + "/actions/"
    j = json.loads(e.gh(prefix + "jobs/150819221828"))
    n.require(j["run_id"] == PARTIAL[1] and j["conclusion"] == "failure"
              and j["runner_name"] == "DESKTOP-SAFGO15", "prior job identity")
    by_name = {s["name"]: s for s in j["steps"]}
    for name in ("Place ignored sentinel before destructive checkout", "Run actions/checkout@v4",
                 "Prove workspace cleanup", "Run actions/upload-artifact@v4"):
        # There are two upload steps with the same name; use explicit number below.
        if name != "Run actions/upload-artifact@v4":
            n.require(by_name[name]["conclusion"] == "success", "prior step not successful: " + name)
    step = by_name["Run approved production build path and isolated closure fixtures"]
    n.require(step["conclusion"] == "failure" and any(s["number"] == 9 and s["conclusion"] == "success"
              for s in j["steps"]), "prior failure/upload receipt")
    # The Actions token cannot read historical job logs in this repository.
    # Use the exact selected markers inspected independently via the GitHub connector.
    # Reconcile them against authenticated original ZIP receipts below and live job metadata.
    log = json.loads(Path("scripts/ci-opt1/closure-original-log-receipt.json").read_bytes())
    n.require(log["schema"] == "ci-opt1-connector-log-extract-v1" and log["job_id"] == j["id"]
              and log["run_id"] == PARTIAL[1] and log["failed_artifact_id"] == FIRST[0]
              and log["original_failure"] == "TRANSIENT_ARTIFACT_DOWNLOAD_TIMEOUT", "log receipt identity")
    n.require(log["sentinel_before"] < log["git_clean"] < log["sentinel_after"], "checkout marker order")
    log.update(job_started_at=j["started_at"], job_completed_at=j["completed_at"],
               original_step_started_at=step["started_at"], original_step_completed_at=step["completed_at"])
    return log


def exact_archive_policy(a, b):
    # Git archive applies core.autocrlf to text files. Reproduce the exact producer
    # bytes, never normalize or waive hashes. The same policy must match both
    # original commits and the present consumer; raw Git inputs must also agree.
    p, q = read(a, "candidate.json"), read(b, "candidate.json")
    root = Path.cwd()
    rev = os.environ["GITHUB_SHA"]
    n.require(not n.git(root, "diff", "--name-only", FIRST[2], PARTIAL[2], "--", *n.INPUTS).strip()
              and not n.git(root, "diff", "--name-only", PARTIAL[2], rev, "--", *n.INPUTS).strip(),
              "raw tracked Native inputs changed")
    matches, diagnostics = [], {}
    for autocrlf, eol in (("false", "lf"), ("true", "crlf")):
        os.environ.update(GIT_CONFIG_COUNT="2", GIT_CONFIG_KEY_0="core.autocrlf",
                          GIT_CONFIG_VALUE_0=autocrlf, GIT_CONFIG_KEY_1="core.eol",
                          GIT_CONFIG_VALUE_1=eol)
        maps = [n.file_map(n.source_files(root, x)) for x in (FIRST[2], PARTIAL[2], rev)]
        expected = [p["native_inputs"], q["native_inputs"], q["native_inputs"]]
        diffs = [sorted(k for k in set(m)|set(z) if m.get(k)!=z.get(k)) for m,z in zip(maps,expected)]
        diagnostics[autocrlf] = {"mismatch_counts": [len(d) for d in diffs], "examples": [d[:4] for d in diffs]}
        if not any(diffs):
            matches.append((autocrlf,eol))
    print("CI_OPT1_EXACT_ARCHIVE_POLICY", json.dumps(diagnostics), flush=True)
    n.require(bool(matches), "no exact producer archive byte policy matches")
    autocrlf,eol = matches[0]
    os.environ.update(GIT_CONFIG_VALUE_0=autocrlf, GIT_CONFIG_VALUE_1=eol)
    return {"core.autocrlf": autocrlf, "core.eol": eol, "exact_byte_match": True,
            "raw_git_diff_empty": True, "diagnostics": diagnostics}

def reconcile(a, b, log):
    first, partial = read(a, "closure.json"), read(b, "closure.json")
    p, q = read(a, "candidate.json"), read(b, "candidate.json")
    original_reuse = read(b, "cross-commit-reuse.json")
    n.require(first["mode"] == "initialize" and partial["mode"] == "verify", "closure modes")
    for rec, art, m, z in ((first, FIRST, p, a), (partial, PARTIAL, q, b)):
        n.require(rec["revision"] == art[2] == m["publisher_sha"] and rec["run_id"] == str(art[1])
                  and rec["runner"] == "DESKTOP-SAFGO15" and rec["build"] == read(z, "metrics.json")
                  and rec["build"]["namespace"] == "production" and rec["physics"] == rec["parser"] == "NOT_RUN",
                  "closure identity")
        n.require(m["producer_sha"] == rec["producer_sha"] == m["source_sha"] and
                  rec["fingerprint"] == m["fingerprint"] == rec["build"]["candidate"] and
                  rec["dll_sha256"] == m["dll_sha256"], "candidate/closure identity")
        for name, field in ((n.DLL, "dll_sha256"), ("extension_api.json", "api_sha256")):
            n.require(hashlib.sha256(e.read_one(z, name)).hexdigest() == m[field], "archived member mismatch")
        n.require(m["native_inputs"] == n.file_map(n.source_files(Path.cwd(), art[2])),
                  "archived consumer input mismatch")
        n.require(m["build_base"]["build_driver"] == n.sha(Path(n.__file__)), "approved driver drift")
        n.require(m["fingerprint"] == n.digest({"source": m["native_inputs"], "base": m["build_base"],
                                                "api_sha256": m["api_sha256"]}), "fingerprint mismatch")
    n.require(first["cache_key"] == partial["cache_key"] == n.digest(p["build_base"])
              and first["slot"] == partial["slot"], "persistent slot/key mismatch")
    n.require(first["receipt_sha256_after"] == partial["cache_validations"][0]["receipt_sha256_before"],
              "receipt continuity failed")
    n.require(len(partial["cache_validations"]) == 2 and all(v["hit"] for v in partial["cache_validations"])
              and partial["build"]["cache_hit"] is True and first["cache_validations"][-1]["hit"],
              "production cache hit not proved")
    n.require(all(partial["build"]["build"][k] == 0 for k in ("cpp_compiles", "first_party_compiles",
                                                           "bindings_generations", "links")),
              "recompilation or relink")
    for field in ("native_inputs", "fingerprint", "producer_sha", "dll_sha256", "api_sha256", "godot_sha256"):
        n.require(p[field] == q[field], "cross-commit identity mismatch: " + field)
    n.require(e.read_one(a, n.DLL) == e.read_one(b, n.DLL) and
              e.read_one(a, "extension_api.json") == e.read_one(b, "extension_api.json"), "artifact bytes differ")
    n.require(original_reuse == log["reuse"] and partial["build"] == log["build"], "partial receipt/log mismatch")
    n.require(original_reuse["status"] == "PASS_REUSED" and original_reuse["artifact_id"] == FIRST[0]
              and original_reuse["run_id"] == FIRST[1] and original_reuse["archive_sha256"] == FIRST[3]
              and original_reuse["publisher_sha"] == FIRST[2] and original_reuse["consumer_sha"] == PARTIAL[2]
              and original_reuse["producer_sha"] == p["producer_sha"]
              and original_reuse["dll_sha256"] == p["dll_sha256"]
              and original_reuse["fingerprint"] == p["fingerprint"], "original reuse receipt mismatch")
    return first, partial, p, original_reuse

def remaining_negatives(a, m, key, old_reuse):
    root = Path.cwd()
    original = os.environ["GITHUB_SHA"]
    n.require(n.file_map(n.source_files(root, original)) == m["native_inputs"], "recovery Native inputs changed")
    args = types.SimpleNamespace(artifact=str(FIRST[0]), run=str(FIRST[1]), publisher=FIRST[2], digest=FIRST[3])
    # Reconcile the original positive verification with the same authenticated in-memory ZIP.
    # This is archive-only: no build, parser or production cache access.
    os.environ["GITHUB_SHA"] = PARTIAL[2]
    try:
        e.candidate_from_archive(args, a)
        n.require(json.loads((root / "ci-opt1-reuse.json").read_bytes()) == old_reuse, "reused receipt not reproduced")
    finally:
        os.environ["GITHUB_SHA"] = original
    base = n.source_files(root, PARTIAL[2])
    header = next(p for p in sorted(base) if p.startswith("native/src/") and p.endswith(".hpp"))
    cases = [(header, b"\n// isolated header input fixture\n"),
             ("native/SConstruct", b"\n# isolated build/ABI input fixture\n")]
    rejects = {}
    for name, suffix in cases:
        fake = synthetic_commit(root, PARTIAL[2], name, base[name]+suffix)
        changed = n.file_map(n.source_files(root, fake))
        n.require(set(changed) == set(m["native_inputs"]) and
                  [p for p in changed if changed[p] != m["native_inputs"][p]] == [name], "not isolated")
        os.environ["GITHUB_SHA"] = fake
        try:
            try:
                e.candidate_from_archive(args, a)
            except RuntimeError as ex:
                n.require(str(ex) == "consumer Native inputs differ", "wrong rejection: " + str(ex))
            else:
                raise RuntimeError("changed Native input accepted")
        finally:
            os.environ["GITHUB_SHA"] = original
        n.require(n.sha(root/n.DLL) == m["dll_sha256"] and
                  n.sha(root/"extension_api.json") == m["api_sha256"] and
                  json.loads((root/"ci-opt1-reuse.json").read_bytes()) == old_reuse,
                  "rejected input changed accepted bytes or receipt")
        rejects[name] = {"status": "PASS_EXECUTED", "reason": "consumer Native inputs differ",
                         "fixture_sha": fake, "old_sha256": m["native_inputs"][name], "new_sha256": changed[name]}
    # Real DLL from the production archive is a cached binary member. Use it in an
    # isolated partial inventory fixture rather than reading/mutating Windows objects.
    with tempfile.TemporaryDirectory(prefix="ci-opt1-negative-") as d:
        work = Path(d)/"fixture"
        work.mkdir()
        target = work/"cached.dll"
        target.write_bytes(e.read_one(a, n.DLL))
        (work/"extension_api.json").write_bytes(e.read_one(a, "extension_api.json"))
        before = n.sha(target)
        receipt = Path(d)/"fixture.json"
        n.write_json(receipt, {"schema": n.SCHEMA, "key": key, "files": n.inventory(work),
                               "api_sha256": n.sha(work/"extension_api.json")})
        wrong = expect_rejected(work, receipt, n.digest({"original": key, "abi_fixture": "incompatible"}), "cache key mismatch")
        with target.open("ab") as f:
            f.write(b"CI-OPT-1 isolated corrupt cached binary")
        corrupt = expect_rejected(work, receipt, key, "cache content mismatch")
        corrupt.update(original_binary_sha256=before, corrupt_binary_sha256=n.sha(target),
                       member="actual production DLL", scope="partial cache fixture; pre-dependency inventory gate")
    n.require(hashlib.sha256(e.read_one(a, n.DLL)).hexdigest() == before == m["dll_sha256"], "archive mutated")
    n.require(n.git(root, "rev-parse", "HEAD").decode().strip() == original and
              not n.git(root, "status", "--porcelain", "--untracked-files=no").strip(), "tracked sources changed")
    return {"changed_inputs_rejected": rejects, "key_incompatible": wrong, "corrupt_binary": corrupt,
            "accepted_archive_unchanged": True, "production_cache_access": "NOT_RUN"}

def main():
    t = time.perf_counter()
    n.require(os.environ["GITHUB_REF"] == "refs/heads/exp/v3-reservoir-parcels", "wrong branch")
    n.require(os.environ["RUNNER_OS"] == "Linux", "recovery must not run on production Windows host")
    retries = check_retry_contract()
    # One envelope download, retaining both previously authenticated original ZIP byte streams.
    log = log_evidence()
    out = Path("reports/generated/ci-opt1-recovery")
    out.mkdir(parents=True, exist_ok=True)
    envelope = e.archive(*ENVELOPE)
    a = e.archive(*FIRST, authenticated_container_bytes=e.read_one(envelope, "authenticated-initial.zip"))
    (out/"authenticated-initial.zip").write_bytes(a.fp.getvalue())
    b = e.archive(*PARTIAL, authenticated_container_bytes=e.read_one(envelope, "authenticated-partial.zip"))
    (out/"authenticated-partial.zip").write_bytes(b.fp.getvalue())
    policy = exact_archive_policy(a, b)
    first, partial, m, reused = reconcile(a, b, log)
    n.write_json(out/"initialization.json", first)
    n.write_json(out/"persistence.json", partial)
    n.write_json(out/"cross-commit-reuse.json", reused)
    n.write_json(out/"log-evidence.json", log)
    result = remaining_negatives(a, m, first["cache_key"], reused)
    n.write_json(out/"recovery.json", {
        "schema": "ci-opt1-focal-recovery-v1", "status": "PASS_EXECUTED",
        "original_action_status": "FAIL_NETWORK_NOT_RELABELLED", "source_artifacts": [FIRST, PARTIAL],
        "successful_zip_downloads": 1, "original_zip_downloads": 0, "reused_archive_envelope": ENVELOPE,
        "archive_policy": policy, "retry_contract": retries,
        "persistence": "PASS_REUSED", "clean_checkout": "PASS_REUSED", "cross_commit_dll": "PASS_REUSED",
        "receipt_continuity": "PASS_EXECUTED", "negatives": result, "original_native_total_seconds": partial["native_total_seconds"],
        "original_toolchain_seconds": partial["toolchain_seconds"],
        "original_production_inventory_seconds": sum(x["seconds"] for x in partial["inventories"] if x["scope"]=="production"),
        "original_initial_native_total_seconds": first["native_total_seconds"],
        "original_scons_seconds": partial["build"]["build"]["seconds"],
        "original_full_step_timing": "NOT_AVAILABLE_FAILED_BEFORE_STEP_TIMING_PUBLICATION",
        "recovery_seconds": round(time.perf_counter()-t,3), "build": "NOT_RUN", "scons": "NOT_RUN",
        "parser": "NOT_RUN", "simulation": "NOT_RUN", "consumer_sha": os.environ["GITHUB_SHA"]})
    print("CI_OPT1_FOCAL_RECOVERY_PASS", (out/"recovery.json").read_text(), flush=True)

if __name__ == "__main__":
    main()
