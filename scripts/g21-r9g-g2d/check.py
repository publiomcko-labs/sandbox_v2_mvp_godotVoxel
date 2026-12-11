#!/usr/bin/env python3
"""Independent, strict R9-G2d-1 C++ differential receipt checker."""
import csv
import json
import sys
from pathlib import Path

root = Path(sys.argv[1])
label = sys.argv[2]
rows = list(csv.DictReader((root / f"{label}.csv").open(encoding="utf-8", newline="")))
assert len(rows) == 48, f"expected 48 rows, got {len(rows)}"
pairs = {}
for r in rows:
    k = (r["case"], int(r["slots"]), int(r["rep"]))
    mode = int(r["cache_on"])
    assert mode in (0, 1) and mode not in pairs.setdefault(k, {}), (k, mode)
    pairs[k][mode] = r
assert len(pairs) == 24 and all(set(v) == {0, 1} for v in pairs.values())
groups = {}
for k, p in sorted(pairs.items()):
    name, count, rep = k
    off, on = p[0], p[1]
    assert rep in (0, 1, 2)
    assert name in ("open", "floor", "edit") and count in (1, 64, 128, 512)
    assert name == "open" or count in (128, 512)
    for col in ("motion_sdf_calls", "fast_trials", "fast_accepted",
                "substeps", "collisions", "suspended", "conflicts", "ledger_exact"):
        assert off[col] == on[col], (k, col)
    assert off["ledger_exact"] == "1"
    assert int(off["cache_hits"]) == 0
    assert int(on["proof_calls"]) <= int(off["proof_calls"])
    if name == "open":
        assert int(on["cache_hits"]) > 0
        assert int(on["proof_sdf_samples"]) < int(off["proof_sdf_samples"])
    if name == "edit":
        assert int(on["cache_invalidations"]) > 0
        assert int(on["suspended"]) >= count * 2
    groups.setdefault(f"{name}/{count}", []).append({
        "proof_sdf_off": int(off["proof_sdf_samples"]),
        "proof_sdf_on": int(on["proof_sdf_samples"]),
        "hits": int(on["cache_hits"]),
        "misses": int(on["cache_misses"]),
        "rechecks": int(on["residency_calls"]),
        "recheck_ns": int(on["residency_check_ns"]),
        "evictions": int(on["cache_evictions"]),
    })
assert len(groups) == 8 and all(len(v) == 3 for v in groups.values())
log = (root / f"{label}-status.log").read_text(encoding="utf-8")
assert "R9G_G2D_DIRECT_ADVERSARIAL_PASS" in log
assert "R9G_G2D_CORE_DIFFERENTIAL_PASS pairs=24" in log
summary = {}
for group, reps in groups.items():
    before = sum(x["proof_sdf_off"] for x in reps)
    after = sum(x["proof_sdf_on"] for x in reps)
    summary[group] = {
        "reps": 3,
        "hits": sum(x["hits"] for x in reps),
        "proof_sdf_off": before,
        "proof_sdf_on": after,
        "saved_proof_sdf_reads": before - after,
        "rechecks": sum(x["rechecks"] for x in reps),
        "recheck_ns_descriptive": sum(x["recheck_ns"] for x in reps),
        "evictions": sum(x["evictions"] for x in reps),
    }
assert summary["open/512"]["saved_proof_sdf_reads"] > 0
out = {
    "schema": "r9g-g2d1-core-analytic-v1",
    "compiler": label,
    "status": "CORE_POSITIVE_BOX_CACHE_FOCAL_PASS",
    "exact_pairs": len(pairs),
    "source": "unchanged RPL1 MotionCore, analytic full-box SDF proof",
    "groups": summary,
    "limitations": [
        "Not a Native/VoxelTool resident proof or a 512-real Human37 replay.",
        "Proof source performs deterministic analytic vertex SDF tests; saved reads are proof-only, not a 512-real FPS claim.",
        "Different environment/epoch means full cache reset; Native integration requires live authority and tile residency receipts.",
        "No change to physical solver, hydraulic thresholds, ledger, approved pin or DFL5."
    ],
}
(root / f"{label}-summary.json").write_text(
    json.dumps(out, indent=2), encoding="utf-8")
print("R9G_G2D_CORE_VALIDATOR_PASS", label, len(pairs),
      summary["open/512"])
