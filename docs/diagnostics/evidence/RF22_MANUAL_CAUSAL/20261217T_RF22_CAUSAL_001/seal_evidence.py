#!/usr/bin/env python3
"""Seal selected text evidence; large binaries, cache, and cloned project excluded."""
from __future__ import annotations
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent
FILES = [
    "replay.py", "replay-summary.json", "causal-diagnosis.md", "seal_evidence.py", "write_task_receipt.py", "task-receipt.json",
    "runtime-observability.diff",
    "builds/run_core_focals.py", "builds/core-focals-receipt.json",
    "builds/rf22a-gcc-compile.log", "builds/rf22a-gcc-run.log",
    "builds/rf22a-msvc-compile.log", "builds/rf22a-msvc-run.log",
    "builds/rf22b-gcc-compile.log", "builds/rf22b-gcc-run.log",
    "builds/rf22b-msvc-compile.log", "builds/rf22b-msvc-run.log",
    "builds/r1_diagnostic_build.py", "builds/r1-build/r1-build-receipt.json",
    "builds/r1-build/r1-incremental-dry-graph.txt.gz",
    "builds/r1-build/r1-incremental-build.log",
    "builds/r1-build/r1-incremental-build-objects.txt",
    "builds/godot-parser.stdout.log", "builds/godot-parser.stderr.log",
    "ci-opt2-plan.json", "ci-opt2-affected-scope.json", "builds/run_ci_opt2_core.py", "builds/compare_negotiated_boundary_base.py", "builds/create_ci_opt2_affected_scope.py", "builds/pack_ci_opt2_evidence.py", "builds/ci-opt2-evidence.zip",
]
lines = []
for rel in sorted(set(FILES)):
    target = ROOT / rel
    data = target.read_bytes()
    if not rel.endswith((".gz", ".zip")):
        data = data.replace(b"\r\n", b"\n")
        target.write_bytes(data)
    digest = hashlib.sha256(data).hexdigest()
    lines.append(f"{digest}  {rel}  {len(data)} bytes")
(ROOT / "SHA256SUMS").write_bytes(("\n".join(lines) + "\n").encode("ascii"))
print(f"SEALED {len(lines)} selected files")
