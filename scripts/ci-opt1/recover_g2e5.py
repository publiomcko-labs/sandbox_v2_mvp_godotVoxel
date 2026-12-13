"""G2e5 focal continuation: authenticate existing binary/parser, never compile."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import time
import types
import zipfile
import native as n
import evidence as e

RUNTIME="6567cc1a5d049e29164ef2ad562f331b383f9bdb"
BUILD=(16673267111,49105449071,RUNTIME,"b1c211235fb771833560bd18766cb32ad4b15ba09613833865887fd3cc2ad5a7","failure")
PARSER=(16674210331,49105449071,RUNTIME,"bccc20a8455148d07efa5376e2485503e74297a56f4273008f5861fd0885ce33","failure")
PREVIOUS=(16641407128,49031057972,"7bc38bb3cb02d4ff3d6e410b3302d7d060ad8bcc","692a75fb6ff879f0d8289cce0ae272fd507a3561751a8bb53bb2e2d8a5f83618","success")
ARCHIVES={"build-authenticated.zip":BUILD,"parser-authenticated.zip":PARSER,"previous-production-authenticated.zip":PREVIOUS}
DLL_SHA="9073d33f092a13023a45f532c05bdeff15268be71b174b9cef89303c1e44419e"
CHECKER="scripts/g21-r9g-g2e5/check.py"
HARNESS="scripts/g21-r9g-g2e5/native_pair.gd"
FRAMEWORK=r"C:\Windows\Microsoft.NET\Framework64\v4.0.30319"
ORIGINAL_JOBS={
    49105449071:("failure",{151052911176,151052911393,151052911450,151052954411,151057739688}),
    49105449025:("success",{151052910969,151052911249}),
    49105448986:("success",{151052911112,151052911236,151059973148,151059973174,151059973197,151059973202,151059973204}),
}
BASE_FILES=("g2e5-native-candidate.json","ci-opt1-reuse.json","prior-validation.json",
            "cache-efficiency.json","dependency-audit.json","original_checker.py","original_harness.gd",
            "baseline_screen.json","OFF/metadata.json","OFF/stdout.txt","OFF/stderr.txt",*ARCHIVES)
ON_FILES=("ON/metadata.json","ON/stdout.txt","ON/stderr.txt")

def read(path):
    return json.loads(Path(path).read_text(encoding="utf-8-sig"))

def member(z,name):
    return json.loads(e.read_one(z,name).decode("utf-8-sig"))

def exact_checkout():
    n.require(os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","wrong branch")
    n.require(n.git(Path.cwd(),"rev-parse","HEAD").decode().strip()==RUNTIME,"wrong runtime checkout")
    n.require(not n.git(Path.cwd(),"status","--porcelain","--untracked-files=no").strip(),"tracked runtime drift")
    os.environ.update(GIT_CONFIG_COUNT="2",GIT_CONFIG_KEY_0="core.autocrlf",
                      GIT_CONFIG_VALUE_0="true",GIT_CONFIG_KEY_1="core.eol",GIT_CONFIG_VALUE_1="crlf")

def prior_jobs():
    prefix="/repos/"+os.environ["GITHUB_REPOSITORY"]+"/actions/"
    out={}
    for run,(conclusion,ids) in ORIGINAL_JOBS.items():
        w=json.loads(e.gh(prefix+"runs/"+str(run)))
        n.require(w["head_sha"]==RUNTIME and w["conclusion"]==conclusion,"prior run identity/disposition")
        jobs=json.loads(e.gh(prefix+"runs/"+str(run)+"/jobs"))["jobs"]
        got={j["id"]:j for j in jobs}
        n.require(ids<=set(got) and all(got[i]["conclusion"]=="success" for i in ids),"prior required job not successful")
        out[str(run)]={"conclusion":conclusion,"successful_jobs":[{"id":i,"name":got[i]["name"]} for i in sorted(ids)]}
        if run==BUILD[1]:
            failed=got[151061902111]
            steps={x["name"]:x["conclusion"] for x in failed["steps"]}
            n.require(failed["conclusion"]=="failure" and
                      steps["Verify prior successful Native build and exact G2e5 source"]=="failure" and
                      steps["Run isolated OFF/ON physical pair with identical edits"]=="skipped",
                      "prior collection already executed or wrong failure")
            out[str(run)]["collection"]="FAIL_CACHE_GATE_BEFORE_PHYSICS"
    return out

def manifest(z,identity):
    m=member(z,"candidate.json")
    n.require(m["schema"]==n.SCHEMA and m["publisher_sha"]==m["consumer_sha"]==identity[2]
              and m["source_sha"]==m["producer_sha"] and m["target"]=="template_debug"
              and m["godot_sha256"]==n.ENGINE and m["performance"]=="NOT_TESTED"
              and m["pin_promoted"] is False,"candidate contract")
    n.require(m["native_inputs"]==n.file_map(n.source_files(Path.cwd(),m["producer_sha"])),"producer inputs differ")
    n.require(m["native_inputs"]==n.file_map(n.source_files(Path.cwd(),identity[2])),"publisher inputs differ")
    n.require(m["build_base"]["build_driver"]==n.sha(Path(n.__file__)),"driver differs")
    n.require(m["fingerprint"]==n.digest({"source":m["native_inputs"],"base":m["build_base"],
                                         "api_sha256":m["api_sha256"]}),"fingerprint mismatch")
    for name,field in ((n.DLL,"dll_sha256"),("extension_api.json","api_sha256")):
        n.require(hashlib.sha256(e.read_one(z,name)).hexdigest()==m[field],"candidate member mismatch")
    return m

def differences(a,b,prefix=()):
    if isinstance(a,dict) and isinstance(b,dict):
        result=[]
        for key in sorted(set(a)|set(b)):
            if key not in a or key not in b:
                result.append((prefix+(key,),a.get(key),b.get(key)))
            else:
                result+=differences(a[key],b[key],prefix+(key,))
        return result
    return [] if a==b else [(prefix,a,b)]

def validate_archives(zs,prior):
    build=zs["build-authenticated.zip"]
    old=zs["previous-production-authenticated.zip"]
    parser=zs["parser-authenticated.zip"]
    m=manifest(build,BUILD)
    p=manifest(old,PREVIOUS)
    n.require(m["producer_sha"]==RUNTIME and m["dll_sha256"]==DLL_SHA,"unexpected runtime DLL")
    n.require(m["native_inputs"]==n.file_map(n.source_files(Path.cwd(),RUNTIME)),"consumer Native inputs differ")
    reuse=member(parser,"ci-opt1-reuse.json")
    expected={"schema":n.SCHEMA,"status":"PASS_REUSED","artifact_id":BUILD[0],"run_id":BUILD[1],
              "archive_sha256":BUILD[3],"producer_sha":RUNTIME,"publisher_sha":RUNTIME,"consumer_sha":RUNTIME,
              "fingerprint":m["fingerprint"],"dll_sha256":m["dll_sha256"],"api_sha256":m["api_sha256"],
              "godot_sha256":n.ENGINE,"parser":"NOT_RUN","physics":"NOT_RUN"}
    n.require(reuse==expected,"parser authenticated DLL receipt mismatch")
    err=e.read_one(parser,"ci-opt1-parse-err.txt").decode("utf-8",errors="replace")
    e.read_one(parser,"ci-opt1-parse-out.txt")
    n.require(not re.search(r"SCRIPT ERROR:|Parser Error:|GDExtension.*(failed|error)|Failed loading resource",err,re.I),
              "original parser error")
    n.require(any(x["id"]==151057739688 for x in prior[str(BUILD[1])]["successful_jobs"]),"no prior parser job")
    metrics=member(build,"metrics.json")
    n.require(metrics["namespace"]=="production" and metrics["cache_hit"] is False and
              metrics["candidate"]==m["fingerprint"] and metrics["build"]["cpp_compiles"]>0 and
              metrics["build"]["bindings_generations"]>0,"original cache failure not preserved")
    delta=differences(p["build_base"],m["build_base"])
    n.require(len(delta)==1 and delta[0][0][:2]==("toolchain","search_trees") and
              delta[0][0][-1].lower()==FRAMEWORK.lower(),"unexpected build key delta")
    path,old_hash,new_hash=delta[0]
    env=m["build_base"]["toolchain"]["env"]
    n.require(FRAMEWORK.lower() in [x.lower().rstrip("\\") for x in env["LIBPATH"].split(";")]
              and FRAMEWORK.lower() not in [x.lower().rstrip("\\") for v in ("LIB","INCLUDE") for x in env[v].split(";")],
              "Framework not isolated to LIBPATH")
    efficiency={"status":"FAIL_CACHE_EFFICIENCY_PRESERVED","physical_reuse_authorized":True,
                "source_artifact":BUILD[0],"old_artifact":PREVIOUS[0],"original_run":BUILD[1],
                "old_key":n.digest(p["build_base"]),"new_key":n.digest(m["build_base"]),
                "sole_key_delta":{"path":list(path),"old":old_hash,"new":new_hash},
                "original_metrics":metrics,"original_parser_artifact":PARSER[0],
                "physical_runtime":RUNTIME,"dll_sha256":m["dll_sha256"],"api_sha256":m["api_sha256"],
                "engine_sha256":n.ENGINE,"fingerprint":m["fingerprint"],
                "archive_policy":{"core.autocrlf":"true","core.eol":"crlf"},
                "recovery_build":"NOT_RUN","recovery_parser":"PASS_REUSED"}
    return m,reuse,efficiency

def pe_audit(data):
    off=struct.unpack_from("<I",data,0x3c)[0]
    n.require(data[:2]==b"MZ" and data[off:off+4]==b"PE\0\0","invalid PE")
    sections=struct.unpack_from("<H",data,off+6)[0]
    optlen=struct.unpack_from("<H",data,off+20)[0]
    opt=off+24
    n.require(struct.unpack_from("<H",data,opt)[0]==0x20b,"not PE32+")
    n.require(struct.unpack_from("<I",data,opt+108)[0]>=15,"PE data directories missing")
    clr=struct.unpack_from("<II",data,opt+112+14*8)
    imports=struct.unpack_from("<II",data,opt+112+8)
    table=opt+optlen
    def rva(value):
        for i in range(sections):
            h=table+40*i
            virtual_size,va,size,pointer=struct.unpack_from("<IIII",data,h+8)
            if va<=value<va+size:
                return pointer+value-va
        raise RuntimeError("invalid PE RVA")
    names=[]
    if imports[0]:
        pos=rva(imports[0])
        for i in range(512):
            desc=struct.unpack_from("<IIIII",data,pos+20*i)
            if not any(desc): break
            start=rva(desc[3]);end=data.index(b"\0",start)
            names.append(data[start:end].decode("ascii"))
        else: raise RuntimeError("unterminated imports")
    return {"clr_directory_rva":clr[0],"clr_directory_size":clr[1],"imports":names,
            "managed_image":bool(clr[0] or clr[1])}

def dependency_audit(m,efficiency,z):
    result={"status":"REVIEW_REQUIRED_NO_KEY_CHANGE","framework_path":FRAMEWORK,
            "libpath_only":True,"historical_per_file_inventory":"NOT_RECORDED",
            "physical_file_access_trace":"NOT_RECORDED",
            "scope":"read-only static build recipe, PE and present filesystem; no SCons or compilation",
            "compiler_reference":"https://learn.microsoft.com/en-us/cpp/build/reference/cl-environment-variables",
            "linker_reference":"https://learn.microsoft.com/en-us/cpp/build/reference/libpath-additional-libpath"}
    result["pe"]=pe_audit(e.read_one(z,n.DLL))
    pattern=re.compile(r"(?im)^\s*#\s*using\b|(?<![\w/])/(?:clr|ZW|AI)(?=[\s:\"/]|$)|\b(?:MSBuild(?:\.exe)?|dotnet(?:\.exe)?)\b")
    files=n.source_files(Path.cwd(),RUNTIME)
    def hits(files):
        return [{"path":name,"line":i+1,"text":line.strip()[:240]}
                for name,raw in files.items() if name.endswith((".cpp",".hpp",".h",".py",".ps1","SConstruct","SConscript"))
                for i,line in enumerate(raw.decode("utf-8",errors="replace").splitlines()) if pattern.search(line)]
    result["first_party_managed_references"]=hits(files)
    slot=Path(os.environ["LOCALAPPDATA"])/"SandboxV3CI"/"native-v1"/("production-"+efficiency["new_key"][:24])
    try:
        cpp=slot/"third_party/godot-cpp"
        n.require(n.git(cpp,"rev-parse","HEAD").decode().strip()==n.CPP_COMMIT and
                  n.git(cpp,"rev-parse","HEAD^{tree}").decode().strip()==n.CPP_TREE,"cached dependency identity")
        with zipfile.ZipFile(io.BytesIO(n.git(cpp,"archive","--format=zip",n.CPP_COMMIT,"SConstruct","tools","src","include"))) as archive:
            sources={name:archive.read(name) for name in archive.namelist() if not name.endswith("/")}
        result["godot_cpp_tracked_files_scanned"]=len(sources)
        result["godot_cpp_managed_references"]=hits(sources)
    except (OSError,RuntimeError,subprocess.CalledProcessError) as ex:
        result["godot_cpp_scan"]="UNAVAILABLE:"+type(ex).__name__
    try:
        start=time.perf_counter()
        current=n.inventory(Path(FRAMEWORK))
        result["current_framework_inventory"]=current
        result["current_framework_digest"]=n.digest(current)
        result["current_framework_matches_build"]=result["current_framework_digest"]==efficiency["sole_key_delta"]["new"]
        result["current_inventory_seconds"]=round(time.perf_counter()-start,3)
    except (OSError,RuntimeError) as ex:
        result["current_inventory"]="UNAVAILABLE:"+type(ex).__name__
    result["finding"]="LIKELY_OVERBROAD_LIBPATH_INVALIDATOR_NOT_PROVEN_EFFECTIVE_DEPENDENCY; keep key unchanged pending actual access/command proof"
    target=Path(".tools/godot.exe")
    cached=slot/".tools/godot.exe"
    if not target.is_file() or n.sha(target)!=n.ENGINE:
        if cached.is_file() and n.sha(cached)==n.ENGINE:
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(cached,target)
    return result

def prepare(root):
    exact_checkout()
    n.require(os.environ.get("RUNNER_NAME")=="DESKTOP-SAFGO15","wrong Windows runner")
    root.mkdir(parents=True,exist_ok=True)
    prior=prior_jobs()
    zs={}
    for name,identity in ARCHIVES.items():
        z=e.archive(*identity)
        (root/name).write_bytes(z.fp.getvalue())
        zs[name]=z
    m,reuse,eff=validate_archives(zs,prior)
    old_sha=os.environ["GITHUB_SHA"]
    os.environ["GITHUB_SHA"]=RUNTIME
    try:
        e.candidate_from_archive(types.SimpleNamespace(artifact=str(BUILD[0]),run=str(BUILD[1]),
                                 publisher=RUNTIME,digest=BUILD[3]),zs["build-authenticated.zip"])
    finally:
        os.environ["GITHUB_SHA"]=old_sha
    n.require(read("ci-opt1-reuse.json")==reuse,"original parser/build receipt mismatch")
    shutil.copyfile("ci-opt1-reuse.json",root/"ci-opt1-reuse.json")
    n.write_json(root/"prior-validation.json",prior)
    n.write_json(root/"cache-efficiency.json",eff)
    audit=dependency_audit(m,eff,zs["build-authenticated.zip"])
    n.write_json(root/"dependency-audit.json",audit)
    print("G2E5_DEPENDENCY_AUDIT",json.dumps({k:v for k,v in audit.items() if k!="current_framework_inventory"}),flush=True)
    for name,source in (("original_checker.py",CHECKER),("original_harness.gd",HARNESS)):
        (root/name).write_bytes(n.git(Path.cwd(),"show",RUNTIME+":"+source))
    n.write_json(root/"g2e5-native-candidate.json",{"schema":"g2e5_native_unqualified_v1",
                 "source_sha":RUNTIME,"dll_sha256":m["dll_sha256"].upper(),
                 "godot_sha256":n.ENGINE.upper(),"core_only_prior_test":"PASS",
                 "native_gpu_performance":"NOT_TESTED","pin_promoted":False})
    print("G2E5_FOCAL_RECOVERY_PREPARED",json.dumps({"efficiency":eff,"parser":"PASS_REUSED","regressions":"PASS_REUSED"}),flush=True)

def seal(root):
    screen=read(root/"baseline_screen.json")
    n.require(screen["status"] in ("BASELINE_OPPORTUNITY_PASS","INSUFFICIENT_BASELINE_OPPORTUNITY"),"invalid baseline")
    files=BASE_FILES+(ON_FILES if screen["status"]=="BASELINE_OPPORTUNITY_PASS" else ())
    n.require(all((root/name).is_file() for name in files),"incomplete collection")
    n.require((root/"ON/metadata.json").exists()==(screen["status"]=="BASELINE_OPPORTUNITY_PASS"),"ON gate")
    n.write_json(root/"collection-receipt.json",{"schema":"g2e5-focal-recovery-v1","runtime_sha":RUNTIME,
                 "publisher_sha":os.environ["GITHUB_SHA"],"run_id":os.environ["GITHUB_RUN_ID"],
                 "baseline":screen["status"],"files":{name:n.sha(root/name) for name in files},
                 "cache_efficiency":"FAIL_PRESERVED","original_parser":"PASS_REUSED",
                 "qualification":"NOT_RUN"})
    print("G2E5_FOCAL_COLLECTION_SEALED",screen["status"],flush=True)

def evaluate(args):
    exact_checkout()
    z=e.archive(args.artifact,args.run,args.publisher,args.digest)
    rec=member(z,"collection-receipt.json")
    n.require(rec["schema"]=="g2e5-focal-recovery-v1" and rec["runtime_sha"]==RUNTIME
              and rec["publisher_sha"]==args.publisher and rec["run_id"]==str(args.run)
              and rec["cache_efficiency"]=="FAIL_PRESERVED" and rec["original_parser"]=="PASS_REUSED",
              "collection identity")
    jobs=json.loads(e.gh("/repos/"+os.environ["GITHUB_REPOSITORY"]+"/actions/runs/"+str(args.run)+"/jobs"))["jobs"]
    n.require(any(j["name"]=="collect" and j["conclusion"]=="success" for j in jobs),"collection job not successful")
    n.require(rec["baseline"] in ("BASELINE_OPPORTUNITY_PASS","INSUFFICIENT_BASELINE_OPPORTUNITY"),"baseline status")
    names=BASE_FILES+(ON_FILES if rec["baseline"]=="BASELINE_OPPORTUNITY_PASS" else ())
    n.require(set(rec["files"])==set(names),"collection manifest coverage")
    root=Path("reports/generated/g2e5-focal-evaluation")
    root.mkdir(parents=True,exist_ok=True)
    for name in names:
        data=e.read_one(z,name)
        n.require(hashlib.sha256(data).hexdigest()==rec["files"][name],"collection member mismatch")
        p=root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(data)
    n.require((root/"original_checker.py").read_bytes()==n.git(Path.cwd(),"show",RUNTIME+":"+CHECKER) and
              (root/"original_harness.gd").read_bytes()==n.git(Path.cwd(),"show",RUNTIME+":"+HARNESS),"checker/harness drift")
    prior=prior_jobs()
    n.require(prior==read(root/"prior-validation.json"),"prior jobs changed")
    zs={name:e.archive(*identity,authenticated_container_bytes=(root/name).read_bytes())
        for name,identity in ARCHIVES.items()}
    m,reuse,eff=validate_archives(zs,prior)
    n.require(reuse==read(root/"ci-opt1-reuse.json") and eff==read(root/"cache-efficiency.json"),"recovery receipt changed")
    original=read(root/"g2e5-native-candidate.json")
    n.require(original["source_sha"]==RUNTIME and original["dll_sha256"].lower()==m["dll_sha256"] and
              original["godot_sha256"].lower()==n.ENGINE,"physical manifest mismatch")
    baseline=read(root/"baseline_screen.json")
    command=[sys.executable,str(root/"original_checker.py"),str(root),str(root/"g2e5-native-candidate.json")]
    p=subprocess.run(command+["--screen"])
    n.require(p.returncode==(0 if rec["baseline"]=="BASELINE_OPPORTUNITY_PASS" else 2) and
              read(root/"baseline_screen.json")==baseline,"baseline replay of checker differs")
    p=subprocess.run(command)
    result=read(root/"gpu_summary.json")
    n.write_json(root/"evaluation-receipt.json",{"schema":"g2e5-focal-recovery-evaluation-v1",
                 "runtime_sha":RUNTIME,"collection_run":int(args.run),"collection_artifact":int(args.artifact),
                 "collection_digest":args.digest,"consumer_workflow_sha":os.environ["GITHUB_SHA"],
                 "build":BUILD,"parser":PARSER,"regressions":"PASS_REUSED","cache_efficiency":"FAIL_PRESERVED",
                 "build_repeated":False,"parser_repeated":False,"simulation_repeated":False,
                 "physical_result":result["status"],"checker_exit":p.returncode})
    print("G2E5_FOCAL_RECOVERY_RESULT",json.dumps({"status":result["status"],"checker_exit":p.returncode,
                 "cache_efficiency":"FAIL_PRESERVED","runtime":RUNTIME}),flush=True)
    return p.returncode

if __name__=="__main__":
    p=argparse.ArgumentParser();sub=p.add_subparsers(dest="mode",required=True)
    for mode in ("prepare","seal"):
        sub.add_parser(mode).add_argument("root",type=Path)
    ev=sub.add_parser("evaluate")
    for field in ("artifact","run","publisher","digest"):
        ev.add_argument("--"+field,required=True)
    a=p.parse_args()
    if a.mode=="prepare": prepare(a.root)
    elif a.mode=="seal": seal(a.root)
    else: sys.exit(evaluate(a))
