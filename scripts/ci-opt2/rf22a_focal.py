"""RF22A one new focal, baseline first; no regression/Native/benchmark."""
import os,shutil,json,sys
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
ROOT=base.ROOT
OUT=ROOT/"rf22a-evidence"
ANCHOR="c273ae83ea79c7099a393ac357cd28a9b6aae1c4"
def main():
    OUT.mkdir(exist_ok=False)
    request=json.loads((ROOT/"docs/diagnostics/evidence/RF22A_REQUEST.json").read_text(encoding="utf-8"))
    mode=request["mode"]
    result={"status":"FAIL","anchor":ANCHOR,"head":base.git("rev-parse","HEAD"),"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"mode":mode}
    exe=ROOT/"rf22a-focal.exe"
    try:
        base.req(mode in ("baseline","candidate") and request["anchor"]==ANCHOR,"request identity")
        base.req(base.git("merge-base","--is-ancestor",ANCHOR,"HEAD")=="","ancestry")
        changed=base.git("diff","--name-only",ANCHOR,"HEAD","--","native","tests","godot","third_party.lock").splitlines()
        allowed={"native/src/fluids/rpl1_motion.hpp","native/src/fluids/rpl2_basins.hpp","native/src/v3_world_session.cpp"}
        base.req(not changed if mode=="baseline" else set(changed)==allowed,"unexpected source delta")
        base.req(not os.environ.get("RF_C123_TRACE_PATH"),"unexpected trace")
        monitor=mon.Monitor(OUT,base.process_snapshot)
        env,flags=base.toolchain(OUT,"diagnostic")
        runner=base.Executor(OUT,env,monitor)
        src=ROOT/"scripts/ci-opt2/rf22a_focal.cpp";shutil.copyfile(src,OUT/"focal.cpp")
        result["source_sha256"]=base.sha(src)
        gcc_receipt=json.loads((OUT/"toolchain"/"receipt.json").read_text(encoding="utf-8"))["files"]["g++"]
        gcc=Path(gcc_receipt["path"])
        base.req(gcc.is_absolute() and gcc.is_file() and base.sha(gcc)==gcc_receipt["sha256"],"GCC identity")
        extra=["-DRF22A_CANDIDATE"] if mode=="candidate" else []
        runner.run("compile",[gcc,*flags,*extra,"-I","native/src",src,"-o",exe],"monitor-probe",1800)
        result["exe_sha256"]=base.sha(exe)
        remaining=request.get("remaining",False)
        result["remaining"]=remaining
        base.req(not remaining or mode=="candidate","remaining requires candidate")
        log=runner.run("focal",[exe]+(["remaining"] if remaining else []),"monitor-probe",120)
        base.req(log.splitlines()[-1]=="RF22A_FOCAL_PASS","completion")
        print(log,flush=True);result["status"]="RF22A_FOCAL_PASS"
        if mode=="candidate":
            import plan
            report=plan.make_plan(ANCHOR,result["head"])
            base.write(OUT/"regression-plan.json",report)
            print("RF22A_PLAN",len(report["cases"]),report["required"],report["qualification"],flush=True)
    finally:
        if exe.exists():exe.unlink()
        base.write(OUT/"result.json",result);base.seal(OUT)
        print("RF22A_MANIFEST_SHA256",base.sha(OUT/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
