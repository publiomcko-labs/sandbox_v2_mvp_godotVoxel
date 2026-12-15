"""RF22B closure gate: only new integration/budget focals, no regression until PASS."""
import json,os,sys,shutil,tempfile,zipfile
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
from rf22a_closure_focal import msvc_identity
ROOT=base.ROOT
AUTH="6e3663090e254c15c2d0ee49b0f835b3b748a8e2"
CANDIDATE="0052631a5733fff591c834237df249f750acc4e9"
FIXTURE="scripts/ci-opt2/rf22b_budget_recovery_focal.cpp"
REQUEST="docs/diagnostics/evidence/RF22B_BUDGET_RECOVERY_REQUEST.json"
def main():
    compiler=sys.argv[1]
    out=ROOT/"rf22b-budget-recovery-evidence"/(compiler+"-"+os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
    out.mkdir(parents=True,exist_ok=False)
    result={"status":"FAIL","head":base.git("rev-parse","HEAD"),"authorization":AUTH,"compiler":compiler,"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"native":0,"benchmarks":0,"regressions":0}
    try:
        base.req(compiler in ("gcc","msvc","plan"),"compiler")
        base.req(result["head"]==os.environ["GITHUB_SHA"] and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","identity")
        base.req(json.loads((ROOT/REQUEST).read_bytes())=={"authorization":AUTH,"candidate":CANDIDATE,"mode":"local-budget-recovery-focals-and-plan"},"request")
        base.req(base.git("merge-base","--is-ancestor",AUTH,CANDIDATE)=="" and base.git("diff","--name-only",CANDIDATE,"HEAD","--","native","tests","godot","third_party.lock")=="" and set(base.git("diff","--name-only",AUTH,CANDIDATE,"--","native","tests","godot","third_party.lock").splitlines())=={"native/src/fluids/rpl1_motion.hpp","native/src/fluids/rpl2_basins.hpp"},"runtime drift")
        if compiler=="plan":
            from rf22b_budget_recovery_plan import run
            run(out,result["head"],result);return
        monitor=mon.Monitor(out,base.process_snapshot)
        if compiler=="gcc":
            env,flags=base.toolchain(out,"diagnostic")
            rec=json.loads((out/"toolchain/receipt.json").read_text(encoding="utf-8"))["files"]["g++"]
            tool=Path(rec["path"]);base.req(base.sha(tool)==rec["sha256"],"GCC identity")
        else:
            env=dict(os.environ);flags=["/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX"]
            rec=msvc_identity();base.write(out/"msvc-toolchain.json",rec);tool=Path(rec["files"]["cl.exe"]["path"])
        src=ROOT/FIXTURE;shutil.copyfile(src,out/"focal.cpp")
        result["fixture_sha256"]=base.sha(src);result["flags"]=flags
        executor=base.Executor(out,env,monitor)
        with tempfile.TemporaryDirectory(prefix="rf22b-recovery-") as d:
            work=Path(d);historical=work/"historical";historical.mkdir()
            archive=work/"baseline.zip";base.git("archive","--format=zip","--output="+str(archive),AUTH,"native/src")
            with zipfile.ZipFile(archive) as z:
                base.req(all(n.startswith("native/src/") or n in ("native/","native/src/") for n in z.namelist()),"archive scope")
                z.extractall(historical)
            result["baseline_archive_sha256"]=base.sha(archive)
            for label,inc in [("baseline",historical/"native/src"),("candidate",ROOT/"native/src")]:
                exe=work/(label+".exe")
                macro=[] if label=="baseline" else (["-DRF22B_RECOVERY"] if compiler=="gcc" else ["/DRF22B_RECOVERY"])
                cmd=[tool,*flags,*macro,"-I",inc,src,"-o",exe] if compiler=="gcc" else [tool,*flags,*macro,"/I",inc,src,"/Fe:"+str(exe),"/Fo:"+str(work/(label+".obj"))]
                executor.run(label+"-compile",cmd,"monitor-probe",1800)
                result[label+"_exe_sha256"]=base.sha(exe)
                log=executor.run(label+"-run",[exe],"monitor-probe",900)
                expected="RF22B_RECOVERY_BASELINE_STARVATION_CONFIRMED" if label=="baseline" else "RF22B_RECOVERY_PASS"
                base.req(log.splitlines()[-1]==expected,"completion marker "+label)
            result["status"]="RF22B_RECOVERY_FOCALS_PASS"
    except BaseException as e:
        result["error"]=str(e);raise
    finally:
        for label in ("baseline-run","candidate-run"):
            log=out/(label+".log")
            if log.exists():print(log.read_text(encoding="utf-8",errors="replace"),flush=True)
        base.write(out/"result.json",result);base.seal(out)
        print("RF22B_RECOVERY_MANIFEST",base.sha(out/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
