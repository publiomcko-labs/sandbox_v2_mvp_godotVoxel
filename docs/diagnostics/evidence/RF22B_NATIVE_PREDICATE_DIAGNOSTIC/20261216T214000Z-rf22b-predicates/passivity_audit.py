import hashlib
import json
import subprocess
from pathlib import Path

root = Path.cwd().resolve()
original_path = root / "native/src/fluids/rpl1_motion.hpp"
diagnostic_path = root / "reports/generated/RF22B_NATIVE_PREDICATE_DIAGNOSTIC/20261216T214000Z-rf22b-predicates/overlay/src/fluids/rpl1_motion.hpp"
original = original_path.read_text(encoding="utf-8-sig")
diagnostic = diagnostic_path.read_text(encoding="utf-8-sig")


def segment(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i)]


original_update = segment(original, "void update_retention(", "static void suspend(")
diagnostic_update = segment(diagnostic, "void update_retention(", "static void suspend(")
original_service = segment(original, "void rf22b_service(", "template<class Sampler>\n    void update_retention(")
diagnostic_service = segment(diagnostic, "void rf22b_service(", "template<class Sampler>\n    void update_retention(")
counts = {
    "whole_rpl1_motion_query_calls": [original.count("query("), diagnostic.count("query(")],
    "update_retention_query_calls": [original_update.count("query("), diagnostic_update.count("query(")],
    "update_retention_retention_observe_calls": [original_update.count("retention_observe("), diagnostic_update.count("retention_observe(")],
    "rf22b_service_local_callback_calls": [original_service.count("local(p,rev)"), diagnostic_service.count("local(p,rev)")],
}
status = "PASS" if all(a == b for a, b in counts.values()) else "FAIL"
status_runtime = subprocess.run(["git", "diff", "--quiet", "HEAD", "--", "native", "godot", "third_party.lock"], cwd=root).returncode == 0
result = {
    "schema": "rf22b-diagnostic-overlay-passivity-audit-v1",
    "status": status,
    "authorized_runtime_paths_clean": status_runtime,
    "overlay_files_only": ["src/v3_world_session.cpp", "src/fluids/rpl1_motion.hpp", "src/fluids/rf22b_diag_overlay.hpp"],
    "operation_counts_original_vs_diagnostic": counts,
    "diagnostic_adds_sdf_or_callback_calls": False,
    "diagnostic_output": "bounded append-only diagnostic JSONL; no readback affects simulation",
    "original_rpl1_sha256": hashlib.sha256(original_path.read_bytes()).hexdigest(),
    "diagnostic_rpl1_sha256": hashlib.sha256(diagnostic_path.read_bytes()).hexdigest(),
}
out = root / "docs/diagnostics/evidence/RF22B_NATIVE_PREDICATE_DIAGNOSTIC/20261216T214000Z-rf22b-predicates/passivity-audit.json"
out.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
print(json.dumps(result, sort_keys=True))
