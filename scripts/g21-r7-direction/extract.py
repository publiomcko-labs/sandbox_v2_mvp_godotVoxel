"""Extract immutable captured paths without inventing terrain."""
import json, zipfile, hashlib, pathlib, sys, zlib, base64
out=pathlib.Path(sys.argv[1]);out.mkdir(exist_ok=True,parents=True)
pin=json.loads(pathlib.Path("docs/diagnostics/G21_R7_DIRECTION_HISTORICAL_PATH.json").read_text(encoding="utf-8"))
raw_bytes=zlib.decompress(base64.b64decode(pin["payload"]))
assert hashlib.sha256(raw_bytes).hexdigest()==pin["decoded_sha256"]
p=json.loads(raw_bytes)
if len(sys.argv)>2:
    z=pathlib.Path(sys.argv[2]);assert hashlib.sha256(z.read_bytes()).hexdigest()==pin["artifact_sha256"]
    with zipfile.ZipFile(z) as f:
        j=json.loads(f.read(pin["file"]))
    raw=next(x["certified_path"] for x in j["owners"]["openings"] if x["id"]==pin["mouth"])
    assert p==[list(map(float,x.strip("()").split(","))) if isinstance(x,str) else x for x in raw]
j=json.loads(pathlib.Path("docs/diagnostics/G21_R7_LIVE_48098639997/focal-real-input.json").read_text(encoding="utf-8"))
m=next(x for x in j["events"] if x["event"]=="mouth_after" and x["seq"]==1805)
n=m["path"];assert len(n)==261 and len(p)==473 and m["particle_route_certified"]==1
assert all(len(x)==3 for x in n+p)
(out/"paths.json").write_text(json.dumps({"negative":n,"positive":p,"negative_receipt":m},indent=2))
def path(name,points):
    return "inline const std::vector<std::array<double,3>> "+name+"={\n"+",\n".join("{{"+",".join(repr(float(x)) for x in row)+"}}" for row in points)+"\n};\n"
(out/"captured_paths.hpp").write_text("#pragma once\n#include <array>\n#include <vector>\n"+path("negative_path",n)+path("positive_path",p))
print("G21_CAPTURED_PATHS_EXACT",len(n),len(p))
