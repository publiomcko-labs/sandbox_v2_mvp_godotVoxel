"""CI-OPT-1-R1: narrowly exclude only two NGen diagnostic logs.
Retain all other toolchain bytes, original cache validation and original slot.
No implicit cold build or hydraulic execution. Production migration fail-closed.
"""
import argparse
import contextlib
import copy
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import uuid
import zipfile
from unittest.mock import patch

import native as n
import evidence as e

AUDIT=(16677371604,49116483279,"04e8319fbcaaac1591d2e36cb15ccea6c19b383f","b03aa8436afa8d242176ac33ff67f2f83037f0ed76cea20fbac3beb7d44e81cc","success")
COLLECTION=(16675044612,49112498310,"26cc8e25c0d26d9b9cb9cf8afac1923345aebd99","f39a40a6d2b6581fd064d66003793e1c67427cf728660c0a2b38d509de65e31b","failure")
BUILD=(16673267111,49105449071,"6567cc1a5d049e29164ef2ad562f331b383f9bdb","b1c211235fb771833560bd18766cb32ad4b15ba09613833865887fd3cc2ad5a7","failure")
FRAMEWORK=r"C:\Windows\Microsoft.NET\Framework64\v4.0.30319"
LOGS=frozenset(("ngen.log","ngen.old.log"))
ANCHOR_KEY="e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03"
POLICY="ci-opt1-r1-ngen-diagnostic-logs-v1"
FORBIDDEN=re.compile(r"(?im)^\s*#\s*(?:using|import)\b|(?<![\w/])/(?:clr|ZW|AI|FU)(?=[\s:\"\x27/]|$)|ngen(?:\.old)?\.log")
def checked(ok,message): n.require(ok,message)
def project(inv):
    # No pattern or suffix-based exclusion. Only two exact root log names.
    return {k:v for k,v in inv.items() if k not in LOGS}

def native_contract(source):
    for name,data in source.items():
        if name.endswith((".c",".cc",".cpp",".h",".hpp",".py",".ps1","SConstruct","SConscript")):
            checked(not FORBIDDEN.search(data.decode("utf-8",errors="replace")),"managed/log dependency or unsupported build input: "+name)

def stable_base(base,inv):
    b=copy.deepcopy(base)
    trees=b["toolchain"]["search_trees"]
    checked(FRAMEWORK in trees,"unexpected Framework location")
    # Exact all-file hash remains captured in the evidence; projection affects only cache lookup.
    checked(trees[FRAMEWORK]==n.digest(inv),"Framework full inventory not anchored")
    trees[FRAMEWORK]=n.digest(project(inv))
    b["r1_policy"]={"schema":POLICY,"implementation_sha256":n.sha(__file__),
                    "excluded_exact_root_diagnostics":sorted(LOGS),"anchor_key":ANCHOR_KEY}
    return b

def selftest():
    a={"ngen.log":"a","ngen.old.log":"b","mscorlib.dll":"c","x/config":"d","nested/ngen.log":"e","x.log":"f"}
    b=dict(a);b["ngen.log"]="new";b.pop("ngen.old.log")
    checked(project(a)==project(b),"diagnostic churn invalidates")
    for path in ("mscorlib.dll","x/config","nested/ngen.log","x.log"):
        b=dict(a);b[path]="new";checked(project(a)!=project(b),"real dependency ignored: "+path)
    for line in ("#using <mscorlib.dll>","#import \"thing.tlb\"","env.Append(CCFLAGS=['/clr'])",
                 "env.Append(CCFLAGS=['/FU:foo.dll'])","env.Append(CCFLAGS=['/AI:foo'])","read('ngen.log')"):
        try: native_contract({"native/SConstruct":line.encode()})
        except RuntimeError: pass
        else: raise RuntimeError("unsupported managed/log reference accepted")
    first=r"cl /Fosrc\world_bootstrap.obj /c src\world_bootstrap.cpp /IC:\cache\third_party\godot-cpp\include"
    dep=r"cl /Foobj.obj /c ..\third_party\godot-cpp\src\core.cpp /Isrc"
    checked(compile_sources(first)==["src/world_bootstrap.cpp"],"include path misclassified as compile input")
    checked(any("godot-cpp/" in x for x in compile_sources(dep)),"dependency compile missed")
    try: compile_sources("cl /c @unknown.rsp")
    except RuntimeError: pass
    else: raise RuntimeError("opaque compile response accepted")
    print("R1_NARROW_POLICY_CONTRACT_PASS",flush=True)

def archive_anchor(out):
    # The previous audit already authenticated the G2e5 collection; reuse the nested bytes.
    z=e.archive(*AUDIT)
    (out/"audit-authenticated.zip").write_bytes(z.fp.getvalue())
    collection=e.archive(*COLLECTION,authenticated_container_bytes=e.read_one(z,"original-collection.zip"))
    build=e.archive(*BUILD,authenticated_container_bytes=e.read_one(collection,"build-authenticated.zip"))
    m=json.loads(e.read_one(build,"candidate.json"))
    audit=json.loads(e.read_one(collection,"dependency-audit.json"))
    inv=json.loads(e.read_one(z,"framework-inventory.json"))
    checked(inv==audit["current_framework_inventory"] and n.digest(inv)==audit["current_framework_digest"] and
            audit["current_framework_matches_build"] and not audit["pe"]["managed_image"] and
            not audit["first_party_managed_references"] and not audit["godot_cpp_managed_references"],"historical dependency proof mismatch")
    checked(n.digest(m["build_base"])==ANCHOR_KEY and m["build_base"]["build_driver"]==n.sha(Path(n.__file__)) and
            m["build_base"]["toolchain"]["search_trees"][FRAMEWORK]==n.digest(inv),"original production anchor mismatch")
    checked(m["dll_sha256"]==hashlib.sha256(e.read_one(build,n.DLL)).hexdigest() and
            m["api_sha256"]==hashlib.sha256(e.read_one(build,"extension_api.json")).hexdigest(),"original build bytes mismatch")
    checked(m["fingerprint"]==n.digest({"source":m["native_inputs"],"base":m["build_base"],"api_sha256":m["api_sha256"]}),"original fingerprint")
    return m,inv

def log_kind(root,inv):
    # Logs are diagnostics, not PE/COFF or metadata. Inspect only a prefix; never publish contents.
    result={}
    for name in sorted(LOGS):
        if name not in inv: continue
        p=root/name;n.no_reparse(p)
        with p.open("rb") as f: raw=f.read(65536)
        checked(raw[:2]!=b"MZ" and raw[:4] not in (b"BSJB",b"\x64\x86\x00\x00",b"\x4c\x01\x00\x00") and not raw.startswith(b"!<arch>"),"excluded path is binary dependency: "+name)
        if raw.startswith((b"\xff\xfe",b"\xfe\xff")):
            text=raw.decode("utf-16",errors="ignore")
        elif b"\x00" in raw:
            text=raw.decode("utf-16-le",errors="ignore")
        else:
            text=raw.decode("utf-8",errors="replace")
        # Explicit diagnostics markers, not a blanket extension exemption.
        checked(not raw or bool(re.search(r"(?i)ngen|native image|compil|assembly|service|logging",text)), "unrecognized diagnostic log format: "+name)
        result[name]={"sha256":inv[name],"bytes":p.stat().st_size,"diagnostic_text":True}
    return result

@contextlib.contextmanager
def locked(store):
    import msvcrt
    n.no_reparse(store)
    with (store/"exclusive.lock").open("a+b") as f:
        f.seek(0)
        if not f.read(1): f.write(b"0");f.flush()
        f.seek(0);msvcrt.locking(f.fileno(),msvcrt.LK_LOCK,1)
        try: yield
        finally: f.seek(0);msvcrt.locking(f.fileno(),msvcrt.LK_UNLCK,1)

def source_map(root,revision):
    files=n.source_files(root,revision)
    native_contract(files)
    return files,n.file_map(files)

def toolchain_current(old,oldinv,source):
    # Read the Framework tree once, retain hashes of every non-diagnostic file.
    start=time.perf_counter()
    actual={}
    orig=n.inventory
    def inventory(path,*a,**kw):
        result=orig(path,*a,**kw)
        if str(Path(path)).lower()==FRAMEWORK.lower(): actual.update(result)
        return result
    n.inventory=inventory
    try: tc=n.toolchain()
    finally: n.inventory=orig
    checked(actual,"missing Framework inventory")
    base={"toolchain":tc,"build_driver":n.sha(Path(n.__file__)),
          "build_scripts":{k:v for k,v in source.items() if not k.startswith("native/src/")}}
    expected=stable_base(old["build_base"],oldinv)
    current=stable_base(base,actual)
    checked(current==expected,"real toolchain/build-script dependency changed; no migration or cold build")
    delta={k:{"historical":oldinv.get(k),"current":actual.get(k)} for k in sorted(set(oldinv)|set(actual)) if oldinv.get(k)!=actual.get(k)}
    checked(set(delta)<=LOGS,"non-log Framework dependency changed")
    result={"stable_key":n.digest(current),"full_key_current":n.digest(base),"full_key_anchor":ANCHOR_KEY,
            "framework_file_count":len(actual),"retained_framework_file_count":len(project(actual)),
            "framework_delta":delta,"log_classification":log_kind(Path(FRAMEWORK),actual),
            "framework_full_sha256":n.digest(actual),"framework_projected_sha256":n.digest(project(actual)),
            "fingerprint_seconds":round(time.perf_counter()-start,3),
            "policy":current["r1_policy"]}
    # Exercise real anchored key projection with isolated changes in memory.
    simulated=dict(actual);simulated["ngen.log"]="0"*64
    test=copy.deepcopy(base);test["toolchain"]["search_trees"][FRAMEWORK]=n.digest(simulated)
    checked(stable_base(test,simulated)==current,"log churn changes stable key")
    simulated=dict(actual);simulated["mscorlib.dll"]="1"*64
    test=copy.deepcopy(base);test["toolchain"]["search_trees"][FRAMEWORK]=n.digest(simulated)
    checked(stable_base(test,simulated)!=current,"assembly drift not invalidated")
    return current,result

def compile_sources(command):
    # Inspect actual translation-unit arguments, never /I include directories.
    # Unknown/opaque compile commands are refused, not counted as zero.
    if not re.search(r"(^|\s)[/-]c(?:\s|$)",command,re.I): return []
    checked(not re.search(r"(^|\s)@",command),"opaque compile response file")
    tokens=re.findall(r'"([^"]+)"|([^\s"]+)',command)
    sources=[]
    for a,b in tokens:
        token=(a or b).replace("\\","/").lower()
        if not token.startswith(("/i","-i","/fo","/fd","/fi","/tc","/tp")) and re.search(r"\.(?:c|cc|cpp|cxx)$",token):
            sources.append(token)
    checked(bool(sources),"compile source argument not identified")
    checked(all("godot-cpp/" in x or x.startswith("src/") or "/native/src/" in x for x in sources),"unclassified compilation unit")
    return sources

def analyze_graph(raw,changed=False):
    checked(not FORBIDDEN.search(raw),"managed/log dependency in SCons graph or commands")
    checked("world_bootstrap" in raw and "godot-cpp" in raw,"incomplete dependency graph")
    lines=raw.splitlines()
    commands=[x for x in lines if re.match(r"^\s*(?:[\"].*?[\\/]?)?(?:cl(?:\.exe)?|link(?:\.exe)?|lib(?:\.exe)?)(?:[\" ]|$)",x,re.I)]
    units=[u for x in commands for u in compile_sources(x)]
    compile_lines=[x for x in lines if re.search(r"\bCompiling\s",x)]
    cpp=[x for x in units if "godot-cpp/" in x]
    first=[x for x in units if "godot-cpp/" not in x]
    checked(not cpp and not any("godot-cpp" in x.lower() for x in compile_lines),"dry-run would rebuild godot-cpp")
    checked(not any("Generating " in x and "gdextension_interface" in x for x in lines),"dry-run would regenerate bindings")
    if changed: checked(any("world_bootstrap" in x for x in first+compile_lines),"source-only probe not scheduled")
    return {"graph_lines":len(lines),"actual_command_count":len(commands),"first_party_compile_commands":len(first),
            "cpp_compile_commands":len(cpp),"translation_units":units,"managed_or_ngen_log_dependency":False}

def graph(work,out,label,changed=False):
    t=time.perf_counter()
    command=[shutil.which("scons"),"-C",str(work/"native"),"platform=windows","target=template_debug",
             "custom_api_file="+str(work/"extension_api.json"),"-j4","-n","--tree=all,prune","verbose=yes"]
    p=subprocess.run(command,cwd=work,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=180)
    raw=p.stdout.decode("utf-8",errors="replace")
    (out/(label+".txt")).write_text(raw,encoding="utf-8")
    checked(p.returncode==0,"SCons dry graph failed")
    result=analyze_graph(raw,changed)
    result.update(seconds=round(time.perf_counter()-t,3),graph_sha256=n.sha(out/(label+".txt")),reused=False)
    return result

def retained_graph(out,label,data,changed=False):
    path=out/(label+".txt");path.write_bytes(data)
    result=analyze_graph(data.decode("utf-8",errors="strict"),changed)
    result.update(seconds=None,graph_sha256=n.sha(path),reused=True)
    return result

def remove_probe(path):
    # Only remove an explicitly quarantined disposable probe, never a cache anchor.
    checked("-r1-probe-" in path.name,"unsafe cleanup target")
    def readonly(func,name,exc):
        os.chmod(name,stat.S_IWRITE)
        func(name)
    try:
        shutil.rmtree(path,onexc=readonly)
        return "REMOVED"
    except OSError as ex:
        print("R1_PROBE_CLEANUP_DEFERRED",type(ex).__name__,flush=True)
        return "QUARANTINED"


def prove(work,receipt,out,old,files,source,prior=None):
    before=n.sha(receipt)
    initial=json.loads(receipt.read_bytes())
    if prior is not None:
        checked(before==prior["restore"]["receipt_sha256"],"restored receipt changed since previous graph")
        stale=work.parent/prior["restore"]["quarantine"]
        checked(stale.parent==work.parent and stale.name.startswith(work.name+"-r1-probe-quarantine-"),"unsafe old probe path")
        if stale.exists(): remove_probe(stale)
    checked(initial["source"]==old["native_inputs"]==source and initial["dll_sha256"]==old["dll_sha256"],"production anchor has changed; stop")
    checked(n.sha(work/n.DLL)==initial["dll_sha256"],"slot DLL changed")
    # Preserve the entire original production slot. Copy at the same absolute path
    # so existing SCons absolute signatures stay valid; no mutation of original.
    t=time.perf_counter()
    total=sum(p.stat().st_size for p in work.rglob("*") if p.is_file())
    checked(shutil.disk_usage(work.parent).free>total+256*1024**2,"insufficient space for isolated same-path probe")
    backup=work.with_name(work.name+"-r1-original-"+uuid.uuid4().hex[:8])
    work.rename(backup)
    try:
        shutil.copytree(backup,work,copy_function=shutil.copy2)
        clone_seconds=round(time.perf_counter()-t,3)
        checked(n.inventory(work,skip_git=True)==initial["files"],"isolated copy identity")
        if prior is None:
            cpp=work/"third_party/godot-cpp"
            with zipfile.ZipFile(io.BytesIO(n.git(cpp,"archive","--format=zip",n.CPP_COMMIT,"SConstruct","tools","src","include"))) as z:
                native_contract({name:z.read(name) for name in z.namelist() if not name.endswith("/")})
            for folder in (cpp/"gen"/"include",cpp/"gen"/"src"):
                if folder.is_dir():
                    native_contract({p.as_posix():p.read_bytes() for p in folder.rglob("*") if p.is_file() and p.suffix in (".h",".hpp",".cpp",".c")})
            warm=graph(work,out,"warm-dry-graph")
        else:
            # Previous run reached both graphs only after exact cache and source checks.
            # Receipt, original manifest and effective toolchain are revalidated now.
            warm=retained_graph(out,"warm-dry-graph",prior["warm"])
        checked(warm["actual_command_count"]==0,"original warm graph not empty")
        probe=work/"native/src/world_bootstrap.cpp"
        probe.write_bytes(probe.read_bytes()+b"\n// CI-OPT-1-R1 isolated first-party source probe\n")
        incremental_graph=(graph(work,out,"incremental-dry-graph",True) if prior is None else
                           retained_graph(out,"incremental-dry-graph",prior["incremental"],True))
        checked(incremental_graph["translation_units"]==["src/world_bootstrap.cpp"],"unexpected focal translation unit")
        # Production build removes the DLL when source identity changes; only the
        # disposable probe copy is modified here, never the original receipt.
        (work/n.DLL).unlink()
        metrics=n.scons(work,out/"incremental.txt")
        checked(metrics["cpp_compiles"]==metrics["bindings_generations"]==0 and metrics["first_party_compiles"]>0 and metrics["links"]>0,"incremental work gate")
        # Native objects in godot-cpp must remain byte-identical, not only log counters.
        after=n.inventory(work,skip_git=True)
        relevant=lambda k:k.startswith("third_party/godot-cpp/") and k.lower().endswith((".obj",".lib",".dll",".o",".a",".os"))
        originals={k:v for k,v in initial["files"].items() if relevant(k)}
        checked(bool(originals) and originals=={k:v for k,v in after.items() if relevant(k)},"dependency binaries changed")
        result={"clone_seconds":clone_seconds,"warm_graph":warm,"incremental_graph":incremental_graph,
                "incremental_build":metrics,"dependency_binary_members_unchanged":len(originals),
                "synthetic_probe_published":False,"original_receipt_sha256":before}
    finally:
        # Original receipt never rewritten. Never reuse probe output.
        quarantine=work.with_name(work.name+"-r1-probe-disposable-"+uuid.uuid4().hex[:8])
        if work.exists(): work.rename(quarantine)
        backup.rename(work)
        checked(n.sha(receipt)==before and n.validate_cache(work,receipt,ANCHOR_KEY),"original production restoration failed")
        print("R1_ORIGINAL_RESTORED",before,flush=True)
        if quarantine.exists(): remove_probe(quarantine)
    result["original_production_restored"]=True
    return result

def production(work,receipt,out,base,source,files):
    # Stable-key lookup already passed against the authenticated anchor; real changes
    # are refused, never silently reused. Existing slot uses same path/signatures.
    prior=json.loads(receipt.read_bytes())
    previous=prior["source"]
    receipt.unlink()
    n.sync_sources(work,files,previous)
    if previous!=source and (work/n.DLL).exists(): (work/n.DLL).unlink()
    metrics=n.scons(work,out/"build.txt")
    checked(metrics["cpp_compiles"]==metrics["bindings_generations"]==0,"unexpected dependency rebuild")
    n.verify_dependency(work)
    api=n.sha(work/"extension_api.json")
    for name in (n.DLL,"extension_api.json"):
        target=out/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(work/name,target)
    revision=os.environ["GITHUB_SHA"]
    producer=prior["producer_sha"] if previous==source and metrics["links"]==0 and prior["dll_sha256"]==n.sha(out/n.DLL) else revision
    candidate={"schema":n.SCHEMA,"source_sha":producer,"producer_sha":producer,"publisher_sha":revision,
               "consumer_sha":revision,"native_inputs":source,"fingerprint":n.digest({"source":source,"base":base,"api_sha256":api}),
               "build_base":base,"api_sha256":api,"dll_sha256":n.sha(out/n.DLL),"godot_sha256":n.ENGINE,
               "target":"template_debug","performance":"NOT_TESTED","pin_promoted":False}
    n.write_json(out/"candidate.json",candidate)
    n.write_json(receipt,{"schema":n.SCHEMA,"key":ANCHOR_KEY,"source":source,"api_sha256":api,
                 "producer_sha":producer,"dll_sha256":candidate["dll_sha256"],"files":n.inventory(work,skip_git=True)})
    checked(n.validate_cache(work,receipt,ANCHOR_KEY),"published production receipt invalid")
    return {"build":metrics,"candidate":candidate["fingerprint"],"namespace":"production","cache_hit":True,"parser":"NOT_RUN"}

RESTORED=(16677970140,49117280131,"288e3621172d3605ac743e9ec6b861d68d5a656d","470b616649b0b3d0478eb31e9944bddc087060673422aa36760f510132cdf77f","success")
FAILED=(16677342958,49116770790,"899e3e8a6172d603f9b82c0e5bbc0bfa3ab703cb","5b5e97ae624f96c225bb9729ced93e252881c516d96de1a8f4bb63481d5b82a1","failure")

def resume_inputs(out):
    z=e.archive(*RESTORED)
    (out/"restore-authenticated.zip").write_bytes(z.fp.getvalue())
    old=e.archive(*FAILED,authenticated_container_bytes=e.read_one(z,"previous-focal.zip"))
    receipt=json.loads(e.read_one(z,"restore.json"))
    fp=json.loads(e.read_one(old,"fingerprint-audit.json"))
    checked(receipt["status"]=="PASS_ORIGINAL_RESTORED" and receipt["dll_sha256"]=="9073d33f092a13023a45f532c05bdeff15268be71b174b9cef89303c1e44419e" and fp["full_key_anchor"]==ANCHOR_KEY,"prior proof identity")
    prior={"restore":receipt,"fingerprint":fp,"warm":e.read_one(old,"warm-dry-graph.txt"),
           "incremental":e.read_one(old,"incremental-dry-graph.txt")}
    for label,key in (("warm-dry-graph.txt","warm"),("incremental-dry-graph.txt","incremental")):
        # Restore workflow rewrote the graph using text mode; compare semantic lines
        # against original exact bytes, retain original bytes for re-evaluation.
        original_bytes=prior[key]
        derived=e.read_one(z,label)
        checked(derived in (original_bytes,original_bytes.replace(b"\n",b"\r\n")),"unexpected derivative graph transformation")
    audit=e.read_one(old,"audit-authenticated.zip")
    original=e.archive
    def cached(*a,**kw):
        if a==AUDIT:kw["authenticated_container_bytes"]=audit
        return original(*a,**kw)
    with patch.object(e,"archive",side_effect=cached):
        anchor,inv=archive_anchor(out)
    n.write_json(out/"prior-recovery.json",{"restored_artifact":RESTORED,"failed_artifact":FAILED,"restore":receipt,"previous_fingerprint":fp})
    return anchor,inv,prior

def run(mode,resume=False):
    t=time.perf_counter()
    root=Path.cwd().resolve()
    checked(os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels" and os.environ["RUNNER_NAME"]=="DESKTOP-SAFGO15","wrong branch/runner")
    revision=os.environ["GITHUB_SHA"]
    checked(n.git(root,"rev-parse","HEAD").decode().strip()==revision and not n.git(root,"status","--porcelain","--untracked-files=no").strip(),"checkout drift")
    os.environ.update(GIT_CONFIG_COUNT="2",GIT_CONFIG_KEY_0="core.autocrlf",GIT_CONFIG_VALUE_0="true",GIT_CONFIG_KEY_1="core.eol",GIT_CONFIG_VALUE_1="crlf")
    out=root/"reports/generated/ci-opt1-r1"/(os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
    out.mkdir(parents=True,exist_ok=True)
    selftest()
    prior=None
    if resume: old,inv,prior=resume_inputs(out)
    else: old,inv=archive_anchor(out)
    files,source=source_map(root,revision)
    base,audit=toolchain_current(old,inv,source)
    if prior is not None:
        checked(audit["framework_projected_sha256"]==prior["fingerprint"]["framework_projected_sha256"],"prior projected dependency tree changed")
    n.write_json(out/"fingerprint-audit.json",audit)
    print("R1_FINGERPRINT_AUDIT",json.dumps(audit),flush=True)
    store=Path(os.environ["LOCALAPPDATA"])/"SandboxV3CI"/"native-v1"
    work=store/("production-"+ANCHOR_KEY[:24]);receipt=work.with_suffix(".json")
    with locked(store):
        start=time.perf_counter()
        checked(n.validate_cache(work,receipt,ANCHOR_KEY),"existing production cache invalid; no cold build authorized")
        cache_seconds=round(time.perf_counter()-start,3)
        if mode=="verify":
            result=prove(work,receipt,out,old,files,source,prior)
        else:
            # R1 production path must be approved explicitly and anchored by the
            # successful focal verification receipt before use. No auto-fallback.
            raise RuntimeError("R1 production publication gated on orchestrator approval")
        result.update(status="R1_FOCAL_PASS",mode=mode,cache_validation_seconds=cache_seconds,
                      fingerprint=audit,wall_seconds=round(time.perf_counter()-t,3),
                      physics="NOT_RUN",parser="NOT_RUN",full_qualification="NOT_RUN")
        n.write_json(out/"r1-result.json",result)
        print("R1_FOCAL_PASS",json.dumps(result),flush=True)

if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("mode",choices=("selftest","verify","build"));p.add_argument("--resume",action="store_true");a=p.parse_args()
    if a.mode=="selftest": selftest()
    else: run(a.mode,a.resume)
