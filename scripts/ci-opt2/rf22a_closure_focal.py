"""Only new GCC controls and MSVC legacy+new controls; monitor functional jobs."""
import json,os,shutil,sys
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
ROOT=base.ROOT
ANCHOR="5dd4ee193ca9d97161dcc12245daaecfe5ae91c6"
OUT=ROOT/"rf22a-closure-focal"
def msvc_identity():
    files={}
    for name in ("cl.exe","link.exe","c1xx.dll","c2.dll"):
        p=Path(shutil.which(name) or "")
        if not p.is_file():
            p=Path(shutil.which("cl.exe") or "").parent/name
        base.req(p.is_file(),"missing MSVC tool "+name)
        files[name]={"path":str(p.resolve()),"sha256":base.sha(p)}
    env={k:os.environ.get(k,"") for k in ("VCToolsVersion","WindowsSDKVersion","VCToolsInstallDir","WindowsSdkDir","INCLUDE","LIB","LIBPATH")}
    base.req(env["VCToolsVersion"] and env["WindowsSDKVersion"] and env["INCLUDE"] and env["LIB"],"MSVC SDK environment")
    return {"files":files,"environment":env}
def main():
    compiler=sys.argv[1]
    OUT.mkdir(exist_ok=False)
    result={"status":"FAIL","anchor":ANCHOR,"head":base.git("rev-parse","HEAD"),"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"compiler":compiler,"completed":[]}
    work=ROOT/"rf22a-closure-work"
    try:
        base.req(compiler in ("gcc","msvc"),"compiler")
        base.req(base.git("merge-base","--is-ancestor",ANCHOR,"HEAD")=="" and base.git("diff","--name-only",ANCHOR,"HEAD","--","native","tests","godot","third_party.lock","scripts/ci-opt2/rf22a_focal.cpp")=="","runtime or accepted fixture drift")
        base.req(not os.environ.get("RF_C123_TRACE_PATH"),"unexpected historical tracing")
        monitor=mon.Monitor(OUT,base.process_snapshot)
        if compiler=="gcc":
            env,flags=base.toolchain(OUT,"diagnostic")
            receipt=json.loads((OUT/"toolchain/receipt.json").read_text(encoding="utf-8"))["files"]["g++"]
            tool=Path(receipt["path"]);base.req(tool.is_absolute() and base.sha(tool)==receipt["sha256"],"GCC identity")
        else:
            env=dict(os.environ);flags=["/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX"]
            identity=msvc_identity();base.write(OUT/"msvc-toolchain.json",identity);tool=Path(identity["files"]["cl.exe"]["path"])
        runner=base.Executor(OUT,env,monitor)
        work.mkdir(exist_ok=False)
        request=json.loads((ROOT/"docs/diagnostics/evidence/RF22A_CLOSURE_FOCAL_REQUEST.json").read_text(encoding="utf-8"))
        remaining=request.get("remaining",False)
        result["remaining"]=remaining
        sources=[("controls","rf22a_closure_focal.cpp","RF22A_FUNCTIONAL_CONTROLS_PASS")]
        if compiler=="msvc" and not remaining:sources.insert(0,("legacy","rf22a_focal.cpp","RF22A_FOCAL_PASS"))
        for label,name,marker in sources:
            src=ROOT/"scripts/ci-opt2"/name
            shutil.copyfile(src,OUT/name)
            exe=work/(label+".exe")
            cmd=[tool,*flags,"-DRF22A_CANDIDATE","-I","native/src",src,"-o",exe] if compiler=="gcc" else [tool,*flags,"/DRF22A_CANDIDATE","/I","native/src",src,"/Fe:"+str(exe),"/Fo:"+str(work/(label+".obj"))]
            runner.run(label+"-compile",cmd,"monitor-probe",1800)
            log=runner.run(label+"-run",[exe]+(["remaining"] if remaining and label=="controls" else []),"monitor-probe",120)
            base.req(log.splitlines()[-1]==marker and log.splitlines().count(marker)==1,"focal completion marker")
            print(log,flush=True)
            result["completed"].append({"label":label,"source_sha256":base.sha(src),"exe_sha256":base.sha(exe),"marker":marker})
        result["status"]="RF22A_FUNCTIONAL_FOCALS_PASS"
    finally:
        if work.is_dir():shutil.rmtree(work)
        base.write(OUT/"result.json",result);base.seal(OUT)
        print("RF22A_CLOSURE_MANIFEST",base.sha(OUT/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
