import hashlib
import gzip
import json
import math
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
OUT = Path(__file__).resolve().parent
CAPTURE = ROOT / "reports/g21-owner99-recovery/20261207-flow-capture"
DIAG = ROOT / "reports/g21-wet-connection-51-52/20261207-human37-diagnostic"
DIAG_GZIP = OUT / "complementary-metadata.json.gz"
BASE = ROOT / "reports/generated/g21-human-rev37/candidate-10x/20261206-234651-726"
BASE_GZIP = OUT / "candidate10x-metadata.json.gz"


def sha(path):
    data=path.read_bytes()
    if path.suffix != ".gz" and b"\0" not in data:
        data=data.replace(b"\r\n",b"\n")
    return hashlib.sha256(data).hexdigest().upper()


def point(value):
    if isinstance(value, (list, tuple)) and len(value) >= 3:
        return [float(x) for x in value[:3]]
    if isinstance(value, str):
        nums = re.findall(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?", value)
        if len(nums) >= 3:
            return [float(x) for x in nums[:3]]
    return None


def near_xz(a, x, z, radius=4.0):
    p = point(a)
    return p is not None and math.hypot(p[0] - x, p[2] - z) <= radius


def read_json(path):
    if path.suffix == ".gz":
        return json.loads(gzip.decompress(path.read_bytes()))
    if path.exists():
        return json.loads(path.read_text(encoding="utf-8"))
    raise FileNotFoundError(path)


def extract(label, metadata_path, owner_xz=(114.0, 51.0), other_xz=(104.2051, 41.96795)):
    doc = read_json(metadata_path)
    rows = []
    for sample in doc.get("human_samples", []):
        owners = sample.get("owners", [])
        for owner in owners:
            if not near_xz(owner.get("center"), *owner_xz):
                continue
            other_by_id = {o.get("id"): o for o in owners}
            cut = owner.get("cut", {})
            for wet in cut.get("local_wet_receipts", []):
                neighbor = other_by_id.get(wet.get("owner"), {})
                if not near_xz(neighbor.get("center"), *other_xz):
                    continue
                rows.append({
                    "capture": label,
                    "sim_s": sample.get("sim_s"),
                    "revision": sample.get("revision"),
                    "owner": owner.get("id"),
                    "owner_center": point(owner.get("center")),
                    "owner_mass_l": owner.get("litres"),
                    "owner_capacity_l": owner.get("capacity"),
                    "owner_head_m": owner.get("head"),
                    "owner_generation": wet.get("self_generation"),
                    "neighbor": wet.get("owner"),
                    "neighbor_center": point(neighbor.get("center")),
                    "neighbor_head_m": neighbor.get("head"),
                    "neighbor_generation": wet.get("other_generation"),
                    "wet_ceiling_m": wet.get("ceiling_m"),
                    "witness_focus": point(wet.get("focus")),
                    "active_focus": point(wet.get("active_focus")),
                    "focus_count": wet.get("focus_count"),
                    "focus_cursor": wet.get("focus_cursor"),
                    "endpoints_selected": wet.get("endpoints_selected"),
                    "from": point(wet.get("from")),
                    "to": point(wet.get("to")),
                    "missing_self": wet.get("missing_self"),
                    "missing_other": wet.get("missing_other"),
                    "endpoint_probes": wet.get("endpoint_probes"),
                    "fast_turns": wet.get("fast_turns"),
                    "fast_probes": wet.get("fast_probes"),
                    "fallback_turns": wet.get("fallback_turns"),
                    "fallback_probes": wet.get("fallback_probes"),
                    "local_wet_probes_cumulative": wet.get("probes"),
                    "whole_basin_sdf_queries": cut.get("sdf_queries"),
                    "whole_basin_cache_hits": cut.get("cache_hits"),
                    "state": wet.get("state"),
                    "proof_kind": wet.get("proof_kind"),
                    "passage_upper_m": wet.get("passage_upper_m"),
                    "section_radius_lower_m": wet.get("section_radius_lower_m"),
                    "path": [point(p) for p in wet.get("path", [])],
                    "diagnostic_turns": wet.get("diagnostic_turns", []),
                })
    return rows, doc


published_path = CAPTURE / "metadata.json"
complement_path = DIAG_GZIP
baseline_path = BASE_GZIP
complement_metadata_sha256 = hashlib.sha256(gzip.decompress(DIAG_GZIP.read_bytes())).hexdigest().upper()
if complement_metadata_sha256 != "ACC3A2DAB6AB6F38A577C2A15A78F7D732FA6822DCE962749CD8000F17B25A91":
    raise ValueError("Complementary Human37 source metadata hash does not match the recorded capture.")
baseline_metadata_sha256 = hashlib.sha256(gzip.decompress(BASE_GZIP.read_bytes())).hexdigest().upper()
if baseline_metadata_sha256 != "5AD874D1018ED503EC082952E983E4F3A74E37D572992256BD8589EDEE591A83":
    raise ValueError("Candidate10x source metadata hash does not match the recorded capture.")
published, published_doc = extract("published_pending_51_52", published_path)
complement, complement_doc = extract("one_complementary_human37_spatial_99_100", complement_path)
baseline, baseline_doc = extract("candidate10x_reference_99_100", baseline_path)

timeline_path = OUT / "wet-route-timeline.jsonl"
with timeline_path.open("w", encoding="utf-8", newline="\n") as f:
    for row in published + complement + baseline:
        f.write(json.dumps(row, ensure_ascii=False, separators=(",", ":"), allow_nan=False) + "\n")

known_path = point("(103.9799, -1.94090401242428, 44.13719)")
known_to = point("(103.4551, -1.94090401242428, 43.46794)")
old_ceiling = -1.93939811814561
pending_ceiling = -1.94132284450419
margin = 0.001
passage_y = -1.94090401242428

summary = {
    "status": "HOLD_ORCHESTRATOR_REVIEW",
    "classification": "FIRST_DEMONSTRATED_VETO_IS_WET_CEILING_ON_THE_PREVIOUSLY_CONNECTED_SEGMENT; CURRENT_PENDING_ALTERNATIVE_FAILURES_NOT_FULLY_CLASSIFIED",
    "runtime_reference": "2c41c8c2d559d97b8d59ccdd126d97dd389c1d49",
    "text_hash_policy": "SHA256 after CRLF-to-LF normalization for text artifacts; gzip artifacts use raw bytes.",
    "captures": {
        "published_pending": {
            "metadata": str(published_path.relative_to(ROOT)).replace("\\", "/"),
            "sha256": sha(published_path),
            "f9": str((CAPTURE / "rpl2-2026-12-07 11-25-38.json").relative_to(ROOT)).replace("\\", "/"),
            "f9_sha256": sha(CAPTURE / "rpl2-2026-12-07 11-25-38.json"),
            "milestones_sha256": sha(CAPTURE / "milestones.jsonl"),
            "raw_trace_sha256": sha(CAPTURE / "owner99-flow.raw.jsonl"),
            "milestones_original_windows_file_sha256": "1B8C0C19205C30BFCB4CC5B981F79963574EC6254C81C395925F64B9FF335CC3",
            "raw_trace_original_windows_file_sha256": "71F129B689C22BD8062D20C7A0FCD531B812ED64E6488D4049BF0D5117A43E2A",
            "row_count": len(published),
            "horizon_s": published_doc.get("human_original_final", {}).get("sim_s"),
        },
        "complementary_human37": {
            "metadata": str(complement_path.relative_to(ROOT)).replace("\\", "/"),
            "sha256": complement_metadata_sha256,
            "gzip_artifact": str(DIAG_GZIP.relative_to(ROOT)).replace("\\", "/"),
            "gzip_sha256": sha(DIAG_GZIP),
            "f9": str((OUT / "complementary-f9.json").relative_to(ROOT)).replace("\\", "/"),
            "f9_sha256": sha(OUT / "complementary-f9.json"),
            "stdout_sha256": sha(OUT / "human37-stdout.txt"),
            "stderr_sha256": sha(OUT / "human37-stderr.txt"),
            "row_count": len(complement),
            "horizon_s": complement_doc.get("human_original_final", {}).get("sim_s"),
            "reason": complement_doc.get("reason"),
            "turn_detail_rows": sum(len(r["diagnostic_turns"]) for r in complement),
            "runtime_source_sha": "2c41c8c2d559d97b8d59ccdd126d97dd389c1d49",
            "diagnostic_native_sha256": "B1F8F3D8B8B609F3FB29FC6290BAC12970FC32D8515B177D03F90631C74A27EF",
            "godot_sha256": "4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3",
            "fixture_sha256": "11D16D1777B354A8BED34D5DE080CBEC6B10D371525EC527CF50AAD1BD61A1B7",
            "seed": 20261119,
            "edits": 37,
            "scale": 10,
            "diagnostic_instrumentation_patch_sha256": sha(OUT / "instrumentation.patch"),
            "diagnostic_harness_sha256": sha(OUT / "human37-diagnostic-harness.gd"),
            "capture_script_sha256": sha(OUT / "human37-capture-script.ps1"),
        },
        "candidate10x_reference": {
            "metadata": str(baseline_path.relative_to(ROOT)).replace("\\", "/"),
            "metadata_sha256": baseline_metadata_sha256,
            "metadata_gzip_sha256": sha(baseline_path),
            "row_count": len(baseline),
            "f9": str((OUT / "candidate10x-f9.json").relative_to(ROOT)).replace("\\", "/"),
            "f9_sha256": sha(OUT / "candidate10x-f9.json"),
        },
    },
    "physical_mapping": {
        "published_self": {"id": "rpl:basin:51", "center_xz": [113.9321, 50.8474]},
        "complement_self": {"id": "rpl:basin:99", "center_xz": [114.1049, 50.88719]},
        "self_xz_distance_m": math.hypot(113.9321 - 114.1049, 50.8474 - 50.88719),
        "published_neighbor": {"id": "rpl:basin:52", "center_xz": [104.2051, 41.96795]},
        "complement_neighbor": {"id": "rpl:basin:100", "center_xz": [104.2051, 41.96794]},
        "neighbor_xz_distance_m": math.hypot(104.2051 - 104.2051, 41.96795 - 41.96794),
        "shared_boundary_witness_xz": [103.4551, 43.46795],
        "published_feed_l": {"rpl:basin:52:overflow:0": 46974, "rpl:basin:15:overflow:0": 27755, "rpl:lake-opening:2": 9268},
        "complement_feed_l": {"rpl:basin:100:overflow:0": 48969, "rpl:basin:43:overflow:0": 25994, "rpl:lake-opening:2": 9278},
    },
    "published_pending_summary": {
        "receipts": len(published),
        "first_sim_s": published[0]["sim_s"] if published else None,
        "last_sim_s": published[-1]["sim_s"] if published else None,
        "last_state": published[-1]["state"] if published else None,
        "last_focus_cursor": published[-1]["focus_cursor"] if published else None,
        "last_focus_count": published[-1]["focus_count"] if published else None,
        "last_fast_turns": published[-1]["fast_turns"] if published else None,
        "last_fast_probes": published[-1]["fast_probes"] if published else None,
        "last_fallback_turns": published[-1]["fallback_turns"] if published else None,
        "last_fallback_probes": published[-1]["fallback_probes"] if published else None,
        "last_local_wet_probes": published[-1]["local_wet_probes_cumulative"] if published else None,
        "last_whole_basin_sdf_queries": published[-1]["whole_basin_sdf_queries"] if published else None,
        "last_whole_basin_cache_hits": published[-1]["whole_basin_cache_hits"] if published else None,
        "state_counts": {s: sum(1 for r in published if r["state"] == s) for s in sorted({r["state"] for r in published})},
        "observed_unknown_receipts": sum(1 for r in published if r["state"] == "UNKNOWN"),
    },
    "complementary_result": {
        "receipt_rows": len(complement),
        "turn_detail_rows": sum(len(r["diagnostic_turns"]) for r in complement),
        "first_connected": next((r for r in complement if r["state"] == "WET_CONNECTED"), None),
        "final_state": complement[-1]["state"] if complement else None,
        "fresh_owner_ids_differ_from_published_capture": True,
        "turn_trace_not_armed": "The diagnostic gate compared Basin.anchor with the owner-center coordinates. In the F9, the basin99 certificate anchor x/z is the basin100 anchor, not the basin99 physical center, so the predicate did not arm. Receipts contain no detailed turn rows. No second Human37 was run.",
        "ownership_anchor_example": {
            "owner99_center": "(114.1049, -1.939398, 50.88719)",
            "owner99_serialized_certificate_anchor": "(104.2051, -4.655422, 41.96794)",
            "neighbor100_center": "(104.2051, -1.938272, 41.96794)",
            "interpretation": "The anchor-based matcher used the neighbor-domain x/z instead of the owner99 physical center, so it did not arm."
        },
    },
    "ceiling_gate_focal": {
        "known_path_from": known_path,
        "known_path_to": known_to,
        "passage_y_m": passage_y,
        "sdf_margin_m": margin,
        "higher_ceiling_m": old_ceiling,
        "higher_clearance_after_margin_m": old_ceiling - margin - passage_y,
        "lower_pending_ceiling_m": pending_ceiling,
        "required_path_y_below_m": pending_ceiling - margin,
        "violation_m": passage_y - (pending_ceiling - margin),
        "higher_ceiling_production_result": "FREE; 35 SDF calls",
        "lower_ceiling_production_result": "BLOCKED by height gate before SDF; 0 SDF calls",
        "focal_output": (OUT / "focal-output.txt").read_bytes().decode("utf-16").strip(),
    },
    "interpretation": [
        "The published 51->52 proof advances across focuses and keeps cumulative counters monotonic; the receipts do not show a work reset.",
        "PENDING_BUDGET is a per-turn continuation state here. Fallback probe growth is consistent with repeated 280-work slices, not a single exhausted global budget.",
        "The one complementary Human37 reaches the same spatial pair under IDs 99->100 and proves a local segment at the higher ceiling. Its turn-level diagnostic array is empty because the spatial gate used the ownership anchor rather than the physical center; this is an instrumentation miss, not evidence of no work.",
        "The first confirmed veto on the previously connected segment at the lower published water level is the strict wet-ceiling check in G21WetSegment::advance, before SDF. This does not prove every alternative route in the published capture failed for the same reason; per-turn failure causes for its 3D alternatives remain unobserved.",
    ],
}

(OUT / "analysis-summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2, allow_nan=False) + "\n", encoding="utf-8")
print(json.dumps({"timeline_rows": len(published) + len(complement) + len(baseline), "published": len(published), "complementary": len(complement), "baseline": len(baseline), "timeline_sha256": sha(timeline_path), "summary_sha256": sha(OUT / "analysis-summary.json")}, indent=2))
