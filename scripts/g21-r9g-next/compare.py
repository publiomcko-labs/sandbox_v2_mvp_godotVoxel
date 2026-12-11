#!/usr/bin/env python3
"""Compare original streams byte for byte, with bounded diagnostic on mismatch."""
import hashlib
import sys
from pathlib import Path
if len(sys.argv)!=3:
    raise SystemExit("usage: compare.py left right")
a,b=map(Path,sys.argv[1:])
with a.open("rb") as fa,b.open("rb") as fb:
    position=0
    while True:
        x,y=fa.read(65536),fb.read(65536)
        if x!=y:
            common=min(len(x),len(y))
            offset=next((i for i in range(common) if x[i]!=y[i]),common)
            print(f"R9G_STREAM_MISMATCH {a.name} {b.name} byte={position+offset} left={x[offset:offset+64]!r} right={y[offset:offset+64]!r}",file=sys.stderr)
            raise SystemExit(1)
        if not x:break
        position+=len(x)
print(f"R9G_STREAM_EXACT {a.name} {b.name} bytes={position}")
