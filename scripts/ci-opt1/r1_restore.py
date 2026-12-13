"""Restore immutable R1 production anchor after a failed probe; no build."""
import json,os,re,time,uuid
from pathlib import Path
import native as n
import evidence as e
import native_r1 as r
FAILED=(16677342958,49116770790,"899e3e8a6172d603f9b82c0e5bbc0bfa3ab703cb","5b5e97ae624f96c225bb9729ced93e252881c516d96de1a8f4bb63481d5b82a1","failure")
start=time.perf_counter()
n.require(os.environ["RUNNER_NAME"]=="DESKTOP-SAFGO15" and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","wrong runner")
out=Path("reports/generated/ci-opt1-r1-restore")
out.mkdir(parents=True,exist_ok=True)
store=Path(os.environ["LOCALAPPDATA"])/"SandboxV3CI"/"native-v1"
work=store/("production-"+r.ANCHOR_KEY[:24]);receipt=work.with_suffix(".json")
with r.locked(store):
    before=n.sha(receipt)
    m=json.loads(receipt.read_bytes())
    n.require(m["key"]==r.ANCHOR_KEY and m["dll_sha256"]=="9073d33f092a13023a45f532c05bdeff15268be71b174b9cef89303c1e44419e","wrong original receipt")
    backups=list(store.glob(work.name+"-r1-original-*"))
    n.require(len(backups)==1,"expected exactly one untouched original backup")
    original=backups[0]
    n.require(n.validate_cache(original,receipt,r.ANCHOR_KEY) and n.sha(original/n.DLL)==m["dll_sha256"],"original backup invalid")
    quarantine=work.with_name(work.name+"-r1-probe-quarantine-"+uuid.uuid4().hex[:8])
    if work.exists(): work.rename(quarantine)
    original.rename(work)
    n.require(n.sha(receipt)==before and n.validate_cache(work,receipt,r.ANCHOR_KEY),"restored original invalid")
    result={"status":"PASS_ORIGINAL_RESTORED","receipt_sha256":before,"dll_sha256":m["dll_sha256"],
            "slot":work.name,"quarantine":quarantine.name,"restore_seconds":round(time.perf_counter()-start,3)}
    n.write_json(out/"restore.json",result)
    print("R1_ORIGINAL_RESTORED",json.dumps(result),flush=True)
z=e.archive(*FAILED)
(out/"previous-focal.zip").write_bytes(z.fp.getvalue())
for label in ("warm-dry-graph","incremental-dry-graph"):
    names=[p for p in z.namelist() if p.endswith("/"+label+".txt") or p==label+".txt"]
    if not names: continue
    raw=z.read(names[0]).decode("utf-8",errors="replace")
    lines=raw.splitlines()
    commands=[x for x in lines if re.match(r'^\s*(?:[\"].*?[\\/]?)?(?:cl(?:\.exe)?|link(?:\.exe)?|lib(?:\.exe)?)(?:[\" ]|$)',x,re.I)]
    comp=[x for x in lines if re.search(r"\bCompiling\s",x)]
    cpp=[x for x in commands if re.search(r"(^|\s)[/-]c(?:\s|$)",x,re.I) and "godot-cpp" in x.lower()]
    print("R1_GRAPH_DIAGNOSIS",json.dumps({"label":label,"lines":len(lines),"commands":len(commands),
        "cpp_commands":len(cpp),"short_compiling_lines":len(comp),"first_commands":[x[:1800] for x in commands[:3]],
        "first_cpp_commands":[x[:1800] for x in cpp[:3]],"first_short_lines":comp[:3],
        "explain":[x[:1000] for x in lines if "because" in x.lower()][:10]}),flush=True)
    (out/(label+".txt")).write_text(raw,encoding="utf-8")
