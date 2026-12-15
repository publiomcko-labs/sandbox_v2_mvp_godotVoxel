"""RF22B: exact new differential focals only, on monitored CPU runners."""
import json,os,shutil,sys,tempfile,zipfile
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
from rf22a_closure_focal import msvc_identity
ROOT=base.ROOT
ANCHOR="ed0021f880406dc5dfb0bdb35f8089de0cc69c1c"
CANDIDATE="aca937b6a621e8a095f7c8a5bb53471c2d40375d"
CONTRACT="27353b624e4ad1ec087281166cf1f40b8f2eddb7"
FIXTURE="scripts/ci-opt2/rf22b_implementation_focal.cpp"
REQUEST="docs/diagnostics/evidence/RF22B_IMPLEMENTATION_REQUEST.json"
SOURCE={"native/src/fluids/rpl3_temporal_retention.hpp","native/src/fluids/rpl1_motion.hpp","native/src/fluids/rpl2_basins.hpp","native/src/v3_world_session.cpp"}
HARNESS={FIXTURE,"scripts/ci-opt2/rf22b_implementation.py","scripts/ci-opt2/rf22b_implementation_plan.py",".github/workflows/g21-rf22b-implementation.yml"}
def identity():
    head=base.git("rev-parse","HEAD")
    q=json.loads((ROOT/REQUEST).read_bytes())
    base.req(q=={"anchor":ANCHOR,"contract":CONTRACT,"candidate":CANDIDATE,"mode":"local-floor-differentials-and-plan-only"},"request identity")
    base.req(head==os.environ["GITHUB_SHA"] and os.environ["GITHUB_REPOSITORY"]=="publiomcko-labs/sandbox_v2_mvp_godotVoxel" and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","remote identity")
    base.req(base.git("merge-base","--is-ancestor",ANCHOR,CONTRACT)=="" and base.git("merge-base","--is-ancestor",CONTRACT,CANDIDATE)=="" and base.git("merge-base","--is-ancestor",CANDIDATE,head)=="","ancestry")
    base.req(base.git("diff","--name-only",CANDIDATE,head,"--","native","tests","godot","third_party.lock",FIXTURE)=="","candidate drift")
    delta=set(base.git("diff","--name-only",ANCHOR,head).splitlines())
    base.req({p for p in delta if not p.startswith("docs/")}==SOURCE|HARNESS,"scope drift")
    base.req(not os.environ.get("RF_C123_TRACE_PATH"),"unexpected trace")
    return head
def focal(out,result,compiler):
    monitor=mon.Monitor(out,base.process_snapshot)
    if compiler=="gcc":
        env,flags=base.toolchain(out,"diagnostic")
        rec=json.loads((out/"toolchain/receipt.json").read_text(encoding="utf-8"))["files"]["g++"]
        tool=Path(rec["path"])
        base.req(tool.is_absolute() and tool.is_file() and base.sha(tool)==rec["sha256"],"GCC identity")
    else:
        env=dict(os.environ);flags=["/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX"]
        rec=msvc_identity();base.write(out/"msvc-toolchain.json",rec);tool=Path(rec["files"]["cl.exe"]["path"])
    src=ROOT/FIXTURE
    shutil.copyfile(src,out/"focal.cpp")
    result["source_sha256"]=base.sha(src);result["flags"]=flags
    executor=base.Executor(out,env,monitor)
    with tempfile.TemporaryDirectory(prefix="rf22b-") as work:
        work=Path(work);historical=work/"historical";historical.mkdir()
        archive=work/"baseline.zip"
        base.git("archive","--format=zip","--output="+str(archive),ANCHOR,"native/src")
        with zipfile.ZipFile(archive) as z:
            base.req(all(n.startswith("native/src/") or n in ("native/","native/src/") for n in z.namelist()),"archive scope")
            z.extractall(historical)
        result["baseline_archive_sha256"]=base.sha(archive)
        outputs={}
        for label,root in [("baseline",historical),("candidate",ROOT)]:
            exe=work/(label+".exe")
            macro=[] if label=="baseline" else (["-DRF22B_CANDIDATE"] if compiler=="gcc" else ["/DRF22B_CANDIDATE"])
            inc=root/"native/src"
            cmd=[tool,*flags,*macro,"-I",inc,src,"-o",exe] if compiler=="gcc" else [tool,*flags,*macro,"/I",inc,src,"/Fe:"+str(exe),"/Fo:"+str(work/(label+".obj"))]
            executor.run(label+"-compile",cmd,"monitor-probe",1800)
            log=executor.run(label+"-run",[exe],"monitor-probe",120)
            lines=log.splitlines()
            base.req(lines and lines[-1]=="RF22B_DIFFERENTIAL_COMPLETE" and lines.count("RF22B_DIFFERENTIAL_COMPLETE")==1,"focal completion")
            first="FIRST -1" if label=="baseline" else "FIRST 40"
            base.req(lines.count(first)==1,"differential candidate clock")
            outputs[label]=[l for l in lines if l.startswith(("KIN ","FALL ","TRANSACTION "))]
            base.req(len(outputs[label])==47,"physical comparison rows")
            result.setdefault("completed",[]).append({"label":label,"source":ANCHOR if label=="baseline" else CANDIDATE,"exe_sha256":base.sha(exe),"log_sha256":base.sha(out/(label+"-run.log")),"candidate_first_tick":-1 if label=="baseline" else 40})
            print(log,flush=True)
        base.req(outputs["baseline"]==outputs["candidate"],"kinematic/accounting differential")
    result.update(status="RF22B_FOCAL_DIFFERENTIAL_PASS",physical_rows=47,temporal_qualification="NOT_RUN")
def main():
    mode=sys.argv[1];base.req(mode in ("plan","gcc","msvc"),"mode")
    out=ROOT/"rf22b-implementation-evidence"/(mode+"-"+os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
    out.mkdir(parents=True,exist_ok=False)
    result={"status":"FAIL","anchor":ANCHOR,"candidate":CANDIDATE,"contract":CONTRACT,"mode":mode,"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"regressions":0,"native":0,"benchmarks":0,"services_changed":0}
    try:
        head=identity();result["head"]=head
        if mode=="plan":
            from rf22b_implementation_plan import plan_only
            plan_only(out,head,result)
        else:focal(out,result,mode)
    except BaseException as exc:result["error"]=str(exc);raise
    finally:
        base.write(out/"result.json",result);base.seal(out)
        print("RF22B_IMPLEMENTATION_MANIFEST",mode,base.sha(out/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
