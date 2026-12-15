"""RF2.2 causal components only; no benchmark or regression."""
import os,shutil,json
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
ROOT=base.ROOT
OUT=ROOT/"rf22-evidence"
ANCHOR="0786f400b2c132770cedd3262ad635d32650e4c6"
def main():
    OUT.mkdir(exist_ok=False)
    result={"status":"FAIL","anchor":ANCHOR,"head":base.git("rev-parse","HEAD"),"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"scope":"causal components; no timing qualification"}
    exe=ROOT/"rf22-focal.exe"
    try:
        base.req(base.git("merge-base","--is-ancestor",ANCHOR,"HEAD")=="","ancestry")
        base.req(base.git("diff","--name-only",ANCHOR,"HEAD","--","native","tests","godot","third_party.lock")=="","production or accepted fixture drift")
        base.req(not os.environ.get("RF_C123_TRACE_PATH"),"unexpected historical tracing")
        monitor=mon.Monitor(OUT,base.process_snapshot)
        env,flags=base.toolchain(OUT,"diagnostic")
        runner=base.Executor(OUT,env,monitor)
        src=ROOT/"scripts/ci-opt2/rf22_focal.cpp"
        shutil.copyfile(src,OUT/"focal.cpp")
        result["source_sha256"]=base.sha(src)
        gcc_receipt=json.loads((OUT/"toolchain"/"receipt.json").read_text(encoding="utf-8"))["files"]["g++"]
        gcc=Path(gcc_receipt["path"])
        base.req(gcc.is_absolute() and gcc.is_file() and base.sha(gcc)==gcc_receipt["sha256"],"admitted GCC identity")
        runner.run("compile",[gcc,*flags,"-I","native/src",src,"-o",exe],"monitor-probe",1800)
        result["exe_sha256"]=base.sha(exe)
        log=runner.run("focal",[exe],"monitor-probe",120)
        base.req(log.splitlines()[-1]=="RF22_CAUSAL_COMPONENTS_PASS","missing completion")
        print(log,flush=True)
        result["status"]="CAUSAL_COMPONENTS_PASS"
    finally:
        if exe.exists():exe.unlink()
        base.write(OUT/"result.json",result)
        base.seal(OUT)
        print("RF22_MANIFEST_SHA256",base.sha(OUT/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
