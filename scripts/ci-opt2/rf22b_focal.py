"""One new RF22B diagnostic focal, no production change or prior test repeat."""
import os,shutil,json
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
ROOT=base.ROOT
OUT=ROOT/"rf22b-evidence"/(os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
ANCHOR="8f531cb96786e1feb78b25c86ad8d5eba9838e27"
def main():
    OUT.mkdir(parents=True,exist_ok=False)
    result={"status":"FAIL","anchor":ANCHOR,"head":base.git("rev-parse","HEAD"),"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"scope":"RF22B diagnostic-only analytic path witnesses and unchanged retention/capacity helpers","regressions":0,"native":0,"benchmarks":0}
    exe=OUT/"rf22b-focal.exe"
    try:
        q=json.loads((ROOT/"docs/diagnostics/evidence/RF22B_DIAGNOSTIC_REQUEST.json").read_bytes())
        base.req(q["anchor"]==ANCHOR and q["mode"]=="causal-diagnostic-only","authorization")
        base.req(base.git("merge-base","--is-ancestor",ANCHOR,"HEAD")=="","ancestry")
        base.req(base.git("diff","--name-only",ANCHOR,"HEAD","--","native","tests","godot","third_party.lock")=="","production or accepted fixtures changed")
        base.req(not os.environ.get("RF_C123_TRACE_PATH"),"unexpected trace")
        monitor=mon.Monitor(OUT,base.process_snapshot)
        env,flags=base.toolchain(OUT,"diagnostic")
        runner=base.Executor(OUT,env,monitor)
        src=ROOT/"scripts/ci-opt2/rf22b_focal.cpp"
        shutil.copyfile(src,OUT/"focal.cpp")
        result["source_sha256"]=base.sha(src)
        gcc_receipt=json.loads((OUT/"toolchain"/"receipt.json").read_text(encoding="utf-8"))["files"]["g++"]
        gcc=Path(gcc_receipt["path"])
        base.req(gcc.is_absolute() and gcc.is_file() and base.sha(gcc)==gcc_receipt["sha256"],"admitted GCC")
        runner.run("compile",[gcc,*flags,"-I","native/src",src,"-o",exe],"monitor-probe",1800)
        result["exe_sha256"]=base.sha(exe)
        log=runner.run("focal",[exe],"monitor-probe",120)
        base.req(log.splitlines()[-1]=="RF22B_CAUSAL_FOCALS_PASS","completion marker")
        print(log,flush=True)
        result["status"]="RF22B_CAUSAL_FOCALS_PASS"
    finally:
        if exe.exists():exe.unlink()
        base.write(OUT/"result.json",result)
        base.seal(OUT)
        print("RF22B_MANIFEST_SHA256",base.sha(OUT/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
