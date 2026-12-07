import collections
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
RUN = Path(__file__).resolve().parent
CURRENT = json.loads((RUN / "metadata.json").read_text(encoding="utf-8"))
REFERENCE_PATH = ROOT / "reports/generated/g21-human-rev37/candidate-10x/20261206-234651-726/metadata.json"
PRIOR_DIAG_PATH = ROOT / "reports/generated/g21-basin99-owner-recovery/20261207-single-human37/metadata.json"
REFERENCE = json.loads(REFERENCE_PATH.read_text(encoding="utf-8"))
PRIOR_DIAG = json.loads(PRIOR_DIAG_PATH.read_text(encoding="utf-8"))
RAW_PATH = RUN / "owner99-flow.raw.jsonl"
RAW_LINES = [json.loads(line) for line in RAW_PATH.read_text(encoding="utf-8").splitlines() if line.strip()]
SCHEMA_LINES = [json.loads(line) for line in (RUN / "schema-smoke.jsonl").read_text(encoding="utf-8").splitlines() if line.strip()]


def sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest().upper()


def owner_rows(meta: dict, revision: int):
    for sample in meta.get("human_samples", []):
        if sample.get("phase") == "original" and int(sample.get("revision", -1)) == revision:
            return sample
    return None


def owner_signature(sample: dict | None):
    if not sample:
        return []
    return [
        {
            "id": owner.get("id"),
            "center": owner.get("center"),
            "capacity_litres": owner.get("capacity"),
            "head_m": owner.get("head"),
            "generation": owner.get("generation"),
        }
        for owner in sample.get("owners", [])
    ]


current_edits = {int(row["revision"]): row for row in CURRENT.get("human_timing", [])}
reference_edits = {int(row["revision"]): row for row in REFERENCE.get("human_timing", [])}
first_divergence = None
for revision in range(1, 38):
    current_sample = owner_rows(CURRENT, revision)
    reference_sample = owner_rows(REFERENCE, revision)
    current_signature = owner_signature(current_sample)
    reference_signature = owner_signature(reference_sample)
    if current_signature != reference_signature:
        first_divergence = {
            "revision": revision,
            "current_sim_s": current_sample.get("sim_s") if current_sample else None,
            "reference_sim_s": reference_sample.get("sim_s") if reference_sample else None,
            "current_owners": current_signature,
            "reference_owners": reference_signature,
            "current_edit_timing": current_edits.get(revision),
            "reference_edit_timing": reference_edits.get(revision),
        }
        break

event_counts = collections.Counter(row.get("event", "?") for row in RAW_LINES)
queue_rows = [row for row in RAW_LINES if row.get("event") == "owner99_tick"]
scheduler_rows = [row for row in RAW_LINES if row.get("event") == "owner99_scheduler_slot"]
queue_reasons = collections.Counter(row.get("queue_reason") for row in queue_rows)
selected_owners = collections.Counter(row.get("selected_owner") for row in scheduler_rows)
schema_states = sorted({row.get("state") for row in SCHEMA_LINES if row.get("event") == "owner99_joint_cover_return"})
f9_path_value = Path(CURRENT["human_original_f9"])
if not f9_path_value.is_absolute():
    f9_path_value = (ROOT / f9_path_value).resolve()
f9_data = json.loads(f9_path_value.read_text(encoding="utf-8"))
final = CURRENT["human_original_final"]
final_owner_ids = [owner.get("id") for owner in final.get("owners", [])]

summary = {
    "schema": "g21_owner99_flow_capture_summary_v1",
    "classification": "D_TARGET_ABSENT_CAPTURE_DIVERGED_BEFORE_OWNER99",
    "decision": "EVIDENCE_INSUFFICIENT_FOR_OWNER_RECOVERY_GATE",
    "runtime_reference": "2c41c8c2d559d97b8d59ccdd126d97dd389c1d49",
    "checkpoint": "cf872684ae2d448d1c4a9640dc1563418549321e",
    "diagnostic_native_sha256": "6EE5FCAD080EB71AB8C94F3C8FB4E70BDE37F07739AA2171FF7A9F939C58DB71",
    "godot_sha256": "4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3",
    "fixture": {
        "path": "docs/fixtures/rpl3_human_20261204_rev37_edits.json",
        "sha256": "11D16D1777B354A8BED34D5DE080CBEC6B10D371525EC527CF50AAD1BD61A1B7",
        "seed": 20261119,
        "edits": 37,
        "revision": 37,
        "scale": 10,
        "horizon_sim_s": 282.75,
    },
    "run": {
        "reason": CURRENT.get("reason"),
        "harness_exit_code": json.loads((RUN / "execution-summary.json").read_text(encoding="utf-8")).get("exit_code"),
        "world_id": "g21_owner99_flow_human37",
        "simulated_seconds": final.get("sim_s"),
        "revision": final.get("revision"),
        "ledger_exact": final.get("ledger_exact"),
        "mass_balance_litres": final.get("mass_balance_litres"),
        "source_emitted_litres": final.get("source_emitted"),
        "final_owner_ids": final_owner_ids,
        "f9_path": str(f9_path_value.relative_to(ROOT)).replace("\\", "/"),
        "f9_sha256": sha(f9_path_value),
        "metadata_sha256": sha(RUN / "metadata.json"),
    },
    "target": {
        "owner": "rpl:basin:99",
        "participant": "rpl:basin:100",
        "present_in_current_samples": any("rpl:basin:99" in [o.get("id") for o in s.get("owners", [])] for s in CURRENT.get("human_samples", [])),
        "present_in_final_f9": "rpl:basin:99" in final_owner_ids,
        "tick_events": len(queue_rows),
        "queue_reasons": dict(queue_reasons),
        "scheduler_slots": len(scheduler_rows),
        "selected_owners": dict(selected_owners),
        "turn_start_events": event_counts.get("owner99_turn_start", 0),
        "state_transition_events": event_counts.get("owner99_state_transition", 0),
        "publication_decisions": event_counts.get("owner99_publication_turn", 0),
        "coverage_returns": event_counts.get("owner99_joint_cover_return", 0),
        "connector_results": event_counts.get("owner99_connector_result", 0),
        "water_attempts": event_counts.get("owner99_water_attempt", 0),
        "conclusion": "No live basin99 progress, owner_recovery transition, joint candidate, coverage proof, water attempt, or publication gate was observed through the original horizon.",
    },
    "instrumentation_validation": {
        "raw_jsonl_lines": len(RAW_LINES),
        "raw_jsonl_parse_errors": 0,
        "raw_jsonl_sha256": sha(RAW_PATH),
        "raw_event_counts": dict(event_counts),
        "schema_smoke_lines": len(SCHEMA_LINES),
        "schema_smoke_parse_errors": 0,
        "coverage_return_states_exercised": schema_states,
        "required_coverage_return_states": ["RANGE", "MISSING_BAND", "PENDING", "COVERED", "MISSING_CELL", "SOLID_CONNECTOR", "UNKNOWN"],
    },
    "first_divergence_vs_candidate10x": first_divergence,
    "causal_limit": "The first observed divergence is at edit revision 18. The capture build contains diagnostic per-parcel instrumentation in the absorption loop; this may have shifted wall-clock-driven simulation progress, but one run cannot isolate that cause. Since the target basin was absent, this run cannot answer whether owner_recovery vetoes a valid basin99 extension.",
    "comparators": {
        "candidate10x_metadata_path": str(REFERENCE_PATH.relative_to(ROOT)).replace("\\", "/"),
        "candidate10x_metadata_sha256": sha(REFERENCE_PATH),
        "prior_partial_capture_path": str(PRIOR_DIAG_PATH.relative_to(ROOT)).replace("\\", "/"),
        "prior_partial_capture_metadata_sha256": sha(PRIOR_DIAG_PATH),
        "prior_partial_capture_reason": PRIOR_DIAG.get("reason"),
    },
}
(RUN / "summary.json").write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

comparison = {
    "schema": "g21_owner99_candidate10x_comparison_v1",
    "source_path": str(REFERENCE_PATH.relative_to(ROOT)).replace("\\", "/"),
    "source_metadata_sha256": sha(REFERENCE_PATH),
    "first_divergence_revision": first_divergence["revision"] if first_divergence else None,
    "revisions": [],
}
for revision in (17, 18):
    current_sample = owner_rows(CURRENT, revision)
    reference_sample = owner_rows(REFERENCE, revision)
    comparison["revisions"].append({
        "revision": revision,
        "current_sim_s": current_sample.get("sim_s") if current_sample else None,
        "current_owners": owner_signature(current_sample),
        "reference_sim_s": reference_sample.get("sim_s") if reference_sample else None,
        "reference_owners": owner_signature(reference_sample),
        "current_edit_timing": current_edits.get(revision),
        "reference_edit_timing": reference_edits.get(revision),
    })
(RUN / "candidate10x-revision18.json").write_text(json.dumps(comparison, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

milestones = []
for revision in (17, 18, 35, 36, 37):
    current_sample = owner_rows(CURRENT, revision)
    reference_sample = owner_rows(REFERENCE, revision)
    if current_sample or reference_sample:
        milestones.append({
            "event": "replay_owner_snapshot_comparison",
            "revision": revision,
            "current_sim_s": current_sample.get("sim_s") if current_sample else None,
            "current_owners": owner_signature(current_sample),
            "reference_sim_s": reference_sample.get("sim_s") if reference_sample else None,
            "reference_owners": owner_signature(reference_sample),
            "first_divergence": bool(first_divergence and first_divergence["revision"] == revision),
        })
for tick in (1685, 2656, 2732, 5657):
    row = next((r for r in queue_rows if r.get("tick") == tick), None)
    if row:
        milestones.append({
            "event": "owner99_queue_tick",
            "tick": tick,
            "simulated_seconds": row.get("simulated_seconds"),
            "queue_reason": row.get("queue_reason"),
            "demanded_owner": row.get("demanded_owner"),
            "pending_capacity_full": row.get("pending_capacity_full"),
            "owner": row.get("owner"),
            "progress": row.get("progress"),
            "nearby_water_count": len(row.get("nearby_water", [])),
        })
milestones.append({
    "event": "f9_original_horizon",
    "reason": CURRENT.get("reason"),
    "simulated_seconds": final.get("sim_s"),
    "revision": final.get("revision"),
    "ledger_exact": final.get("ledger_exact"),
    "final_owner_ids": final_owner_ids,
})
(RUN / "milestones.jsonl").write_text("".join(json.dumps(x, separators=(",", ":"), ensure_ascii=False) + "\n" for x in milestones), encoding="utf-8")

artifact_names = [
    "metadata.json", f9_path_value.name, "owner99-flow.raw.jsonl", "schema-smoke.jsonl",
    "execution-summary.json", "command.txt", "stdout.txt", "stderr.txt",
    "rpl2_basins.diagnostic.hpp", "rpl2_basins.instrumentation.patch", "preexisting-native-probe.patch",
    "capture-harness.gd", "capture-human37.ps1", "build-diagnostic.ps1", "schema-smoke.ps1",
    "test_g21_owner99_schema_smoke.cpp", "summarize-capture.py", "report.md", "summary.json", "candidate10x-revision18.json", "milestones.jsonl",
]
manifest_files = []
for name in artifact_names:
    path = RUN / name
    if path.exists() and path.is_file():
        manifest_files.append({"path": name, "bytes": path.stat().st_size, "sha256": sha(path)})
manifest = {
    "schema": "g21_owner99_flow_capture_manifest_v1",
    "runtime_reference": summary["runtime_reference"],
    "checkpoint": summary["checkpoint"],
    "diagnostic_native_sha256": summary["diagnostic_native_sha256"],
    "reference_native_sha256": "70E5A0797432393C0711EDCB2A0E9D85D07495560C6951F40B1AE46A0273C1CC",
    "godot_sha256": summary["godot_sha256"],
    "fixture": summary["fixture"],
    "run_reason": summary["run"]["reason"],
    "classification": summary["classification"],
    "files": manifest_files,
}
(RUN / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
print(json.dumps({"summary": summary, "manifest_files": len(manifest_files)}, indent=2, ensure_ascii=False))
