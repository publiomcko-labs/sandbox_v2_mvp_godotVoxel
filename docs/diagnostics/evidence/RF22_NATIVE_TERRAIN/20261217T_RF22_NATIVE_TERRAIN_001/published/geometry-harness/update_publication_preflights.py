from __future__ import annotations

import gzip
import hashlib
import json
import pathlib
import shutil

RUN = pathlib.Path(__file__).resolve().parent
PUB = RUN / "published"
TRACE = PUB / "traces"

def sha(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

index_path = PUB / "compressed-source-index.json"
index = json.loads(index_path.read_text(encoding="utf-8"))
known = {entry["source"] for entry in index["files"]}
for src in sorted((RUN / "geometry").glob("*/report.json")):
    rel = src.relative_to(RUN).as_posix()
    if rel in known:
        continue
    dest = TRACE / f"{rel}.gz"
    dest.parent.mkdir(parents=True, exist_ok=True)
    with src.open("rb") as inp, dest.open("wb") as raw, gzip.GzipFile(filename="", mode="wb", fileobj=raw, compresslevel=6, mtime=0) as out:
        shutil.copyfileobj(inp, out, 1024 * 1024)
    digest = hashlib.sha256()
    with gzip.open(dest, "rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    if digest.hexdigest() != sha(src):
        raise RuntimeError(f"gzip round trip mismatch for {rel}")
    index["files"].append({"source": rel, "source_sha256": sha(src), "source_bytes": src.stat().st_size, "gzip": dest.relative_to(PUB).as_posix(), "gzip_sha256": sha(dest), "gzip_bytes": dest.stat().st_size, "round_trip_verified": True})
index["files"].sort(key=lambda entry: entry["source"])
index_path.write_text(json.dumps(index, indent=2, sort_keys=True) + "\n", encoding="utf-8")

for src in (
    RUN / "geometry" / "run_refined_preflight.py",
    RUN / "package_publication.py",
    RUN / "update_publication_preflights.py",
    RUN / "projects" / "R" / "tests" / "rf22_native_geometry_adaptation.gd",
    RUN / "projects" / "V" / "tests" / "rf22_native_geometry_adaptation.gd",
):
    dest = PUB / "geometry-harness" / src.name
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dest)

lines = []
for path in sorted(p for p in PUB.rglob("*") if p.is_file() and p.name != "SHA256SUMS"):
    lines.append(f"{sha(path)}  {path.relative_to(PUB).as_posix()}")
(PUB / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8")
print(json.dumps({"new_compressed_sources": len(index["files"]), "published_files": len(lines), "published_bytes": sum(p.stat().st_size for p in PUB.rglob("*") if p.is_file()), "sha256sums_sha256": sha(PUB / "SHA256SUMS")}, indent=2))
