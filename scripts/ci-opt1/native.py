"""CI-OPT-1: authenticated runner-local incremental Native workspace.
Only the trusted Windows runner account may write this store. Not a signature
against compromise of that account. Never use a fork/PR checkout.
"""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import time
import uuid
import zipfile

ENGINE = "4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3"
CPP_COMMIT = "507ed9d840c01a3c5b2a39af8bb4000bfac30bf5"
CPP_TREE = "f2a6a12ea4ed4a308a609931d3bd95c06fe7fcf8"
DLL = "godot/bin/sandbox_native.windows.template_debug.x86_64.dll"
SCHEMA = "sandbox-ci-opt1-v1"
INPUTS = ("native", "scripts/bootstrap-windows.ps1", "third_party.lock")

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def sha(path):
    with Path(path).open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def canonical(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":")).encode()

def digest(obj):
    return hashlib.sha256(canonical(obj)).hexdigest()

def write_json(path, obj):
    path = Path(path)
    tmp = path.with_name(path.name + ".tmp-" + uuid.uuid4().hex)
    tmp.write_bytes(canonical(obj))
    os.replace(tmp, path)

def git(root, *args):
    return subprocess.check_output(["git", "-c", "safe.directory=" + Path(root).resolve().as_posix(), "-C", str(root), *args])

def source_files(root, revision):
    raw = git(root, "archive", "--format=zip", revision, *INPUTS)
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        files = {i.filename: z.read(i) for i in z.infolist() if not i.is_dir()}
    require("native/SConstruct" in files and "third_party.lock" in files, "source archive incomplete")
    return files

def file_map(files):
    return {n: hashlib.sha256(v).hexdigest() for n, v in sorted(files.items())}

def no_reparse(path):
    st = path.lstat()
    require(not path.is_symlink() and not (getattr(st, "st_file_attributes", 0) & 0x400),
            "reparse point not allowed: " + str(path))

def inventory(root, skip_git=False, skip_pyc=False):
    result = {}
    for directory, dirs, files in os.walk(root):
        current = Path(directory)
        no_reparse(current)
        for d in list(dirs):
            no_reparse(current / d)
            if (skip_git and d == ".git") or (skip_pyc and d == "__pycache__"):
                dirs.remove(d)
        for name in files:
            if skip_pyc and name.endswith(".pyc"):
                continue
            path = current / name
            no_reparse(path)
            require(stat.S_ISREG(path.stat().st_mode), "non-regular file")
            result[path.relative_to(root).as_posix()] = sha(path)
    return result

def toolchain():
    import SCons
    require(SCons.__version__ == "4.10.0" and sys.version_info[:2] == (3, 12), "wrong SCons/Python")
    env_names = ("VCToolsVersion", "WindowsSDKVersion", "VCToolsInstallDir", "WindowsSdkDir",
                 "INCLUDE", "LIB", "LIBPATH", "CL", "_CL_", "LINK", "_LINK_", "CFLAGS",
                 "CXXFLAGS", "CPPFLAGS", "LDFLAGS", "SCONSFLAGS", "Platform", "VSCMD_ARG_TGT_ARCH",
                 "VSCMD_ARG_HOST_ARCH")
    env = {n: os.environ.get(n, "") for n in env_names}
    require(env["VSCMD_ARG_TGT_ARCH"].lower() == "x64", "MSVC x64 required")
    # Reject external flag overrides rather than silently changing the ABI.
    require(not any(env[n] for n in ("CL", "_CL_", "LINK", "_LINK_", "CFLAGS", "CXXFLAGS",
                                     "CPPFLAGS", "LDFLAGS", "SCONSFLAGS")), "unexpected build flags")
    tools = {}
    for name in ("cl.exe", "link.exe", "lib.exe", "rc.exe", "mt.exe"):
        p = shutil.which(name)
        require(p, "missing " + name)
        tools[name] = {"path": str(Path(p).resolve()), "sha256": sha(p)}
    # Hash actual transitive SDK/MSVC headers and libraries, not version labels alone.
    directories = {}
    for name in ("INCLUDE", "LIB", "LIBPATH"):
        for value in env[name].split(";"):
            if not value:
                continue
            p = Path(value).resolve()
            if str(p) in directories:
                continue
            directories[str(p)] = digest(inventory(p)) if p.is_dir() else "ABSENT"
    for t in tools.values():
        p = Path(t["path"]).parent
        if str(p) not in directories:
            directories[str(p)] = digest(inventory(p))
    base = Path(sys.base_prefix)
    python_bins = {p.name: sha(p) for p in base.glob("*.dll")}
    return {"env": env, "tools": tools, "search_trees": directories,
            "python": sys.version, "python_exe": sha(sys.executable),
            "python_bins": python_bins, "scons": SCons.__version__,
            "scons_tree": digest(inventory(Path(SCons.__file__).parent, skip_pyc=True)),
            "args": ["platform=windows", "target=template_debug", "-j4"],
            "engine": ENGINE, "cpp_commit": CPP_COMMIT, "cpp_tree": CPP_TREE}

def verify_dependency(work):
    cpp = work / "third_party/godot-cpp"
    require(git(cpp, "rev-parse", "HEAD").decode().strip() == CPP_COMMIT, "godot-cpp commit mismatch")
    require(git(cpp, "rev-parse", "HEAD^{tree}").decode().strip() == CPP_TREE, "godot-cpp tree mismatch")
    require(not git(cpp, "status", "--porcelain", "--untracked-files=no").strip(), "godot-cpp source drift")
    require(sha(work / ".tools/godot.exe") == ENGINE, "engine mismatch")
    api = json.loads((work / "extension_api.json").read_text(encoding="utf-8-sig"))
    require(any(x["name"] == "VoxelLodTerrain" for x in api["classes"]), "wrong custom API")

def validate_cache(work, receipt, key):
    if not work.is_dir() or not receipt.is_file():
        return False
    try:
        no_reparse(receipt)
        m = json.loads(receipt.read_bytes())
        require(m["schema"] == SCHEMA and m["key"] == key, "cache key mismatch")
        require(m["files"] == inventory(work, skip_git=True), "cache content mismatch")
        require(m["api_sha256"] == sha(work / "extension_api.json"), "API mismatch")
        verify_dependency(work)
        return True
    except (OSError, ValueError, RuntimeError, KeyError, subprocess.CalledProcessError) as e:
        print("CACHE_REJECTED:", e, flush=True)
        return False

def sync_sources(work, files, previous):
    for name in previous.keys() - files.keys():
        (work / name).unlink()
    for name, data in files.items():
        p = work / name
        if not p.exists() or p.read_bytes() != data:
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)

def logged(command, cwd, log):
    t = time.perf_counter()
    with log.open("w", encoding="utf-8") as out:
        p = subprocess.Popen(command, cwd=cwd, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
        for line in p.stdout:
            out.write(line)
            print(line, end="", flush=True)
        require(p.wait() == 0, "build command failed: " + str(command[0]))
    lines = log.read_text(encoding="utf-8").splitlines()
    compiling = [x for x in lines if re.search(r"\bCompiling\s", x)]
    cpp = [x for x in compiling if "godot-cpp" in x.lower()]
    first = [x for x in compiling if x not in cpp and re.search(r"\bsrc[/\\]", x)]
    return {"seconds": round(time.perf_counter()-t, 3), "cpp_compiles": len(cpp),
            "first_party_compiles": len(first),
            "bindings_generations": sum("Generating " in x and "gdextension_interface" in x for x in lines),
            "links": sum("Linking " in x for x in lines), "log_sha256": sha(log)}

def scons(work, log):
    # Same arguments/order as bootstrap; the first-party alias is intentionally preserved.
    command = [shutil.which("scons") or "scons", "-C", str(work / "native"),
               "platform=windows", "target=template_debug",
               "custom_api_file=" + str(work / "extension_api.json"), "-j4", "--debug=explain"]
    a = logged(command + ["v3_native_objects"], work, log.with_name(log.stem+"-objects.txt"))
    b = logged(command, work, log)
    return {n: a[n]+b[n] for n in ("seconds", "cpp_compiles", "first_party_compiles",
                                    "bindings_generations", "links")}

def selftest():
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        p = Path(d)
        (p / "a").write_bytes(b"one")
        old = inventory(p)
        (p / "a").write_bytes(b"two")
        require(old != inventory(p), "corruption undetected")
        require(digest({"abi": 1}) != digest({"abi": 2}), "ABI invalidation failed")
        require(file_map({"native/src/header.hpp": b"a"}) != file_map({"native/src/header.hpp": b"b"}), "header invalidation failed")
    print("CI_OPT1_IDENTITY_SELFTEST_PASS")

def run(qualify):
    import msvcrt
    root = Path.cwd().resolve()
    revision = os.environ["GITHUB_SHA"]
    require(os.environ["GITHUB_REF"] == "refs/heads/exp/v3-reservoir-parcels", "wrong branch")
    require(os.environ["RUNNER_NAME"] == "DESKTOP-SAFGO15", "wrong runner")
    require(git(root, "rev-parse", "HEAD").decode().strip() == revision, "wrong HEAD")
    require(not git(root, "status", "--porcelain", "--untracked-files=no").strip(), "tracked source drift")
    files = source_files(root, revision)
    lock = json.loads(files["third_party.lock"])
    require(lock["godot_cpp"]["commit"] == CPP_COMMIT, "new dependency pin requires review")
    output = root / "reports/generated/ci-opt1" / (os.environ["GITHUB_RUN_ID"] + "-" + os.environ["GITHUB_RUN_ATTEMPT"])
    output.mkdir(parents=True, exist_ok=True)
    t = time.perf_counter()
    tc = toolchain()
    source = file_map(files)
    base = {"toolchain": tc, "build_driver": sha(__file__),
            "build_scripts": {n: h for n, h in source.items() if not n.startswith("native/src/")}}
    key = digest(base)
    setup_seconds = round(time.perf_counter()-t, 3)
    store = Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI" / "native-v1"
    store.mkdir(parents=True, exist_ok=True)
    no_reparse(store)
    # Qualification gets a cold, unique namespace, never deletes a useful cache.
    namespace = ("q-" + os.environ["GITHUB_RUN_ID"] + "-" + os.environ["GITHUB_RUN_ATTEMPT"]) if qualify else "production"
    slot = store / (namespace + "-" + key[:24])
    receipt = slot.with_suffix(".json")
    with (store / "exclusive.lock").open("a+b") as guard:
        guard.seek(0)
        if not guard.read(1):
            guard.write(b"0")
            guard.flush()
        guard.seek(0)
        msvcrt.locking(guard.fileno(), msvcrt.LK_LOCK, 1)
        try:
            t = time.perf_counter()
            hit = validate_cache(slot, receipt, key)
            prior = json.loads(receipt.read_bytes()) if hit else {}
            previous = prior.get("source", {})
            if not hit and slot.exists():
                # Preserve invalid or interrupted work for inspection.
                slot.rename(slot.with_name(slot.name + "-rejected-" + uuid.uuid4().hex[:8]))
            if receipt.exists():
                receipt.unlink()
            sync_sources(slot, files, previous)
            cache_seconds = round(time.perf_counter()-t, 3)
            if hit:
                # A changed effective input set requires a newly linked candidate, even
                # if SCons determines a particular header is unused. Keep dependency objects.
                if previous != source:
                    (slot / DLL).unlink()
                metrics = scons(slot, output / "build.txt")
            else:
                # Use only an independently checked engine already in the runner checkout.
                engine = root / ".tools/godot.exe"
                cmd = ["pwsh", "-NoProfile", "-File", str(slot / "scripts/bootstrap-windows.ps1")]
                if engine.is_file() and sha(engine) == ENGINE:
                    p = slot / ".tools/godot.exe"
                    p.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(engine, p)
                    cmd.append("-SkipDownload")
                metrics = logged(cmd, slot, output / "cold.txt")
            verify_dependency(slot)
            require((slot / DLL).is_file(), "DLL missing")
            api_sha = sha(slot / "extension_api.json")
            fp = digest({"source": source, "base": base, "api_sha256": api_sha})
            # Preserve the actual unmodified candidate before any synthetic mutation.
            for name in (DLL, "extension_api.json"):
                target = output / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(slot / name, target)
            producer = (prior["producer_sha"] if hit and previous == source and
                        metrics["links"] == 0 and prior.get("dll_sha256") == sha(output / DLL)
                        else revision)
            candidate = {"schema": SCHEMA, "source_sha": producer, "producer_sha": producer,
                         "publisher_sha": revision, "consumer_sha": revision,
                         "native_inputs": source, "fingerprint": fp, "build_base": base,
                         "api_sha256": api_sha, "dll_sha256": sha(output / DLL),
                         "godot_sha256": ENGINE, "target": "template_debug",
                         "performance": "NOT_TESTED", "pin_promoted": False}
            write_json(output / "candidate.json", candidate)
            manifest = {"schema": SCHEMA, "key": key, "source": source,
                        "api_sha256": api_sha, "producer_sha": producer, "dll_sha256": candidate["dll_sha256"],
                        "files": inventory(slot, skip_git=True)}
            write_json(receipt, manifest)
            require(validate_cache(slot, receipt, key), "published cache verification failed")
            report = {"schema": SCHEMA, "cache_hit": hit, "setup_seconds": setup_seconds,
                      "cache_validation_sync_seconds": cache_seconds, "build": metrics,
                      "candidate": fp, "namespace": namespace}
            if qualify:
                require(not hit, "qualification cold namespace was not cold")
                warm = scons(slot, output / "warm.txt")
                require(warm["cpp_compiles"] == warm["bindings_generations"] == warm["first_party_compiles"] == 0,
                        "warm rebuild detected")
                require(sha(slot / DLL) == candidate["dll_sha256"], "warm DLL unexpectedly changed")
                # Invalidate manifest before modifying anything; never publish synthetic DLL.
                receipt.unlink()
                p = slot / "native/src/world_bootstrap.cpp"
                original = p.read_bytes()
                try:
                    p.write_bytes(original + b"\n// CI-OPT-1 incremental compilation probe\n")
                    inc = scons(slot, output / "incremental.txt")
                    require(inc["cpp_compiles"] == inc["bindings_generations"] == 0
                            and inc["first_party_compiles"] > 0, "incremental dependency rebuild or no first-party compile")
                finally:
                    p.write_bytes(original)
                report.update(warm=warm, incremental=inc,
                              qualification_namespace_not_promoted=True)
                # Probe corruption and key mismatch without touching the production cache.
                require(not validate_cache(slot, receipt, key), "unpublished cache accepted")
            write_json(output / "metrics.json", report)
            # Speed up the isolated parser job when no intervening checkout cleans this copy.
            cached_engine = root / ".tools/godot.exe"
            cached_engine.parent.mkdir(parents=True, exist_ok=True)
            if not cached_engine.is_file() or sha(cached_engine) != ENGINE:
                shutil.copy2(slot / ".tools/godot.exe", cached_engine)
            print("CI_OPT1_BUILD_STAGE_PASS", json.dumps(report), flush=True)
        finally:
            guard.seek(0)
            msvcrt.locking(guard.fileno(), msvcrt.LK_UNLCK, 1)

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=("selftest", "build", "qualify"))
    args = parser.parse_args()
    selftest() if args.mode == "selftest" else run(args.mode == "qualify")
