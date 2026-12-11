#!/usr/bin/env python3
"""Independently qualify immutable CPU evidence after an instrument-only CI failure.

The original C++ test had completed all 54 exact physical ON/OFF comparisons and
four unchanged regression binaries; MSYS2 then lacked the Python executable.
This replays the verification from a SHA-pinned ZIP, not the costly compilation.
"""
import csv
import hashlib
import io
import json
import statistics
import sys
import zipfile
from pathlib import Path

archive = Path(sys.argv[1])
destination = Path(sys.argv[2])
EXPECTED_SHA = "d41b1f9ff267336a5fb8b41c291a4a91799a91f53bc582a6ce07cab26bbd9aab"
ACTUAL_SHA = hashlib.sha256(archive.read_bytes()).hexdigest()
assert ACTUAL_SHA == EXPECTED_SHA, "archived CPU evidence SHA256 mismatch"

with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None, "archive member CRC invalid"
    entries = z.namelist()
    def read(name):
        assert entries.count(name) == 1, (name, entries)
        return z.read(name).decode("utf-8-sig")
    rows = list(csv.DictReader(io.StringIO(read("differential.csv"))))
    trace = read("differential-status.txt")
    assert "R9G_G2A_CERTIFIED_FAST_SWEEP_PASS" in trace
    expected_logs = {
        "rpl1_motion": "RPL1_MOTION_GCC_MSVC_FOCAL_PASS",
        "r14_channel": "RPL3_R14_NARROW_FLOW_PASS",
        "g21_relay": "G21_RELAY_CORE_PASS",
        "rpl2_basins": "RPL2_BASINS_GCC_MSVC_FOCAL_PASS",
    }
    for name, marker in expected_logs.items():
        assert marker in read(f"{name}-regression.log"), name + " regression missing"

assert len(rows) == 108, "108 OFF/ON rows required; no missing workload"
by_case = {}
for row in rows:
    key = (row["case"], int(row["slots"]), int(row["rep"]))
    mode = int(row["diagnostic_on"])
    assert mode in (0, 1) and mode not in by_case.setdefault(key, {}), "duplicate run"
    by_case[key][mode] = row
assert len(by_case) == 54 and all(set(v) == {0, 1} for v in by_case.values())
cases = {(name, slots) for name, slots, _ in by_case}
assert len(cases) == 18
assert all({i for name, n, i in by_case if name == case and n == slots} == {0, 1, 2}
           for case, slots in cases), "three paired repetitions missing"

physically_compared = (
    "substeps", "collisions", "blocked", "suspended", "conflicts",
    "deferred", "narrowing"
)
volume_cols = ("vol_1_5_ticks", "vol_6_20_ticks", "vol_gt20_ticks")
groups = {}
for (name, slots, rep), pair in sorted(by_case.items()):
    baseline, candidate = pair[0], pair[1]
    for key in physically_compared:
        assert baseline[key] == candidate[key], (name, slots, rep, key)
    # Original profiling was deliberately enabled only for the ON run.
    # OFF has a zero observational census, NOT missing particles.
    assert sum(int(baseline[x]) for x in volume_cols) == 0
    assert sum(int(candidate[x]) for x in volume_cols) == slots * 12
    assert int(baseline["fast_trials"]) == 0
    assert int(baseline["fast_accepted"]) == 0
    assert int(baseline["fast_saved_body_checks"]) == 0
    trials = int(candidate["fast_trials"])
    accepted = int(candidate["fast_accepted"])
    fallback = int(candidate["fast_fallbacks"])
    assert trials == accepted + fallback
    assert int(candidate["fast_saved_body_checks"]) >= accepted
    off_sdf, on_sdf = int(baseline["sdf_misses"]), int(candidate["sdf_misses"])
    assert off_sdf > 0 and on_sdf > 0
    if name in ("free_fall", "wide_cave", "unknown_edit"):
        assert accepted > 0 and on_sdf < off_sdf, (name, slots, rep)
        if name == "unknown_edit":
            assert fallback > 0, "UNKNOWN must not be cached as free"
    else:
        assert accepted == 0 and on_sdf == off_sdf, (name, slots, rep)
    groups.setdefault(f"{name}/{slots}", []).append({
        "saved": off_sdf - on_sdf, "off": off_sdf, "on": on_sdf,
        "accepted": accepted, "fallbacks": fallback
    })

summary = {}
for key, entries in sorted(groups.items()):
    assert len(entries) == 3
    saved = sum(x["saved"] for x in entries)
    denominator = sum(x["off"] for x in entries)
    summary[key] = {
        "pairs": 3,
        "accepted_envelope_certificates": sum(x["accepted"] for x in entries),
        "conservative_fallbacks": sum(x["fallbacks"] for x in entries),
        "sdf_misses_off": denominator,
        "sdf_misses_on": sum(x["on"] for x in entries),
        "sdf_misses_reduction_percent": round(100 * saved / denominator, 3)
    }
result = {
    "schema": "r9g-g2a-cpu-archival-independent-verification-v1",
    "verification": "PASS",
    "original_run_id": 48787078025,
    "original_run_status": "FAIL_INFRASTRUCTURE_PYTHON_NOT_FOUND_DO_NOT_RELABEL",
    "original_source_sha": "3c6adb9c7be7d44ea36ea8374517fb6b552740ba",
    "original_artifact_id": 16524694715,
    "original_archive_sha256": ACTUAL_SHA,
    "original_core_blob_sha": "c32b149b7d95f98d9a3800d149751cfb4c3c27c2",
    "exact_54_pairs": True,
    "physical_trace_identical": "asserted by the original C++ executable for all 54 pairs",
    "original_unchanged_core_regressions": list(expected_logs.keys()),
    "groups": summary,
    "limits": [
        "Only analytical-SDF workload, not a 512-parcel integrated Voxel Tools cave.",
        "Baseline diagnostic counters were disabled while candidate's were enabled; observational volume counters cannot be directly compared.",
        "Timing medians are confounded by asymmetric instrumentation; use SDF miss deltas and physical equality only, do not claim actual solver speedup.",
        "Original Action remains FAIL; independent SHA-pinned artifact verifier passes.",
        "Original R9-F 47L/5L physical gates remain FAIL; no pin promotion."
    ]
}
destination.mkdir(parents=True, exist_ok=True)
(destination / "verified_cpu.json").write_text(
    json.dumps(result, indent=2, ensure_ascii=False), encoding="utf-8"
)
print("R9G_G2A_54_PAIR_ARCHIVAL_VERIFIED_PASS",
      "free_fall_512", summary["free_fall/512"],
      "UNKNOWN_fallback", summary["unknown_edit/512"]["conservative_fallbacks"])
