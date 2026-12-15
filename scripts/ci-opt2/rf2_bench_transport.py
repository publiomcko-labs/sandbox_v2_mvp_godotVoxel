"""Sealed RF2.1 contract transport independent of Actions artifact service."""
import argparse, base64, hashlib, io, json, os, re, sys, zipfile
from pathlib import Path
import rf2_bench as bench

EXPECTED={"SHA256SUMS","result.json","commands.json","compile-pair-rf1.log","compile-pair-rf2.log","pair-1-rf1.log","pair-1-rf2.log","toolchain/receipt.json","toolchain/package-integrity.txt"}
LIMIT=2*1024*1024
CHUNK=3000
def req(ok,msg):
    if not ok:raise RuntimeError(msg)
def digest(b):return hashlib.sha256(b).hexdigest()
def unique_manifest(data):
    entries={}
    for line in data.decode("utf-8").splitlines():
        m=re.fullmatch(r"([a-f0-9]{64})  ([A-Za-z0-9_.\-/]+)",line)
        req(m is not None,"manifest syntax")
        h,p=m.groups()
        req(p not in entries and p!="SHA256SUMS" and all(x not in ("",".","..") for x in p.split("/")),"manifest path or duplicate")
        entries[p]=h
    return entries
def validate(data,head):
    req(len(data)<=LIMIT,"contract archive too large")
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        names=z.namelist()
        req(len(names)==len(set(names)) and set(names)==EXPECTED and z.testzip() is None,"archive member set/CRC")
        req(sum(i.file_size for i in z.infolist())<=16*1024*1024,"archive expansion bound")
        m=unique_manifest(z.read("SHA256SUMS"))
        req(set(m)==EXPECTED-{"SHA256SUMS"},"manifest coverage")
        req(all(digest(z.read(p))==h for p,h in m.items()),"manifest hash")
        result=json.loads(z.read("result.json"))
        req(result["head"]==head and result["source"]==bench.SOURCE and result["rf1"]==bench.RF1 and result["mode"]=="contract" and result["status"]=="CONTRACT_PASS_NO_TIMING" and result["original_benchmarks"]==[] and len(result["pairs"])==1,"contract identity")
        rows=json.loads(z.read("commands.json"))
        expected=[("compile-pair-rf1","compile"),("compile-pair-rf2","compile"),("pair-1-rf1","contract"),("pair-1-rf2","contract")]
        req([(x["label"],x["phase"]) for x in rows]==expected and all(x["status"]=="PASS" and x["exit_code"]==0 and x["log_sha256"]==m[x["label"]+".log"] for x in rows),"command receipt")
        paired=bench.compare_pair(z.read("pair-1-rf1.log").decode("utf-8"),z.read("pair-1-rf2.log").decode("utf-8"),False)
        paired.update(round=1,order=["rf1","rf2"])
        req(json.loads(json.dumps(paired))==result["pairs"][0],"pair replay mismatch")
        tool=json.loads(z.read("toolchain/receipt.json"))
        req(tool["result"]=="PASS" and tool["mode"]=="contract" and tool["host"]=="DESKTOP-SAFGO15" and re.fullmatch(r"DESKTOP-SAFGO15-cpu-0[123]",tool["runner"]) and tool["integrity_sha256"]==m["toolchain/package-integrity.txt"] and tool["network_install"] is False,"toolchain receipt")
    return {"sha256":digest(data),"members":len(names),"manifest_sha256":digest(zipfile.ZipFile(io.BytesIO(data)).read("SHA256SUMS")),"result_sha256":m["result.json"],"runner":tool["runner"]}
def build(root,head):
    files={p.relative_to(root).as_posix():p for p in root.rglob("*") if p.is_file()}
    req(set(files)==EXPECTED and all(not p.is_symlink() for p in files.values()),"unexpected evidence member")
    buf=io.BytesIO()
    with zipfile.ZipFile(buf,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for name,p in sorted(files.items()):
            info=zipfile.ZipInfo(name,date_time=(2026,1,1,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED
            z.writestr(info,p.read_bytes())
    data=buf.getvalue()
    return data,validate(data,head)
def emit(data,run,attempt,head):
    enc=base64.b64encode(data).decode("ascii");chunks=[enc[i:i+CHUNK] for i in range(0,len(enc),CHUNK)]
    h=digest(data)
    print(f"RF2_EVIDENCE_BEGIN {run} {attempt} {head} {len(data)} {h} {len(chunks)}",flush=True)
    for i,c in enumerate(chunks):print(f"RF2_EVIDENCE_CHUNK {i:06d} {c}",flush=True)
    print(f"RF2_EVIDENCE_END {h}",flush=True)
def decode_log(log,run,attempt,head):
    rows=[]
    for l in log.splitlines():
        # GitHub prefixes each emitted line with UTC timestamp.
        m=re.search(r"(RF2_EVIDENCE_(?:BEGIN|CHUNK|END) [A-Za-z0-9+/= .\-]+)$",l)
        if m:rows.append(m.group(1))
    req(len(rows)>=3,"missing log transport")
    h=rows[0].split();req(len(h)==7 and h[:4]==["RF2_EVIDENCE_BEGIN",str(run),str(attempt),head],"log producer identity")
    n=int(h[4]);count=int(h[6]);req(0<n<=LIMIT and len(rows)==count+2 and rows[-1]=="RF2_EVIDENCE_END "+h[5],"log envelope")
    parts=[]
    for i,row in enumerate(rows[1:-1]):
        p=row.split();req(len(p)==3 and p[:2]==["RF2_EVIDENCE_CHUNK",f"{i:06d}"] and 0<len(p[2])<=CHUNK,"log chunk order")
        parts.append(p[2])
    data=base64.b64decode("".join(parts),validate=True)
    req(len(data)==n and digest(data)==h[5],"log digest")
    return data
def main():
    ap=argparse.ArgumentParser();ap.add_argument("root",type=Path);ap.add_argument("output",type=Path);a=ap.parse_args()
    head=os.environ["GITHUB_SHA"];run=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    req(os.environ.get("GITHUB_ACTIONS")=="true" and os.environ.get("GITHUB_REPOSITORY")=="publiomcko-labs/sandbox_v2_mvp_godotVoxel" and os.environ.get("GITHUB_REF")=="refs/heads/exp/v3-reservoir-parcels","transport context")
    data,meta=build(a.root,head)
    # Verify framing and corruption rejection before publishing the actual bytes.
    from contextlib import redirect_stdout
    b=io.StringIO()
    with redirect_stdout(b):emit(data,run,attempt,head)
    log=b.getvalue();req(decode_log(log,run,attempt,head)==data,"roundtrip")
    for bad in (log.replace("RF2_EVIDENCE_END","BROKEN_END"),log.replace("RF2_EVIDENCE_CHUNK 000000","RF2_EVIDENCE_CHUNK 000001",1),log.replace(head,"0"*40,1)):
        try:decode_log(bad,run,attempt,head)
        except (RuntimeError,ValueError):continue
        raise RuntimeError("negative transport accepted")
    a.output.parent.mkdir(parents=True,exist_ok=True)
    with a.output.open("xb") as f:f.write(data)
    print("RF2_TRANSPORT_CONTRACTS_PASS roundtrip=1 negative=3 "+json.dumps(meta,sort_keys=True),flush=True)
    emit(data,run,attempt,head)
if __name__=="__main__":main()
