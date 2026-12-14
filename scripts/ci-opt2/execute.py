"""Execute grouped selected CPU cases using the original flags/protocols."""
import hashlib,json,os,platform,re,shutil,subprocess,tempfile,time
from pathlib import Path
from plan import digest
from reuse import authenticate_group

OUT=Path.cwd()/"ci-opt2-evidence"
REPO=os.environ.get("GITHUB_REPOSITORY","")
WORKFLOW=os.environ.get("GITHUB_WORKFLOW_REF","").split("@")[0].removeprefix(REPO+"/")
if WORKFLOW not in (".github/workflows/g21-ci-opt2-execution.yml",".github/workflows/g21-ci-opt2-smoke.yml",".github/workflows/g21-ci-opt2-gate.yml",".github/workflows/g21-ci-opt2-smoke-recovery.yml",".github/workflows/g21-ci-opt2-failure-contract.yml"):
    raise RuntimeError("unapproved execution workflow")
def require(c,m):
    if not c:raise RuntimeError(m)
from rest import gh
def api(p):return json.loads(gh(p))
def hashfile(p):
    h=hashlib.sha256()
    with open(p,"rb") as f:
        for chunk in iter(lambda:f.read(1048576),b""):h.update(chunk)
    return h.hexdigest()
def environment(entry):
    # No generic reuse on mutable local runners. Hosted image, SDK include/lib
    # trees and tool binaries must all be identified; unavailable => execute.
    if not entry["hosted"] or entry["compiler"]!="msvc":return None
    try:
        keys=("ImageOS","ImageVersion","VCToolsInstallDir","WindowsSdkDir","WindowsSDKVersion","UCRTVersion","INCLUDE","LIB","LIBPATH")
        env={k:os.environ.get(k,"") for k in keys}
        if any(not env[k] for k in ("ImageOS","ImageVersion","VCToolsInstallDir","WindowsSdkDir","WindowsSDKVersion","INCLUDE","LIB")):return None
        dirs={Path(x).resolve() for k in ("INCLUDE","LIB","LIBPATH") for x in env[k].split(";") if x}
        cl=Path(shutil.which("cl") or "").resolve();link=Path(shutil.which("link") or "").resolve()
        if not cl.is_file() or not link.is_file():return None
        dirs.update((cl.parent,link.parent));files={}
        for d in sorted(dirs,key=str):
            if not d.is_dir():return None
            for p in sorted(d.rglob("*"),key=str):
                if p.is_symlink():return None
                if p.is_file():files[str(p)]=hashfile(p)
        if not files:return None
        return digest({"env":env,"files":files,"os":platform.platform(),"arch":platform.machine(),"cl":str(cl),"link":str(link)})
    except (OSError,ValueError):return None
def cid(row):return row["group"]+":"+row["test"]
def reuse(row,pins,env):
    if not env or row["uncertain"]:return None
    found=[p for p in pins if p.get("case")==cid(row)]
    if len(found)!=1:return None
    p=found[0]
    if p.get("repository")!=REPO or p.get("workflow")!=WORKFLOW or p.get("environment")!=env or p.get("input_fingerprint")!=row["fingerprint"]:return None
    try:
        for k in ("artifact_id","run_id","job_id"):require(type(p[k]) is int and p[k]>0,"bad id")
        return authenticate_group(gh(f"actions/artifacts/{p['artifact_id']}/zip"),api(f"actions/artifacts/{p['artifact_id']}"),api(f"actions/runs/{p['run_id']}"),api(f"actions/jobs/{p['job_id']}"),p)
    except (OSError,ValueError,RuntimeError,KeyError,subprocess.SubprocessError):return None
def run_case(row,compiler,log,work):
    def cmd(args,negative=False):
        with log.open("ab") as f:
            f.write(("\nCOMMAND "+json.dumps([str(x) for x in args])+"\n").encode());f.flush()
            p=subprocess.run([str(x) for x in args],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=600)
            f.write(p.stdout)
        require((p.returncode!=0) if negative else (p.returncode==0),"unexpected return "+str(p.returncode))
        return p.stdout
    def compile_one(name,inc):
        exe=work/(name+".exe")
        if compiler=="msvc":
            args=["cl","/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX","/I",inc,row["test"],"/Fe:"+str(exe),"/Fo:"+str(work/(name+".obj"))]
        else:
            args=["g++","-Wa,-mbig-obj","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic","-I",inc,row["test"],"-o",exe]
        cmd(args);return exe
    bases=[]
    def baseline(sha,name):
        d=work/name;cmd([os.environ.get("CI_OPT2_GIT","git"),"worktree","add","--detach",d,sha]);bases.append(d)
        require(subprocess.check_output([os.environ.get("CI_OPT2_GIT","git"),"-C",str(d),"rev-parse","HEAD"],text=True).strip()==sha,"baseline mismatch")
        return d/"native/src"
    g=row["group"];a=row["baselines"]
    try:
        if g=="capacity-differential":
            old=compile_one("g19",baseline(a[0],"base"));new=compile_one("g20","native/src")
            cmd([old]);cmd([new])
        elif g=="integrated-differential":
            x=compile_one("g20-2",baseline(a[0],"base2"));y=compile_one("g20-3",baseline(a[1],"base3"));z=compile_one("candidate","native/src")
            for _ in range(3):
                for exe in (x,y,z):cmd([exe,"2"]);cmd([exe,"2","motion"])
                cmd([x,"5"])
        elif g=="previous-support":
            old=compile_one("previous",baseline(a[0],"base"));data=cmd([old],negative=True).decode(errors="replace")
            require("G20_OFFCENTRE_SUPPORT_DIAG" in data and re.search(r"assertion.*after\.position_m\.x",data,re.I) and "G20_OFFCENTRE_SUPPORT_PASS" not in data,"wrong historical failure")
            require(b"G20_OFFCENTRE_SUPPORT_PASS" in cmd([compile_one("current","native/src")]),"missing candidate marker")
        else:cmd([compile_one("candidate","native/src")])
    finally:
        for d in bases:subprocess.run([os.environ.get("CI_OPT2_GIT","git"),"worktree","remove","--force",str(d)],check=True,timeout=120)
def main():
    os.environ.pop("RF_C123_TRACE_PATH",None)
    entry=json.loads(os.environ["CI_OPT2_ENTRY"]);pins=json.loads(os.environ.get("CI_OPT2_REUSE_PINS") or "[]")
    require(isinstance(pins,list),"pins must be array")
    require(os.environ.get("RUNNER_NAME")!="DESKTOP-SAFGO15" and os.environ.get("RUNNER_OS")=="Windows","GPU reserved or OS mismatch")
    require(subprocess.check_output([os.environ.get("CI_OPT2_GIT","git"),"rev-parse","HEAD"],text=True).strip()==os.environ["GITHUB_SHA"],"checkout identity")
    if entry["compiler"]=="msvc":require(shutil.which("cl") is not None,"MSVC missing")
    else:require(shutil.which("g++") is not None and os.environ.get("MSYSTEM")=="UCRT64","UCRT64 required")
    run=int(os.environ["GITHUB_RUN_ID"]);attempt=int(os.environ["GITHUB_RUN_ATTEMPT"])
    jobs=[j for j in api(f"actions/runs/{run}/attempts/{attempt}/jobs?per_page=100")["jobs"] if j["name"]==os.environ["CI_OPT2_JOB_NAME"]]
    require(len(jobs)==1,"job identity ambiguous")
    env=environment(entry);OUT.mkdir(exist_ok=False);(OUT/"logs").mkdir()
    manifest={"run_id":run,"job_id":jobs[0]["id"],"producer_sha":os.environ["GITHUB_SHA"],"run_attempt":attempt,"workflow":WORKFLOW,"repository":REPO,"runner":os.environ.get("RUNNER_NAME"),"cases":[]}
    seen=set();failed=False
    for row in entry["cases"]:
        case=cid(row);require(case not in seen,"duplicate case");seen.add(case);start=time.monotonic()
        result={"case":case,"input_fingerprint":row["fingerprint"],"environment":env}
        prior=reuse(row,pins,env)
        if prior:result.update(result="AUTHENTICATED_REUSE",exit_code=0,producer=prior)
        else:
            log=OUT/"logs"/(hashlib.sha256(case.encode()).hexdigest()+".txt");log.write_text("")
            try:
                with tempfile.TemporaryDirectory(prefix="ci-opt2-") as d:run_case(row,entry["compiler"],log,Path(d))
                result.update(result="PASS",exit_code=0)
            except Exception as exc:
                failed=True
                with log.open("ab") as f:f.write(("\nERROR "+str(exc)+"\n").encode())
                result.update(result="FAIL",exit_code=1)
            result["log_sha256"]=hashfile(log)
        result["duration_s"]=round(time.monotonic()-start,3);manifest["cases"].append(result)
        (OUT/"receipt.json").write_text(json.dumps(manifest,indent=2)+"\n")
        print("CI_OPT2_CASE",case,result["result"],result["duration_s"],flush=True)
        if failed:break
    require(not failed,"selected group failed; remainder still required")
if __name__=="__main__":main()
