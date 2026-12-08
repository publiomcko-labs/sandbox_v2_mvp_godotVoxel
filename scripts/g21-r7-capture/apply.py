"""Apply exact diagnostic overlay to a pristine Actions checkout; fail on drift."""
import hashlib, json, pathlib, subprocess
root=pathlib.Path(__file__).resolve().parents[2]
here=pathlib.Path(__file__).resolve().parent
patch=json.loads((here/"overlay.json").read_text(encoding="utf-8"))
def blob(raw):
    return hashlib.sha1(b"blob "+str(len(raw)).encode()+b"\0"+raw).hexdigest()
files={}
for path, expected in patch["files"].items():
    raw=subprocess.check_output(["git","show","HEAD:"+path],cwd=root)
    if blob(raw)!=expected: raise SystemExit("source drift "+path)
    files[path]=raw.decode("utf-8")
    if (root/path).read_text(encoding="utf-8")!=files[path]: raise SystemExit("dirty file "+path)
for op in patch["operations"]:
    path=op["path"]; old=op["old"]
    if files[path].count(old)!=1: raise SystemExit("nonunique anchor "+path)
    files[path]=files[path].replace(old,op["new"],1)
new=root/patch["new_file"]
if new.exists(): raise SystemExit("trace header already exists")
for path, value in files.items(): (root/path).write_bytes(value.encode("utf-8"))
new.write_bytes((here/"g21_r7_trace.hpp").read_bytes())
print("G21_R7_OVERLAY_APPLIED", len(patch["operations"]))
