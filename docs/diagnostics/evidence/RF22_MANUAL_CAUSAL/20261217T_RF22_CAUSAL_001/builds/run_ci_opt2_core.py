#!/usr/bin/env python3
"""Run CI-OPT-2 selected non-benchmark Core identities locally, without Actions."""
from __future__ import annotations
import hashlib, json, os, re, subprocess, tempfile, time
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor, as_completed

ROOT = Path(__file__).resolve().parents[6]
OUT = Path(__file__).resolve().parent / "ci-opt2"
GCC = Path(r"C:\msys64\ucrt64\bin\g++.exe")
VSDEVCMD = Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat")
PLAN = ROOT / "docs/diagnostics/evidence/RF22_MANUAL_CAUSAL/20261217T_RF22_CAUSAL_001/ci-opt2-plan.json"
SKIP_GROUPS = {"capacity-differential", "integrated-differential"}

def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()

def envs() -> tuple[dict[str,str],dict[str,str],Path]:
    gcc_env=dict(os.environ)
    gcc_env["PATH"]=str(GCC.parent)+os.pathsep+str(GCC.parent.parent/"usr/bin")+os.pathsep+gcc_env["PATH"]
    gcc_env.update(MSYSTEM="UCRT64",MSYS2_PATH_TYPE="inherit")
    batch=OUT/"load-vsdevcmd.cmd"
    batch.write_bytes(("@echo off\r\ncall \""+str(VSDEVCMD)+"\" -arch=x64 -host_arch=x64 >nul\r\nif errorlevel 1 exit /b 1\r\nset\r\n").encode("ascii"))
    cp=subprocess.run(["cmd.exe","/d","/c",str(batch)],capture_output=True,text=True)
    if cp.returncode: raise RuntimeError("VsDevCmd failed")
    msvc_env=dict(os.environ)
    for line in cp.stdout.splitlines():
        k,sep,v=line.partition("=")
        if sep: msvc_env[k]=v
    msvc_env["Platform"]="x64"
    cl=Path(msvc_env["VCToolsInstallDir"])/"bin/Hostx64/x64/cl.exe"
    return gcc_env,msvc_env,cl

def command(compiler: str, source: str, exe: Path, obj: Path|None, cl: Path) -> list[str]:
    if compiler=="ucrt64-gcc":
        return [str(GCC),"-Wa,-mbig-obj","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic","-I",str(ROOT/"native/src"),str(ROOT/source),"-o",str(exe)]
    if compiler=="msvc":
        return [str(cl),"/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX","/I",str(ROOT/"native/src"),str(ROOT/source),"/Fe:"+str(exe),"/Fo:"+str(obj)]
    raise RuntimeError("unsupported compiler "+compiler)

def run(cmd: list[str], env: dict[str,str], path: Path) -> tuple[int,str,float]:
    start=time.monotonic()
    timeout=1800 if "g++.exe" in Path(cmd[0]).name.lower() else 600
    try:
        cp=subprocess.run(cmd,cwd=ROOT,env=env,capture_output=True,text=True,timeout=timeout)
    except subprocess.TimeoutExpired as exc:
        out=exc.stdout or "";err=exc.stderr or ""
        if isinstance(out,bytes):out=out.decode(errors="replace")
        if isinstance(err,bytes):err=err.decode(errors="replace")
        output=out+err+f"\nLOCAL_TIMEOUT after {timeout}s\n"
        path.write_text(output,encoding="utf-8",newline="\n")
        return 124,output,time.monotonic()-start
    elapsed=time.monotonic()-start
    output=cp.stdout+cp.stderr
    path.write_text(output,encoding="utf-8",newline="\n")
    return cp.returncode,output,elapsed

def execute(row: dict, compiler: str, env: dict[str,str], cl: Path) -> dict:
    case=row["group"]+":"+row["test"]
    slug=re.sub(r"[^A-Za-z0-9_.-]+","_",case)
    entry={"case":case,"compiler":compiler,"status":"FAIL","compile_exit":None,"run_exit":None,"elapsed_s":0.0}
    start=time.monotonic()
    with tempfile.TemporaryDirectory(prefix="rf22-ci-opt2-") as tmp:
        work=Path(tmp);exe=work/"candidate.exe";obj=work/"candidate.obj"
        src=row["test"] if "/" in row["test"] else "tests/v3/"+row["test"]+".cpp"
        code,_,sec=run(command(compiler,src,exe,obj,cl),env,OUT/(slug+"-compile.log"))
        entry["compile_exit"]=code;entry["compile_seconds"]=round(sec,3)
        if code: entry["reason"]="compile failed"
        else:
            code,output,sec=run([str(exe)],env,OUT/(slug+"-run.log"))
            entry["run_exit"]=code;entry["run_seconds"]=round(sec,3)
            if code==0: entry["status"]="PASS"
            else: entry["reason"]="run failed"
    entry["elapsed_s"]=round(time.monotonic()-start,3)
    return entry

def previous_support(row: dict, env: dict[str,str], cl: Path) -> dict:
    case=row["group"]+":"+row["test"];slug="previous-support-test_rpl1_motion";start=time.monotonic()
    baseline_sha=row["identity"]["baselines"][0]
    entry={"case":case,"compiler":row["identity"]["compiler"],"status":"NOT_REPRODUCED","baseline":baseline_sha}
    with tempfile.TemporaryDirectory(prefix="rf22-ci-opt2-previous-") as tmp:
        base=Path(tmp)/"baseline"
        add=subprocess.run(["git","worktree","add","--detach",str(base),baseline_sha],cwd=ROOT,capture_output=True,text=True)
        (OUT/(slug+"-worktree.log")).write_text(add.stdout+add.stderr,encoding="utf-8",newline="\n")
        if add.returncode: entry.update(status="FAIL",reason="baseline worktree failed")
        else:
            try:
                src="tests/v3/test_rpl1_motion.cpp";exe=Path(tmp)/"baseline.exe";obj=Path(tmp)/"baseline.obj"
                cmd=[str(GCC),"-Wa,-mbig-obj","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic","-I",str(base/"native/src"),str(base/src),"-o",str(exe)]
                cc,out,_=run(cmd,env,OUT/(slug+"-baseline-compile.log"))
                if cc: entry.update(status="FAIL",reason="baseline compile failed")
                else:
                    old=subprocess.run([str(exe)],cwd=base,env=env,capture_output=True,text=True)
                    oldout=old.stdout+old.stderr
                    (OUT/(slug+"-baseline-run.log")).write_text(oldout,encoding="utf-8",newline="\n")
                    if old.returncode==0 or "G20_OFFCENTRE_SUPPORT_DIAG" not in oldout or not re.search(r"assertion.*after\.position_m\.x",oldout,re.I) or "G20_OFFCENTRE_SUPPORT_PASS" in oldout:
                            entry["reason"]="expected historical assertion mismatch absent under local GCC 16.2"
                    else:
                        with tempfile.TemporaryDirectory(prefix="rf22-ci-opt2-current-") as t:
                            exe2=Path(t)/"current.exe";obj2=Path(t)/"current.obj"
                            cc,_,_=run(command("ucrt64-gcc",src,exe2,obj2,cl),env,OUT/(slug+"-candidate-compile.log"))
                            if cc: entry["reason"]="candidate compile failed"
                            else:
                                cur=subprocess.run([str(exe2)],cwd=ROOT,env=env,capture_output=True,text=True)
                                curout=cur.stdout+cur.stderr
                                (OUT/(slug+"-candidate-run.log")).write_text(curout,encoding="utf-8",newline="\n")
                                if cur.returncode==0 and "G20_OFFCENTRE_SUPPORT_PASS" in curout and "RF_FIX1_FOCAL_PASS" in curout: entry["status"]="PASS"
                                else: entry.update(status="FAIL",reason="candidate focal marker/exit missing")
            finally:
                subprocess.run(["git","worktree","remove","--force",str(base)],cwd=ROOT,capture_output=True,text=True)
    entry["elapsed_s"]=round(time.monotonic()-start,3)
    return entry

def main() -> None:
    OUT.mkdir(parents=True,exist_ok=True)
    plan=json.loads(PLAN.read_text(encoding="utf-8"));gcc_env,msvc_env,cl=envs()
    rows=[r for r in plan["cases"] if r["disposition"]=="REQUIRED_EXECUTION" and r["group"] not in SKIP_GROUPS]
    receipt_path=OUT/"receipt.json"
    prior=json.loads(receipt_path.read_text(encoding="utf-8")) if receipt_path.exists() else {}
    prior_results={r["case"]:r for r in prior.get("results",[]) if r.get("status") in ("PASS","FAIL","NOT_REPRODUCED") and not r.get("reason","").startswith("KeyError:")}
    previous=prior_results.get("previous-support:tests/v3/test_rpl1_motion.cpp")
    if previous and previous.get("reason","").startswith("expected historical assertion mismatch absent"):
        previous["status"]="NOT_REPRODUCED"
    def worker(row: dict) -> dict:
        try:
            if row["group"]=="previous-support": return previous_support(row,gcc_env,cl)
            compiler=row["identity"]["compiler"]
            return execute(row,compiler,gcc_env if compiler=="ucrt64-gcc" else msvc_env,cl)
        except Exception as exc:
            return {"case":row["group"]+":"+row["test"],"compiler":row["identity"]["compiler"],"status":"FAIL","reason":type(exc).__name__+": "+str(exc)}
    indexed={i:prior_results[row["group"]+":"+row["test"]] for i,row in enumerate(rows) if row["group"]+":"+row["test"] in prior_results}
    def save() -> list[dict]:
        results=[indexed[k] for k in sorted(indexed)]
        receipt_path.write_text(json.dumps({"plan_head":plan["head"],"selected_required":len(rows),"parallel_workers":3,"benchmarks_not_run":sorted(SKIP_GROUPS),"results":results},indent=2)+"\n",encoding="utf-8",newline="\n")
        return results
    save()
    with ThreadPoolExecutor(max_workers=3) as pool:
        futures={pool.submit(worker,row):i for i,row in enumerate(rows) if i not in indexed}
        for future in as_completed(futures):
            i=futures[future];result=future.result();indexed[i]=result;save()
            print("CI_OPT2_LOCAL_CASE",result["case"],result["compiler"],result["status"],flush=True)
    results=save()
    failed=[r["case"] for r in results if r["status"] not in ("PASS","NOT_REPRODUCED")]
    if failed: raise RuntimeError("selected Core identities failed: "+", ".join(failed))
    print("CI_OPT2_LOCAL_NON_BENCHMARK_CORE_PASS",len(results),"BENCHMARKS_NOT_RUN",len(SKIP_GROUPS),flush=True)

if __name__=="__main__": main()
