#!/usr/bin/env python3
"""R9-G2d-2: real VoxelTool 19-edit triplet with strict provenance and safety."""
import json
import statistics
import sys
from pathlib import Path

root = Path(sys.argv[1])
n = int(sys.argv[2])
assert n == 1, "G2d-2 focal authorizes one bounded three-mode triplet"
modes = ("OFF", "G2A", "G2D")
outputs = []
for triplet in range(n):
    recs = {}
    for mode in modes:
        path = root / f"p{triplet}-{mode}" / "metadata.json"
        if not path.is_file():
            raise SystemExit(f"Missing real Native receipt {path}")
        d = json.loads(path.read_text(encoding="utf-8-sig"))
        expected = ("0", "0") if mode == "OFF" else (
            "1", "1" if mode == "G2D" else "0")
        if (d.get("status"), d.get("reason")) != (
                "PASS", "R9G_R6_REAL_NATIVE_TRACE_PASS"):
            raise SystemExit(f"Native physical gate failed: {mode}, {d.get('reason')}")
        if (d.get("g2a_mode"), d.get("g2d_mode")) != expected:
            raise SystemExit(f"Native experimental flag mismatch in {mode}")
        if d.get("trace_mode") != "OFF" or not d.get("final", {}).get(
                "ledger_exact"):
            raise SystemExit(f"Native exact ownership / trace missing in {mode}")
        metrics = d.get("r6_metrics", {})
        if (int(metrics.get("edits_accepted", 0)) != 19 or
                int(metrics.get("source_emitted_litres", 0)) <= 0 or
                int(metrics.get("peak_parcels", 0)) <= 0):
            raise SystemExit(f"Missing same 19 physical edits and flow in {mode}")
        observations = d.get("observations", [])
        if len(observations) < 8 or not all(
                o.get("ledger_exact") and int(o.get("parcel_litres", -1)) >= 0
                for o in observations):
            raise SystemExit(f"Missing physical parcel/ledger receipts {mode}")
        if mode != "OFF" and int(metrics.get(
                "g2a_accepted_observed_frames_sum", 0)) == 0:
            raise SystemExit(f"No real G2a VoxelTool Free envelope in {mode}")
        if mode == "OFF" and int(metrics.get(
                "g2a_accepted_observed_frames_sum", -1)) != 0:
            raise SystemExit("G2a bypassed when OFF")
        if mode != "G2D" and int(metrics.get(
                "g2d_hits_per_frame_sum", -1)) != 0:
            raise SystemExit("G2d reused certificates while disabled")
        if mode == "G2D" and int(metrics.get(
                "g2d_stale_per_frame_sum", 0)) != 0:
            raise SystemExit("Stale cache candidate observed in Native mode")
        for o in observations:
            if bool(o.get("g2d_cache_requested", mode == "G2D")) != (mode == "G2D"):
                raise SystemExit(f"Native G2d request mismatch in {mode}")
            active = bool(o.get("g2d_cache_enabled"))
            if active and mode != "G2D":
                raise SystemExit(f"G2d active outside opt-in in {mode}")
            if int(metrics.get("peak_parcels", 0)) < 128 and active:
                raise SystemExit(f"G2d active below screening floor in {mode}")
            if not active and (
                int(o.get("g2d_cache_hits", 0)) or
                int(o.get("g2d_cache_lookups", 0))):
                raise SystemExit(f"G2d consulted while screened OFF in {mode}")
            if int(o.get("g2d_cache_stale", 0)):
                raise SystemExit(f"Stale cached certificate reported in {mode}")
            if int(o.get("g2d_cache_hits", 0)) > int(o.get(
                    "g2d_residency_checks", 0)):
                raise SystemExit(f"Cache hit without residency check {mode}")
            if int(o.get("g2d_cache_hits", 0)) > int(o.get(
                    "g2d_cache_lookups", 0)):
                raise SystemExit(f"Cache hit exceeds lookups in {mode}")
            if any(float(o.get(x, 0)) < 0 for x in (
                    "motion_ms", "step_ms", "sdf_queries",
                    "g2a_proof_interpolations")):
                raise SystemExit(f"Invalid physical telemetry in {mode}")
        recs[mode] = d
        outputs.append({
            "triplet": triplet, "mode": mode,
            "source": d["source_sha"], "dll": d["dll_sha256"],
            "engine": d["engine_sha256"],
            "sample_count": len(observations),
            "edits_accepted": metrics["edits_accepted"],
            "peak_parcels": metrics["peak_parcels"],
            "emitted_litres": metrics["source_emitted_litres"],
            "g2a_accepted_observed": metrics["g2a_accepted_observed_frames_sum"],
            "g2a_trials_observed": metrics["g2a_trials_observed_frames_sum"],
            "g2d_hits_observed": metrics.get("g2d_hits_per_frame_sum", 0),
            "g2d_residency_observed": metrics.get(
                "g2d_residency_per_frame_sum", 0),
            "g2a_proof_interpolations_observed": metrics.get(
                "g2a_proof_interpolations_per_frame_sum", 0),
            "median_motion_ms": statistics.median(
                o["motion_ms"] for o in observations),
            "median_step_ms": statistics.median(
                o["step_ms"] for o in observations),
            "median_sdf_step": statistics.median(
                o["sdf_queries"] for o in observations)
        })
    for k in ("source_sha", "dll_sha256", "engine_sha256"):
        if not recs["OFF"].get(k) or len({recs[m][k] for m in modes}) != 1:
            raise SystemExit(f"Physical triplet identity mismatch for {k}")
    edit_ledger = [[(e.get("n"), e.get("p")) for e in recs[m]["edits"]]
                   for m in modes]
    if any(e != edit_ledger[0] for e in edit_ledger[1:]):
        raise SystemExit("Real brush positions/order diverged across modes")
    sim_times = [float(recs[m]["r6_metrics"]["end_sim_s"]) for m in modes]
    if max(sim_times) - min(sim_times) > .25:
        raise SystemExit("Non-comparable physical simulation time horizons")

g2a, g2d = outputs[1], outputs[2]
hits = int(g2d["g2d_hits_observed"])
g2a_reads = int(g2a["g2a_proof_interpolations_observed"])
g2d_reads = int(g2d["g2a_proof_interpolations_observed"])
g2a_trials = max(1, int(g2a["g2a_trials_observed"]))
g2d_trials = max(1, int(g2d["g2a_trials_observed"]))
normalized_proof_reads_g2a = g2a_reads / g2a_trials
normalized_proof_reads_g2d = g2d_reads / g2d_trials
positive_reduction = hits > 0 and (
    normalized_proof_reads_g2d < normalized_proof_reads_g2a)
report = {
    "schema": "r9g-g2d2-native-real-voxel-triplet-v1",
    "status": ("REAL_NATIVE_G2D_POSITIVE_REUSE_FOCAL_PASS"
               if positive_reduction else
               "REAL_NATIVE_PHYSICS_PASS_CACHE_PERFORMANCE_NOT_PROVEN"),
    "triplets": n,
    "sessions": outputs,
    "g2d_physical_hits_observed_frames_sum": hits,
    "g2a_proof_interpolations_per_fast_trial": normalized_proof_reads_g2a,
    "g2d_proof_interpolations_per_fast_trial": normalized_proof_reads_g2d,
    "normalized_proof_cost_reduction_observed": positive_reduction,
    "native_qualification": (
        "PERFORMANCE_QUALIFIED" if positive_reduction
        else "LOW_DENSITY_INCONCLUSIVE" if int(g2d["peak_parcels"]) < 128
        else "NO_VERIFIED_REAL_GAIN"),
    "limitations": [
        "Observed-frame sums and GPU medians are descriptive, not controlled 512-real statistical speedup.",
        "No strong VoxelTool tile-generation API; cache cannot persist across Motion ticks and checks current LOD0 residency on every hit.",
        "The 19 real edits happen before focal motion in this fixture; edit/stream mid-tick and forced unload/reload require additional negative Native tests.",
        "R9-F 47L/5L/512-full integrated gates remain FAIL; pin, launcher and DFL5 unchanged."
    ]
}
(root / "gpu_summary.json").write_text(json.dumps(
    report, indent=2), encoding="utf-8")
print("R9G_G2D_NATIVE_TRIPLET_PHYSICAL_PASS",
      "hits=", hits, "norm_g2a=", normalized_proof_reads_g2a,
      "norm_g2d=", normalized_proof_reads_g2d)
if not positive_reduction:
    if int(g2d["peak_parcels"]) < 128:
        raise SystemExit(
            "G2D2_LOW_DENSITY_NOT_PERFORMANCE_QUALIFIED: "
            "real peak below 128-parcel screening floor; "
            "do not claim Native cache speedup")
    raise SystemExit("Real Native G2d cache saved no verified normalized SDF proof cost")
print("R9G_G2D_NATIVE_POSITIVE_REUSE_PASS")
