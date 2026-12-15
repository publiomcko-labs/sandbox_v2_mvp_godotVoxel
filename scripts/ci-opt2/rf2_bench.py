"""RF2.1 only: original differentials and an independent RF1/RF2 temporal pair."""
import argparse, ctypes, hashlib, json, math, os, re, shutil, statistics, subprocess, sys, tempfile, time
from pathlib import Path
from contextlib import ExitStack
from datetime import datetime, timezone

ROOT=Path(__file__).resolve().parents[2]
SOURCE="5a617a2ce8a1b61919710be2fbbfc3e242c2bc03"
RF1="65d46ba5a17711afdef4beb77dd478cb79e23d91"
BASES={"g19":"6e313ecfd5eac2963269d91a906c0f6db5d5f2b6","g20-2":"79f260bef39a2930ed168a50355e685c2cca0e37","g20-3":"b1a0b084806698b2322b35457fac900c8e97c922","rf1":RF1,"rf2":SOURCE}
FIXTURES={"benchmark_g20_capacity.cpp":"5e805eea052dda04969ce7a45ee23ad909fb0197","benchmark_g20_integrated.cpp":"0104dc77f3e9e19adc5a3a42aa4415514caeeb5b","test_rf_fix2_refinement.cpp":"057485b098ecee98db5febb1d923ee8f1a117010"}
FLAGS=["-Wa,-mbig-obj","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic"]
AMOUNTS=(1,3,5,20)
PAIRS=10

def req(ok,why):
    if not ok: raise RuntimeError(why)
def now():return datetime.now(timezone.utc).isoformat()
def sha(p):
    h=hashlib.sha256()
    with open(p,"rb") as f:
        for chunk in iter(lambda:f.read(1048576),b""):h.update(chunk)
    return h.hexdigest()
def write(p,v):p.write_text(json.dumps(v,indent=2,sort_keys=True)+"\n",encoding="utf-8")
def git(*args,cwd=ROOT):
    return subprocess.check_output(["git",*map(str,args)],cwd=cwd,text=True,stderr=subprocess.STDOUT,timeout=180).strip()
def schedule():
    runs=[("capacity-g19","capacity-g19",[]),("capacity-rf2","capacity-rf2",[])]
    for i in range(1,4):
        for name in ("g20-2","g20-3","rf2"):
            for args in (["2"],["2","motion"]):
                runs.append((f"integrated-{i}-{name}-{args[-1]}",f"integrated-{name}",args))
        runs.append((f"integrated-{i}-g20-2-5","integrated-g20-2",["5"]))
    return runs
def pair_order(i):return ("rf1","rf2") if i%2 else ("rf2","rf1")
def parse_pair(data,measure):
    lines=data.splitlines()
    req(lines.count("RF2_PAIR_COMPLETE")==1 and lines[-1]=="RF2_PAIR_COMPLETE","pair completion marker")
    states={};lookups={};totals={}
    for line in lines[:-1]:
        p=line.split();req(bool(p),"empty pair line")
        if p[0] in ("STATE","LOOKUP"):
            k=(int(p[1]),int(p[2]));target=states if p[0]=="STATE" else lookups
            req(k not in target and k[0] in AMOUNTS and 0<=k[1]<80,"pair tick identity")
            if p[0]=="STATE":req(len(p)>50,"incomplete state");target[k]=line
            else:req(len(p)==5,"lookup record");target[k]=(int(p[3]),int(p[4]))
        elif p[0]=="TOTAL":
            req(len(p)==8 and int(p[1]) not in totals,"duplicate/invalid total")
            a=int(p[1]);nums=list(map(int,p[2:7]));ns=float(p[7])
            req(a in AMOUNTS and min(nums)>=0 and math.isfinite(ns) and (ns>0 if measure else ns==0),"invalid pair total")
            totals[a]={"raw":nums[0],"hits":nums[1],"saved":nums[2],"quiet":nums[3],"collisions":nums[4],"ns":ns}
        else:raise RuntimeError("unexpected pair output")
    keys={(a,t) for a in AMOUNTS for t in range(80)}
    req(set(states)==set(lookups)==keys and set(totals)==set(AMOUNTS),"incomplete pair")
    for a in AMOUNTS:
        t=totals[a];req(t["hits"]==sum(lookups[a,i][0] for i in range(80)) and t["saved"]==sum(lookups[a,i][1] for i in range(80)),"lookup totals mismatch")
        req(t["quiet"]>=40 and t["collisions"]>=40,"wall opportunity absent")
    return states,lookups,totals
def compare_pair(a,b,measure):
    x,l,ta=parse_pair(a,measure);y,m,tb=parse_pair(b,measure)
    req(x==y,"physical state/counter divergence")
    req(all(s==0 and h==m[k][0]+m[k][1] for k,(h,s) in l.items()),"tick lookup relation")
    for amount in AMOUNTS:
        p,q=ta[amount],tb[amount]
        req(all(p[k]==q[k] for k in ("raw","quiet","collisions")),"pair physical total mismatch")
        req(q["saved"]>0 if amount<=5 else q["saved"]==0,"micro/control lookup contract")
    req(sum(tb[a]["saved"] for a in (1,3,5))==8058 and sum(tb[a]["raw"] for a in (1,3,5))==14917 and sum(tb[a]["quiet"] for a in (1,3,5))==207,"approved focal witness mismatch")
    return {"rf1":ta,"rf2":tb,"physical_ticks":len(x)}
def metrics(data,kind,args):
    marker="G20_COMPARE " if kind=="capacity" else "G20_INTEGRATED_COMPARE "
    lines=[l for l in data.splitlines() if l.startswith(marker)]
    req(len(lines)==1,"missing/ambiguous benchmark marker")
    fields={}
    for p in lines[0].split()[1:]:
        k,v=p.split("=",1);req(k not in fields,"duplicate metric");fields[k]=v
    if kind=="capacity":
        req(all(0<=int(fields[k])<640 for k in ("first_survey_tick","first_form_tick","first_absorb_tick")),"capacity event range")
        timekeys=("formation_ms","absorber_ms_during_formation","full_step_ms")
    else:
        req(fields["ticks"]=="1400" and fields["ledger"]=="exact" and float(fields["retention"])==float(args[0]) and fields["mode"]==("motion" if len(args)==2 else "integrated"),"integrated identity")
        timekeys=("motion_ms","absorber_ms","consolidate_ms","total_ms")
    req(all(math.isfinite(float(fields[k])) and float(fields[k])>=0 for k in timekeys),"invalid time metric")
    return fields

def process_snapshot():
    # Toolhelp + CPU counters: no command lines, tokens, or process environment.
    from ctypes import wintypes as w
    k=ctypes.WinDLL("kernel32",use_last_error=True)
    class PE(ctypes.Structure):
        _fields_=[("dwSize",w.DWORD),("cntUsage",w.DWORD),("th32ProcessID",w.DWORD),("th32DefaultHeapID",ctypes.c_size_t),("th32ModuleID",w.DWORD),("cntThreads",w.DWORD),("th32ParentProcessID",w.DWORD),("pcPriClassBase",w.LONG),("dwFlags",w.DWORD),("szExeFile",w.WCHAR*260)]
    k.CreateToolhelp32Snapshot.argtypes=[w.DWORD,w.DWORD];k.CreateToolhelp32Snapshot.restype=w.HANDLE
    k.Process32FirstW.argtypes=[w.HANDLE,ctypes.POINTER(PE)];k.Process32NextW.argtypes=k.Process32FirstW.argtypes
    k.CloseHandle.argtypes=[w.HANDLE];k.OpenProcess.argtypes=[w.DWORD,w.BOOL,w.DWORD];k.OpenProcess.restype=w.HANDLE
    ft=ctypes.POINTER(w.FILETIME)
    k.GetProcessTimes.argtypes=[w.HANDLE,ft,ft,ft,ft]
    k.GetSystemTimes.argtypes=[ft,ft,ft]
    def val(t):return (t.dwHighDateTime<<32)+t.dwLowDateTime
    handle=k.CreateToolhelp32Snapshot(2,0);req(handle not in (None,ctypes.c_void_p(-1).value),"process snapshot failed")
    p=PE();p.dwSize=ctypes.sizeof(p);rows=[]
    try:
        ok=k.Process32FirstW(handle,ctypes.byref(p));req(ok,"empty process inventory")
        while ok:
            pid=int(p.th32ProcessID);cpu=None;created=None
            ph=k.OpenProcess(0x1000,False,pid)
            if ph:
                try:
                    c,e,a,b=(w.FILETIME() for _ in range(4))
                    if k.GetProcessTimes(ph,ctypes.byref(c),ctypes.byref(e),ctypes.byref(a),ctypes.byref(b)):cpu=val(a)+val(b);created=val(c)
                finally:k.CloseHandle(ph)
            rows.append({"pid":pid,"ppid":int(p.th32ParentProcessID),"name":p.szExeFile,"cpu_100ns":cpu,"created_100ns":created})
            ok=k.Process32NextW(handle,ctypes.byref(p))
        req(ctypes.get_last_error()==18,"incomplete process inventory")
    finally:k.CloseHandle(handle)
    a,b,c=(w.FILETIME() for _ in range(3));req(k.GetSystemTimes(ctypes.byref(a),ctypes.byref(b),ctypes.byref(c)),"system CPU counters unavailable")
    class Mem(ctypes.Structure):
        _fields_=[("length",w.DWORD),("load",w.DWORD)]+[(x,ctypes.c_ulonglong) for x in ("total","available","page","page_available","virtual","virtual_available","extended")]
    m=Mem();m.length=ctypes.sizeof(m);k.GlobalMemoryStatusEx.argtypes=[ctypes.POINTER(Mem)]
    req(k.GlobalMemoryStatusEx(ctypes.byref(m)),"memory counters unavailable")
    return {"utc":now(),"processes":rows,"cpu_100ns":{"idle":val(a),"kernel":val(b),"user":val(c)},"memory":{"load_pct":m.load,"available":m.available,"total":m.total}}
def inspect_processes(rows,allowed,child=None,worker=None):
    own={child} if child else set()
    while True:
        expanded=own|{p["pid"] for p in rows if p["ppid"] in own}
        if expanded==own:break
        own=expanded
    names={p["pid"]:p["name"].lower().removesuffix(".exe") for p in rows}
    listeners={pid for pid,n in names.items() if n=="runner.listener"}
    req(listeners==set(allowed),"runner listener drift or concurrent runner")
    workers={pid for pid,n in names.items() if n=="runner.worker"}
    req(workers==({worker} if worker else set()),"unexpected Runner.Worker")
    blocked=re.compile(r"^(godot.*|g\+\+|gcc|cc1plus|cl|link|ld|collect2|as|scons|cmake|ninja|msbuild|llama.*|hermes.*|pair.*|capacity-.*|integrated-.*|rf1|rf2|pacman)$",re.I)
    req(not any(blocked.fullmatch(n) and pid not in own for pid,n in names.items()),"concurrent known workload")
class Guard:
    def __init__(self,window,out,lease):
        self.allowed=window["allowed_listener_pids"];self.out=out;self.lease=lease;self.lease_sha=sha(lease)
        self.controller=(window["controller_pid"],window["controller_created_100ns"])
        self.deadline=datetime.fromisoformat(window["expires_utc"].replace("Z","+00:00"))
        self.worker=None
        req(window["host"]=="DESKTOP-SAFGO15" and window["mode"] in ("local","action") and window["dispatch_suspended"] is True and window["services_stopped"] is True,"exclusive window receipt")
        req(window["operator_inventory_confirmed"] is True and os.environ.get("COMPUTERNAME")==window["host"],"operator host context")
        req(all(type(p) is int and p>0 for p in self.allowed) and len(set(self.allowed))==len(self.allowed),"unexpected listener list")
        if window["mode"]=="action":
            req(os.environ.get("GITHUB_ACTIONS")=="true" and os.environ.get("RUNNER_NAME")=="DESKTOP-SAFGO15-cpu-01" and os.environ.get("GITHUB_REPOSITORY")=="publiomcko-labs/sandbox_v2_mvp_godotVoxel" and os.environ.get("GITHUB_REF")=="refs/heads/exp/v3-reservoir-parcels","online runner identity")
            req(len(self.allowed) in (1,2),"online listener inventory")
            marker=json.loads((ROOT/"docs/diagnostics/evidence/RF2_BENCH_REQUEST.json").read_text(encoding="utf-8-sig"))
            req(marker=={"mode":"measure","nonce":window["nonce"],"prepared_head":window["head"]} and git("rev-parse","HEAD^")==window["head"] and git("rev-parse","HEAD")==os.environ.get("GITHUB_SHA"),"window/trigger binding")
            req(git("diff","--name-only","HEAD^","HEAD")=="docs/diagnostics/evidence/RF2_BENCH_REQUEST.json","unexpected trigger commit delta")
            rows=process_snapshot()["processes"];by={p["pid"]:p for p in rows}
            pid=os.getpid();chain=set()
            while pid in by and pid not in chain:
                chain.add(pid);pid=by[pid]["ppid"]
            workers=[p["pid"] for p in rows if p["name"].lower().removesuffix(".exe")=="runner.worker" and p["pid"] in chain]
            req(len(workers)==1 and window["executor_listener_pid"] in chain and window["executor_listener_pid"] in self.allowed,"worker ancestry")
            self.worker=workers[0]
        else:
            req(not os.environ.get("GITHUB_ACTIONS") and len(self.allowed)<=1 and git("rev-parse","HEAD")==window["head"],"local operator context")
    def sample(self,label,child=None):
        s=process_snapshot();s.update(label=label,child=child)
        with (self.out/"host-samples.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(s,separators=(",",":"))+"\n")
        req(self.lease.is_file() and sha(self.lease)==self.lease_sha and datetime.now(timezone.utc)<self.deadline,"window revoked or expired")
        req(any((p["pid"],p["created_100ns"])==self.controller for p in s["processes"]),"operator controller gone")
        inspect_processes(s["processes"],self.allowed,child,self.worker)

class Executor:
    def __init__(self,out,env,guard=None):
        self.out=out;self.env=env;self.guard=guard;self.rows=[]
    def run(self,label,args,phase,timeout):
        req(not any(r["label"]==label for r in self.rows),"duplicate command")
        log=self.out/(label+".log");t=time.monotonic();p=None
        row={"label":label,"phase":phase,"args":list(map(str,args)),"started_utc":now(),"status":"FAIL"}
        try:
            if self.guard:self.guard.sample(label+":pre")
            with log.open("xb") as f:
                p=subprocess.Popen(list(map(str,args)),cwd=ROOT,env=self.env,stdout=f,stderr=subprocess.STDOUT)
                if self.guard:self.guard.sample(label+":started",p.pid)
                while p.poll() is None:
                    if time.monotonic()-t>=timeout:raise RuntimeError("command timeout")
                    if self.guard:self.guard.sample(label+":during",p.pid)
                    try:p.wait(timeout=1)
                    except subprocess.TimeoutExpired:pass
                row["exit_code"]=p.returncode
            if self.guard:self.guard.sample(label+":post")
            req(p.returncode==0,"nonzero exit "+label)
            row["status"]="PASS"
        except BaseException as exc:
            row["error"]=str(exc)
            if p is not None and p.poll() is None:
                if os.name=="nt":subprocess.run(["taskkill","/PID",str(p.pid),"/T","/F"],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=30)
                else:p.kill()
                p.wait(timeout=30)
            raise
        finally:
            row["duration_s"]=time.monotonic()-t;row["ended_utc"]=now()
            if log.exists():row["log_sha256"]=sha(log)
            self.rows.append(row);write(self.out/"commands.json",self.rows)
        return log.read_text(encoding="utf-8",errors="strict")

def verify_source():
    req(git("diff","--name-only",SOURCE,"HEAD","--","native","tests","godot","third_party.lock")=="" and git("diff","--name-only","HEAD","--","native","tests","godot","scripts/ci-opt2")=="" ,"source drift")
    req(git("rev-parse",SOURCE+":.github/workflows/g21-relay-core.yml")=="eca3961ebcc39dca5bdaede62cf6318c050a9417","protocol blob mismatch")
    req(git("rev-parse","HEAD:.github/workflows/g21-relay-core.yml")=="eca3961ebcc39dca5bdaede62cf6318c050a9417","current protocol drift")
    for file,blob in FIXTURES.items():req(git("rev-parse",SOURCE+":tests/v3/"+file)==blob,"fixture blob mismatch")
    req(git("rev-parse",RF1+":native/src/fluids/rpl1_motion.hpp")=="c0819514698a4f67c7b555bb4300f5217eee441b" and git("rev-parse",SOURCE+":native/src/fluids/rpl1_motion.hpp")=="0eb6a92eb4149bf195431c5b457591c5d5e57b33","motion source mismatch")
    req(git("merge-base","--is-ancestor",SOURCE,"HEAD")=="","source ancestry")
    return git("rev-parse","HEAD")
def toolchain(out,mode):
    if os.name!="nt":
        req(mode=="contract","measurement requires Windows host");return dict(os.environ),["-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic"]
    if mode=="contract" or os.environ.get("GITHUB_ACTIONS")=="true":
        import ucrt64 as u
    else:
        import rf2_bench_ucrt64 as u
    u.OUT=out/"toolchain";u.OUT.mkdir()
    receipt={"mode":mode,"host":os.environ.get("COMPUTERNAME"),"runner":os.environ.get("RUNNER_NAME"),"result":"FAIL","network_install":False}
    try:
        env=u.admit(receipt);receipt["result"]="PASS";return env,FLAGS
    finally:write(u.OUT/"receipt.json",receipt)
def seal(out):
    files=sorted(p for p in out.rglob("*") if p.is_file() and p!=out/"SHA256SUMS")
    (out/"SHA256SUMS").write_text("".join(f"{sha(p)}  {p.relative_to(out).as_posix()}\n" for p in files),encoding="utf-8")
def selftest():
    s=schedule();req(len(s)==23 and len({x[0] for x in s})==23,"schedule length/identity")
    req(s[:2]==[("capacity-g19","capacity-g19",[]),("capacity-rf2","capacity-rf2",[])],"capacity order")
    for i in range(3):
        req([(x[1],x[2]) for x in s[2+7*i:9+7*i]]==[(f"integrated-{n}",a) for n in ("g20-2","g20-3","rf2") for a in (["2"],["2","motion"])]+[("integrated-g20-2",["5"])],"integrated order")
    req([pair_order(i) for i in range(1,5)]==[("rf1","rf2"),("rf2","rf1"),("rf1","rf2"),("rf2","rf1")],"AB/BA order")
    good=[{"pid":10,"ppid":0,"name":"Runner.Listener.exe"},{"pid":20,"ppid":0,"name":"g++.exe"},{"pid":21,"ppid":20,"name":"cc1plus.exe"}]
    inspect_processes(good,[10],20)
    inspect_processes(good+[{"pid":30,"ppid":10,"name":"Runner.Worker.exe"}],[10],20,30)
    for rows,allowed,child in [(good,[],20),(good,[10],None),(good+[{"pid":30,"ppid":10,"name":"Runner.Worker.exe"}],[10],20),(good+[{"pid":30,"ppid":0,"name":"Godot.exe"}],[10],20)]:
        try:inspect_processes(rows,allowed,child)
        except RuntimeError:continue
        raise RuntimeError("negative guard accepted")
    valid="G20_INTEGRATED_COMPARE mode=motion retention=2 ticks=1400 ledger=exact motion_ms=1 absorber_ms=0 consolidate_ms=0 total_ms=1"
    metrics(valid,"integrated",["2","motion"])
    for bad in (valid.replace("1400","640"),valid.replace("exact","fail"),valid.replace("motion_ms=1","motion_ms=nan"),valid+"\n"+valid):
        try:metrics(bad,"integrated",["2","motion"])
        except RuntimeError:continue
        raise RuntimeError("negative metric accepted")
    print("RF2_BENCH_CONTRACTS_PASS schedule=23 guard_negative=4 metric_negative=4 online_worker_positive=1",flush=True)
def main():
    ap=argparse.ArgumentParser();ap.add_argument("mode",choices=["contract","measure","selftest","seal"]);ap.add_argument("--out",type=Path);ap.add_argument("--window",type=Path);args=ap.parse_args()
    if args.mode=="selftest":selftest();return
    if args.mode=="seal":seal(args.out);return
    selftest();head=verify_source();out=args.out.resolve();out.mkdir(parents=True,exist_ok=False)
    receipt={"head":head,"source":SOURCE,"rf1":RF1,"mode":args.mode,"status":"FAIL","original_benchmarks":[],"pairs":[],"created_utc":now()}
    work=Path(tempfile.mkdtemp(prefix="rf2-bench-work-"));receipt["work_dir"]=str(work)
    guard=None
    try:
        if args.mode=="measure":
            req(os.name=="nt" and args.window is not None,"measurement restricted to verified physical window")
            window=json.loads(args.window.read_text(encoding="utf-8-sig"));guard=Guard(window,out,args.window);write(out/"window-consumed.json",window);guard.sample("admission:pre")
        env,flags=toolchain(out,args.mode)
        env.pop("RF_C123_TRACE_PATH",None)
        if guard:guard.sample("admission:post")
        exe=Executor(out,env,guard)
        gpp=shutil.which("g++",path=env.get("PATH"));req(gpp,"compiler absent")
        receipt["compiler"]=gpp;receipt["compiler_sha256"]=sha(Path(gpp));receipt["flags"]=flags
        receipt["fixture_sha256"]=sha(ROOT/"scripts/ci-opt2/rf2_bench_pair.cpp")
        with ExitStack() as stack:
            trees={}
            for name in (BASES if args.mode=="measure" else ("rf1","rf2")):
                d=work/name;git("worktree","add","--detach",d,BASES[name])
                stack.callback(git,"worktree","remove","--force",d)
                req(git("rev-parse","HEAD",cwd=d)==BASES[name],"worktree source mismatch");trees[name]=d
            binaries={}
            def compile_one(label,version,fixture):
                target=work/(label+(".exe" if os.name=="nt" else ""))
                exe.run("compile-"+label,[gpp,*flags,"-I",trees[version]/"native/src",fixture,"-o",target],"compile",1800)
                binaries[label]=target
                receipt.setdefault("binaries",{})[label]={"sha256":sha(target),"source":BASES[version],"fixture_sha256":sha(fixture)}
            if args.mode=="measure":
                f=trees["rf2"]/"tests/v3"
                for n in ("g19","rf2"):compile_one("capacity-"+n,n,f/"benchmark_g20_capacity.cpp")
                for n in ("g20-2","g20-3","rf2"):compile_one("integrated-"+n,n,f/"benchmark_g20_integrated.cpp")
                for label,binary,argv in schedule():
                    data=exe.run(label,[binaries[binary],*argv],"benchmark",600)
                    receipt["original_benchmarks"].append({"label":label,"metrics":metrics(data,label.split("-")[0],argv)})
                    write(out/"result.json",receipt)
            for n in ("rf1","rf2"):compile_one("pair-"+n,n,ROOT/"scripts/ci-opt2/rf2_bench_pair.cpp")
            for i in range(1,PAIRS+1 if args.mode=="measure" else 2):
                logs={}
                for n in pair_order(i):logs[n]=exe.run(f"pair-{i}-{n}",[binaries["pair-"+n],args.mode],"paired" if args.mode=="measure" else "contract",600)
                p=compare_pair(logs["rf1"],logs["rf2"],args.mode=="measure");p.update(round=i,order=pair_order(i))
                receipt["pairs"].append(p);write(out/"result.json",receipt)
                if i==1:
                    # Reject malformed real fixture output, without reexecuting it.
                    for bad in (logs["rf2"].replace("RF2_PAIR_COMPLETE",""),logs["rf2"].replace("STATE 1 0 ","STATE 1 1 ",1),logs["rf2"].replace("STATE 1 0 ","STATE 1 0 altered ",1)):
                        try:compare_pair(logs["rf1"],bad,args.mode=="measure")
                        except RuntimeError:continue
                        raise RuntimeError("negative pair contract accepted")
            if args.mode=="measure":
                receipt["paired_summary"]={}
                for a in AMOUNTS:
                    ratios=[p["rf1"][a]["ns"]/p["rf2"][a]["ns"] for p in receipt["pairs"]]
                    receipt["paired_summary"][a]={"median_speed_ratio":statistics.median(ratios),"min":min(ratios),"max":max(ratios),"ratios":ratios,"rf1_median_ns":statistics.median(p["rf1"][a]["ns"] for p in receipt["pairs"]),"rf2_median_ns":statistics.median(p["rf2"][a]["ns"] for p in receipt["pairs"])}
            receipt["status"]="MEASURED_AWAITING_INDEPENDENT_REVIEW" if args.mode=="measure" else "CONTRACT_PASS_NO_TIMING"
        if guard:guard.sample("measurement:post")
    except BaseException as exc:
        receipt["status"]="FAIL";receipt["error"]=str(exc);raise
    finally:
        receipt["finished_utc"]=now();write(out/"result.json",receipt);seal(out)
        # No removal of logs or binaries on failure; worktrees are removed by ExitStack.
        if receipt["status"]!="FAIL":shutil.rmtree(work)
    print("RF2_BENCH",receipt["status"],flush=True)
if __name__=="__main__":main()
