"""Convert geometry_replay.json to the strict Core replay stream."""
import json
import sys
import math
from pathlib import Path

def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: dom8c-replay-input.py geometry_replay.json")
    d = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
    nr, tail = divmod(len(d["sdf16"]), 19)
    n = len(d["normals"])
    if d["root_stride"] != 19 or tail or not 1 <= nr <= 64 or not 1 <= n <= 8192:
        raise ValueError("replay dimensions")
    for name, stride in (("flags",2),("ordered_meta",3),("proof_meta",3),("physical_meta",2),("points",2)):
        if len(d[name]) != n*stride:
            raise ValueError("replay partition: "+name)
    if d["revision"] != 0:
        raise ValueError("focal expects original revision 0")
    for row in d["points"]+d["normals"]:
        if len(row)!=3 or not all(math.isfinite(x) for x in row):
            raise ValueError("non-finite geometry")
    print(nr,n)
    for i in range(0,len(d["sdf16"]),19):
        row=d["sdf16"][i:i+19]
        if not all(isinstance(x,int) for x in row) or any(not 0<=x<=255 for x in row[3:]):
            raise ValueError("invalid raw bytes")
        print(*row)
    for i in range(n):
        print(*d["ordered_meta"][3*i:3*i+2],*d["flags"][2*i:2*i+2],
              *d["proof_meta"][3*i:3*i+3],*d["physical_meta"][2*i:2*i+2],
              *d["points"][2*i],*d["points"][2*i+1],*d["normals"][i])

if __name__ == "__main__":
    main()
