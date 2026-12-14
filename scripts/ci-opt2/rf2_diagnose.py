"""Diagnostic-only RF2.1; never writes tracked source or releases regressions."""
import hashlib,json,os,subprocess,sys,tempfile
from pathlib import Path
import ucrt64
from execute import timed_command
BASE="8781e0aef91ade844ab00a5c72f391cb2dc1204f"
FIX="tests/v3/test_rf_fix2_refinement.cpp"
def require(ok,message):
    if not ok:raise RuntimeError(message)
def hashfile(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    compiler=sys.argv[1];require(compiler in ("msvc","ucrt64-gcc"),"compiler")
    git=os.environ["CI_OPT2_GIT"]
    root=Path.cwd()
    # Only CI/doc files may differ from the failed revision.
    changed=subprocess.check_output([git,"diff","--name-only",BASE,"HEAD"],text=True).splitlines()
    require(all(p==".github/workflows/g21-ci-opt2-gate.yml" or p=="scripts/ci-opt2/rf2_diagnose.py" or p.startswith("docs/") for p in changed),"unexpected source delta")
    original=Path(FIX).read_bytes()
    base=subprocess.check_output([git,"show",BASE+":"+FIX])
    # checkout may normalize newlines; preserve original Git bytes for all variants.
    require(original.replace(b"\r\n",b"\n")==base,"original fixture drift")
    out=Path("rf2-diagnostic");out.mkdir(exist_ok=False)
    if compiler=="ucrt64-gcc":
        ucrt64.OUT.mkdir(exist_ok=False)
        receipt={"runner":os.environ["RUNNER_NAME"],"head":os.environ["GITHUB_SHA"],"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"job_name":os.environ["CI_OPT2_JOB_NAME"],"result":"FAIL","network_install":False}
        try:
            env=ucrt64.admit(receipt);receipt["result"]="PASS";os.environ.update(env)
        finally:
            (ucrt64.OUT/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
    results={"base":BASE,"head":os.environ["GITHUB_SHA"],"compiler":compiler,"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"original_sha256":hashlib.sha256(base).hexdigest(),"results":{}}
    try:
        # This private artifact enables a byte-exact offline replay. Only known tracked source, not the entire checkout or credentials.
        subprocess.run([git,"archive","--format=zip","--output="+str((out/"source.zip").resolve()),BASE,"native/src","scripts/ci-opt2",FIX],check=True)
        with tempfile.TemporaryDirectory(prefix="rf2-diag-") as tmp:
            work=Path(tmp)
            def run(name,content):
                src=work/(name+".cpp");src.write_bytes(content)
                (out/(name+".cpp")).write_bytes(content)
                exe=work/(name+".exe")
                if compiler=="msvc":
                    args=["cl","/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX","/I","native/src",str(src),"/Fe:"+str(exe),"/Fo:"+str(work/(name+".obj"))]
                else:args=["g++",*ucrt64.FLAGS,str(src),"-o",str(exe)]
                log=out/(name+".log")
                code,_=timed_command(args,log,"compile",1800 if compiler=="ucrt64-gcc" else 600)
                require(code==0,"compile failed "+name)
                code,data=timed_command([exe],log,"run",600)
                results["results"][name]={"exit_code":code,"source_sha256":hashfile(src),"log_sha256":hashfile(log)}
                print("RF2_DIAGNOSTIC",name,code,data.decode(errors="replace")[-5000:],flush=True)
                return code,data
            code,data=run("original",base)
            require(code!=0 and b"p.litres==amount&&same(p.position_m,initial)&&q.work_deferred==0" in data,"original failure not reproduced")
            anchor=b"            assert(p.litres==amount&&same(p.position_m,initial)&&q.work_deferred==0);"
            require(base.count(anchor)==1,"assertion anchor")
            instrumentation=br'''            if(!(p.litres==amount&&same(p.position_m,initial)&&q.work_deferred==0)){
                std::cerr<<std::setprecision(17)<<"RF2_DIAG_FAIL amount="<<amount<<" tick="<<i
                    <<" mass_ok="<<(p.litres==amount)<<" position_ok="<<same(p.position_m,initial)
                    <<" deferred="<<q.work_deferred<<" before="<<initial.x<<","<<initial.y<<","<<initial.z
                    <<" after="<<p.position_m.x<<","<<p.position_m.y<<","<<p.position_m.z
                    <<" axes="<<p.half_axes_m.x<<","<<p.half_axes_m.y<<","<<p.half_axes_m.z
                    <<" speed="<<p.velocity_mps.norm()<<" blocked="<<s.blocked_contact_ticks<<std::endl;
            }
'''
            traced=base.replace(b"#include <iostream>",b"#include <iostream>\n#include <iomanip>",1).replace(anchor,instrumentation+anchor,1).replace(b"int main(){sandbox::rpl::RF2Fixture::run();}",b"int main(){std::cout<<std::unitbuf;sandbox::rpl::RF2Fixture::run();}",1)
            code,data=run("instrumented",traced)
            require(code!=0 and b"RF2_DIAG_FAIL" in data,"instrumented failure not reproduced")
            import re
            match=re.search(rb"RF2_DIAG_FAIL amount=(\d+) tick=(\d+) mass_ok=(\d+) position_ok=(\d+) deferred=(\d+)",data)
            require(match is not None,"missing split assertion diagnostic")
            amount,tick,mass,position,deferred=map(int,match.groups())
            results["diagnosis"]=dict(amount=amount,tick=tick,mass_ok=mass,position_ok=position,deferred=deferred)
            # One predeclared experiment only: make the 20L negative control's
            # initial ellipsoid spherical like the micro controls; never alter
            # any production parameter or assertion. If premise isn't proven,
            # stop with diagnosis, no speculative correction.
            if (amount,mass,position,deferred)==(20,1,0,0):
                old=b"mouth.terrain_revision=7;mouth.sill_m=.1;mouth.area_m2=.15;"
                new=b"mouth.terrain_revision=7;mouth.sill_m=.1;mouth.area_m2=amount==20?.30:.15;"
                require(base.count(old)==1,"control geometry anchor")
                candidate=base.replace(old,new,1)
                code,data=run("candidate_fixture_only",candidate)
                require(code==0 and b"RF2_FOCAL_PASS" in data and b"RF2_OBSERVATION_CONTRACT_PASS comparisons=70000" in data,"candidate full fixture not PASS")
                results["status"]="FIXTURE_ONLY_EXPERIMENT_PASS"
            else:results["status"]="DIAGNOSIS_ONLY_NO_FIX_AUTHORIZED"
    finally:
        (out/"receipt.json").write_text(json.dumps(results,indent=2)+"\n",encoding="utf-8")
        (out/"SHA256SUMS").write_text("".join(hashfile(p)+"  "+p.name+"\n" for p in sorted(out.iterdir()) if p.is_file() and p.name!="SHA256SUMS"),encoding="ascii")
    require(results.get("status")=="FIXTURE_ONLY_EXPERIMENT_PASS","diagnostic requires review")
if __name__=="__main__":main()
