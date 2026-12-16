"""Fail-closed local recovery for RF2.2-B Native R1.

Preflight authenticates accepted B functional/focal evidence, the immutable
CI-OPT-1-R1 proof, the narrowly authorized EOL equivalence and a protected dry
graph. Build mode is a separate explicit stage, gated by that preflight; it
updates only the anchored incremental production cache. No Actions or physics.
"""
from __future__ import annotations

import argparse
import contextlib
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from collections import Counter
import time
import uuid

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts/ci-opt1"), str(ROOT / "scripts/ci-opt2")]
import native as n
import native_r1 as r1
import r1_release
import source_auth

REPO = "publiomcko-labs/sandbox_v2_mvp_godotVoxel"
BRANCH = "exp/v3-reservoir-parcels"
AUTH = "367dcfb2b485ce4d2a23e82e2d60655e9d6af9b1"
RECOVERY_AUTH = "e6d6b17a9f9370ccf92c58c2cd7b2b77b614e6d0"
RUNTIME = "0052631a5733fff591c834237df249f750acc4e9"
BASELINE = "dbe441a34210302fc637f30cf15f7b57429bfbec"
PRODUCER = "0c78e7cbb2677db1932be7e2d1f1f0657051ebf8"
FIXTURE_PUBLICATION = "73f18c2076779949cc11b2730d607718f148e25b"
R2_RUN = 49658621102
R2_VERDICT = 16937050759
R2_DIGEST = "260552926770036dbe0c068ce50bb222004fec450ca2cdc8f176ef4549bd0691"
R2_MANIFEST = "93603a9c6a21003f0a8d61268a08fefc5420891bc19059d0f00c6ed8707cbc1e"
ORIGINAL_RUN = 49644246227
ORIGINAL_VERDICT = 16932202312
ORIGINAL_DIGEST = "093f98c99ce1a3465747ae86e37c357dcf1eb4c8af62187dfd8b2eefbee38117"
ORIGINAL_VERDICT_MANIFEST = "ed191cfccf4369b65be0de15bf85e0c97815aafd5f57879f5661da71772f68c9"
PLAN = 16927799186
PLAN_DIGEST = "f6aa2449c61a958ff897c0b34c9075072e0ec4a3095546848ff74143a893c9fa"
PLAN_MANIFEST = "4f21efa79bd60f9f89b32cd474ebf01117ed8616921e35c496257cbb0d5f2602"
R1_PROOF = (16677288102, 49117660606,
            "f878828d3d50705c62068fe890cce45df3b4729b",
            "e13d77d30ca241dd2ba45003c6430d83d52854873663fad790512d7eb046fdd1")
R1_AUDIT_SHA = "b03aa8436afa8d242176ac33ff67f2f83037f0ed76cea20fbac3beb7d44e81cc"
FIXTURE = "tests/v3/test_g21_r7_retention_relay_focal.cpp"
FIXTURE_BLOB = "6a829fe516cf27a56969621fa18551852f43fb4a"
EOL_BUILD_SCRIPTS = {
    "native/SConstruct": {
        "blob": "1bcf54bcbe332718fee0b31f57b2d40e97d53bbf",
        "lf_sha256": "38283b0b2254c273d28bdfc426968632b58ef9e05811177f2bdf70e9e9ff047b",
        "crlf_sha256": "27be8c41e064afef043cdc495af7b34f943f3c6d52bf79a84ab09245a228983b",
    },
    "scripts/bootstrap-windows.ps1": {
        "blob": "bfbbe455d69f4623eb562b458719125fcbd8eaa7",
        "lf_sha256": "4fcb0ff644868db228d8274438eb40120e27c60dd054103827d00ea55c8aeff5",
        "crlf_sha256": "7f480b3cc35d81c1af46c20b81dccbcbe15a51a80cb406dfa2e99cca933f079d",
    },
    "third_party.lock": {
        "blob": "9c864a776b7a6a1aad14f07018949ead7f78dbea",
        "lf_sha256": "90f0edd7b6167a821b7a13d9a8c7c587cb9b225976e9536573295ecb121cb71f",
        "crlf_sha256": "bba93c07c5cbd9b15e5b0bd1507fa9995918cf35fa830e20337d1e4427e8a0f1",
    },
}


def authenticate_eol_build_script(path: str, raw: bytes, original: bytes,
                                  expected_raw_sha256: str, expected_blob: str) -> dict:
    require(path in EOL_BUILD_SCRIPTS, "unknown path outside the B-only EOL allowlist")
    spec = EOL_BUILD_SCRIPTS[path]
    require(expected_blob == spec["blob"], "EOL manifest Git blob mismatch")
    require(expected_raw_sha256 in (spec["lf_sha256"], spec["crlf_sha256"]),
            "EOL manifest raw SHA256 is not an authorized representation")
    return source_auth.authenticate_source(raw, original, expected_raw_sha256, expected_blob)


def eol_contracts() -> dict:
    rows = {}
    for path, spec in EOL_BUILD_SCRIPTS.items():
        blob = subprocess.run(["git", "-C", str(ROOT), "cat-file", "blob", "HEAD:" + path],
                              check=True, stdout=subprocess.PIPE).stdout
        require(source_auth.blob_id(blob) == spec["blob"], "allowlist blob changed: " + path)
        crlf = blob.replace(b"\n", b"\r\n")
        for raw, expected in ((blob, spec["lf_sha256"]), (crlf, spec["crlf_sha256"])):
            require(hashlib.sha256(raw).hexdigest() == expected, "pinned EOL representation changed: " + path)
            authenticate_eol_build_script(path, raw, blob, expected, spec["blob"])
        negatives = (
            (path, bytes([blob[0] ^ 1]) + blob[1:], spec["blob"], "real byte change"),
            (path, blob.replace(b"\n", b"\r"), spec["blob"], "bare CR"),
            (path, b"\xef\xbb\xbf" + blob, spec["blob"], "BOM"),
            (path, blob + b"\n", spec["blob"], "extra line"),
            ("unknown/" + path, blob, spec["blob"], "unknown path"),
            (path, blob, "0" * 40, "wrong Git blob"),
        )
        for neg_path, raw, blob_id, label in negatives:
            try:
                authenticate_eol_build_script(neg_path, raw, blob,
                                              hashlib.sha256(raw).hexdigest(), blob_id)
            except RuntimeError:
                continue
            raise RuntimeError("EOL negative accepted: " + label + " / " + path)
        try:
            authenticate_eol_build_script(path, blob, blob, "0" * 64, spec["blob"])
        except RuntimeError:
            pass
        else:
            raise RuntimeError("wrong raw manifest SHA accepted: " + path)
        actual = (ROOT / path).read_bytes()
        actual_sha = hashlib.sha256(actual).hexdigest()
        authenticate_eol_build_script(path, actual, blob, actual_sha, spec["blob"])
        rows[path] = {"blob": spec["blob"], "working_raw_sha256": actual_sha,
                      "working_eol": "CRLF" if b"\r\n" in actual else "LF",
                      "lf_sha256": spec["lf_sha256"], "crlf_sha256": spec["crlf_sha256"],
                      "canonical_sha256": hashlib.sha256(blob).hexdigest(),
                      "negative_cases": 7}
    return rows


@contextlib.contextmanager
def r1_archive_eol_config():
    # R1 production used these exact per-process Git settings before git archive.
    # Keep the setting local to source extraction; never alter user/global config.
    names = ["GIT_CONFIG_COUNT", "GIT_CONFIG_KEY_0", "GIT_CONFIG_VALUE_0",
             "GIT_CONFIG_KEY_1", "GIT_CONFIG_VALUE_1"]
    prior = {name: os.environ.get(name) for name in names}
    require(not prior["GIT_CONFIG_COUNT"], "preexisting GIT_CONFIG_COUNT; archive config ambiguous")
    try:
        os.environ.update({"GIT_CONFIG_COUNT": "2", "GIT_CONFIG_KEY_0": "core.autocrlf",
                           "GIT_CONFIG_VALUE_0": "true", "GIT_CONFIG_KEY_1": "core.eol",
                           "GIT_CONFIG_VALUE_1": "crlf"})
        yield
    finally:
        for name, value in prior.items():
            if value is None:
                os.environ.pop(name, None)
            else:
                os.environ[name] = value


def r1_source_map(root: Path, revision: str):
    with r1_archive_eol_config():
        files, source = r1.source_map(root, revision)
    for path, spec in EOL_BUILD_SCRIPTS.items():
        require(source.get(path) == spec["crlf_sha256"],
                "R1 archive did not reproduce its authenticated CRLF hash: " + path)
    return files, source


def require(ok: bool, message: str) -> None:
    if not ok:
        raise RuntimeError(message)


def git(root: Path, *args: str) -> str:
    p = subprocess.run(["git", "-C", str(root), *args], check=True,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return p.stdout.decode("utf-8", errors="strict").strip()


def gh_json(endpoint: str) -> dict:
    raw = subprocess.run(["gh", "api", endpoint], check=True,
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE).stdout
    return json.loads(raw)


def verify_artifact_dir(directory: Path, expected_manifest: str,
                        expected_files: set[str]) -> tuple[str, dict[str, str]]:
    manifest_path = directory / "SHA256SUMS"
    require(manifest_path.is_file(), "SHA256SUMS missing")
    manifest_sha = hashlib.sha256(manifest_path.read_bytes()).hexdigest()
    require(manifest_sha == expected_manifest, "artifact manifest SHA mismatch")
    rows: dict[str, str] = {}
    for line in manifest_path.read_text(encoding="ascii").splitlines():
        digest, relative = line.split(None, 1)
        relative = relative.lstrip("* ")
        require(relative not in rows, "duplicate manifest member")
        payload = directory / relative
        require(payload.is_file(), "manifest member absent: " + relative)
        actual = hashlib.sha256(payload.read_bytes()).hexdigest()
        require(actual == digest, "manifest member SHA mismatch: " + relative)
        rows[relative] = actual
    require(set(rows) == expected_files, "unexpected artifact member set")
    return manifest_sha, rows


def verify_run_artifact(artifact_id: int, run_id: int, producer: str,
                        expected_digest: str) -> dict:
    item = gh_json(f"repos/{REPO}/actions/artifacts/{artifact_id}")
    require(item["id"] == artifact_id and not item["expired"], "artifact expired or ID mismatch")
    require(item["digest"] == "sha256:" + expected_digest, "GitHub artifact digest mismatch")
    require(item["workflow_run"]["id"] == run_id and
            item["workflow_run"]["head_sha"] == producer and
            item["workflow_run"]["head_branch"] == BRANCH,
            "artifact run/producer/branch mismatch")
    return item


def verify_workspace(root: Path) -> None:
    staged = git(root, "diff", "--cached", "--name-only")
    changed = git(root, "diff", "--name-only")
    require(staged == "", "staged user changes present")
    require(set(filter(None, changed.splitlines())) <= {
                "docs/SANDBOX_EXECUTOR_HANDOFF.md", "scripts/ci-opt1/evidence.py",
                "scripts/ci-opt2/rf22b_native_local_gate.py"},
            "unexpected tracked source changes")
    transport = (root / "scripts/ci-opt1/evidence.py").read_text(encoding="utf-8")
    require('REPOSITORY = "publiomcko-labs/sandbox_v2_mvp_godotVoxel"' in transport and
            'os.environ.get("GITHUB_REPOSITORY", REPOSITORY)' in transport,
            "local artifact transport adaptation mismatch")
    for path in ("scripts/ci-opt1/native.py", "scripts/ci-opt1/native_r1.py"):
        blob = subprocess.run(["git", "-C", str(root), "cat-file", "blob", f"HEAD:{path}"],
                              check=True, stdout=subprocess.PIPE).stdout
        require((root / path).read_bytes() == blob,
                "R1 implementation must match exact Git bytes (checkout with core.autocrlf=false): " + path)
    eol_contracts()


def protected_dry_graph(root: Path, output: Path, expected_stable_key: str) -> dict:
    """Check B's SCons graph in a disposable same-path cache clone."""
    head = git(root, "rev-parse", "HEAD")
    old, old_inventory = r1.archive_anchor(output)
    files, source = r1_source_map(root, head)
    for path, spec in EOL_BUILD_SCRIPTS.items():
        require(old["native_inputs"].get(path) == spec["crlf_sha256"] and
                old["build_base"]["build_scripts"].get(path) == spec["crlf_sha256"],
                "authenticated R1 artifact does not contain the approved historical EOL hash: " + path)
    base, audit = r1.toolchain_current(old, old_inventory, source)
    require(audit["stable_key"] == expected_stable_key,
            "effective R1 toolchain/policy fingerprint mismatch; no cache mutation")
    store = Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI/native-v1"
    work = store / ("production-" + r1.ANCHOR_KEY[:24])
    receipt = work.with_suffix(".json")
    with r1.locked(store):
        require(n.validate_cache(work, receipt, r1.ANCHOR_KEY),
                "approved production cache invalid; no build")
        receipt_sha = n.sha(receipt)
        prior = json.loads(receipt.read_bytes())
        total = sum(p.stat().st_size for p in work.rglob("*") if p.is_file())
        free = shutil.disk_usage(work.parent).free
        require(free > total + 256 * 1024**2,
                "insufficient space for isolated same-path dry graph; no build")
        backup = work.with_name(work.name + "-r1-original-" + uuid.uuid4().hex[:8])
        clone_seconds = 0.0
        graph_result = None
        work.rename(backup)
        try:
            started = time.perf_counter()
            shutil.copytree(backup, work, copy_function=shutil.copy2)
            clone_seconds = round(time.perf_counter() - started, 3)
            require(n.inventory(work, skip_git=True) == prior["files"],
                    "isolated cache clone identity mismatch")
            n.sync_sources(work, files, prior["source"])
            graph_result = r1.graph(work, output, "native-b-r1-prebuild-dry-graph")
            require(graph_result["cpp_compile_commands"] == 0 and
                    not graph_result["managed_or_ngen_log_dependency"],
                    "dry graph predicts dependency rebuild or policy drift; no build")
        finally:
            quarantine = work.with_name(work.name + "-r1-probe-disposable-" + uuid.uuid4().hex[:8])
            if work.exists():
                work.rename(quarantine)
            backup.rename(work)
            require(n.sha(receipt) == receipt_sha and
                    n.validate_cache(work, receipt, r1.ANCHOR_KEY),
                    "original cache restoration failed")
            if quarantine.exists():
                r1.remove_probe(quarantine)
        require(graph_result is not None, "dry graph did not complete")
    return {"status": "PASS", "stable_key": audit["stable_key"],
            "full_key_current": audit["full_key_current"],
            "full_key_anchor": audit["full_key_anchor"],
            "framework_file_count": audit["framework_file_count"],
            "retained_framework_file_count": audit["retained_framework_file_count"],
            "framework_delta": audit["framework_delta"],
            "graph": graph_result, "clone_seconds": clone_seconds,
            "free_bytes_before_clone": free, "cache_bytes": total,
            "original_receipt_sha256": receipt_sha,
            "original_cache_restored_and_revalidated": True,
            "engine_sha256": n.ENGINE,
            "source_files": len(files), "source_sha256": n.digest(source)}


def verify(root: Path, artifacts: Path, output: Path) -> dict:
    head = git(root, "rev-parse", "HEAD")
    require(git(root, "branch", "--show-current") == BRANCH, "wrong branch")
    require(git(root, "rev-parse", f"origin/{BRANCH}") == head, "local/remote HEAD mismatch")
    verify_workspace(root)
    require(git(root, "merge-base", "--is-ancestor", AUTH, head) == "", "authorization not ancestor")
    require(git(root, "merge-base", "--is-ancestor", RECOVERY_AUTH, head) == "",
            "EOL recovery authorization not ancestor")
    require(git(root, "merge-base", "--is-ancestor", RUNTIME, head) == "", "B runtime not ancestor")
    require(git(root, "diff", "--name-only", RUNTIME, head, "--", "native", "godot", "third_party.lock") == "",
            "runtime or locked dependency drift from B")
    test_delta = git(root, "diff", "--name-only", RUNTIME, head, "--", "tests")
    require(test_delta in ("", FIXTURE), "unexpected test source drift")
    require(git(root, "merge-base", "--is-ancestor", FIXTURE_PUBLICATION, head) == "" and
            git(root, "rev-parse", f"{head}:{FIXTURE}") == FIXTURE_BLOB and
            git(root, "rev-parse", f"{FIXTURE_PUBLICATION}:{FIXTURE}") == FIXTURE_BLOB,
            "corrected focal fixture blob mismatch")
    fixture_bytes = subprocess.run(["git", "-C", str(root), "cat-file", "blob", FIXTURE_BLOB],
                                   check=True, stdout=subprocess.PIPE).stdout
    fixture_identity = source_auth.authenticate_source(
        fixture_bytes, fixture_bytes, hashlib.sha256(fixture_bytes).hexdigest(), FIXTURE_BLOB)
    require(fixture_identity["raw_equal_git_blob"] is True, "fixture raw/blob identity failed")

    request = json.loads((root / "docs/diagnostics/evidence/RF22B_RELAY_RECOVERY_REQUEST.json").read_bytes())
    require(request == {"authorization": AUTH, "candidate": RUNTIME,
                        "baseline": BASELINE, "verdict": ORIGINAL_VERDICT},
            "published R2 request mismatch")
    require(git(root, "rev-parse", "HEAD:docs/SANDBOX_ORCHESTRATOR_HANDOFF.md"),
            "orchestrator mandate missing")

    r2_api = verify_run_artifact(R2_VERDICT, R2_RUN, PRODUCER, R2_DIGEST)
    r2_run = gh_json(f"repos/{REPO}/actions/runs/{R2_RUN}")
    require(r2_run["status"] == "completed" and r2_run["conclusion"] == "success" and
            r2_run["head_sha"] == PRODUCER and r2_run["head_branch"] == BRANCH,
            "R2 producing workflow did not succeed")
    r2_dir = artifacts / "verdict"
    _, r2_hashes = verify_artifact_dir(r2_dir, R2_MANIFEST, {"receipt.json"})
    r2 = json.loads((r2_dir / "receipt.json").read_bytes())
    require(r2["result"] == "RF22B_FOCAL_FIXTURE_RECOVERED_AWAITING_INDEPENDENT_EVALUATION" and
            r2["head"] == PRODUCER and r2["authorization"] == AUTH and
            r2["runtime"] == RUNTIME and r2["run"] == R2_RUN and r2["attempt"] == 1,
            "R2 verdict identity mismatch")
    require(r2["covered_functional"] == 59 and len(r2["functional"]) == 59 and not r2["missing"],
            "R2 functional coverage incomplete")
    require(Counter(x["status"] for x in r2["functional"]) ==
            Counter({"PASS": 51, "AUTHENTICATED_HISTORICAL_PASS": 8}),
            "R2 functional disposition mismatch")
    require(len(r2["reused_focals"]) == 6 and len(r2["additional_focals"]) == 8 and
            len(r2["original_failures"]) == 2,
            "R2 focal partition mismatch")
    corrected = [x for x in r2["additional_focals"] if x.get("status") == "PASS_CORRECTED_FIXTURE"]
    require(len(corrected) == 2 and all(x["source_identity"]["git_blob"] == FIXTURE_BLOB and
            x["source_identity"]["raw_equal_git_blob"] is True for x in corrected),
            "R2 corrected fixture identity mismatch")
    require(r2["original_verdict"] == ORIGINAL_VERDICT and
            r2["original_verdict_manifest"] == ORIGINAL_VERDICT_MANIFEST and
            r2["original_plan_manifest"] == PLAN_MANIFEST and
            r2["native"] == "NOT_AUTHORIZED" and r2["benchmarks"] == "NOT_AUTHORIZED" and
            r2["C_D_E"] == "NOT_AUTHORIZED", "R2 scope/chain mismatch")

    verify_run_artifact(ORIGINAL_VERDICT, ORIGINAL_RUN,
                        "c6b370ee6d5dee09fd072f14be006f2bbafbb07d", ORIGINAL_DIGEST)
    old_dir = artifacts / "original-verdict"
    _, old_hashes = verify_artifact_dir(old_dir, ORIGINAL_VERDICT_MANIFEST, {"receipt.json"})
    old = json.loads((old_dir / "receipt.json").read_bytes())
    require(old["head"] == "c6b370ee6d5dee09fd072f14be006f2bbafbb07d" and
            old["runtime"] == RUNTIME and old["plan_artifact"] == PLAN and
            old["covered_functional"] == old["functional_required"] == 59,
            "original verdict/plan binding mismatch")
    plan_api = verify_run_artifact(PLAN, ORIGINAL_RUN,
                                   "c6b370ee6d5dee09fd072f14be006f2bbafbb07d", PLAN_DIGEST)
    plan_dir = artifacts / "original-plan"
    _, plan_hashes = verify_artifact_dir(plan_dir, PLAN_MANIFEST, {"plan.json"})
    plan = json.loads((plan_dir / "plan.json").read_bytes())
    require(plan["head"] == old["head"] and plan["runtime"] == RUNTIME and
            plan["authorization"] == old["authorization"] and
            plan["functional_required"] == 51 and plan["required_functional"] == 59 and
            old["plan_digest"] == "sha256:" + PLAN_DIGEST,
            "original plan binding mismatch")
    require(old["individual"] == r2["functional"], "R2 changed one or more of the 59 accepted rows")

    proof_api = verify_run_artifact(R1_PROOF[0], R1_PROOF[1], R1_PROOF[2], R1_PROOF[3])
    proof_dir = artifacts / "r1-proof" / f"{R1_PROOF[1]}-1"
    proof = json.loads((proof_dir / "r1-result.json").read_bytes())
    r1_release.proof_contract(proof, n.sha(Path(r1.__file__)))
    audit = proof_dir / "audit-authenticated.zip"
    require(hashlib.sha256(audit.read_bytes()).hexdigest() == R1_AUDIT_SHA,
            "approved R1 nested audit member mismatch")
    r1_release.selftest()
    source_auth.contracts()

    cache = Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI/native-v1"
    work = cache / "production-e71fb312e9f32011275dfb5c"
    cache_receipt = cache / "production-e71fb312e9f32011275dfb5c.json"
    cache_valid = n.validate_cache(work, cache_receipt, r1.ANCHOR_KEY)
    require(cache_valid, "approved R1 production cache rejected; no build allowed")
    dry_graph = protected_dry_graph(root, output.parent, proof["fingerprint"]["stable_key"])

    out = {
        "schema": "rf22b-native-r1-local-preflight-v2-eol-recovery",
        "status": "PREBUILD_GRAPH_PASS_BUILD_NOT_STARTED",
        "branch": BRANCH, "head": head, "authorization": AUTH,
        "recovery_authorization": RECOVERY_AUTH,
        "runtime": RUNTIME, "baseline": BASELINE,
        "orchestrator_handoff_blob": git(root, "rev-parse", "HEAD:docs/SANDBOX_ORCHESTRATOR_HANDOFF.md"),
        "executor_handoff_blob": git(root, "rev-parse", "HEAD:docs/SANDBOX_EXECUTOR_HANDOFF.md"),
        "r2": {"run": R2_RUN, "artifact": R2_VERDICT, "digest": R2_DIGEST,
               "manifest": R2_MANIFEST, "receipt_sha256": r2_hashes["receipt.json"],
               "rows": 59, "pass": 51, "historical": 8,
               "focals_reused": 6, "corrected_fixture_pass": 2,
               "original_failures_preserved": 2,
               "api_artifact_expired": r2_api["expired"],
               "source_producer": r2_api["workflow_run"]["head_sha"]},
        "original": {"run": ORIGINAL_RUN, "verdict_artifact": ORIGINAL_VERDICT,
                     "verdict_digest": ORIGINAL_DIGEST,
                     "verdict_manifest": ORIGINAL_VERDICT_MANIFEST,
                     "plan_artifact": PLAN, "plan_digest": PLAN_DIGEST,
                     "plan_manifest": PLAN_MANIFEST,
                     "verdict_receipt_sha256": old_hashes["receipt.json"],
                     "plan_sha256": plan_hashes["plan.json"],
                     "accepted_rows_identical": True},
        "r1_proof": {"artifact": R1_PROOF[0], "run": R1_PROOF[1],
                     "publisher": R1_PROOF[2], "digest": R1_PROOF[3],
                     "audit_member_sha256": R1_AUDIT_SHA,
                     "fingerprint_stable_key": proof["fingerprint"]["stable_key"],
                     "status": proof["status"],
                     "original_production_restored": proof["original_production_restored"],
                     "parser": proof["parser"], "physics": proof["physics"]},
        "fixture": fixture_identity,
        "eol_recovery": {"status": "PASS", "archive_config": {
                              "core.autocrlf": "true", "core.eol": "crlf",
                              "scope": "temporary process environment for git archive only"},
                          "scripts": eol_contracts()},
        "fixture_publication": {"commit": FIXTURE_PUBLICATION, "git_blob": FIXTURE_BLOB,
                                "head_blob": git(root, "rev-parse", f"{head}:{FIXTURE}")},
        "cache": {"path_alias": "%LOCALAPPDATA%/SandboxV3CI/native-v1/production-e71fb312e9f32011275dfb5c",
                  "anchor_key": r1.ANCHOR_KEY, "validated": cache_valid},
        "prebuild_graph": dry_graph,
        "contracts": {"r1_release_selftest": "PASS", "source_auth_contracts": "PASS"},
        "not_run": ["regressions", "focals", "hydraulic simulation", "benchmarks", "Actions"],
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(out, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return out


def build_local(root: Path, preflight_path: Path, output: Path, local_run_id: str) -> dict:
    """Run the approved incremental production build without CI identity vars."""
    pre = json.loads(preflight_path.read_bytes())
    head = git(root, "rev-parse", "HEAD")
    require(pre["status"] == "PREBUILD_GRAPH_PASS_BUILD_NOT_STARTED" and
            pre["head"] == head and git(root, "branch", "--show-current") == BRANCH,
            "preflight does not authorize this local HEAD")
    require(pre["r2"]["artifact"] == R2_VERDICT and pre["r2"]["digest"] == R2_DIGEST and
            pre["r2"]["manifest"] == R2_MANIFEST and
            pre["r2"]["receipt_sha256"] == "68b4b2699c21c7f0fd2fb01669df8b0d556e0546d578de98776cf2b1b143394d" and
            pre["r1_proof"]["artifact"] == R1_PROOF[0] and
            pre["r1_proof"]["digest"] == R1_PROOF[3] and
            pre["r1_proof"]["audit_member_sha256"] == R1_AUDIT_SHA,
            "authenticated preflight pins mismatch")
    verify_workspace(root)
    require(os.environ.get("GITHUB_SHA") is None and os.environ.get("GITHUB_RUN_ID") is None and
            os.environ.get("GITHUB_REF") is None,
            "refusing simulated GitHub Actions identity")
    require(os.environ.get("RUNNER_NAME") is None and os.environ.get("R1_APPROVED") is None,
            "refusing simulated runner/approval environment")
    require(local_run_id and local_run_id.startswith("rf22b-native-r1-local-"),
            "local run ID format")

    output.mkdir(parents=True, exist_ok=True)
    old, old_inventory = r1.archive_anchor(output)
    files, source = r1_source_map(root, head)
    base, audit = r1.toolchain_current(old, old_inventory, source)
    require(audit["stable_key"] == pre["prebuild_graph"]["stable_key"] and
            audit["stable_key"] == pre["r1_proof"]["fingerprint_stable_key"],
            "R1 stable toolchain key changed after dry graph")

    store = Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI/native-v1"
    work = store / ("production-" + r1.ANCHOR_KEY[:24])
    receipt = work.with_suffix(".json")
    with r1.locked(store):
        require(n.validate_cache(work, receipt, r1.ANCHOR_KEY),
                "approved cache invalid; refusing cold fallback")
        before_receipt_sha = n.sha(receipt)
        require(before_receipt_sha == pre["prebuild_graph"]["original_receipt_sha256"],
                "cache receipt changed after prebuild graph")
        prior = json.loads(receipt.read_bytes())
        previous = prior["source"]
        before_inventory = n.inventory(work, skip_git=True)
        before_dep = {k: v for k, v in before_inventory.items()
                      if k.startswith("third_party/godot-cpp/") and
                      k.lower().endswith((".obj", ".lib", ".dll", ".o", ".a", ".os"))}
        require(bool(before_dep), "dependency binary baseline missing")

        receipt.unlink()
        n.sync_sources(work, files, previous)
        if previous != source and (work / n.DLL).exists():
            (work / n.DLL).unlink()
        build_metrics = n.scons(work, output / "incremental.txt")
        require(build_metrics["cpp_compiles"] == 0 and
                build_metrics["bindings_generations"] == 0,
                "unexpected dependency or binding rebuild")
        n.verify_dependency(work)
        after_inventory = n.inventory(work, skip_git=True)
        after_dep = {k: v for k, v in after_inventory.items()
                     if k.startswith("third_party/godot-cpp/") and
                     k.lower().endswith((".obj", ".lib", ".dll", ".o", ".a", ".os"))}
        require(before_dep == after_dep, "godot-cpp dependency binaries changed")

        api_sha = n.sha(work / "extension_api.json")
        for name in (n.DLL, "extension_api.json"):
            target = output / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(work / name, target)
        producer = (prior["producer_sha"] if previous == source and build_metrics["links"] == 0
                    and prior["dll_sha256"] == n.sha(output / n.DLL) else head)
        candidate = {"schema": n.SCHEMA, "source_sha": producer, "producer_sha": producer,
                     "publisher_sha": head, "consumer_sha": head, "native_inputs": source,
                     "fingerprint": n.digest({"source": source, "base": base, "api_sha256": api_sha}),
                     "build_base": base, "api_sha256": api_sha,
                     "dll_sha256": n.sha(output / n.DLL), "godot_sha256": n.ENGINE,
                     "target": "template_debug", "performance": "NOT_TESTED", "pin_promoted": False}
        n.write_json(output / "candidate.json", candidate)
        cache_record = {"schema": n.SCHEMA, "key": r1.ANCHOR_KEY, "source": source,
                        "api_sha256": api_sha, "producer_sha": producer,
                        "dll_sha256": candidate["dll_sha256"],
                        "files": n.inventory(work, skip_git=True)}
        n.write_json(receipt, cache_record)
        require(n.validate_cache(work, receipt, r1.ANCHOR_KEY),
                "updated cache receipt invalid")

    result = {
        "schema": "rf22b-native-r1-local-build-v2-eol-recovery", "status": "BUILD_PASS_PARSER_PENDING",
        "task": local_run_id, "head": head, "authorization": AUTH,
        "recovery_authorization": RECOVERY_AUTH,
        "runtime": RUNTIME, "producer_sha": producer,
        "cache_anchor_key": r1.ANCHOR_KEY,
        "cache_receipt_before_sha256": before_receipt_sha,
        "cache_valid_after_build": True,
        "fingerprint": {"stable_key": audit["stable_key"],
                        "full_key_current": audit["full_key_current"],
                        "full_key_anchor": audit["full_key_anchor"],
                        "framework_file_count": audit["framework_file_count"],
                        "framework_delta": audit["framework_delta"],
                        "policy": audit["policy"]},
        "source": {"files": len(files), "sha256": n.digest(source),
                   "changed_paths": sorted(k for k in set(previous) | set(source)
                                            if previous.get(k) != source.get(k))},
        "build": build_metrics,
        "godot_cpp_binary_members_unchanged": len(before_dep),
        "dll_sha256": candidate["dll_sha256"], "api_sha256": api_sha,
        "engine_sha256": n.ENGINE,
        "candidate_sha256": n.sha(output / "candidate.json"),
        "logs": {"build": n.sha(output / "incremental.txt"),
                 "objects": n.sha(output / "incremental-objects.txt")},
        "physics": "NOT_RUN", "parser": "NOT_RUN", "full_qualification": "NOT_RUN",
        "pin_promoted": False, "performance": "NOT_TESTED"}
    n.write_json(output / "local-build.json", result)
    print("RF22B_NATIVE_R1_LOCAL_BUILD_PASS", json.dumps(result, separators=(",", ":")), flush=True)
    return result


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--phase", choices=("preflight", "build"), default="preflight")
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--artifacts", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--preflight", type=Path)
    parser.add_argument("--run-id", default="")
    args = parser.parse_args()
    if args.phase == "preflight":
        if args.artifacts is None:
            parser.error("--artifacts required for preflight")
        result = verify(args.root.resolve(), args.artifacts.resolve(), args.output.resolve())
        print("RF22B_NATIVE_R1_LOCAL_PREFLIGHT_PASS", json.dumps(result, separators=(",", ":")))
    else:
        if args.preflight is None:
            parser.error("--preflight required for build")
        result = build_local(args.root.resolve(), args.preflight.resolve(), args.output.resolve(), args.run_id)


if __name__ == "__main__":
    main()
