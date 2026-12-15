"""Execute grouped selected CPU cases using the original flags/protocols."""
import hashlib,json,os,platform,re,shutil,subprocess,tempfile,time,ctypes
from pathlib import Path
from plan import digest
from reuse import authenticate_group

OUT=Path.cwd()/"ci-opt2-evidence"
REPO=os.environ.get("GITHUB_REPOSITORY","")
WORKFLOW=os.environ.get("GITHUB_WORKFLOW_REF","").split("@")[0].removeprefix(REPO+"/")
if WORKFLOW not in (".github/workflows/g21-ci-opt2-execution.yml",".github/workflows/g21-ci-opt2-smoke.yml",".github/workflows/g21-ci-opt2-gate.yml",".github/workflows/g21-ci-opt2-smoke-recovery.yml",".github/workflows/g21-ci-opt2-failure-contract.yml",'.github/workflows/g21-rf22a-closure-core.yml','.github/workflows/g21-rf22b-closure-core.yml'):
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
def host_sample():
    class Memory(ctypes.Structure):
        _fields_=[("length",ctypes.c_ulong),("load",ctypes.c_ulong)]+[(n,ctypes.c_ulonglong) for n in
                 ("total_phys","avail_phys","total_page","avail_page","total_virtual","avail_virtual","extended")]
    class FileTime(ctypes.Structure):
        _fields_=[("lo",ctypes.c_ulong),("hi",ctypes.c_ulong)]
    try:
        mem=Memory();mem.length=ctypes.sizeof(mem);k=ctypes.windll.kernel32
        if not k.GlobalMemoryStatusEx(ctypes.byref(mem)):return {}
        a,b,c=FileTime(),FileTime(),FileTime()
        if not k.GetSystemTimes(ctypes.byref(a),ctypes.byref(b),ctypes.byref(c)):return {}
        val=lambda t:(t.hi<<32)+t.lo
        return {"idle":val(a),"kernel":val(b),"user":val(c),"physical_total_mib":mem.total_phys//1048576,
                "physical_free_mib":mem.avail_phys//1048576,"commit_available_mib":mem.avail_page//1048576,
                "memory_load_pct":mem.load}
    except (AttributeError,OSError,ValueError):return {}
def resource_delta(first,last):
    out={k:v for k,v in last.items() if k not in ("idle","kernel","user")}
    if first and last:
        total=last["kernel"]-first["kernel"]+last["user"]-first["user"]
        if total>0:out["host_cpu_busy_pct"]=round(100*(1-(last["idle"]-first["idle"])/total),2)
    return out
def timed_command(args,log,phase,timeout):
    command=[str(x) for x in args];start=time.monotonic()
    first=host_sample();previous=first;stats=[];error=None
    with log.open("ab") as f:
        f.write(("\nCOMMAND "+json.dumps(command)+"\nPHASE "+phase+" TIMEOUT_S "+str(timeout)+"\n").encode());f.flush()
        offset=f.tell()
        p=subprocess.Popen(command,stdout=f,stderr=subprocess.STDOUT)
        while True:
            left=timeout-(time.monotonic()-start)
            if left<=0:
                error="timeout in "+phase+" after "+str(timeout)+" seconds"
                if p.poll() is None:
                    subprocess.run(["taskkill","/PID",str(p.pid),"/T","/F"],capture_output=True,timeout=30)
                    try:p.wait(timeout=15)
                    except subprocess.TimeoutExpired:p.kill();p.wait(timeout=15)
                break
            try:p.wait(timeout=min(15,left));break
            except subprocess.TimeoutExpired:
                now=host_sample();d=resource_delta(previous,now)
                d["elapsed_s"]=round(time.monotonic()-start,2);stats.append(d);previous=now
                print("CI_OPT2_RESOURCE",phase,json.dumps(d,separators=(",",":")),flush=True)
    result=log.read_bytes()[offset:]
    summary={"phase":phase,"elapsed_s":round(time.monotonic()-start,3),"exit_code":p.returncode,
        "timeout_s":timeout,"host":resource_delta(first,host_sample()),"start":resource_delta({},first),"samples":stats}
    if error:summary["error"]=error
    with log.open("ab") as f:f.write(("\nCI_OPT2_COMMAND_RESULT "+json.dumps(summary,separators=(",",":"))+"\n").encode())
    print("CI_OPT2_COMMAND_RESULT",phase,summary["elapsed_s"],p.returncode,"timeout="+str(bool(error)),flush=True)
    if error:raise RuntimeError(error)
    return p.returncode,result

def run_case(row,compiler,log,work):
    def cmd(args,negative=False,phase="run"):
        timeout=1800 if phase=="compile" and compiler=="ucrt64-gcc" else 600
        code,data=timed_command(args,log,phase,timeout)
        require((code!=0) if negative else (code==0),"unexpected return "+str(code))
        return data
    def compile_one(name,inc):
        exe=work/(name+".exe")
        if compiler=="msvc":
            args=["cl","/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX","/I",inc,row["test"],"/Fe:"+str(exe),"/Fo:"+str(work/(name+".obj"))]
        else:
            args=["g++","-Wa,-mbig-obj","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic","-I",inc,row["test"],"-o",exe]
        cmd(args,phase="compile");return exe
    bases=[]
    def baseline(sha,name):
        d=work/name;cmd([os.environ.get("CI_OPT2_GIT","git"),"worktree","add","--detach",d,sha],phase="setup");bases.append(d)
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
            candidate=cmd([compile_one("current","native/src")])
            require(b"G20_OFFCENTRE_SUPPORT_PASS" in candidate,"missing candidate marker")
            require(b"RF_FIX1_FOCAL_PASS" in candidate,"current RF1 fixture must execute")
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
