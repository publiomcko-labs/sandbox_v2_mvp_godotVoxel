"""RF22B closure gate: only new integration/budget focals, no regression until PASS."""
import json,os,sys,shutil,tempfile
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
from rf22a_closure_focal import msvc_identity
ROOT=base.ROOT
AUTH="8f83faebf480afdd96a240cb32dfb9bccefadf2b"
FIXTURE="scripts/ci-opt2/rf22b_functional_focal.cpp"
REQUEST="docs/diagnostics/evidence/RF22B_FUNCTIONAL_REQUEST.json"
def main():
    compiler=sys.argv[1]
    out=ROOT/"rf22b-functional-evidence"/(compiler+"-"+os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
    out.mkdir(parents=True,exist_ok=False)
    result={"status":"FAIL","head":base.git("rev-parse","HEAD"),"authorization":AUTH,"compiler":compiler,"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"native":0,"benchmarks":0,"regressions":0}
    try:
        base.req(compiler in ("gcc","msvc"),"compiler")
        base.req(result["head"]==os.environ["GITHUB_SHA"] and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","identity")
        base.req(json.loads((ROOT/REQUEST).read_bytes())=={"authorization":AUTH,"mode":"integration-budget-gate-only"},"request")
        base.req(base.git("merge-base","--is-ancestor",AUTH,"HEAD")=="" and base.git("diff","--name-only",AUTH,"HEAD","--","native","tests","godot","third_party.lock")=="","runtime drift")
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
        with tempfile.TemporaryDirectory(prefix="rf22b-functional-") as d:
            work=Path(d);exe=work/"focal.exe"
            cmd=[tool,*flags,"-I","native/src",src,"-o",exe] if compiler=="gcc" else [tool,*flags,"/I","native/src",src,"/Fe:"+str(exe),"/Fo:"+str(work/"focal.obj")]
            executor.run("compile",cmd,"monitor-probe",1800)
            result["exe_sha256"]=base.sha(exe)
            log=executor.run("focal",[exe],"monitor-probe",600)
            base.req(log.splitlines()[-1]=="RF22B_INTEGRATED_FOCALS_PASS","completion marker")
            result["status"]="RF22B_INTEGRATED_FOCALS_PASS"
    except BaseException as e:
        result["error"]=str(e);raise
    finally:
        log=out/"focal.log"
        if log.exists():print(log.read_text(encoding="utf-8",errors="replace"),flush=True)
        base.write(out/"result.json",result);base.seal(out)
        print("RF22B_FUNCTIONAL_MANIFEST",base.sha(out/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
