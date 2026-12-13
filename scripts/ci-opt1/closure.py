"""CI-OPT-1 focal closure: drive the approved production path without changing its key."""
import argparse
import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import types

import native as n
import evidence as e

def read(p):
    return json.loads(Path(p).read_bytes())

def production(mode, output):
    # Instrument the actual approved implementation, not an alternative cache.
    original = n.validate_cache
    inventory = n.inventory
    toolchain = n.toolchain
    calls, inventories, toolchain_times = [], [], []
    state = {}
    def measured_inventory(root, *args, **kwargs):
        t = time.perf_counter()
        try:
            return inventory(root, *args, **kwargs)
        finally:
            inventories.append({"scope": "production" if "production-" in str(root) else "toolchain_or_other",
                                "seconds": round(time.perf_counter()-t, 3)})
    def measured_toolchain():
        t = time.perf_counter()
        try:
            return toolchain()
        finally:
            toolchain_times.append(round(time.perf_counter()-t, 3))
    def measured_validate(work, receipt, key):
        t = time.perf_counter()
        existed = work.exists() or receipt.exists()
        old = n.sha(receipt) if receipt.is_file() else None
        ok = original(work, receipt, key)
        calls.append({"seconds": round(time.perf_counter()-t, 3), "hit": ok,
                      "receipt_sha256_before": old, "slot": work.name})
        if len(calls) == 1:
            state.update(work=work, receipt=receipt, key=key)
            if ok:
                state["previous"] = read(receipt)
            else:
                # Never silently rebuild an already initialized production store in closure.
                n.require(mode == "initialize" and not existed and
                          not any(work.parent.glob("production-*.json")) and
                          not any(work.parent.glob("production-*")),
                          "production miss after initialization or incompatible existing namespace; no cold rebuild authorized")
        return ok
    n.validate_cache, n.inventory, n.toolchain = measured_validate, measured_inventory, measured_toolchain
    t = time.perf_counter()
    try:
        n.run(False)
    finally:
        n.validate_cache, n.inventory, n.toolchain = original, inventory, toolchain
    total = round(time.perf_counter()-t, 3)
    m = read(output / "metrics.json")
    c = read(output / "candidate.json")
    n.require(len(calls) == 2 and calls[-1]["hit"], "publication not verified")
    n.require(m["namespace"] == "production" and m["cache_hit"] == calls[0]["hit"], "not production")
    n.require(c["publisher_sha"] == os.environ["GITHUB_SHA"], "publisher mismatch")
    if m["cache_hit"]:
        b = m["build"]
        n.require(all(b[k] == 0 for k in ("cpp_compiles", "first_party_compiles", "bindings_generations", "links")),
                  "unexpected recurring compilation/link")
        old = state["previous"]
        n.require(c["native_inputs"] == old["source"] and c["producer_sha"] == old["producer_sha"]
                  and c["dll_sha256"] == old["dll_sha256"], "warm candidate identity changed")
    n.require(mode != "verify" or m["cache_hit"], "persistence not proven")
    result = {"mode": mode, "run_id": os.environ["GITHUB_RUN_ID"], "revision": os.environ["GITHUB_SHA"],
              "runner": os.environ["RUNNER_NAME"], "native_total_seconds": total,
              "toolchain_seconds": toolchain_times, "inventories": inventories,
              "cache_validations": calls, "receipt_sha256_after": n.sha(state["receipt"]),
              "cache_key": state["key"], "slot": state["work"].name, "build": m,
              "producer_sha": c["producer_sha"], "dll_sha256": c["dll_sha256"],
              "fingerprint": c["fingerprint"], "physics": "NOT_RUN", "parser": "NOT_RUN"}
    return result, state, c

def expect_rejected(work, receipt, key, reason):
    capture = io.StringIO()
    with contextlib.redirect_stdout(capture):
        accepted = n.validate_cache(work, receipt, key)
    msg = capture.getvalue()
    print(msg, end="")
    n.require(not accepted and reason in msg, "negative cache fixture did not reach expected rejection")
    return {"status": "PASS_EXECUTED", "reason": reason}

def cache_fixtures(state):
    # Small isolated fixture uses bytes from a real cached object, but never modifies
    # or links into production. The full real cache is positively verified above.
    objects = list(state["work"].rglob("*.obj"))
    n.require(bool(objects), "no cached MSVC object for corruption fixture")
    obj = min(objects, key=lambda p: p.stat().st_size)
    before = n.sha(obj)
    with tempfile.TemporaryDirectory(prefix="ci-opt1-negative-") as d:
        root = Path(d)
        work = root / "fixture"
        work.mkdir()
        shutil.copyfile(obj, work / "object.obj")
        shutil.copyfile(state["work"] / "extension_api.json", work / "extension_api.json")
        receipt = root / "fixture.json"
        key = state["key"]
        inventory = n.inventory(work)
        n.write_json(receipt, {"schema": n.SCHEMA, "key": key, "files": inventory,
                               "api_sha256": n.sha(work / "extension_api.json")})
        n.require(inventory == n.inventory(work), "fixture inventory baseline")
        incompatible = n.digest({"original": key, "abi_fixture": "incompatible"})
        wrong = expect_rejected(work, receipt, incompatible, "cache key mismatch")
        with (work / "object.obj").open("ab") as f:
            f.write(b"CI-OPT-1 isolated corrupt object")
        corrupt = expect_rejected(work, receipt, key, "cache content mismatch")
        corrupt.update(original_object_sha256=before, corrupt_object_sha256=n.sha(work / "object.obj"))
    n.require(n.sha(obj) == before, "production object changed by fixture")
    return {"key_incompatible": wrong, "corrupt_object": corrupt,
            "production_object_unchanged": True, "scope": "actual validator pre-dependency gates; isolated partial fixture"}

def synthetic_commit(root, rev, path, data):
    # Use a disposable index and unreachable local commit. Never modify checked-out
    # sources, branch refs, or any cache. This is an actual Git archive identity test.
    with tempfile.TemporaryDirectory(prefix="ci-opt1-index-") as d:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(d) / "index"))
        cmd = ["git", "-c", "safe.directory=" + root.resolve().as_posix(), "-C", str(root)]
        def call(*args, input=None):
            return subprocess.check_output(cmd + list(args), env=env, input=input).decode().strip()
        call("read-tree", rev)
        blob = call("hash-object", "-w", "--stdin", input=data)
        call("update-index", "--cacheinfo", "100644," + blob + "," + path)
        tree = call("write-tree")
        return call("-c", "user.name=CI OPT1 fixture", "-c", "user.email=ci-opt1-fixture@example.invalid",
                    "commit-tree", tree, "-p", rev, "-m", "isolated Native input negative fixture")

def artifact_checks(output, c, previous_run, previous_sha, artifact_id, artifact_digest):
    root = Path.cwd()
    revision = os.environ["GITHUB_SHA"]
    n.require(previous_sha != revision, "cross-commit proof requires distinct revisions")
    z = e.archive(artifact_id, previous_run, previous_sha, artifact_digest, "success")
    prev = json.loads(e.read_one(z, "candidate.json"))
    first = json.loads(e.read_one(z, "closure.json"))
    n.require(first["mode"] == "initialize" and first["run_id"] == str(previous_run)
              and first["revision"] == previous_sha, "initialization receipt mismatch")
    n.require(prev["native_inputs"] == c["native_inputs"] and prev["fingerprint"] == c["fingerprint"]
              and prev["dll_sha256"] == c["dll_sha256"] and prev["producer_sha"] == c["producer_sha"],
              "production DLL not reused across commits")
    args = types.SimpleNamespace(artifact=str(artifact_id), run=str(previous_run),
                                 publisher=previous_sha, digest=artifact_digest)
    e.candidate_from_archive(args, z)
    reuse = read(root / "ci-opt1-reuse.json")
    n.require(reuse["consumer_sha"] == revision and reuse["publisher_sha"] == previous_sha
              and reuse["producer_sha"] == c["producer_sha"]
              and n.sha(root / n.DLL) == c["dll_sha256"], "cross-commit verification failed")
    shutil.copyfile(root / "ci-opt1-reuse.json", output / "cross-commit-reuse.json")
    base = n.source_files(root, revision)
    header = next(p for p in sorted(base) if p.startswith("native/src/") and p.endswith(".hpp"))
    config = "native/SConstruct"
    cases = [(header, base[header] + b"\n// isolated header input fixture\n"),
             (config, base[config] + b"\n# isolated build/ABI input fixture\n")]
    rejected = {}
    for path, data in cases:
        fake = synthetic_commit(root, revision, path, data)
        changed = n.file_map(n.source_files(root, fake))
        n.require(set(changed) == set(c["native_inputs"]) and
                  [p for p in changed if changed[p] != c["native_inputs"][p]] == [path],
                  "fixture did not isolate expected input")
        old = n.sha(root / n.DLL)
        os.environ["GITHUB_SHA"] = fake
        try:
            try:
                e.candidate_from_archive(args, z)
            except RuntimeError as error:
                n.require(str(error) == "consumer Native inputs differ", "unexpected rejection: " + str(error))
            else:
                raise RuntimeError("changed Native input artifact accepted")
        finally:
            os.environ["GITHUB_SHA"] = revision
        n.require(n.sha(root / n.DLL) == old and read(root / "ci-opt1-reuse.json") == reuse,
                  "failed candidate verification modified accepted artifact")
        rejected[path] = {"status": "PASS_EXECUTED", "reason": "consumer Native inputs differ",
                          "fixture_sha": fake, "old_sha256": c["native_inputs"][path], "new_sha256": changed[path]}
    n.require(n.git(root, "rev-parse", "HEAD").decode().strip() == revision and
              not n.git(root, "status", "--porcelain", "--untracked-files=no").strip(),
              "tracked checkout changed")
    return {"first_run": int(previous_run), "first_revision": previous_sha,
            "first_artifact_id": int(artifact_id), "first_archive_sha256": artifact_digest,
            "native_inputs_equal": True, "reuse": reuse, "changed_inputs_rejected": rejected,
            "prior_receipt_sha256": first["receipt_sha256_after"]}

def main():
    p = argparse.ArgumentParser()
    p.add_argument("mode", choices=("initialize", "verify"))
    p.add_argument("--previous-run")
    p.add_argument("--previous-sha")
    p.add_argument("--artifact")
    p.add_argument("--digest")
    a = p.parse_args()
    output = Path("reports/generated/ci-opt1") / (os.environ["GITHUB_RUN_ID"] + "-" + os.environ["GITHUB_RUN_ATTEMPT"])
    result, state, c = production(a.mode, output)
    n.write_json(output / "closure.json", result)
    if a.mode == "verify":
        t = time.perf_counter()
        n.require(all((a.previous_run, a.previous_sha, a.artifact, a.digest)), "prior run inputs missing")
        result["cross_commit"] = artifact_checks(output, c, a.previous_run, a.previous_sha, a.artifact, a.digest)
        n.require(result["cache_validations"][0]["receipt_sha256_before"] == result["cross_commit"]["prior_receipt_sha256"],
                  "production receipt was not preserved from first Action")
        result["fixtures"] = cache_fixtures(state)
        result["extra_validation_seconds"] = round(time.perf_counter()-t, 3)
        result["clean_checkout_sentinel_removed"] = not Path(".tools/ci-opt1-closure-clean-sentinel").exists()
        n.require(result["clean_checkout_sentinel_removed"], "clean checkout sentinel survived")
        n.write_json(output / "closure.json", result)
    print("CI_OPT1_CLOSURE_PASS", json.dumps(result), flush=True)

if __name__ == "__main__":
    main()
