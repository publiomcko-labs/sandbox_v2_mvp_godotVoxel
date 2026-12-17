#!/usr/bin/env python3
"""Recompute 1-5 L sighting and same-ID transition statistics from RF22DE JSON."""
import csv
import gzip
import hashlib
import json
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[5]
SOURCE = ROOT / "docs/diagnostics/evidence/RF22DE_INTEGRATED/20261217T_C_CONTROL/published"
OUT = Path(__file__).resolve().parent


def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def band(litres):
    if litres <= 5:
        return "1-5L"
    if litres < 20:
        return "6-19L"
    if litres < 100:
        return "20-99L"
    if litres < 250:
        return "100-249L"
    return "250L+"


def main():
    manifest = []
    for row in (SOURCE / "SHA256SUMS").read_text(encoding="ascii").splitlines():
        expected, name = row.split("  ", 1)
        path = SOURCE / name
        actual = sha(path)
        manifest.append({"path": name, "expected": expected, "actual": actual,
                         "bytes": path.stat().st_size, "pass": actual == expected})
    if not all(x["pass"] for x in manifest):
        raise SystemExit("RF22DE evidence SHA256SUMS mismatch")

    summary = {"schema": "rf22_microparcel_offline_audit_v1",
               "source_manifest_entries": len(manifest), "source_manifest_verified": True,
               "runs": {}, "limitations": [
                   "A sighting is a parcel present in one saved snapshot, not a unique birth.",
                   "The old reports have no birth/death event identity, per-ID intake outcome, or destination link.",
                   "They have no split/merge parent-child event records; genealogy is not recoverable from snapshots.",
                   "A source_opening value records source attribution, but cannot prove which event created an ID.",
                   "First/last observed times are interval-censored and disappearances cannot be assigned to absorption.",
                   "The old pair had no RF_C123 event trace; do not infer causal transfer or individual absorption."]}
    episode_rows = []
    for mode in ("baseline", "candidate"):
        path = SOURCE / f"{mode}-report.json.gz"
        with gzip.open(path, "rt", encoding="utf-8") as f:
            report = json.load(f)
        timeline = report["timeline"]
        by_id = defaultdict(list)
        sightings = Counter()
        active = []
        volume_samples = Counter()
        opening_sources = Counter()
        quiet_small = 0
        absorbed = emitted = coalesced = subdivided = 0
        for index, row in enumerate(timeline):
            active.append(len(row["parcels"]))
            step = row["mechanisms"]["step"]
            emitted += int(step.get("emitted_litres", 0))
            absorbed += int(step.get("absorbed_litres", 0))
            coalesced += int(step.get("rpl3_coalesced", 0))
            subdivided += int(step.get("rpl3_subdivided", 0))
            for p in row["parcels"]:
                litres = int(p["litres"])
                sightings[band(litres)] += 1
                volume_samples[litres] += 1
                source = p.get("source_opening") or ""
                if source:
                    opening_sources[source] += 1
                speed = sum(float(x) ** 2 for x in p.get("velocity", [])) ** 0.5
                if 1 <= litres <= 5 and speed <= 0.09:
                    quiet_small += 1
                by_id[str(p["id"])].append({"index": index,
                    "sim_s": float(row["simulated_seconds"]), "litres": litres,
                    "source_opening": source, "phase": p.get("phase"),
                    "speed_mps": speed, "position": p.get("position"),
                    "revision": row.get("revision")})

        transitions = Counter()
        in_small_ids = set()
        born_seen = 0
        exits = 0
        duration = []
        for pid, states in by_id.items():
            for s in states:
                if 1 <= s["litres"] <= 5:
                    in_small_ids.add(pid)
            for a, b in zip(states, states[1:]):
                if b["index"] == a["index"] + 1:
                    transitions[f"{band(a['litres'])}->{band(b['litres'])}"] += 1
                    if not (1 <= a["litres"] <= 5) and 1 <= b["litres"] <= 5:
                        transitions["enter_1_5_same_id"] += 1
                    if 1 <= a["litres"] <= 5 and not (1 <= b["litres"] <= 5):
                        transitions["leave_1_5_same_id"] += 1
            if states and 1 <= states[0]["litres"] <= 5:
                born_seen += 1
            if states and 1 <= states[-1]["litres"] <= 5:
                exits += 1
            span = states[-1]["sim_s"] - states[0]["sim_s"]
            duration.append(max(0.0, span))
            episodes = 1
            for a, b in zip(states, states[1:]):
                if b["index"] > a["index"] + 1:
                    episodes += 1
            episode_rows.append({"mode": mode, "parcel_id": pid,
                "first_snapshot": states[0]["index"], "last_snapshot": states[-1]["index"],
                "episodes_observed": episodes, "first_litres": states[0]["litres"],
                "last_litres": states[-1]["litres"],
                "ever_1_5L": any(1 <= s["litres"] <= 5 for s in states),
                "1_5L_sightings": sum(1 for s in states if 1 <= s["litres"] <= 5),
                "source_openings": ";".join(sorted({s["source_opening"] for s in states if s["source_opening"]})),
                "first_time_s": states[0]["sim_s"], "last_time_s": states[-1]["sim_s"],
                "observed_span_s": span,
                "immobile_1_5L_sightings_le_0_09mps": sum(1 for s in states if 1 <= s["litres"] <= 5 and s["speed_mps"] <= .09)})

        final = report["final"]
        summary["runs"][mode] = {
            "status": report["status"], "reason": report["reason"],
            "snapshots": len(timeline), "small_parcel_sightings_reported": len(report["small_parcel_observations"]),
            "recomputed_volume_band_sightings": dict(sightings),
            "small_parcel_unique_ids_ever_observed": len(in_small_ids),
            "parcel_ids_observed_any_size": len(by_id),
            "first_snapshot_1_5L_ids": born_seen,
            "last_snapshot_1_5L_ids": exits,
            "same_id_consecutive_transitions": dict(transitions),
            "same_id_observed_span_s": {"mean": sum(duration)/len(duration) if duration else 0,
                "max": max(duration, default=0)},
            "small_sightings_with_speed_le_0_09mps": quiet_small,
            "source_opening_sightings_top20": opening_sources.most_common(20),
            "emitted_litres_over_saved_steps": emitted,
            "absorbed_litres_over_saved_steps": absorbed,
            "coalesced_counter_sum": coalesced, "subdivided_counter_sum": subdivided,
            "final_active_ids": len(final.get("parcels", [])),
            "final_mobile_litres": final.get("parcel_litres"),
            "final_stored_litres": final.get("reservoir_litres"),
            "ledger_exact": final.get("ledger_exact"),
            "lineage_field_present_in_snapshot": any("split_lineage_id" in p for row in timeline for p in row["parcels"]),
            "per_id_birth_or_absorption_event_present": False,
            "per_id_destination_present": False}
    (OUT / "microparcel-audit.json").write_text(json.dumps(summary, indent=2)+"\n", encoding="utf-8")
    with (OUT / "microparcel-id-episodes.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(episode_rows[0]))
        writer.writeheader(); writer.writerows(episode_rows)
    with (OUT / "input-hash-audit.json").open("w", encoding="utf-8") as f:
        json.dump({"verified": manifest}, f, indent=2); f.write("\n")
    print(json.dumps({m: {k:v for k,v in summary["runs"][m].items() if k in (
        "small_parcel_sightings_reported", "small_parcel_unique_ids_ever_observed",
        "parcel_ids_observed_any_size", "first_snapshot_1_5L_ids", "last_snapshot_1_5L_ids",
        "same_id_consecutive_transitions", "small_sightings_with_speed_le_0_09mps",
        "emitted_litres_over_saved_steps", "absorbed_litres_over_saved_steps",
        "coalesced_counter_sum", "subdivided_counter_sum")}
        for m in summary["runs"]}, indent=2))


if __name__ == "__main__":
    main()
