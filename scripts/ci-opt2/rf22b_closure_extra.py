"""Four explicitly authorized functional focals on both compilers."""
import os,sys,json,shutil,tempfile,zipfile
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
from rf22a_closure_focal import msvc_identity
from rf22b_closure_core import source,EXTRA_PATHS,CANDIDATE
ROOT=base.ROOT
A_BASE="c273ae83ea79c7099a393ac357cd28a9b6aae1c4"
MARKERS=["RF2_FOCAL_PASS","G21_R7_SYNTHETIC_DISCRIMINANT_PASS","RF22A_FOCAL_PASS","RF22A_FUNCTIONAL_CONTROLS_PASS"]
def main():
    compiler=sys.argv[1];out=ROOT/"rf22b-extra";out.mkdir(exist_ok=False)
    result={"status":"FAIL","head":base.git("rev-parse","HEAD"),"runtime":CANDIDATE,"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"compiler":compiler,"cases":[]}
    try:
        base.req(compiler in ("gcc","msvc"),"compiler");source(result["head"])
        monitor=mon.Monitor(out,base.process_snapshot)
        if compiler=="gcc":
            env,flags=base.toolchain(out,"diagnostic")
            rec=json.loads((out/"toolchain/receipt.json").read_text(encoding="utf-8"))["files"]["g++"]
            tool=Path(rec["path"]);base.req(base.sha(tool)==rec["sha256"],"GCC identity")
        else:
            env=dict(os.environ);flags=["/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX"]
            rec=msvc_identity();base.write(out/"msvc-toolchain.json",rec);tool=Path(rec["files"]["cl.exe"]["path"])
        result["flags"]=flags;runner=base.Executor(out,env,monitor)
        with tempfile.TemporaryDirectory(prefix="rf22b-extra-") as d:
            work=Path(d);hist=work/"historical";hist.mkdir();archive=work/"baseline.zip"
            base.git("archive","--format=zip","--output="+str(archive),A_BASE,"native/src")
            with zipfile.ZipFile(archive) as z:
                base.req(all(n.startswith("native/src/") or n in ("native/","native/src/") for n in z.namelist()),"historical scope");z.extractall(hist)
            result["baseline_archive_sha256"]=base.sha(archive)
            for i,(path,marker) in enumerate(zip(EXTRA_PATHS,MARKERS)):
                src=ROOT/path;dest=out/"sources"/path;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(src,dest)
                row={"path":path,"status":"FAIL","source_sha256":base.sha(src),"logs":{},"arms":[]};result["cases"].append(row)
                arms=[("baseline",hist/"native/src",False),("candidate",ROOT/"native/src",True)] if i==2 else [("candidate",ROOT/"native/src",i==3)]
                try:
                    for label,inc,macro in arms:
                        name=f"focal-{i}-{label}";exe=work/(name+".exe")
                        defs=(["-DRF22A_CANDIDATE"] if compiler=="gcc" else ["/DRF22A_CANDIDATE"]) if macro else []
                        cmd=[tool,*flags,*defs,"-I",inc,src,"-o",exe] if compiler=="gcc" else [tool,*flags,*defs,"/I",inc,src,"/Fe:"+str(exe),"/Fo:"+str(work/(name+".obj"))]
                        runner.run(name+"-compile",cmd,"monitor-probe",1800)
                        log=runner.run(name+"-run",[exe],"monitor-probe",600)
                        base.req(sum(l.startswith(marker) for l in log.splitlines())==1,"focal marker")
                        row["arms"].append({"label":label,"source":A_BASE if label=="baseline" else CANDIDATE,"exe_sha256":base.sha(exe),"marker":marker})
                    row["status"]="PASS"
                except Exception as e:row["error"]=str(e)
                finally:
                    for p in out.glob(f"focal-{i}-*.log"):row["logs"][p.stem]=base.sha(p)
            result["status"]="PASS" if all(c["status"]=="PASS" for c in result["cases"]) else "FAIL"
    finally:
        base.write(out/"result.json",result);base.seal(out);print("RF22B_EXTRA_MANIFEST",base.sha(out/"SHA256SUMS"),flush=True)
    base.req(result["status"]=="PASS","extra focal failure")
if __name__=="__main__":main()
