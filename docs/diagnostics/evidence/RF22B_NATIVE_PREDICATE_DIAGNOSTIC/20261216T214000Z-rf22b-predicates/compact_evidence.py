import gzip
import hashlib
import json
import os
import shutil
from pathlib import Path

root = Path.cwd().resolve()
evidence = root / "docs/diagnostics/evidence/RF22B_NATIVE_PREDICATE_DIAGNOSTIC/20261216T214000Z-rf22b-predicates"
raw_store = root / "reports/generated/RF22B_NATIVE_PREDICATE_DIAGNOSTIC/20261216T214000Z-rf22b-predicates/raw-reports"
raw_store.mkdir(parents=True, exist_ok=True)
workspace = str(root).encode("utf-8")
localappdata = os.environ["LOCALAPPDATA"].encode("utf-8")

for name in (
    "baseline-execution.json", "diagnostic-execution.json", "build-receipt.json",
    "baseline-stdout.txt", "baseline-stderr.txt", "diagnostic-stdout.txt",
    "diagnostic-stderr.txt", "diagnostic-build.txt", "diagnostic-build-objects.txt",
):
    path = evidence / name
    data = path.read_bytes().replace(workspace, b"<WORKSPACE>").replace(localappdata, b"<LOCALAPPDATA>")
    path.write_bytes(data)

for name in ("baseline", "diagnostic"):
    source = evidence / (name + ".json")
    raw = source.read_bytes()
    compressed = gzip.compress(raw, compresslevel=9, mtime=0)
    target = evidence / (name + ".json.gz")
    target.write_bytes(compressed)
    roundtrip = gzip.decompress(target.read_bytes())
    if hashlib.sha256(roundtrip).digest() != hashlib.sha256(raw).digest():
        raise RuntimeError("gzip round-trip hash mismatch: " + name)
    shutil.move(str(source), str(raw_store / (name + ".json")))
    print(json.dumps({"report": name, "raw_bytes": len(raw), "gzip_bytes": len(compressed),
                      "raw_sha256": hashlib.sha256(raw).hexdigest(),
                      "gzip_sha256": hashlib.sha256(compressed).hexdigest()}))
