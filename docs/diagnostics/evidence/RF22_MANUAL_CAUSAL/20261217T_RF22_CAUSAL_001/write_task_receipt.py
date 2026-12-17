#!/usr/bin/env python3
"""Write a compact receipt for the manual-session causal follow-up."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[5]
package = Path(__file__).resolve().parent
report = root / "docs/diagnostics/G21_RF22_MANUAL_CAUSAL_RECOVERY.md"
core = json.loads((package / "builds/core-focals-receipt.json").read_text())
r1 = json.loads((package / "builds/r1-build/r1-build-receipt.json").read_text())
receipt = {
    "schema": "sandbox-v3-rf22-manual-causal-receipt-v1",
    "task": "RF22_MANUAL_CAUSAL_RECOVERY/20261217T_RF22_CAUSAL_001",
    "branch": "exp/v3-reservoir-parcels",
    "base_head": "3c1aecdcfa6925216c8a99cbc097172500cb0b40",
    "manual_runtime_source": "bbef72c34d8aba2c4170052641287508ff8355ee",
    "manual_loaded_dll_sha256": "fc21dc854a344f5eb9652acb1a036505d0087df65178de48f0095f2f2b664a5f",
    "original_r1_dll_sha256": r1["original_dll_sha256"],
    "diagnostic_dll_sha256": r1["diagnostic_dll_sha256"],
    "engine_sha256": r1["engine_sha256"],
    "r1_fingerprint": r1["stable_r1_fingerprint"],
    "r1_receipt_before_sha256": r1["r1_receipt_before_sha256"],
    "r1_receipt_after_sha256": r1["r1_receipt_after_sha256"],
    "r1_incremental_build": r1["incremental_build"],
    "production_cache_restored": r1["production_cache_restored"],
    "core_focals": {"status": core["status"], "cases": core["results"]},
    "native_parser": {
        "status": "PARTIAL",
        "voxel_tools_api_marker": "A0_VOXEL_CPP_API_OK",
        "exit_code": -1073741819,
        "reason": "headless editor shutdown access violation after extension/parser load",
    },
    "native_integrated_scenario": "NOT_RUN",
    "front_status": {"A": "PARTIAL", "B": "PARTIAL", "blocked_parcels": "PARTIAL", "C": "PARTIAL", "D": "PARTIAL", "E": "NOT_REACHED"},
    "runtime_physics_changed": False,
    "benchmark_or_manual_campaign": "NOT_RUN",
    "report_sha256": hashlib.sha256(report.read_bytes()).hexdigest(),
}
(package / "task-receipt.json").write_bytes((json.dumps(receipt, indent=2) + "\n").encode("utf-8"))
print(json.dumps(receipt, indent=2))
