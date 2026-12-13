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

def graph(work,out,label,changed=False):
    # Exact SCons recipes and actual dependency graph; no compilation in dry run.
    t=time.perf_counter()
    command=[shutil.which("scons"),"-C",str(work/"native"),"platform=windows","target=template_debug",
             "custom_api_file="+str(work/"extension_api.json"),"-j4","-n","--tree=all,prune","verbose=yes"]
    p=subprocess.run(command,cwd=work,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=180)
    raw=p.stdout.decode("utf-8",errors="replace")
    (out/(label+".txt")).write_text(raw,encoding="utf-8")
    checked(p.returncode==0,"SCons dry graph failed")
    checked(not FORBIDDEN.search(raw),"managed/log dependency in SCons graph or commands")
    # Check actual source graph, not only recipe. A graph containing no native sources is invalid.
    checked("world_bootstrap" in raw and "godot-cpp" in raw,"incomplete dependency graph")
    commands=[x for x in raw.splitlines() if re.match(r"^\s*(?:[\"].*?[\\/]?)?(?:cl(?:\.exe)?|link(?:\.exe)?|lib(?:\.exe)?)(?:[\" ]|$)",x,re.I)]
    compile_lines=[x for x in raw.splitlines() if re.search(r"\bCompiling\s",x)]
    # verbose=yes may show actual cl rather than short status strings; include both.
    cpp_commands=[x for x in commands if re.search(r"(^|\s)[/-]c(?:\s|$)",x,re.I) and "godot-cpp" in x.lower()]
    first_commands=[x for x in commands if re.search(r"(^|\s)[/-]c(?:\s|$)",x,re.I) and "world_bootstrap" in x.lower()]
    checked(not cpp_commands and not any("godot-cpp" in x.lower() for x in compile_lines),"dry-run would rebuild godot-cpp")
    checked(not any("Generating " in x and "gdextension_interface" in x for x in raw.splitlines()),"dry-run would regenerate bindings")
    if changed: checked(first_commands or any("world_bootstrap" in x for x in compile_lines),"source-only probe not scheduled")
    return {"seconds":round(time.perf_counter()-t,3),"graph_sha256":n.sha(out/(label+".txt")),
            "graph_lines":len(raw.splitlines()),"actual_command_count":len(commands),
            "first_party_compile_commands":len(first_commands),"cpp_compile_commands":len(cpp_commands),
            "managed_or_ngen_log_dependency":False}

def prove(work,receipt,out,old,files,source):
    before=n.sha(receipt)
    initial=json.loads(receipt.read_bytes())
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
        cpp=work/"third_party/godot-cpp"
        # Scan tracked dependency recipes/sources plus generated headers, and first-party
        # inputs. This is source/graph proof, not an OS file-access trace.
        with zipfile.ZipFile(io.BytesIO(n.git(cpp,"archive","--format=zip",n.CPP_COMMIT,"SConstruct","tools","src","include"))) as z:
            native_contract({name:z.read(name) for name in z.namelist() if not name.endswith("/")})
        for folder in (cpp/"gen"/"include",cpp/"gen"/"src"):
            if folder.is_dir():
                native_contract({p.as_posix():p.read_bytes() for p in folder.rglob("*") if p.is_file() and p.suffix in (".h",".hpp",".cpp",".c")})
        warm=graph(work,out,"warm-dry-graph")
        probe=work/"native/src/world_bootstrap.cpp"
        probe.write_bytes(probe.read_bytes()+b"\n// CI-OPT-1-R1 isolated first-party source probe\n")
        incremental_graph=graph(work,out,"incremental-dry-graph",True)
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
        if work.exists(): shutil.rmtree(work)
        backup.rename(work)
    checked(n.sha(receipt)==before and n.validate_cache(work,receipt,ANCHOR_KEY),"original production restoration failed")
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

def run(mode):
    t=time.perf_counter()
    root=Path.cwd().resolve()
    checked(os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels" and os.environ["RUNNER_NAME"]=="DESKTOP-SAFGO15","wrong branch/runner")
    revision=os.environ["GITHUB_SHA"]
    checked(n.git(root,"rev-parse","HEAD").decode().strip()==revision and not n.git(root,"status","--porcelain","--untracked-files=no").strip(),"checkout drift")
    os.environ.update(GIT_CONFIG_COUNT="2",GIT_CONFIG_KEY_0="core.autocrlf",GIT_CONFIG_VALUE_0="true",GIT_CONFIG_KEY_1="core.eol",GIT_CONFIG_VALUE_1="crlf")
    out=root/"reports/generated/ci-opt1-r1"/(os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
    out.mkdir(parents=True,exist_ok=True)
    selftest()
    old,inv=archive_anchor(out)
    files,source=source_map(root,revision)
    base,audit=toolchain_current(old,inv,source)
    n.write_json(out/"fingerprint-audit.json",audit)
    print("R1_FINGERPRINT_AUDIT",json.dumps(audit),flush=True)
    store=Path(os.environ["LOCALAPPDATA"])/"SandboxV3CI"/"native-v1"
    work=store/("production-"+ANCHOR_KEY[:24]);receipt=work.with_suffix(".json")
    with locked(store):
        start=time.perf_counter()
        checked(n.validate_cache(work,receipt,ANCHOR_KEY),"existing production cache invalid; no cold build authorized")
        cache_seconds=round(time.perf_counter()-start,3)
        if mode=="verify":
            result=prove(work,receipt,out,old,files,source)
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
    p=argparse.ArgumentParser();p.add_argument("mode",choices=("selftest","verify","build"));a=p.parse_args()
    if a.mode=="selftest": selftest()
    else: run(a.mode)
