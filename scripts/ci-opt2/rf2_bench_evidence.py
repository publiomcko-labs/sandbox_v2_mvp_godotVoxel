"""Evidence recovery independent of the artifact service, no repeat execution."""
import argparse, hashlib, io, json, os, zipfile
from pathlib import Path
from rf2_bench_transport import unique_manifest, emit, decode_log

def req(ok,msg):
    if not ok:raise RuntimeError(msg)
def sha(data):return hashlib.sha256(data).hexdigest()
def main():
    ap=argparse.ArgumentParser();ap.add_argument("root",type=Path);ap.add_argument("output",type=Path);a=ap.parse_args()
    req(os.environ.get("GITHUB_ACTIONS")=="true" and os.environ.get("GITHUB_REPOSITORY")=="publiomcko-labs/sandbox_v2_mvp_godotVoxel","producer identity")
    m=unique_manifest((a.root/"SHA256SUMS").read_bytes())
    paths={p.relative_to(a.root).as_posix():p for p in a.root.rglob("*") if p.is_file()}
    req(set(paths)==set(m)|{"SHA256SUMS"} and all(not p.is_symlink() for p in paths.values()),"manifest member coverage")
    req(all(sha(paths[k].read_bytes())==v for k,v in m.items()),"member digest")
    buf=io.BytesIO()
    with zipfile.ZipFile(buf,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for name,p in sorted(paths.items()):z.write(p,name)
    data=buf.getvalue()
    with zipfile.ZipFile(io.BytesIO(data)) as z:req(z.testzip() is None and set(z.namelist())==set(paths),"ZIP integrity")
    a.output.parent.mkdir(parents=True,exist_ok=True)
    with a.output.open("xb") as f:f.write(data)
    print("RF2_RECOVERY_ZIP_SHA256",sha(data),"bytes",len(data),"members",len(paths),flush=True)
    # Log transport uses the existing tested 2 MiB framing bound.
    req(len(data)<=2*1024*1024,"log transport bound exceeded; sealed ZIP retained, no remeasurement")
    run=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"]);head=os.environ["GITHUB_SHA"]
    from contextlib import redirect_stdout
    b=io.StringIO()
    with redirect_stdout(b):emit(data,run,attempt,head)
    req(decode_log(b.getvalue(),run,attempt,head)==data,"log transport roundtrip")
    print(b.getvalue(),end="",flush=True)
if __name__=="__main__":main()
