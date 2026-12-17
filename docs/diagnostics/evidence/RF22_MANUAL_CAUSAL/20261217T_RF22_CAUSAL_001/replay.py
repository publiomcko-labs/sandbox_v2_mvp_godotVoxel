#!/usr/bin/env python3
"""Authenticate and summarize the published RF2.2 manual session trace."""
from __future__ import annotations

import collections
import gzip
import hashlib
import json
from pathlib import Path


ROOT = Path(__file__).resolve().parents[5]
SESSION = ROOT / "docs/diagnostics/evidence/RF22_MANUAL_SESSION/20261217T151014Z-610b3602"
OUT = Path(__file__).with_name("replay-summary.json")


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


manifest = json.loads((SESSION / "publication-manifest.json").read_text(encoding="utf-8"))
hashes: dict[str, dict[str, str]] = {}
for name, expected in manifest["files"].items():
    if name.endswith("uncompressed_sha256"):
        continue
    data = (SESSION / name).read_bytes()
    actual = sha(data)
    assert actual == expected, f"{name}: {actual} != {expected}"
    hashes[name] = {"sha256": actual, "result": "PASS"}
    if name.endswith(".gz"):
        key = name.removesuffix(".gz") + ".uncompressed_sha256"
        raw_hash = sha(gzip.decompress(data))
        assert raw_hash == manifest["files"][key], f"{key}: {raw_hash} != {manifest['files'][key]}"
        hashes[key] = {"sha256": raw_hash, "result": "PASS"}

raw = gzip.decompress((SESSION / "simulation.jsonl.gz").read_bytes())
records = [json.loads(line) for line in raw.splitlines()]
counts = collections.Counter(record["kind"] for record in records)
ticks = [record["tick"] for record in records if record["kind"] == "hydraulic_tick"]
samples = [record for record in records if record["kind"] == "sample"]
edits = [record["edit"] for record in records if record["kind"] == "terrain_edit"]
step_sums: collections.Counter[str] = collections.Counter()
step_max: collections.Counter[str] = collections.Counter()
for tick in ticks:
    for key, value in tick["step"].items():
        if isinstance(value, (int, float)) and not isinstance(value, bool):
            step_sums[key] += value
            step_max[key] = max(step_max[key], value)

basin54 = []
particle_series: dict[int, list[dict]] = collections.defaultdict(list)
for sample in samples:
    snap = sample["rpl2_snapshot"]
    basin = next((item for item in snap["basins"] if item.get("id") == "rpl:basin:54"), None)
    if basin:
        cut = basin.get("g20_cut", {})
        basin54.append({
            "sample": sample["sample"], "utc": sample["utc"],
            "stored_litres": basin.get("litres"), "capacity_litres": basin.get("capacity_litres"),
            "capacity_state": basin.get("g20_capacity_limit_state"), "head_m": basin.get("head_m"),
            "capacity_expansions": cut.get("capacity_expansions"), "survey_state": cut.get("state"),
            "survey_attempts": cut.get("attempts"), "geometric_steps": cut.get("geometric_steps"),
            "visited_nodes": cut.get("visited_nodes"), "queued_nodes": cut.get("queued_nodes"),
            "cumulative_survey_work_ms": cut.get("work_ms"),
            "intake_attempts": basin.get("g20_intake_attempts"),
            "intake_sdf_queries": basin.get("g20_intake_sdf_queries"),
        })
    for parcel in snap["parcels"]:
        particle_series[parcel["id"]].append({
            "sample": sample["sample"], "utc": sample["utc"], "id": parcel["id"],
            "litres": parcel["litres"], "position": parcel["position"],
            "velocity": parcel["velocity"], "phase": parcel["phase"],
            "blocked_contact_ticks": parcel["blocked_contact_ticks"],
            "g20_floor_contact": parcel.get("g20_floor_contact"),
            "g20_current_known": parcel.get("g20_current_known"),
            "g20_candidate": parcel.get("g20_candidate"),
            "g20_reason": parcel.get("g20_reason"),
            "g20_retention_s": parcel.get("g20_retention_s"),
            "source_opening": parcel.get("source_opening"),
        })

session_report = json.loads((SESSION / "session-report.json").read_text(encoding="utf-8"))
analysis = session_report["mechanism_analysis"]
host_raw = gzip.decompress((SESSION / "host-metrics.jsonl.gz").read_bytes())
host = [json.loads(line) for line in host_raw.splitlines()]
host_pid = [row for row in host if row.get("pid") == session_report["identity"]["pid"]]

out = {
    "schema": "sandbox-v3-rf22-manual-replay-v1",
    "session_id": manifest["session_id"],
    "branch": manifest["branch"],
    "source_head_reference": manifest["source_head_reference"],
    "runtime_source_revision": manifest["runtime_source_revision"],
    "loaded_dll_sha256": manifest["loaded_dll_sha256"],
    "hashes": hashes,
    "trace": {
        "decompressed_bytes": len(raw), "decompressed_sha256": sha(raw),
        "raw_line_count": len(records), "record_counts": dict(counts),
        "sample_count": len(samples), "first_sample": samples[0]["sample"],
        "last_sample": samples[-1]["sample"], "first_sample_utc": samples[0]["utc"],
        "last_sample_utc": samples[-1]["utc"], "revision_start": samples[0]["terrain_revision"],
        "revision_end": samples[-1]["terrain_revision"], "accepted_edits": len(edits),
        "accepted_edit_revisions": [e["revision"] for e in edits if e.get("result") == "accepted"],
        "hydraulic_call_records": len(ticks), "fixed_ticks_sum": int(step_sums["ticks"]),
        "first_call_utc": ticks[0]["utc"], "last_call_utc": ticks[-1]["utc"],
        "ledger_inexact_tick_calls": sum(not t["step"].get("ledger_exact", False) for t in ticks),
        "ledger_inexact_samples": sum(not s["rpl2_snapshot"].get("ledger_exact", False) for s in samples),
    },
    "counter_sums": {key: step_sums[key] for key in [
        "rf22a_contact_sweep_trials", "rf22a_contact_sweep_accepted",
        "rf22b_floor_attempts", "rf22b_floor_accepted", "rf22b_floor_deferred",
        "rf22b_floor_unknown", "rf22b_floor_body_unproved", "rf22b_floor_no_witness",
        "absorbed_litres", "emitted_litres", "sdf_queries", "rpl3_step_ms",
        "rpl3_motion_ms", "rpl3_intake_contact_ms", "rpl3_absorber_survey_ms",
        "rpl3_absorber_parcels_ms", "rpl3_absorber_prepare_ms", "rpl3_remap_ms",
        "rpl3_relay_ms", "rpl3_interface_ms", "rpl3_owner_turn_ms",
        "rpl3_consolidate_ms", "rpl3_subdivided", "rpl3_coalesced"]},
    "counter_max_per_call": {key: step_max[key] for key in [
        "rf22a_contact_sweep_trials", "rf22b_floor_attempts", "absorbed_litres", "sdf_queries"]},
    "reported_mechanisms": analysis,
    "basin54_samples": basin54,
    "stationary_blocked_particle_series": {
        str(p["id"]): particle_series.get(p["id"], [])
        for p in analysis["stationary_blocked_particles_at_close"]
    },
    "host_metrics": {
        "samples": len(host), "pid_samples": len(host_pid),
        "cpu_average_percent_of_machine": sum(x.get("cpu_percent_of_machine", 0) for x in host_pid) / max(1, len(host_pid)),
        "cpu_peak_percent_of_machine": max((x.get("cpu_percent_of_machine", 0) for x in host_pid), default=0),
        "working_set_peak_bytes": max((x.get("working_set_bytes", 0) for x in host_pid), default=0),
    },
}
OUT.write_text(json.dumps(out, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
print(json.dumps({"out": str(OUT), "trace": out["trace"], "counter_sums": out["counter_sums"],
                  "host_metrics": out["host_metrics"], "hashes": hashes}, indent=2, ensure_ascii=False))
