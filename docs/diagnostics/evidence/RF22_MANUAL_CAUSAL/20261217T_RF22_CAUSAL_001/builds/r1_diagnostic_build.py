#!/usr/bin/env python3
"""Incrementally build current diagnostic sources on a disposable R1 cache clone."""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import uuid

ROOT = Path(__file__).resolve().parents[6]
OUT = Path(__file__).resolve().parent / "r1-build"
sys.path[:0] = [str(ROOT / "scripts/ci-opt1"), str(ROOT / "scripts/ci-opt2")]
import native as n
import native_r1 as r1

BRANCH = "exp/v3-reservoir-parcels"
STABLE_R1_FINGERPRINT = "f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7"
VSDEVCMD = Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat")
VENV = Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI/venv-py312-scons410/Scripts"


def checked(ok: bool, message: str) -> None:
    n.require(ok, message)


def load_toolchain_environment() -> None:
    batch = OUT / "load-vsdevcmd.cmd"
    batch.write_text('@echo off\r\ncall "' + str(VSDEVCMD) + '" -arch=x64 -host_arch=x64 >nul\r\n'
                     'if errorlevel 1 exit /b 1\r\nset\r\n', encoding="ascii")
    p = subprocess.run(["cmd.exe", "/d", "/c", str(batch)], stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, text=True, cwd=ROOT)
    checked(p.returncode == 0, "VsDevCmd x64 initialization failed")
    for line in p.stdout.splitlines():
        key, sep, value = line.partition("=")
        if sep and key:
            os.environ[key] = value
    os.environ["Platform"] = "x64"
    os.environ["PATH"] = str(VENV) + os.pathsep + os.environ["PATH"]
    checked(os.environ.get("VSCMD_ARG_TGT_ARCH", "").lower() == "x64", "MSVC x64 environment absent")
    checked(not any(os.environ.get(k) for k in ("CL", "_CL_", "LINK", "_LINK_", "CFLAGS", "CXXFLAGS",
                                                 "CPPFLAGS", "LDFLAGS", "SCONSFLAGS")),
            "external compiler flags are set")


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    start = time.perf_counter()
    checked(n.git(ROOT, "rev-parse", "--abbrev-ref", "HEAD").decode().strip() == BRANCH, "wrong branch")
    head = n.git(ROOT, "rev-parse", "HEAD").decode().strip()
    checked(head == "3c1aecdcfa6925216c8a99cbc097172500cb0b40", "unexpected entry HEAD")
    load_toolchain_environment()
    saved = {k: os.environ.get(k) for k in ("GIT_CONFIG_COUNT", "GIT_CONFIG_KEY_0", "GIT_CONFIG_VALUE_0",
                                             "GIT_CONFIG_KEY_1", "GIT_CONFIG_VALUE_1")}
    checked(not saved["GIT_CONFIG_COUNT"], "preexisting Git EOL override")
    os.environ.update(GIT_CONFIG_COUNT="2", GIT_CONFIG_KEY_0="core.autocrlf", GIT_CONFIG_VALUE_0="true",
                      GIT_CONFIG_KEY_1="core.eol", GIT_CONFIG_VALUE_1="crlf")
    try:
        files = n.source_files(ROOT, head)
    finally:
        for key, value in saved.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value
    source = n.file_map(files)
    r1.native_contract(files)

    store = Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI/native-v1"
    work = store / ("production-" + r1.ANCHOR_KEY[:24])
    receipt = work.with_suffix(".json")
    before_receipt = n.sha(receipt)
    original = json.loads(receipt.read_bytes())
    checked(n.validate_cache(work, receipt, r1.ANCHOR_KEY), "anchored R1 cache invalid")
    checked(n.sha(work / n.DLL) == original["dll_sha256"], "anchored DLL/receipt mismatch")
    engine = work / ".tools/godot.exe"
    checked(n.sha(engine) == n.ENGINE, "cached Godot identity mismatch")

    anchor, inventory = r1.archive_anchor(OUT)
    base, fingerprint = r1.toolchain_current(anchor, inventory, source)
    checked(fingerprint["stable_key"] == STABLE_R1_FINGERPRINT, "stable R1 fingerprint changed")
    checked(fingerprint["full_key_anchor"] == r1.ANCHOR_KEY, "R1 build anchor mismatch")

    initial_inventory = n.inventory(work, skip_git=True)
    dependency_binaries = {k: v for k, v in initial_inventory.items()
                           if k.startswith("third_party/godot-cpp/") and
                           k.lower().endswith((".obj", ".lib", ".dll", ".o", ".a", ".os"))}
    cache_bytes = sum(p.stat().st_size for p in work.rglob("*") if p.is_file())
    checked(shutil.disk_usage(store).free > cache_bytes + 512 * 1024**2, "insufficient space for safe R1 clone")

    with r1.locked(store):
        checked(n.sha(receipt) == before_receipt and n.validate_cache(work, receipt, r1.ANCHOR_KEY),
                "R1 cache changed before lock")
        backup = work.with_name(work.name + "-rf22causal-original-" + uuid.uuid4().hex[:8])
        quarantine = store / ("rf22causal-r1-probe-" + uuid.uuid4().hex[:8])
        work.rename(backup)
        restored = False
        try:
            shutil.copytree(backup, work, copy_function=shutil.copy2)
            checked(n.inventory(work, skip_git=True) == initial_inventory, "R1 clone differs from source cache")
            n.sync_sources(work, files, original["source"])
            (work / n.DLL).unlink(missing_ok=True)
            graph = r1.graph(work, OUT, "r1-incremental-dry-graph")
            checked(graph["cpp_compile_commands"] == 0 and graph["first_party_compile_commands"] > 0 and
                    graph["actual_command_count"] == graph["first_party_compile_commands"] + 1 and
                    not graph["managed_or_ngen_log_dependency"],
                    "dry graph is not first-party source compilations plus one link")
            build = n.scons(work, OUT / "r1-incremental-build.log")
            checked(build["cpp_compiles"] == build["bindings_generations"] == 0 and
                    build["first_party_compiles"] > 0 and build["links"] > 0,
                    "incremental R1 build rebuilt dependencies/bindings or skipped candidate source")
            n.verify_dependency(work)
            after_inventory = n.inventory(work, skip_git=True)
            dependency_after = {k: v for k, v in after_inventory.items()
                                if k.startswith("third_party/godot-cpp/") and
                                k.lower().endswith((".obj", ".lib", ".dll", ".o", ".a", ".os"))}
            checked(dependency_after == dependency_binaries, "godot-cpp binaries changed")
            diagnostic = work / n.DLL
            diagnostic_sha = n.sha(diagnostic)
            checked(diagnostic_sha != original["dll_sha256"], "diagnostic DLL did not change")
            shutil.copy2(diagnostic, OUT / "sandbox_native.rf22causal.diagnostic.dll")
        finally:
            if work.exists():
                work.rename(quarantine)
            if backup.exists():
                backup.rename(work)
            restored = n.sha(receipt) == before_receipt and n.validate_cache(work, receipt, r1.ANCHOR_KEY)
            checked(restored and n.sha(work / n.DLL) == original["dll_sha256"], "original R1 cache was not restored")
            if quarantine.exists():
                r1.remove_probe(quarantine)

    result = {"schema": "sandbox-v3-rf22-causal-r1-build-v1", "status": "PASS",
              "head": head, "runtime_source": "bbef72c34d8aba2c4170052641287508ff8355ee",
              "stable_r1_fingerprint": fingerprint["stable_key"],
              "r1_receipt_before_sha256": before_receipt, "r1_receipt_after_sha256": n.sha(receipt),
              "original_dll_sha256": original["dll_sha256"], "diagnostic_dll_sha256": diagnostic_sha,
              "engine_sha256": n.ENGINE, "dry_graph": graph, "incremental_build": build,
              "godot_cpp_binary_files_preserved": len(dependency_binaries),
              "production_cache_restored": True, "elapsed_seconds": round(time.perf_counter() - start, 3)}
    (OUT / "r1-build-receipt.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
