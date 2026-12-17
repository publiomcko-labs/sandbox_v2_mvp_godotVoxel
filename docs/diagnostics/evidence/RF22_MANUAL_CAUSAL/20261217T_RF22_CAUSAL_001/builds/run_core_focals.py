#!/usr/bin/env python3
"""Run the directly affected RF22A/RF22B Core focals under GCC and MSVC."""
from __future__ import annotations

import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[6]
OUT = Path(__file__).resolve().parent
GCC = Path(r"C:\msys64\ucrt64\bin\g++.exe")
MSVC = Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat")
FIXTURES = {
    "rf22a": (ROOT / "scripts/ci-opt2/rf22a_closure_focal.cpp", "RF22A_FUNCTIONAL_CONTROLS_PASS", False),
    "rf22b": (ROOT / "scripts/ci-opt2/rf22b_implementation_focal.cpp", "RF22B_DIFFERENTIAL_COMPLETE", True),
}


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run_case(compiler: str, name: str, source: Path, marker: str, candidate: bool,
             env: dict[str, str], msvc_exe: Path) -> dict:
    exe = Path(os.environ["TEMP"]) / f"rf22-causal-{name}-{compiler}.exe"
    obj = exe.with_suffix(".obj")
    if compiler == "gcc":
        cmd = [str(GCC), "-std=c++20", "-O2", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
               "-I", str(ROOT / "native/src")]
        if candidate:
            cmd.append("-DRF22B_CANDIDATE")
        cmd.extend([str(source), "-o", str(exe)])
    else:
        # C4459 is a pre-existing fixture/header name shadow in the standalone
        # test harness; keep all other /W4 warnings fatal.
        cmd = [str(msvc_exe), "/nologo", "/bigobj", "/O2", "/std:c++20", "/EHsc", "/W4", "/WX", "/wd4459",
               "/I", str(ROOT / "native/src")]
        if candidate:
            cmd.append("/DRF22B_CANDIDATE")
        cmd.extend([str(source), "/Fe:" + str(exe), "/Fo:" + str(obj)])
    cp = subprocess.run(cmd, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    (OUT / f"{name}-{compiler}-compile.log").write_text(cp.stdout, encoding="utf-8")
    if cp.returncode:
        raise RuntimeError(f"{name}/{compiler} compile failed ({cp.returncode})")
    rp = subprocess.run([str(exe)], cwd=ROOT, env=env, stdout=subprocess.PIPE,
                        stderr=subprocess.STDOUT, text=True)
    (OUT / f"{name}-{compiler}-run.log").write_text(rp.stdout, encoding="utf-8")
    if rp.returncode or marker not in rp.stdout:
        raise RuntimeError(f"{name}/{compiler} run failed ({rp.returncode})")
    if candidate and "FIRST 40" not in rp.stdout:
        raise RuntimeError(f"{name}/{compiler} candidate control clock missing")
    return {"case": name, "compiler": compiler, "source_sha256": digest(source),
            "compile_exit": cp.returncode, "run_exit": rp.returncode,
            "exe_sha256": digest(exe), "marker": marker, "status": "PASS"}


def main() -> None:
    only = sys.argv[1] if len(sys.argv) > 1 else "all"
    if only not in ("all", "gcc", "msvc"):
        raise RuntimeError("use all, gcc, or msvc")
    gcc_env = dict(os.environ)
    gcc_env["PATH"] = str(GCC.parent) + os.pathsep + str(GCC.parent.parent / "usr/bin") + os.pathsep + gcc_env["PATH"]
    gcc_env.update(MSYSTEM="UCRT64", MSYS2_PATH_TYPE="inherit")
    batch = OUT / "load-vsdevcmd.cmd"
    batch.write_text('@echo off\r\ncall "' + str(MSVC) + '" -arch=x64 -host_arch=x64 >nul\r\n'
                     'if errorlevel 1 exit /b 1\r\nset\r\n', encoding="ascii")
    cmd = subprocess.run(["cmd.exe", "/d", "/c", str(batch)], cwd=ROOT,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if cmd.returncode:
        raise RuntimeError("VsDevCmd failed")
    msvc_env = dict(os.environ)
    for line in cmd.stdout.splitlines():
        key, sep, value = line.partition("=")
        if sep and key:
            msvc_env[key] = value
    msvc_env["Platform"] = "x64"
    msvc_exe = Path(msvc_env["VCToolsInstallDir"]) / "bin/Hostx64/x64/cl.exe"
    results = []
    for compiler, env in (("gcc", gcc_env), ("msvc", msvc_env)):
        if only not in ("all", compiler):
            continue
        for name, (source, marker, candidate) in FIXTURES.items():
            results.append(run_case(compiler, name, source, marker, candidate, env, msvc_exe))
    result = {"schema": "sandbox-v3-rf22-core-focals-v1", "status": "PASS",
              "runtime_instrumentation_only": True, "results": results,
              "compiler_sha256": {"g++": digest(GCC),
                                  "cl.exe": digest(msvc_exe)}}
    (OUT / "core-focals-receipt.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
