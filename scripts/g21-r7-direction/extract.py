"""Extract immutable captured paths without inventing terrain."""
import json, zipfile, hashlib, pathlib, sys
out=pathlib.Path(sys.argv[1]);out.mkdir(exist_ok=True,parents=True)
z=pathlib.Path(sys.argv[2]);assert hashlib.sha256(z.read_bytes()).hexdigest()=="c933857c0188b86e3b659ae53d1d2df6e60802c0d03de264c9cb71d36cc03be4"
with zipfile.ZipFile(z) as f:
    j=json.loads(f.read("candidate-10x/20261208-142303-747/rpl2-2026-12-08 14-44-41.json"))
raw=next(x["certified_path"] for x in j["owners"]["openings"] if x["id"]=="rpl:basin:112:overflow:0")
p=[list(map(float,x.strip("()").split(","))) if isinstance(x,str) else x for x in raw]
j=json.loads(pathlib.Path("docs/diagnostics/G21_R7_LIVE_48098639997/focal-real-input.json").read_text(encoding="utf-8"))
m=next(x for x in j["events"] if x["event"]=="mouth_after" and x["seq"]==1805)
n=m["path"];assert len(n)==261 and len(p)==473 and m["particle_route_certified"]==1
assert all(len(x)==3 for x in n+p)
(out/"paths.json").write_text(json.dumps({"negative":n,"positive":p,"negative_receipt":m},indent=2))
def path(name,points):
    return "inline const std::vector<std::array<double,3>> "+name+"={\n"+",\n".join("{{"+",".join(repr(float(x)) for x in row)+"}}" for row in points)+"\n};\n"
(out/"captured_paths.hpp").write_text("#pragma once\n#include <array>\n#include <vector>\n"+path("negative_path",n)+path("positive_path",p))
print("G21_CAPTURED_PATHS_EXACT",len(n),len(p))
