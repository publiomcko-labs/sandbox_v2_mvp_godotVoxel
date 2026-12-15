"""Same authenticated R1 DLL, public-API supporting real-lattice diagnostic only."""
import json,os,subprocess,sys,types,hashlib
from pathlib import Path
import native as n
import evidence as e
import native_r1 as r
import r1_release as release
ROOT=Path.cwd()
OUT=ROOT/"rf22a-native-geometry-evidence"/(os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
REQUEST=ROOT/"docs/diagnostics/evidence/RF22A_NATIVE_RECOVERY_REQUEST.json"
BUILD_RUN=49584005067
BUILD_HEAD="78d3e9372cd364ea33a599c19a96bf0d332c20b6"
PREFLIGHT=(16901318022,"2c82efe92d4cd551bfe9309678a906a4755ad615d7ab3ba88b7a0612edbe0c85")
def main():
    OUT.mkdir(parents=True,exist_ok=False)
    result={"status":"FAIL","head":os.environ["GITHUB_SHA"],"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"build_run":BUILD_RUN,"producer_focal":"NOT_PROVEN","native_builds":0,"regressions":0,"benchmarks":0}
    try:
        root,head=release.checkout()
        q=json.loads(REQUEST.read_bytes())
        n.require(q["build_run"]==BUILD_RUN and q["build_head"]==BUILD_HEAD and q["scope"]=="native_support_recovery_only","request identity")
        n.require(n.file_map(n.source_files(root,head))==n.file_map(n.source_files(root,BUILD_HEAD)),"Native source changed")
        # The shared GPU concurrency group prevents overlap with R1.
        # Allow only brief API settlement after the prior job releases it.
        import time
        for attempt in range(12):
            run=json.loads(e.gh("/repos/"+os.environ["GITHUB_REPOSITORY"]+"/actions/runs/"+str(BUILD_RUN)))
            if run["status"]=="completed":break
            time.sleep(5)
        jobs=json.loads(e.gh("/repos/"+os.environ["GITHUB_REPOSITORY"]+"/actions/runs/"+str(BUILD_RUN)+"/attempts/1/jobs?per_page=100"))["jobs"]
        n.require(run["head_sha"]==BUILD_HEAD and run["conclusion"]=="success" and run["status"]=="completed" and run["run_attempt"]==1 and run["path"]==".github/workflows/g21-rf22a-native.yml","R1 producer run")
        jj=[j for j in jobs if j["id"]==152685182842 and j["name"]=="rf22a-native / windows" and j["conclusion"]=="success" and j["runner_name"]=="DESKTOP-SAFGO15"]
        n.require(len(jj)==1 and all(any(s["name"]==name and s["conclusion"]=="success" for s in jj[0]["steps"]) for name in ("Incremental production only","Publish authenticated R1 build","Authenticate local grouped build or prior build artifact","Isolated parser only")),"R1 build/parser job")
        p=e.archive(PREFLIGHT[0],BUILD_RUN,BUILD_HEAD,PREFLIGHT[1],"success")
        v=json.loads(e.read_one(p,"receipt.json"))
        n.require(v["result"]=="RF22A_NATIVE_R1_AUTHORIZED" and v["head"]==BUILD_HEAD and v["covered_functional"]==59 and v["new_functional_executions"]==0,"functional preflight")
        # Resolve only the exact successful R1 run's unique published
        # artifacts; never guess IDs or permit an alternate producer.
        arts=json.loads(e.gh("/repos/"+os.environ["GITHUB_REPOSITORY"]+"/actions/runs/"+str(BUILD_RUN)+"/artifacts?per_page=100"))["artifacts"]
        for k in ("build","parser"):
            name=f"ci-opt1-r1-{k}-{BUILD_RUN}-1"
            matches=[x for x in arts if x["name"]==name and not x["expired"]]
            n.require(len(matches)==1 and matches[0]["workflow_run"]["id"]==BUILD_RUN,"missing/ambiguous R1 artifact "+name)
            actual={"artifact":matches[0]["id"],"digest":matches[0]["digest"].removeprefix("sha256:")}
            n.require(isinstance(actual["artifact"],int) and len(actual["digest"])==64,"artifact input")
            n.require(k not in q or q[k]==actual,"pinned artifact differs")
            q[k]=actual
        z=e.archive(q["build"]["artifact"],BUILD_RUN,BUILD_HEAD,q["build"]["digest"],"success")
        m=json.loads(e.read_one(z,"candidate.json"));metrics=json.loads(e.read_one(z,"metrics.json"))
        n.require(metrics["cache_hit"] is True and metrics["namespace"]=="production" and metrics["build"]["cpp_compiles"]==metrics["build"]["bindings_generations"]==0 and metrics["stable_key"]==v["proof"]["stable_key"] and metrics["proof_artifact"]==16677288102,"R1 incremental metrics")
        n.require(m["build_base"]["r1_policy"]["implementation_sha256"]==n.sha(Path(r.__file__)),"R1 policy")
        pz=e.archive(q["parser"]["artifact"],BUILD_RUN,BUILD_HEAD,q["parser"]["digest"],"success")
        parser=json.loads(e.read_one(pz,"ci-opt1-reuse.json"))
        n.require(parser["dll_sha256"]==m["dll_sha256"] and parser["fingerprint"]==m["fingerprint"] and parser["consumer_sha"]==BUILD_HEAD and parser["godot_sha256"]==n.ENGINE,"parser same DLL")
        import re
        err=e.read_one(pz,"ci-opt1-parse-err.txt").decode("utf-8",errors="replace")
        n.require(not re.search(r"SCRIPT ERROR:|Parser Error:|GDExtension.*(failed|error)|Failed loading resource",err,re.I),"parser errors")
        e.candidate_from_archive(types.SimpleNamespace(artifact=q["build"]["artifact"],run=BUILD_RUN,publisher=BUILD_HEAD,digest=q["build"]["digest"]),z)
        n.require(n.sha(ROOT/n.DLL)==m["dll_sha256"] and n.sha(ROOT/".tools/godot.exe")==n.ENGINE,"installed engine/DLL")
        result.update(dll_sha256=m["dll_sha256"],engine_sha256=n.ENGINE,build=q["build"],parser=q["parser"],fingerprint=m["fingerprint"],preflight=PREFLIGHT[0])
        # Setup is runtime-only, pinned engine must already exist; no download or build fallback.
        subprocess.run(["pwsh","-NoProfile","-File","scripts/bootstrap-windows.ps1","-RuntimeOnly","-SkipDownload"],check=True,timeout=120)
        n.require(n.sha(ROOT/n.DLL)==m["dll_sha256"] and n.sha(ROOT/".tools/godot.exe")==n.ENGINE,"runtime setup changed inputs")
        import shutil
        src=ROOT/"scripts/ci-opt2/rf22a_native_geometry.gd";dst=ROOT/"godot/tests/rf22a_native_geometry.gd"
        shutil.copyfile(src,dst)
        n.require(n.sha(src)==n.sha(dst),"script copy")
        cache=ROOT/"godot/.godot";cache.mkdir(exist_ok=True);(cache/"extension_list.cfg").write_text("res://sandbox_native.gdextension\n",encoding="utf-8")
        isolated=OUT/"fixture";isolated.mkdir()
        worlds=isolated/"worlds";worlds.mkdir();mods=isolated/"mods";mods.mkdir()
        env=dict(os.environ)
        n.require(not any(env.get(k) for k in ("RF_C123_TRACE_PATH","RPL3_STRESS_SCALE","R9G_G2A_FAST_SWEEP","R9G_G2D_CORRIDOR_CACHE")),"unexpected inherited runtime flags")
        env.update(V3_MOD_ROOT=str(mods.resolve()),V3_WORLD_ROOT=str(worlds.resolve()),V3_WORLD_ID="rf22a_native_dry_lattice",V3_WORLD_SEED="20261119",V3_GEOLOGY_PROFILE="earth:temperate",V3_CAVE_PROFILE="karst:natural",V3_CAVE_SPAWN="96,23,24",RF22A_NATIVE_FOCAL_JSON=str((OUT/"geometry.json").resolve()))
        result["script_sha256"]=n.sha(src)
        result["prior_failed_artifact"]=16900974417
        result["prior_prefix"]="PRESERVED; initial geometry re-established as fixture setup"
        with (OUT/"stdout.txt").open("wb") as stdout,(OUT/"stderr.txt").open("wb") as stderr:
            p=subprocess.Popen([str((ROOT/".tools/godot.exe").resolve()),"--path",str((ROOT/"godot").resolve()),"--rendering-method","gl_compatibility","--script","res://tests/rf22a_native_geometry.gd"],env=env,stdout=stdout,stderr=stderr)
            try:result["exit_code"]=p.wait(timeout=240)
            except subprocess.TimeoutExpired:p.kill();p.wait(timeout=30);raise RuntimeError("bounded focal timed out")
        n.require(n.sha(ROOT/n.DLL)==m["dll_sha256"],"DLL mutated")
        f=json.loads((OUT/"geometry.json").read_bytes());result["geometry"]=f
        n.require(result["exit_code"]==0 and f["status"]=="SUPPORTING_GEOMETRY_PASS_PRODUCER_PENDING" and f["reason"]=="SUPPORTING_REAL_LATTICE_ONLY" and f["final"]["ledger_exact"] and f["producer_direct_verdict"]=="NOT_EXPOSED","supporting focal not complete")
        result["status"]="RF22A_REAL_LATTICE_SUPPORT_PASS_PRODUCER_NOT_PROVEN"
    finally:
        n.write_json(OUT/"receipt.json",result)
        files=[p for p in sorted(OUT.iterdir()) if p.is_file() and p.name!="SHA256SUMS"]
        (OUT/"SHA256SUMS").write_text("".join(n.sha(p)+"  "+p.name+"\n" for p in files),encoding="utf-8")
        print(result["status"],flush=True)
if __name__=="__main__":main()
