#!/usr/bin/env python3
"""Pack exact CI-OPT-2 text outputs with an internal per-file SHA-256 list."""
from __future__ import annotations
import hashlib,zipfile
from pathlib import Path

ROOT=Path(__file__).resolve().parent
OUT=ROOT/"ci-opt2-evidence.zip"
files=[]
for folder in (ROOT/"ci-opt2",ROOT/"ci-opt2-baseline"):
    for path in sorted(folder.glob("*")):
        if path.is_file() and path.name!="load-vsdevcmd.cmd":
            files.append((path.relative_to(ROOT).as_posix(),path.read_bytes()))
manifest="".join(f"{hashlib.sha256(data).hexdigest()}  {name}  {len(data)} bytes\n" for name,data in files).encode("ascii")
with zipfile.ZipFile(OUT,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for name,data in files+[("SHA256SUMS",manifest)]:
        info=zipfile.ZipInfo(name,(2026,12,17,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED;info.external_attr=0o100644<<16
        z.writestr(info,data)
print(f"PACKED {len(files)} exact text outputs; archive_bytes={OUT.stat().st_size}")
