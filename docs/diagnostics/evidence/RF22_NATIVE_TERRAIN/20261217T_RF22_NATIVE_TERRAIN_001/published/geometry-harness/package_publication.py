from __future__ import annotations

import gzip
import hashlib
import json
import pathlib
import shutil

RUN = pathlib.Path(__file__).resolve().parent
PUB = RUN / "published"
TRACE = PUB / "traces"
if PUB.exists():
    raise RuntimeError(f"refusing to overwrite existing publication directory: {PUB}")
TRACE.mkdir(parents=True)

def sha(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def copy_file(src: pathlib.Path) -> None:
    rel = src.relative_to(RUN)
    dest = PUB / rel
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dest)

def gzip_file(src: pathlib.Path) -> dict:
    rel = src.relative_to(RUN)
    dest = TRACE / (str(rel).replace("\\", "/") + ".gz")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with src.open("rb") as inp, dest.open("wb") as raw, gzip.GzipFile(filename="", mode="wb", fileobj=raw, compresslevel=6, mtime=0) as out:
        shutil.copyfileobj(inp, out, 1024 * 1024)
    check = hashlib.sha256()
    with gzip.open(dest, "rb") as verify:
        for chunk in iter(lambda: verify.read(1024 * 1024), b""):
            check.update(chunk)
    original_sha = sha(src)
    if check.hexdigest() != original_sha:
        raise RuntimeError(f"gzip verification failed: {rel}")
    return {"source": str(rel).replace("\\", "/"), "source_sha256": original_sha, "source_bytes": src.stat().st_size, "gzip": str(dest.relative_to(PUB)).replace("\\", "/"), "gzip_sha256": sha(dest), "gzip_bytes": dest.stat().st_size, "round_trip_verified": True}

compressed = []
# Complete campaign snapshots, one representative pilot per arm, and every geometry attempt.
for base in (RUN / "runs", RUN / "geometry"):
    for src in sorted(base.rglob("*report.json")):
        if "published" not in src.parts:
            compressed.append(gzip_file(src))
for src in (RUN / "runs" / "host-samples.jsonl", RUN / "builds" / "builds" / "R" / "R-dry-graph.txt", RUN / "builds" / "builds" / "V" / "V-dry-graph.txt"):
    if src.exists():
        compressed.append(gzip_file(src))

copy_roots = [RUN / "runs" / "campaign", RUN / "runs" / "pilot95", RUN / "parser", RUN / "geometry"]
for base in copy_roots:
    for src in sorted(base.rglob("*")):
        if not src.is_file() or src.name == "report.json" or src.name.endswith("-report.json") or src.suffix == ".gz":
            continue
        copy_file(src)
for rel in (
    "manifest-95-frozen.json", "microparcel-audit.json", "microparcel-id-episodes.csv", "input-hash-audit.json",
    "audit_microparcels.py", "runs/analyze_campaign.py", "runs/run_local_monitored.py",
    "geometry/run_refined_preflight.py", "builds/build_rf22_r1.py", "builds/load-vsdevcmd-rf22-native.cmd",
    "builds/builds/build-manifest.json", "builds/builds/R/R-incremental-build.log", "builds/builds/R/R-incremental-build-objects.txt",
    "builds/builds/V/V-incremental-build.log", "builds/builds/V/V-incremental-build-objects.txt",
    "parser/R/gui-receipt.json", "parser/R/gui-stdout.log", "parser/R/gui-stderr.log",
    "parser/V/gui-receipt.json", "parser/V/gui-stdout.log", "parser/V/gui-stderr.log",
):
    src = RUN / pathlib.Path(rel)
    if src.exists():
        copy_file(src)

build_manifest = {
    "schema": "rf22_native_rv_build_receipt_v1",
    "branch": "exp/v3-reservoir-parcels",
    "head": "d6033683fa3e81d59ff3454d2fdfcf22f33a517f",
    "r_source": "5a617a2ce8a1b61919710be2fbbfc3e242c2bc03",
    "v_source": "bbef72c34d8aba2c4170052641287508ff8355ee",
    "cache_anchor": "e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03",
    "stable_fingerprint": "f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7",
    "cache_receipt_before_after_sha256": "10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594",
    "production_dll_preserved_sha256": "804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa",
    "godot_voxel_tools_engine_sha256": "4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3",
    "builds": [
        {"label": "R", "source": "5a617a2ce8a1b61919710be2fbbfc3e242c2bc03", "dll_sha256": "d5d67eaeaa8088f349968deff9e0558c15670e74f8bf5e5a375f299c9a106959", "dll_bytes": 3142656, "first_party_compiles": 1, "links": 1, "dependency_cpp_compiles": 0, "bindings_generations": 0, "dry_graph_lines": sum(1 for _ in (RUN / "builds" / "builds" / "R" / "R-dry-graph.txt").open(encoding="utf-8", errors="replace")), "dry_graph_sha256": sha(RUN / "builds" / "builds" / "R" / "R-dry-graph.txt")},
        {"label": "V", "source": "bbef72c34d8aba2c4170052641287508ff8355ee", "dll_sha256": "fc21dc854a344f5eb9652acb1a036505d0087df65178de48f0095f2f2b664a5f", "dll_bytes": 3176960, "first_party_compiles": 1, "links": 1, "dependency_cpp_compiles": 0, "bindings_generations": 0, "elapsed_seconds": 99.436, "dry_graph_lines": 237992, "dry_graph_sha256": sha(RUN / "builds" / "builds" / "V" / "V-dry-graph.txt")},
    ],
    "r1_receipt_restored": True,
    "cold_build": False,
    "actions": False,
}
(PUB / "build-manifest-RV.json").write_text(json.dumps(build_manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
(PUB / "compressed-source-index.json").write_text(json.dumps({"schema": "rf22_native_compressed_trace_index_v1", "files": compressed}, indent=2, sort_keys=True) + "\n", encoding="utf-8")

readme = """# RF2.2 Native terrain evidence package\n\nThis package contains the frozen benchmark manifest, individual pair analysis and receipts, compressed raw reports and host samples, geometry preflights/failures, parser receipts, incremental R1 build logs and hash indexes. Every `.gz` entry is lossless and was verified by decompression SHA-256 against the original local input. The full original files remain in the sibling local `runs/`, `geometry/`, `builds/`, and `parser/` trees.\n\n- `../manifest-95-frozen.json` SHA-256: `ff32705edf82f35f9e4497bd9da4fc0e6edd9eb8ebe52dd8cf8ba01d4708ba66`\n- `analysis.json` contains all 10 attempted pairs, all eligibility decisions, and individual R/V results.\n- `compressed-source-index.json` records source and gzip hashes, lengths, and round-trip verification for each compressed report.\n- `build-manifest-RV.json` contains both DLL hashes and incremental build/cache receipts.\n- `SHA256SUMS` authenticates every file in this package except itself.\n"""
(PUB / "README.md").write_text(readme, encoding="utf-8")

lines = []
for path in sorted(p for p in PUB.rglob("*") if p.is_file() and p.name != "SHA256SUMS"):
    lines.append(f"{sha(path)}  {path.relative_to(PUB).as_posix()}")
(PUB / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8")
print(json.dumps({"files": len(lines), "compressed_sources": len(compressed), "published_bytes": sum(p.stat().st_size for p in PUB.rglob('*') if p.is_file()), "largest": sorted(((p.stat().st_size, str(p.relative_to(PUB))) for p in PUB.rglob('*') if p.is_file()), reverse=True)[:8]}, indent=2))
