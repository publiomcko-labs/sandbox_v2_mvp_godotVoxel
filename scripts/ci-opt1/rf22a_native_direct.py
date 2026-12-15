"""One diagnostic TU compile/link using exact approved R1 command graph.
Original cache is read-only; no SCons invocation, no production rebuild.
"""
import os,sys,json,hashlib,io,zipfile,re,subprocess,shutil,types
from pathlib import Path
from unittest.mock import patch
import native as n
import evidence as e
import native_r1 as r
import r1_release as release
ROOT=Path.cwd()
OUT=ROOT/"rf22a-native-direct-evidence"/(os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
BUILD_HEAD="78d3e9372cd364ea33a599c19a96bf0d332c20b6"
BUILD_RUN=49584005067
BUILD=(16901219122,"49af6b85b71ebab279b4642ed603ba0be99f5b7c0e81c53bfb8c7c5338626cea")
PARSER=(16902761680,"70a865bf9639ea834f91f4ade3168a6ee289854e514222e09806fe02d4719c23")
SUPPORT=(16906507849,49596574056,"1ba4ef085b4b41b00a1b6103cc480df352b65675","2bee5baa32a139a8cf442a022db680503ececef3dc37e218dca981306ed90121")
DLL_SHA="22e010b710c6f94454b593d4839afac31a86830abfd24e405a3500ba99c6d8f3"
FP="da5049db1979a61ed91b8973ff98ba3cc875ec0ccf19e8fd5c4d48d05c5bb3fd"
def sha(x):return hashlib.sha256(x).hexdigest()
def run(args,cwd,name,timeout):
    with (OUT/(name+".txt")).open("wb") as f:
        p=subprocess.run(args,cwd=cwd,stdout=f,stderr=subprocess.STDOUT,timeout=timeout)
    print("RF22A_DIAGNOSTIC_COMMAND",name,p.returncode,flush=True)
    n.require(p.returncode==0,name+" failed")
def main():
    OUT.mkdir(parents=True,exist_ok=False)
    result={"status":"FAIL","head":os.environ["GITHUB_SHA"],"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"production_builds":0,"production_parser_runs":0,"regressions":0,"benchmarks":0,"diagnostic_compiles":0,"diagnostic_links":0,"production_dll":DLL_SHA}
    try:
        root,head=release.checkout()
        source=n.file_map(n.source_files(root,head))
        n.require(source==n.file_map(n.source_files(root,BUILD_HEAD)),"Native source drift")
        z=e.archive(BUILD[0],BUILD_RUN,BUILD_HEAD,BUILD[1],"success")
        m=json.loads(e.read_one(z,"candidate.json"));metrics=json.loads(e.read_one(z,"metrics.json"))
        n.require(m["native_inputs"]==source and m["fingerprint"]==FP and m["dll_sha256"]==DLL_SHA and sha(e.read_one(z,n.DLL))==DLL_SHA and metrics["cache_hit"] and metrics["build"]["cpp_compiles"]==metrics["build"]["bindings_generations"]==0,"qualified build")
        p=e.archive(PARSER[0],BUILD_RUN,BUILD_HEAD,PARSER[1],"success")
        pm=json.loads(e.read_one(p,"ci-opt1-reuse.json"))
        n.require(pm["dll_sha256"]==DLL_SHA and pm["fingerprint"]==FP and not e.read_one(p,"ci-opt1-parse-err.txt").strip(),"qualified parser")
        s=e.archive(*SUPPORT,"success")
        sr=json.loads(e.read_one(s,"receipt.json"))
        n.require(sr["head"]==SUPPORT[2] and sr["run"]==str(SUPPORT[1]) and sr["status"]=="RF22A_REAL_LATTICE_SUPPORT_PASS_PRODUCER_NOT_PROVEN" and sr["dll_sha256"]==DLL_SHA and sr["geometry"]["final"]["ledger_exact"],"support recovery identity")
        result.update(build_artifact=BUILD[0],parser_artifact=PARSER[0],support_artifact=SUPPORT[0],fingerprint=FP)
        # Full stable toolchain identity rechecked using the approved policy.
        actual={};original=n.inventory
        def inv(path,*a,**kw):
            q=original(path,*a,**kw)
            if str(Path(path)).lower()==r.FRAMEWORK.lower():actual.update(q)
            return q
        with patch.object(n,"inventory",side_effect=inv):
            tc=n.toolchain()
        base={"toolchain":tc,"build_driver":n.sha(Path(n.__file__)),"build_scripts":{k:v for k,v in source.items() if not k.startswith("native/src/")}}
        stable=r.stable_base(base,actual)
        n.require(stable==m["build_base"] and n.digest(stable)==metrics["stable_key"],"R1 stable toolchain drift")
        result["stable_key"]=n.digest(stable)
        store=Path(os.environ["LOCALAPPDATA"])/"SandboxV3CI"/"native-v1"
        work=store/("production-"+r.ANCHOR_KEY[:24]);receipt=work.with_suffix(".json")
        # Use an independent directory; never rename or edit original slot.
        build=OUT/"diagnostic-build";build.mkdir()
        with r.locked(store):
            n.require(n.validate_cache(work,receipt,r.ANCHOR_KEY),"approved cache invalid; no fallback")
            before=n.sha(receipt);cache=json.loads(receipt.read_bytes())
            n.require(cache["source"]==source and cache["dll_sha256"]==DLL_SHA and n.sha(work/n.DLL)==DLL_SHA,"production cache identity")
            result["production_receipt_before"]=before
            try:
                tu="native/src/v3_world_session.cpp";original_tu=(work/tu).read_bytes()
                n.require(sha(original_tu)==source[tu],"TU bytes")
                seam=(ROOT/"scripts/ci-opt1/rf22a_direct_seam.inc").read_bytes()
                needle=b"WorldBootstrap *world,const PackedVector3Array &points) const {"
                n.require(original_tu.count(needle)==1 and b"RF22A_DIAGNOSTIC_SEAM_BEGIN" not in original_tu,"unique injection point")
                insertion=b"\n"+seam+b"\n"
                patched=original_tu.replace(needle,needle+insertion,1)
                n.require(patched.replace(needle+insertion,needle,1)==original_tu,"source roundtrip")
                diagnostic_src=build/"v3_world_session.cpp";diagnostic_src.write_bytes(patched)
                obj=build/"v3_world_session.obj";dll=build/"sandbox_native.windows.template_debug.x86_64.dll"
                # The original graph is authenticated by the approved metrics.
                graph=e.read_one(z,"production-dry-graph.txt")
                n.require(sha(graph)==metrics["production_dry_graph"]["graph_sha256"],"original command graph hash")
                lines=[x.strip() for x in graph.decode("utf-8",errors="strict").splitlines() if re.match(r"^\s*(?:cl|link)(?:\.exe)?\s",x,re.I)]
                n.require(len(lines)==2 and lines[0].startswith("cl ") and lines[1].startswith("link ") and not any('"' in l or " @" in l for l in lines),"exact unobscured original commands")
                cc,ld=[l.split() for l in lines]
                n.require(r.compile_sources(lines[0])==["src/v3_world_session.cpp"],"original TU")
                old_obj=r"src\v3_world_session.windows.template_debug.x86_64.obj"
                old_src=r"src\v3_world_session.cpp"
                n.require(cc.count("/Fo"+old_obj)==cc.count(old_src)==ld.count(old_obj)==1,"object/source redirection")
                # Preserve original flags, exact include paths, objects and lib.
                cc=[("/Fo"+str(obj)) if x=="/Fo"+old_obj else str(diagnostic_src) if x==old_src else x for x in cc]
                old_out="/out:"+str(work/n.DLL);old_lib="/implib:"+str((work/n.DLL).with_suffix(".lib"))
                n.require(ld.count(old_out)==ld.count(old_lib)==1,"link output redirection")
                ld=[("/out:"+str(dll)) if x==old_out else ("/implib:"+str(dll.with_suffix(".lib"))) if x==old_lib else str(obj) if x==old_obj else x for x in ld]
                n.require(not any(x.startswith("/out:") and x!=("/out:"+str(dll)) for x in ld),"link output not isolated")
                result.update(original_tu_sha256=sha(original_tu),diagnostic_tu_sha256=sha(patched),seam_sha256=sha(seam),roundtrip_byte_identical=True,graph_sha256=sha(graph),compile_command=cc,link_command=ld)
                n.write_json(OUT/"build-identity.json",result)
                run(cc,work/"native","diagnostic-compile",300);result["diagnostic_compiles"]=1
                n.require(obj.is_file(),"diagnostic object missing")
                run(ld,work/"native","diagnostic-link",180);result["diagnostic_links"]=1
                n.require(dll.is_file() and n.sha(dll)!=DLL_SHA,"diagnostic DLL missing or unchanged")
                result["diagnostic_dll_sha256"]=n.sha(dll);result["diagnostic_obj_sha256"]=n.sha(obj)
            finally:
                n.require(n.sha(receipt)==before and n.validate_cache(work,receipt,r.ANCHOR_KEY) and n.sha(work/n.DLL)==DLL_SHA,"PRODUCTION CACHE MUTATION")
                result["production_receipt_after"]=n.sha(receipt);result["production_cache_unchanged"]=True
        # Extract a clean project from Git, not the live production checkout.
        project=OUT/"project";project.mkdir()
        raw=n.git(root,"archive","--format=zip",head,"godot")
        with zipfile.ZipFile(io.BytesIO(raw)) as pz:pz.extractall(project)
        proj=project/"godot"
        dest=project/n.DLL;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dll,dest)
        n.require(n.sha(dest)==result["diagnostic_dll_sha256"],"diagnostic install")
        engine=ROOT/".tools/godot.exe";n.require(n.sha(engine)==n.ENGINE,"engine identity")
        # Approved production DLL in checkout remains untouched.
        n.require(n.sha(ROOT/n.DLL)==DLL_SHA,"production checkout DLL drift")
        script=ROOT/"scripts/ci-opt2/rf22a_native_direct.gd";target=proj/"tests/rf22a_native_direct.gd";shutil.copy2(script,target)
        cache_dir=proj/".godot";cache_dir.mkdir(exist_ok=True);(cache_dir/"extension_list.cfg").write_text("res://sandbox_native.gdextension\n",encoding="utf-8")
        result["script_sha256"]=n.sha(script);result["cases"]={}
        # Both independent edit mechanisms. Do not skip material on legacy failure.
        for mode in ("material","legacy"):
            folder=OUT/mode;folder.mkdir();worlds=folder/"worlds";worlds.mkdir();mods=folder/"mods";mods.mkdir()
            env=dict(os.environ)
            n.require(not any(env.get(k) for k in ("RF_C123_TRACE_PATH","RPL3_STRESS_SCALE","R9G_G2A_FAST_SWEEP","R9G_G2D_CORRIDOR_CACHE")),"inherited flags")
            env.update(RF22A_DIAGNOSTIC_ONLY="1",RF22A_DIRECT_MODE=mode,RF22A_DIRECT_JSON=str((OUT/(mode+".json")).resolve()),V3_MOD_ROOT=str(mods.resolve()),V3_WORLD_ROOT=str(worlds.resolve()),V3_WORLD_ID="rf22a_direct_"+mode,V3_WORLD_SEED="20261119",V3_GEOLOGY_PROFILE="earth:temperate",V3_CAVE_PROFILE="karst:natural",V3_CAVE_SPAWN="96,23,24")
            with (OUT/(mode+"-stdout.txt")).open("wb") as stdout,(OUT/(mode+"-stderr.txt")).open("wb") as stderr:
                proc=subprocess.Popen([str(engine),"--path",str(proj),"--rendering-method","gl_compatibility","--script","res://tests/rf22a_native_direct.gd"],env=env,stdout=stdout,stderr=stderr)
                try:code=proc.wait(timeout=200)
                except subprocess.TimeoutExpired:proc.kill();proc.wait();code=-1
            report=OUT/(mode+".json")
            result["cases"][mode]={"exit":code,"report":json.loads(report.read_bytes()) if report.exists() else None}
        n.require(n.sha(ROOT/n.DLL)==DLL_SHA and n.sha(dest)==result["diagnostic_dll_sha256"],"production or diagnostic DLL changed")
        result["production_checkout_dll_unchanged"]=True
        n.require(all(v["exit"]==0 and v["report"] and v["report"]["status"]=="PASS" for v in result["cases"].values()),"direct focal controls incomplete")
        result["status"]="RF22A_DIAGNOSTIC_DIRECT_PASS_AWAITING_LIFETIME_EVALUATION"
    finally:
        n.write_json(OUT/"receipt.json",result)
        paths=[p for p in sorted(OUT.iterdir()) if p.is_file() and p.name!="SHA256SUMS"]
        (OUT/"SHA256SUMS").write_text("".join(n.sha(p)+"  "+p.name+"\n" for p in paths),encoding="utf-8")
        print(result["status"],flush=True)
if __name__=="__main__":main()
