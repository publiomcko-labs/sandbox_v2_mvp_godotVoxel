"""RF22B/C/D read-only frontier diagnostics; only disposable observer overlay."""
import json,os,sys,shutil,tempfile,zipfile
from pathlib import Path
import rf2_bench as base
import rf2_bench_monitor as mon
from rf22a_closure_focal import msvc_identity
ROOT=base.ROOT
AUTH="d72098262b5a7c3956c1dcb45a58a352da592ce5"
CANDIDATE="0052631a5733fff591c834237df249f750acc4e9"
PRE_B="ed0021f880406dc5dfb0bdb35f8089de0cc69c1c"
FIXTURE="scripts/ci-opt2/rf22b_frontier_diagnostic.cpp"
REQUEST="docs/diagnostics/evidence/RF22B_FRONTIER_REQUEST.json"
HEADER="native/src/fluids/rpl2_basins.hpp"
def block(s,a,b):
    i=s.index(a);return s[i:s.index(b,i)]
def overlay(work,out):
    archive=work/"runtime.zip"
    base.git("archive","--format=zip","--output="+str(archive),CANDIDATE,"native/src")
    with zipfile.ZipFile(archive) as z:
        base.req(all(n.startswith("native/src/") or n in ("native/","native/src/") for n in z.namelist()),"archive scope")
        z.extractall(work)
    p=work/HEADER
    raw=p.read_bytes()
    original=raw.decode("utf-8").replace("\r\n","\n")
    prior=base.git("show",PRE_B+":"+HEADER).replace("\r\n","\n")
    contact=("inline bool g20_parcel_contact(","// Two sampled capacity domains")
    selector=("        using WorkKey=","        // SDF-proved retention has reached")
    guard=("            const auto state=motion_.states().find(parcel.id);\n            if(state==motion_.states().end()","            last_survey_tick_[key]=tick_;")
    comparison={"archived_header_sha256":base.sha(p),"line_endings":"CRLF normalized to LF in disposable copy only"}
    for name,markers in [("contact",contact),("selector",selector),("guards",guard)]:
        a,b=(block(s,*markers) for s in (prior,original))
        comparison[name]={"exact":a==b,"equal_except_body_identity_overload":a.replace("retention_candidate(p.id)","retention_candidate(p)").replace("retention_candidate(parcel.id)","retention_candidate(parcel)")==b}
        (out/(name+"-pre-B.txt")).write_text(a,encoding="utf-8")
        (out/(name+"-candidate.txt")).write_text(b,encoding="utf-8")
    base.req(comparison["contact"]["exact"],"contact code drift")
    base.write(out/"source-comparison.json",comparison)
    # All additions are logging-only, in a git-archived disposable copy.
    anchor="        // Index traversal does not search an ID across all parcels for"
    trace=r'''        if(::rf22bd_trace){
            auto key_string=[](const WorkKey& key){
                return std::to_string(std::get<0>(key))+","+std::to_string(std::get<1>(key))+","+std::to_string(std::get<2>(key))+","+std::to_string(std::get<3>(key));
            };
            std::cout<<"SELECT "<<tick_<<" selected="<<(selected_region?key_string(*selected_region):"-")<<" capacity_busy="<<pending_capacity_full<<" regions=";
            for(const auto& [key,weight]:eligible_regions)
                std::cout<<key_string(key)<<":"<<weight<<":"<<(r14_pending_keys_.contains(key)&&r14_incremental_.contains(key))<<";";
            // Offline selector control: same real region geometry, but
            // all previously observed alternate owners hypothetically eligible.
            // No modification of runtime state or survey authorization.
            std::map<WorkKey,Litres> observed;
            for(const auto& owner:core_.parcels()){
                const auto it=motion_.states().find(owner.id);
                if(it!=motion_.states().end()&&it->second.retention.alternate_floor)
                    observed[patch_key(owner)]+=owner.litres;
                if(owner.id==::rf22bd_target&&it!=motion_.states().end()){
                    const auto& hist=it->second.retention;
                    std::cout<<" target_key="<<key_string(patch_key(owner))<<" target_candidate="<<motion_.retention_candidate(owner)<<" known="<<hist.current_known<<" floor="<<hist.current_floor<<" age="<<hist.age_s<<" phase="<<static_cast<int>(it->second.phase);
                }
            }
            std::cout<<" observed=";
            for(const auto& [key,weight]:observed)
                std::cout<<key_string(key)<<":"<<weight<<":"<<(r14_pending_keys_.contains(key)&&r14_incremental_.contains(key))<<";";
            std::cout<<std::endl;
        }
'''
    anchor2="            const auto state=motion_.states().find(parcel.id);\n            if(state==motion_.states().end()"
    trace2=r'''            if(::rf22bd_trace&&parcel.id==::rf22bd_target){
                const auto key=patch_key(parcel);const auto attempt=r14_last_unused();
            }
'''
    # Replace placeholder with pure reads of exact gate state.
    trace2=trace2.replace("const auto attempt=r14_last_unused();",r'''const auto attempt=last_survey_tick_.find(key);
                std::cout<<"TARGET_GATES "<<tick_<<" candidate="<<motion_.retention_candidate(parcel)
                    <<" surveyed_before="<<result.surveyed<<" selected_match="<<(selected_region&&*selected_region==key)
                    <<" recent_edit="<<(tick_-last_edit_tick_<20)<<" pending="<<r14_pending_keys_.contains(key)
                    <<" last="<<(attempt==last_survey_tick_.end()?std::string("-"):std::to_string(attempt->second))
                    <<" pending_owner="<<r14_pending_owner_.contains(key)<<std::endl;''')
    for a,t in [(anchor,trace),(anchor2,trace2)]:
        base.req(original.count(a)==1,"observer anchor uniqueness")
    patched=original.replace(anchor,trace+anchor).replace(anchor2,trace2+anchor2)
    base.req(patched.replace(trace,"").replace(trace2,"")==original,"observer reversibility")
    p.write_bytes(patched.encode("utf-8"))
    (out/"observer-header.hpp").write_bytes(p.read_bytes())
    return comparison
def main():
    compiler=sys.argv[1]
    out=ROOT/"rf22b-frontier-evidence"/(compiler+"-"+os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
    out.mkdir(parents=True,exist_ok=False)
    result={"status":"FAIL","head":base.git("rev-parse","HEAD"),"authorization":AUTH,"runtime":CANDIDATE,"compiler":compiler,"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"native":0,"benchmarks":0,"regressions":0}
    try:
        base.req(compiler in ("gcc","msvc"),"compiler")
        base.req(result["head"]==os.environ["GITHUB_SHA"] and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","identity")
        base.req(json.loads((ROOT/REQUEST).read_bytes())=={"authorization":AUTH,"runtime":CANDIDATE,"mode":"frontier-diagnostic-only"},"request")
        base.req(base.git("merge-base","--is-ancestor",AUTH,"HEAD")=="" and base.git("diff","--name-only",CANDIDATE,"HEAD","--","native","tests","godot","third_party.lock")=="","runtime drift")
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
        with tempfile.TemporaryDirectory(prefix="rf22bd-") as d:
            work=Path(d);result["comparison"]=overlay(work,out);exe=work/"diagnostic.exe";inc=work/"native/src"
            cmd=[tool,*flags,"-I",inc,src,"-o",exe] if compiler=="gcc" else [tool,*flags,"/I",inc,src,"/Fe:"+str(exe),"/Fo:"+str(work/"diagnostic.obj")]
            executor.run("compile",cmd,"monitor-probe",1800)
            result["exe_sha256"]=base.sha(exe)
            log=executor.run("diagnostic",[exe],"monitor-probe",900)
            base.req(log.splitlines()[-1]=="RF22BD_DIAGNOSTIC_COMPLETE","completion marker")
            result["log_sha256"]=base.sha(out/"diagnostic.log")
            result["status"]="RF22BD_DIAGNOSTIC_COMPLETE"
    except BaseException as e:
        result["error"]=str(e);raise
    finally:
        log=out/"diagnostic.log"
        if log.exists():
            for line in log.read_text(encoding="utf-8",errors="replace").splitlines():
                if line.startswith(("REGION_RESULT","DOMAIN ","CONTACT ","CONTACT_STEP","HEAD_SWEEP","WITNESS ","LAYER ")):print(line,flush=True)
        base.write(out/"result.json",result);base.seal(out)
        print("RF22BD_MANIFEST",base.sha(out/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
