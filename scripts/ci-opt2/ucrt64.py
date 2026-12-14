"""CI-OPT-2 persistent Windows UCRT64 admission. No install, update or downloads.
Each assigned GCC job must independently prove its own service-account access.
"""
import hashlib,json,os,re,shutil,subprocess,sys,tempfile,time
from pathlib import Path

ROOTS=(r"C:\ProgramData\SandboxV3CI\msys64",r"C:\msys64",r"C:\tools\msys64")
PREFIX="mingw-w64-ucrt-x86_64-"
# Exact R3 combination validated by the local Codex on all three services.
# R2's r598 family was merely observed during failed provisioning, not qualified.
# Reject mixed or arbitrary releases and MSVCRT compilers.
PINS={"gcc":"16.2.0-7","cc-libs":"16.2.0-7","libgcc":"16.2.0-7",
      "libstdc++":"16.2.0-7","binutils":"2.47-5",
      "crt":"14.0.0.r777.g38da246f8-2","headers":"14.0.0.r777.g38da246f8-2",
      "libwinpthread":"14.0.0.r777.g38da246f8-2","winpthreads":"14.0.0.r777.g38da246f8-2"}
REQUIRED=("gcc","cc-libs","libgcc","libstdc++","binutils","crt","headers",
          "libwinpthread","winpthreads","gmp","isl","mpc","mpfr","zlib","zstd",
          "libiconv","gettext-runtime","windows-default-manifest")
FLAGS=["-Wa,-mbig-obj","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic","-I","native/src"]
OUT=Path("ci-opt2-toolchain")
def req(c,m):
    if not c:raise RuntimeError(m)
def validate_packages(v):
    req(set(v)=={PREFIX+x for x in REQUIRED},"incomplete or unexpected package inventory")
    for name,expected in PINS.items():
        req(v[PREFIX+name]==expected,"package version mismatch "+name+": "+v[PREFIX+name])
def sha(p):
    h=hashlib.sha256()
    with p.open("rb") as f:
        for b in iter(lambda:f.read(1048576),b""):h.update(b)
    return h.hexdigest()
def inside(p,root):
    return p.resolve().is_relative_to(root.resolve())
def cmd(args,env,timeout=120,input=None):
    p=subprocess.run([str(x) for x in args],input=input,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,timeout=timeout)
    data=p.stdout.decode("utf-8",errors="replace")
    req(p.returncode==0,"command failed "+str(args[0])+": "+data[-6000:])
    return data
def candidates():
    explicit=os.environ.get("CI_OPT2_UCRT64_ROOT","").strip()
    # An explicit operator setting takes precedence; never search personal
    # profiles, temporary action installations or another runner's workspace.
    return [Path(explicit)] if explicit else [Path(x) for x in ROOTS]
def select_root():
    for p in candidates():
        if not p.is_absolute() or p.drive.upper()!="C:":continue
        root=p.resolve()
        if any(inside(root,Path(x)) for x in (r"C:\Users",r"C:\actions-runners",r"C:\Windows\Temp")):continue
        if any(inside(root,Path(os.environ[k])) for k in ("RUNNER_TEMP","GITHUB_WORKSPACE","TEMP","TMP") if os.environ.get(k)):continue
        if (root/"ucrt64/bin/g++.exe").is_file() and (root/"usr/bin/pacman.exe").is_file():
            return root
    raise RuntimeError("PERSISTENT_UCRT64_MISSING: operator must provision approved machine-readable root; no download fallback")
def tool_path(name,root,env):
    p=Path(shutil.which(name,path=env["PATH"]) or "")
    req(p.is_file() and inside(p,root/"ucrt64"),"wrong tool path "+name)
    return p.resolve()
def admit(receipt):
    req(os.name=="nt" and os.environ.get("RUNNER_OS")=="Windows" and re.fullmatch(r"DESKTOP-SAFGO15-cpu-0[123]",os.environ.get("RUNNER_NAME","")),"wrong runner")
    root=select_root();receipt["root"]=str(root)
    req(not (root/"var/lib/pacman/db.lck").exists(),"MSYS2 package database locked")
    bin_dir=root/"ucrt64/bin";usr=root/"usr/bin"
    env=dict(os.environ)
    # Avoid inherited foreign compiler/include/library search roots.
    for key in ("GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH"):
        req(not env.get(key),"unexpected compiler override "+key)
    old=[p for p in env.get("PATH","").split(os.pathsep) if p and not re.search(r"(?i)(?:msys64|mingw64|ucrt64|[\\/]usr[\\/]bin)(?:[\\/]|$)",p)]
    env["PATH"]=os.pathsep.join([str(bin_dir)]+old);env["MSYSTEM"]="UCRT64"
    env["LC_ALL"]="C";env["LANG"]="C"
    pacenv=dict(env);pacenv["PATH"]=os.pathsep.join([str(usr),str(bin_dir)]+old)
    pacenv["MSYS2_PATH_TYPE"]="inherit";pacenv["MSYSTEM_PREFIX"]="/ucrt64"
    pac=root/"usr/bin/pacman.exe";packages=[PREFIX+x for x in REQUIRED]
    # Local package database queries ONLY. No -S/-Sy/-Syu, no keyring changes.
    versions=cmd([pac,"-Q",*packages],pacenv,timeout=60)
    v=dict(line.split(None,1) for line in versions.splitlines() if line.strip())
    req(set(v)==set(packages),"incomplete package inventory")
    receipt["packages"]=v
    validate_packages(v)
    integrity=cmd([pac,"-Qkk",*packages],pacenv,timeout=360)
    (OUT/"package-integrity.txt").write_text(integrity,encoding="utf-8")
    for name in packages:
        req(re.search(r"(?m)^"+re.escape(name)+r": \d+ total files, 0 altered files\s*$",integrity) is not None,"package integrity not clean: "+name)
    receipt["integrity_sha256"]=sha(OUT/"package-integrity.txt")
    gpp=tool_path("g++.exe",root,env);objdump=tool_path("objdump.exe",root,env)
    target=cmd([gpp,"-dumpmachine"],env).strip()
    version=cmd([gpp,"-dumpfullversion"],env).strip()
    req(target=="x86_64-w64-mingw32" and version=="16.2.0","wrong GCC version or target")
    receipt.update(target=target,gcc_version=version,gcc_banner=cmd([gpp,"--version"],env).splitlines()[0])
    binaries={"g++":gpp,"objdump":objdump}
    for name in ("cc1plus","as","ld","collect2"):
        raw=cmd([gpp,"-print-prog-name="+name],env).strip()
        p=Path(raw)
        if not p.is_file():p=Path(shutil.which(raw,path=env["PATH"]) or "")
        req(p.is_file() and inside(p,root/"ucrt64"),"foreign or missing GCC subtool "+name)
        binaries[name]=p.resolve()
    for name in ("libstdc++.a","libgcc.a"):
        p=Path(cmd([gpp,"-print-file-name="+name],env).strip())
        req(p.is_file() and inside(p,root/"ucrt64"),"foreign or missing GCC library "+name)
        binaries[name]=p.resolve()
    for name in ("libstdc++-6.dll","libgcc_s_seh-1.dll","libwinpthread-1.dll"):
        p=bin_dir/name;req(p.is_file(),"missing runtime "+name);binaries[name]=p
    receipt["files"]={name:{"path":str(p),"sha256":sha(p)} for name,p in binaries.items()}
    with tempfile.TemporaryDirectory(prefix="ci-opt2-ucrt64-") as work:
        p=Path(work);src=p/"probe.cpp";exe=p/"probe.exe"
        src.write_text('#include <concepts>\n#include <iostream>\n#include <vector>\nstatic_assert(std::integral<int>);\nint main(){std::vector<int> v{20,22};std::cout << "UCRT64_CXX20_PASS " << v[0]+v[1] << "\\n";}\n',encoding="ascii")
        cmd([gpp,*FLAGS,src,"-o",exe],env,timeout=120)
        imports=cmd([objdump,"-p",exe],env)
        dlls=re.findall(r"(?im)^\s*DLL Name:\s*(\S+)",imports)
        req(any(x.lower()=="ucrtbase.dll" or x.lower().startswith("api-ms-win-crt-") for x in dlls),"probe is not UCRT")
        req(not any(x.lower()=="msys-2.0.dll" for x in dlls),"MSYS runtime executable forbidden")
        req(cmd([exe],env,timeout=30).strip()=="UCRT64_CXX20_PASS 42","C++20 compile/link/run failed")
        receipt["probe"]={"flags":FLAGS,"exe_sha256":sha(exe),"imports":dlls,"result":"PASS"}
    req(not (root/"var/lib/pacman/db.lck").exists(),"package database changed/locked")
    return env
def main():
    OUT.mkdir(exist_ok=False)
    start=time.monotonic()
    receipt={"runner":os.environ.get("RUNNER_NAME"),"head":os.environ.get("GITHUB_SHA"),
             "run":os.environ.get("GITHUB_RUN_ID"),"attempt":os.environ.get("GITHUB_RUN_ATTEMPT"),
             "job_name":os.environ.get("CI_OPT2_JOB_NAME"),"result":"FAIL","network_install":False}
    try:
        env=admit(receipt);receipt["result"]="PASS"
    except Exception as exc:
        receipt["error"]=str(exc);raise
    finally:
        receipt["duration_s"]=round(time.monotonic()-start,3)
        (OUT/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8")
        print("CI_OPT2_PERSISTENT_UCRT64",receipt["result"],receipt.get("root",""),receipt["duration_s"],flush=True)
    if "--check-only" not in sys.argv:
        # Native Windows Python/Git; no MSYS argument conversion and no pacman
        # subprocess during actual regression execution. execute.py unchanged.
        raise SystemExit(subprocess.call([sys.executable,"scripts/ci-opt2/execute.py"],env=env))
if __name__=="__main__":main()
