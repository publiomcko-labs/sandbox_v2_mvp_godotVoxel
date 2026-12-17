from __future__ import annotations

import hashlib
import json
import os
import pathlib
import subprocess
import sys
import time
import ctypes
from ctypes import wintypes as w

RUN = pathlib.Path(__file__).resolve().parents[1]
VERSION = sys.argv[1] if len(sys.argv) > 1 else "V"
PREFLIGHT_ONLY = sys.argv[2] if len(sys.argv) > 2 else "1"
LABEL = sys.argv[3] if len(sys.argv) > 3 else f"microparcel-{VERSION.lower()}-preflight"
ADAPT_ROUND = sys.argv[4] if len(sys.argv) > 4 else "3"
PROJECT = RUN / "projects" / VERSION
OUT = RUN / "geometry" / LABEL
WORLD = RUN / "worlds" / LABEL
ENGINE = pathlib.Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI" / "native-v1" / "production-e71fb312e9f32011275dfb5c" / ".tools" / "godot.exe"
OUT.mkdir(parents=True, exist_ok=True)
WORLD.mkdir(parents=True, exist_ok=True)

env = os.environ.copy()
env.update(
    V3_MOD_ROOT=str(WORLD / "mods"),
    V3_WORLD_ROOT=str(WORLD / "world"),
    V3_WORLD_ID="rf22de_95_edit_paired",
    V3_WORLD_SEED="20261119",
    V3_GEOLOGY_PROFILE="earth:temperate",
    V3_CAVE_PROFILE="karst:natural",
    V3_CAVE_SPAWN="90,22,20",
    RF22B_MODE="baseline" if VERSION == "R" else "candidate",
    RF22_ADAPT_ROUND=ADAPT_ROUND,
    RF22_PREFLIGHT_ONLY=PREFLIGHT_ONLY,
    RF22B_NATIVE_REPORT=str(OUT / "report.json"),
)
env.pop("RF22B_NATIVE_TRACE_PATH", None)
for key in ("R9_G2A", "R9_G2B", "R9_G2C", "R9_G2D", "R9_G2E", "R9_G2F"):
    env.pop(key, None)

args = [str(ENGINE), "--path", str(PROJECT), "--rendering-method", "gl_compatibility", "--script", "res://tests/rf22_native_geometry_adaptation.gd"]

def loaded_native_module(pid: int) -> str | None:
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    psapi = ctypes.WinDLL("psapi", use_last_error=True)
    kernel.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
    kernel.OpenProcess.restype = w.HANDLE
    kernel.CloseHandle.argtypes = [w.HANDLE]
    psapi.EnumProcessModules.argtypes = [w.HANDLE, ctypes.POINTER(w.HMODULE), w.DWORD, ctypes.POINTER(w.DWORD)]
    psapi.GetModuleFileNameExW.argtypes = [w.HANDLE, w.HMODULE, w.LPWSTR, w.DWORD]
    handle = kernel.OpenProcess(0x0410, False, pid)
    if not handle:
        return None
    try:
        modules = (w.HMODULE * 2048)()
        needed = w.DWORD()
        if not psapi.EnumProcessModules(handle, modules, ctypes.sizeof(modules), ctypes.byref(needed)):
            return None
        count = min(needed.value // ctypes.sizeof(w.HMODULE), len(modules))
        for index in range(count):
            path = ctypes.create_unicode_buffer(32768)
            if psapi.GetModuleFileNameExW(handle, modules[index], path, len(path)) and path.value.lower().endswith("sandbox_native.windows.template_debug.x86_64.dll"):
                return path.value
        return None
    finally:
        kernel.CloseHandle(handle)

with (OUT / "stdout.log").open("w", encoding="utf-8") as stdout, (OUT / "stderr.log").open("w", encoding="utf-8") as stderr:
    proc = subprocess.Popen(args, cwd=PROJECT, env=env, stdout=stdout, stderr=stderr, creationflags=0x08000000)
    module_path = None
    created_100ns = None
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline and proc.poll() is None:
        module_path = loaded_native_module(proc.pid)
        if module_path:
            break
        time.sleep(0.05)
    code = proc.wait()

dll = PROJECT / "bin" / "sandbox_native.windows.template_debug.x86_64.dll"
sha = hashlib.sha256(dll.read_bytes()).hexdigest()
module_sha = hashlib.sha256(pathlib.Path(module_path).read_bytes()).hexdigest() if module_path else None
receipt = {
    "pid": proc.pid,
    "created_100ns": created_100ns,
    "exit_code": code,
    "module_path": module_path,
    "module_sha256": module_sha,
    "project_dll_sha256": sha,
    "report_exists": (OUT / "report.json").exists(),
    "command": args,
    "world_root": str(WORLD),
}
(OUT / "process-receipt.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
print(json.dumps(receipt, sort_keys=True))
raise SystemExit(code)
