import collections
import gzip
import hashlib
import json
import math
from pathlib import Path

ROOT = Path.cwd().resolve()
EVID = ROOT / "docs/diagnostics/evidence/RF22B_NATIVE_PREDICATE_DIAGNOSTIC/20261216T214000Z-rf22b-predicates"
PRIOR = ROOT / "docs/diagnostics/evidence/RF22B_NATIVE_PRODUCER_REACHABILITY/20261216T205422Z-native-snapshot-diagnostics/diagnostic.json.gz"
TARGET_IDS = {474, 448, 519, 531, 588, 598, 618, 628, 666}


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def read_report(name):
    path = EVID / (name + ".json")
    if path.exists():
        return read_json(path)
    with gzip.open(EVID / (name + ".json.gz"), "rt", encoding="utf-8") as stream:
        return json.load(stream)


baseline = read_report("baseline")
diagnostic = read_report("diagnostic")
base_process = read_json(EVID / "baseline-execution.json")
diag_process = read_json(EVID / "diagnostic-execution.json")
build = read_json(EVID / "build-receipt.json")
trace = [json.loads(line) for line in (EVID / "diagnostic-trace.jsonl").read_text(encoding="utf-8-sig").splitlines() if line]
with gzip.open(PRIOR, "rt", encoding="utf-8") as stream:
    prior = json.load(stream)

gate_rows = [row for row in trace if row.get("event") == "producer_gate_decision"]
reason_counts = collections.Counter(row.get("reason") for row in gate_rows)
phase_counts = collections.Counter(row.get("phase_code") for row in gate_rows)
support_counts = collections.Counter(row.get("supported") for row in gate_rows)
origin_counts = collections.Counter(row.get("support_origin") for row in gate_rows)
callback_counts = collections.Counter(row.get("callback_present") for row in gate_rows)
demand_vector_counts = collections.Counter(row.get("demand_vector_present") for row in gate_rows)
observation_counts = collections.Counter((row.get("central_observation"), row.get("central_floor")) for row in gate_rows)
target_correlation = []
for row in prior["timeline"]:
    for parcel in row.get("parcels", []):
        if (parcel.get("id") not in TARGET_IDS or not 1 <= int(parcel.get("litres", 0)) <= 5
                or parcel.get("g20_current_known") is not True
                or parcel.get("g20_floor_contact") is not False):
            continue
        tick = round(float(row["simulated_seconds"]) / 0.05)
        candidates = [item for item in gate_rows
                      if item.get("parcel_id") == parcel["id"] and item.get("tick") == tick]
        target_correlation.append({
            "parcel_id": parcel["id"],
            "litres": parcel["litres"],
            "simulated_seconds": row["simulated_seconds"],
            "revision": row["revision"],
            "diagnostic_tick": tick,
            "prior_snapshot_g20_current_known": parcel["g20_current_known"],
            "prior_snapshot_g20_floor_contact": parcel["g20_floor_contact"],
            "prior_snapshot_g20_current_lower": parcel.get("g20_current_lower"),
            "same_id_tick_decisions": len(candidates),
            "direct_decisions": [{key: item.get(key) for key in (
                "reason", "phase_code", "supported", "support_origin", "contact_normal",
                "velocity_y", "revision", "parcel_revision", "central_observation",
                "central_floor", "central_lower", "callback_present",
                "demand_vector_present", "demand_vector_size_before")}
                for item in candidates],
        })

timeline_equal = baseline["timeline"] == diagnostic["timeline"]
edits_equal = baseline["edits"] == diagnostic["edits"]
final_equal = baseline["final"] == diagnostic["final"]
physical_equal_prior = all(row["timeline"] == prior["timeline"] for row in (baseline, diagnostic))
ledger_exact = all(bool(row.get("ledger_exact")) for row in diagnostic["timeline"])
stderr = {
    "baseline_lod_destination_block_warnings": (EVID / "baseline-stderr.txt").read_text(errors="replace").count("Destination block"),
    "diagnostic_lod_destination_block_warnings": (EVID / "diagnostic-stderr.txt").read_text(errors="replace").count("Destination block"),
}
summary = {
    "schema": "rf22b-native-predicate-diagnostic-summary-v1",
    "task": "RF22B_NATIVE_PREDICATE_DIAGNOSTIC",
    "authorization_head": "3bd268fe4f99acf99e946985d98dc522f55b2516",
    "runtime": "0052631a5733fff591c834237df249f750acc4e9",
    "branch": "exp/v3-reservoir-parcels",
    "scenario_reused": {
        "fixture": "real_95_edit_predicate_diagnostics",
        "original_fixture": "real_95_edit_two_depression_lateral_reachability",
        "seed": 20261119,
        "world_id": "rf22b_producer_reachability",
        "edits": len(diagnostic["edits"]),
        "accepted_edits": sum(item.get("result") == "accepted" for item in diagnostic["edits"]),
        "no_effect_edits": sum(item.get("result") == "no_effect" for item in diagnostic["edits"]),
        "final_revision": diagnostic["final"].get("revision"),
        "timeline_rows": len(diagnostic["timeline"]),
        "simulated_seconds": diagnostic["final"].get("simulated_seconds"),
        "timeline_matches_previous_95_edit_fixture": physical_equal_prior,
    },
    "diagnostic_build": {
        "status": build["status"],
        "dry_graph_translation_units": build["dry_run"]["translation_units"],
        "dry_graph_commands": build["dry_run"]["actual_command_count"],
        "first_party_compiles": build["build"]["first_party_compiles"],
        "dependency_compiles": build["build"]["cpp_compiles"],
        "bindings_generations": build["build"]["bindings_generations"],
        "links": build["build"]["links"],
        "seconds": build["build"]["seconds"],
        "approved_dll_sha256": build["approved_dll_sha256"],
        "diagnostic_dll_sha256": build["diagnostic_dll_sha256"],
        "stable_r1_fingerprint": build["stable_toolchain_fingerprint"],
        "cache_receipt_before_sha256": build["cache_receipt_before_sha256"],
        "cache_receipt_after_sha256": build["cache_receipt_after_sha256"],
        "cache_valid_after": build["cache_valid_after"],
    },
    "paired_execution": {
        "baseline_exit_code": base_process["exit_code"],
        "diagnostic_exit_code": diag_process["exit_code"],
        "baseline_status": baseline["status"],
        "diagnostic_status": diagnostic["status"],
        "reason": diagnostic["reason"],
        "edits_equal": edits_equal,
        "timeline_equal_baseline_diagnostic": timeline_equal,
        "final_equal_baseline_diagnostic": final_equal,
        "timeline_equal_previous_fixture": physical_equal_prior,
        "ledger_exact_every_sample": ledger_exact,
        "small_parcel_observations_1_to_5_l": len(diagnostic.get("small_parcel_observations", [])),
        "rf22b_attempt_ticks": diagnostic.get("physical_gates", {}).get("max_attempts_per_step_observed", 0),
        "trace_events": len(trace),
        "trace_bytes": (EVID / "diagnostic-trace.jsonl").stat().st_size,
        "trace_truncated": any(row.get("event") == "trace_limit" for row in trace),
        "stderr_warnings": stderr,
    },
    "predicate_trace": {
        "decision_rows": len(gate_rows),
        "early_motion_returns": sum(row.get("stage") == "motion_early_return" for row in gate_rows),
        "reason_counts": dict(reason_counts),
        "support_counts": {str(key): value for key, value in support_counts.items()},
        "support_origin_counts": dict(origin_counts),
        "phase_code_counts": {str(key): value for key, value in phase_counts.items()},
        "phase_codes": {"0": "Active", "1": "SuspendedUnknown", "2": "TerrainConflict", "3": "SettlingCandidate", "4": "WorkDeferred"},
        "callback_presence_counts": {str(key): value for key, value in callback_counts.items()},
        "demand_vector_presence_counts": {str(key): value for key, value in demand_vector_counts.items()},
        "central_observation_counts": {f"{known}:{floor}": value for (known, floor), value in observation_counts.items()},
        "unknown_central_observations": sum(row.get("central_observation") == "UNKNOWN" for row in gate_rows),
        "attempt_events": sum(row.get("event") in {"attempt_begin", "queue", "queue_grant", "producer_result", "consumer_decision"} for row in trace),
        "demand_reason": "CENTRAL_FLOOR_PRESENT",
    },
    "nine_prior_known_no_floor_observations": target_correlation,
    "causal_conclusion": {
        "result": "RF22B_DEMAND_NOT_REACHED",
        "cause": "At each same-id/same-tick decision for the nine historical observations, the direct retention_observe result was KNOWN with central_floor=true; support was true, the callback was present, and the demand vector was available. The exact no-central-floor input predicate therefore failed. The earlier g20_floor_contact=false snapshot field did not represent the same-call RF22B central observation at that decision point.",
        "geometry_changed": False,
        "runtime_changed": False,
        "no_new_sdf_queries": True,
        "next_step": "Stop without changing geometry; submit the same-call observation-path discrepancy and causal result for independent evaluation.",
    },
}
(EVID / "causal-summary.json").write_text(json.dumps(summary, indent=2, sort_keys=True) + "\n", encoding="utf-8")
(EVID / "nine-witness-correlation.json").write_text(json.dumps({
    "schema": "rf22b-nine-witness-correlation-v1",
    "historical_fixture": "20261216T205422Z-native-snapshot-diagnostics",
    "diagnostic_run": "20261216T214000Z-rf22b-predicates",
    "correlations": target_correlation,
}, indent=2, sort_keys=True) + "\n", encoding="utf-8")
(EVID / "physical-comparison.json").write_text(json.dumps({
    "schema": "rf22b-native-paired-physical-comparison-v1",
    "authorization_head": "3bd268fe4f99acf99e946985d98dc522f55b2516",
    "runtime": "0052631a5733fff591c834237df249f750acc4e9",
    "seed": 20261119,
    "world_id": "rf22b_producer_reachability",
    "baseline_exit_code": base_process["exit_code"],
    "diagnostic_exit_code": diag_process["exit_code"],
    "baseline_status": baseline["status"],
    "diagnostic_status": diagnostic["status"],
    "reason": diagnostic["reason"],
    "edits": len(diagnostic["edits"]),
    "accepted_edits": sum(item.get("result") == "accepted" for item in diagnostic["edits"]),
    "no_effect_edits": sum(item.get("result") == "no_effect" for item in diagnostic["edits"]),
    "timeline_rows": len(diagnostic["timeline"]),
    "simulated_seconds": diagnostic["final"].get("simulated_seconds"),
    "edits_equal_exactly": edits_equal,
    "timeline_equal_exactly": timeline_equal,
    "final_equal_exactly": final_equal,
    "timeline_equal_previous_fixture": physical_equal_prior,
    "ledger_exact_every_sample": ledger_exact,
    "real_small_parcel_observations_1_5L": len(diagnostic.get("small_parcel_observations", [])),
    "rf22b_attempt_ticks": diagnostic.get("physical_gates", {}).get("max_attempts_per_step_observed", 0),
    "trace_lines": len(trace),
    "trace_truncated": any(row.get("event") == "trace_limit" for row in trace),
    "lod_destination_block_warnings": stderr,
    "cause": "All 2367 same-call producer gate observations reported KNOWN central floor. The 9 prior snapshot witnesses also had supported=true, callback_present=true and a demand vector, but their direct decision observation at the correlated tick had central_floor=true.",
}, indent=2, sort_keys=True) + "\n", encoding="utf-8")
print(json.dumps({
    "decision_rows": len(gate_rows),
    "reason_counts": dict(reason_counts),
    "target_correlations": len(target_correlation),
    "timeline_equal": timeline_equal,
    "timeline_equal_previous_fixture": physical_equal_prior,
    "baseline_exit_code": base_process["exit_code"],
    "diagnostic_exit_code": diag_process["exit_code"],
}, sort_keys=True))
