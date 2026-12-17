#!/usr/bin/env python3
"""Check whether the CI-selected negotiated-boundary failure exists at task base."""
import hashlib,json,os,re,subprocess,tempfile,time
from pathlib import Path

ROOT=Path(__file__).resolve().parents[6]
OUT=Path(__file__).resolve().parent/"ci-opt2-baseline"
GCC=Path(r"C:\msys64\ucrt64\bin\g++.exe")
VS=Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat")
BASE="3c1aecdcfa6925216c8a99cbc097172500cb0b40"
SOURCE="tests/v3/test_g21_negotiated_boundary.cpp"

def sha(p:Path)->str:return hashlib.sha256(p.read_bytes()).hexdigest()
def main()->None:
    OUT.mkdir(parents=True,exist_ok=True)
    batch=OUT/"load-vsdevcmd.cmd"
    batch.write_bytes(("@echo off\r\ncall \""+str(VS)+"\" -arch=x64 -host_arch=x64 >nul\r\nif errorlevel 1 exit /b 1\r\nset\r\n").encode("ascii"))
    init=subprocess.run(["cmd.exe","/d","/c",str(batch)],capture_output=True,text=True)
    if init.returncode:raise RuntimeError("VsDevCmd failed")
    msvc=dict(os.environ)
    for line in init.stdout.splitlines():
        k,sep,v=line.partition("=")
        if sep:msvc[k]=v
    msvc["Platform"]="x64"
    cl=Path(msvc["VCToolsInstallDir"])/"bin/Hostx64/x64/cl.exe"
    gcc=dict(os.environ);gcc["PATH"]=str(GCC.parent)+os.pathsep+str(GCC.parent.parent/"usr/bin")+os.pathsep+gcc["PATH"]
    gcc.update(MSYSTEM="UCRT64",MSYS2_PATH_TYPE="inherit")
    results=[]
    with tempfile.TemporaryDirectory(prefix="rf22-negotiated-base-") as tmp:
        tree=Path(tmp)/"base"
        add=subprocess.run(["git","worktree","add","--detach",str(tree),BASE],cwd=ROOT,capture_output=True,text=True)
        if add.returncode:raise RuntimeError("base worktree add failed: "+add.stderr)
        try:
            for compiler,env in (("gcc",gcc),("msvc",msvc)):
                exe=Path(tmp)/(compiler+"-base.exe");obj=Path(tmp)/(compiler+"-base.obj")
                if compiler=="gcc":
                    cmd=[str(GCC),"-Wa,-mbig-obj","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic","-I",str(tree/"native/src"),str(tree/SOURCE),"-o",str(exe)]
                else:
                    cmd=[str(cl),"/nologo","/bigobj","/O2","/std:c++20","/EHsc","/W4","/WX","/I",str(tree/"native/src"),str(tree/SOURCE),"/Fe:"+str(exe),"/Fo:"+str(obj)]
                c=subprocess.run(cmd,cwd=tree,env=env,capture_output=True,text=True)
                (OUT/(compiler+"-compile.log")).write_text(c.stdout+c.stderr,encoding="utf-8",newline="\n")
                if c.returncode:raise RuntimeError(compiler+" base compile failed")
                r=subprocess.run([str(exe)],cwd=tree,env=env,capture_output=True,text=True)
                output=r.stdout+r.stderr
                (OUT/(compiler+"-run.log")).write_text(output,encoding="utf-8",newline="\n")
                reproduced=(r.returncode!=0 and "G21_NEGOTIATED_FLOW_TRACE" in output and bool(re.search(r"Assertion failed:.*live\.residual-accumulated",output)))
                results.append({"compiler":compiler,"base":BASE,"source_sha256":sha(tree/SOURCE),"compile_exit":c.returncode,"run_exit":r.returncode,"expected_residual_assertion_reproduced":reproduced,"status":"PASS_BASELINE_FAILURE_REPRODUCED" if reproduced else "FAIL"})
        finally:
            subprocess.run(["git","worktree","remove","--force",str(tree)],cwd=ROOT,capture_output=True,text=True)
    receipt={"schema":"ci-opt2-negotiated-boundary-base-control-v1","base":BASE,"results":results,"status":"PASS" if all(r["status"]=="PASS_BASELINE_FAILURE_REPRODUCED" for r in results) else "FAIL"}
    (OUT/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8",newline="\n")
    print(json.dumps(receipt,indent=2))
    if receipt["status"]!="PASS":raise RuntimeError("baseline did not reproduce negotiated-boundary failure")

if __name__=="__main__":main()
