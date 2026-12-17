from __future__ import annotations
import hashlib, json, os, re, shutil, subprocess, sys, time, uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[5]
OUT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "scripts/ci-opt1"))
import native as n
import native_r1 as r
import evidence as e

BRANCH = "exp/v3-reservoir-parcels"
HEAD = "74f6d3eb95ac121f9ef8b32a1c8b157779666a2c"
RUNTIME = "0052631a5733fff591c834237df249f750acc4e9"
STABLE = "f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7"
HEADER = "native/src/fluids/rpl2_basins.hpp"
OVERLAY = OUT / "v3_world_session.diagnostic.cpp"
GDSCRIPT = OUT / "rf22c_native_contact.gd"

def req(ok, message):
    if not ok: raise RuntimeError(message)

def load_vsdevcmd():
    vs = Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat")
    req(vs.is_file(), "VS 2022 VsDevCmd missing")
    batch = OUT / "load-vsdevcmd.cmd"
    batch.write_text('@echo off\r\ncall "' + str(vs) + '" -arch=x64 -host_arch=x64 >nul\r\nif errorlevel 1 exit /b 1\r\nset\r\n', encoding="ascii")
    raw = subprocess.check_output(["cmd.exe", "/d", "/c", str(batch)], stderr=subprocess.STDOUT)
    for line in raw.decode("mbcs", errors="replace").splitlines():
        key, sep, value = line.partition("=")
        if sep and key: os.environ[key] = value
    os.environ["Platform"] = "x64"
    venv = Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI/venv-py312-scons410/Scripts"
    os.environ["PATH"] = str(venv) + os.pathsep + os.environ["PATH"]
    req(os.environ.get("VSCMD_ARG_TGT_ARCH", "").lower() == "x64", "MSVC x64 environment absent")
    return venv

def source_with_eol(root, revision):
    keys = ["GIT_CONFIG_COUNT", "GIT_CONFIG_KEY_0", "GIT_CONFIG_VALUE_0", "GIT_CONFIG_KEY_1", "GIT_CONFIG_VALUE_1"]
    saved = {k: os.environ.get(k) for k in keys}
    req(not saved["GIT_CONFIG_COUNT"], "preexisting GIT_CONFIG_COUNT")
    os.environ.update(GIT_CONFIG_COUNT="2", GIT_CONFIG_KEY_0="core.autocrlf", GIT_CONFIG_VALUE_0="true",
                      GIT_CONFIG_KEY_1="core.eol", GIT_CONFIG_VALUE_1="crlf")
    try: files = n.source_files(root, revision)
    finally:
        for k, v in saved.items():
            if v is None: os.environ.pop(k, None)
            else: os.environ[k] = v
    source = n.file_map(files)
    # Materialize only the authorized RF22C working-tree header delta in the
    # disposable cache clone; leave every other archived input authenticated.
    data = (root / HEADER).read_bytes()
    files[HEADER] = data
    source[HEADER] = hashlib.sha256(data).hexdigest()
    return files, source

def run():
    start = time.perf_counter()
    req(n.git(ROOT, "rev-parse", "HEAD").decode().strip() == HEAD, "HEAD mismatch")
    req(n.git(ROOT, "branch", "--show-current").decode().strip() == BRANCH, "branch mismatch")
    req(n.git(ROOT, "diff", "--name-only", "--", "native", "godot", "third_party.lock").decode().splitlines() == [HEADER],
        "unexpected runtime/terrain/lock worktree delta")
    venv = load_vsdevcmd()
    n.require(not any(os.environ.get(k) for k in ("CL", "_CL_", "LINK", "_LINK_", "CFLAGS", "CXXFLAGS", "CPPFLAGS", "LDFLAGS", "SCONSFLAGS")),
              "external compiler flags set")
    store = Path(os.environ["LOCALAPPDATA"]) / "SandboxV3CI/native-v1"
    work = store / ("production-" + r.ANCHOR_KEY[:24]); receipt = work.with_suffix(".json")
    original_receipt_sha = n.sha(receipt)
    original_receipt = json.loads(receipt.read_bytes())
    req(n.validate_cache(work, receipt, r.ANCHOR_KEY), "R1 cache invalid before build")
    req(original_receipt["source"].get(HEADER) != hashlib.sha256((ROOT / HEADER).read_bytes()).hexdigest(),
        "RF22C header already present in cache; diagnostic build not needed")
    req(n.sha(work / n.DLL) == original_receipt["dll_sha256"], "R1 DLL/receipt mismatch")
    engine = work / ".tools/godot.exe"
    req(n.sha(engine) == n.ENGINE, "Godot engine identity mismatch")
    req(n.sha(ROOT / "native/src/fluids/rpl2_basins.hpp") == hashlib.sha256((ROOT / HEADER).read_bytes()).hexdigest(),
        "header hash mismatch")
    req((OUT / "v3_world_session.diagnostic.cpp").is_file(), "diagnostic overlay missing")
    files, source = source_with_eol(ROOT, HEAD)
    r.native_contract(files)
    old, old_inventory = r.archive_anchor(OUT)
    base, audit = r.toolchain_current(old, old_inventory, source)
    req(audit["stable_key"] == STABLE, "R1 stable fingerprint drift")
    req(audit["full_key_anchor"] == r.ANCHOR_KEY, "R1 anchor mismatch")
    before_inventory = n.inventory(work, skip_git=True)
    dep_before = {k:v for k,v in before_inventory.items() if k.startswith("third_party/godot-cpp/")}
    cache_bytes = sum(p.stat().st_size for p in work.rglob("*") if p.is_file())
    req(shutil.disk_usage(store).free > cache_bytes + 512*1024**2,
        "insufficient space for the isolated same-path R1 clone")
    build_metrics = None; graph = None; candidate_sha = None
    with r.locked(store):
        req(n.validate_cache(work, receipt, r.ANCHOR_KEY), "cache invalid at lock acquisition")
        req(n.sha(receipt) == original_receipt_sha, "R1 receipt changed before clone")
        backup = work.with_name(work.name + "-rf22c-original-" + uuid.uuid4().hex[:8])
        quarantine = store / ("rf22c-r1-probe-" + uuid.uuid4().hex[:8])
        req(not quarantine.exists(), "diagnostic quarantine already exists")
        work.rename(backup)
        restored = False
        try:
            shutil.copytree(backup, work, copy_function=shutil.copy2)
            req(n.inventory(work, skip_git=True) == before_inventory, "clone bytes differ from R1 cache")
            n.sync_sources(work, files, original_receipt["source"])
            (work / HEADER).write_bytes((ROOT / HEADER).read_bytes())
            cpp = work / "native/src/v3_world_session.cpp"
            cpp.write_bytes(OVERLAY.read_bytes())
            (work / n.DLL).unlink()
            graph = r.graph(work, OUT, "rf22c-r1-dry-graph")
            req(graph["translation_units"] == ["src/v3_world_session.cpp"], "unexpected dry-graph translation units")
            req(graph["cpp_compile_commands"] == 0 and graph["first_party_compile_commands"] == 1 and
                graph["actual_command_count"] == 2 and not graph["managed_or_ngen_log_dependency"],
                "R1 dry graph is not exactly one first-party TU plus link")
            build_metrics = n.scons(work, OUT / "rf22c-r1-incremental-build.log")
            req(build_metrics["cpp_compiles"] == 0 and build_metrics["bindings_generations"] == 0 and
                build_metrics["first_party_compiles"] == 1 and build_metrics["links"] == 1,
                "incremental build exceeded one TU/link")
            n.verify_dependency(work)
            after_inventory = n.inventory(work, skip_git=True)
            dep_after = {k:v for k,v in after_inventory.items() if k.startswith("third_party/godot-cpp/")}
            req(dep_after == dep_before, "godot-cpp dependency bytes changed")
            candidate = work / n.DLL; candidate_sha = n.sha(candidate)
            req(candidate_sha != original_receipt["dll_sha256"], "diagnostic DLL did not change")
            shutil.copy2(candidate, OUT / "sandbox_native.rf22c.diagnostic.dll")
            work.rename(quarantine);backup.rename(work);restored=True
        finally:
            if not restored:
                if work.exists() and backup.exists():
                    failed=OUT/("failed-diagnostic-cache-"+uuid.uuid4().hex[:8]);work.rename(failed)
                if backup.exists():backup.rename(work)
            req(n.sha(receipt) == original_receipt_sha and n.validate_cache(work, receipt, r.ANCHOR_KEY),
                "R1 cache/receipt restoration failed")
            req(n.sha(work / n.DLL) == original_receipt["dll_sha256"], "approved DLL was not restored")
            if quarantine.exists(): r.remove_probe(quarantine)

    # Parser and modular contact use the same diagnostic DLL in an isolated copy.
    project = OUT / "parser-project"
    if project.exists(): shutil.rmtree(project)
    shutil.copytree(ROOT / "godot", project, ignore=shutil.ignore_patterns(".godot"))
    (project / "bin").mkdir(parents=True, exist_ok=True)
    shutil.copy2(OUT / "sandbox_native.rf22c.diagnostic.dll", project / "bin/sandbox_native.windows.template_debug.x86_64.dll")
    parser_env = dict(os.environ);parser_env.pop("RF22C_CONTACT_DIAGNOSTIC", None)
    parser = subprocess.run([str(engine), "--headless", "--editor", "--path", str(project), "--quit"],
        cwd=ROOT, env=parser_env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=300)
    (OUT / "godot-parser.stdout.log").write_bytes(parser.stdout)
    (OUT / "godot-parser.stderr.log").write_bytes(parser.stderr)
    parser_text=(parser.stdout+parser.stderr).decode("utf-8",errors="replace")
    req(parser.returncode==0 and not re.search(r"Parser Error:|SCRIPT ERROR:|Failed loading resource|GDExtension.*(failed|error)",parser_text,re.I),
        "Godot parser failed")
    shutil.copy2(GDSCRIPT, project / "tests/rf22c_native_contact.gd")
    report_path=OUT/"native-contact-report.json"
    run_env=dict(os.environ);run_env["RF22C_CONTACT_DIAGNOSTIC"]="1";run_env["RF22C_NATIVE_REPORT"]=str(report_path)
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    native=subprocess.run([str(engine), "--path", str(project), "--rendering-method", "gl_compatibility",
        "--script", "res://tests/rf22c_native_contact.gd"], cwd=ROOT, env=run_env,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=600, startupinfo=startup)
    (OUT/"native-contact.stdout.log").write_bytes(native.stdout)
    (OUT/"native-contact.stderr.log").write_bytes(native.stderr)
    req(native.returncode==0 and report_path.is_file(), "Native Voxel Tools modular run failed")
    native_result=json.loads(report_path.read_bytes())
    req(native_result["status"]=="PASS", "Native contact evidence gates failed")
    req(native_result["isolation"]["rpl2_step_calls"]==0 and
        native_result["isolation"]["hydraulic_consumer_called"] is False, "hydraulic runtime was invoked")
    req(n.validate_cache(work, receipt, r.ANCHOR_KEY) and n.sha(receipt)==original_receipt_sha,
        "R1 cache changed after parser/modular run")
    shutil.rmtree(project)
    receipt_out={"status":"RF22C_NATIVE_INCREMENTAL_AND_MODULAR_PASS","head":HEAD,"runtime":RUNTIME,
        "cache_anchor":r.ANCHOR_KEY,"stable_fingerprint":audit["stable_key"],
        "source_map_sha256":n.digest(source),"r1_receipt_before_sha256":original_receipt_sha,
        "r1_receipt_after_sha256":n.sha(receipt),"approved_dll_sha256":original_receipt["dll_sha256"],
        "diagnostic_dll_sha256":candidate_sha,"engine_sha256":n.ENGINE,"dry_graph":graph,
        "incremental_build":build_metrics,"parser":{"exit":parser.returncode,"stdout_sha256":n.sha(OUT/"godot-parser.stdout.log"),
            "stderr_sha256":n.sha(OUT/"godot-parser.stderr.log")},
        "native_modular":{"exit":native.returncode,"report":native_result,
            "stdout_sha256":n.sha(OUT/"native-contact.stdout.log"),"stderr_sha256":n.sha(OUT/"native-contact.stderr.log")},
        "godot_cpp_unchanged":True,"cache_valid_after":True,"seconds":round(time.perf_counter()-start,3)}
    n.write_json(OUT/"native-r1-modular-receipt.json",receipt_out)
    print("RF22C_NATIVE_INCREMENTAL_AND_MODULAR_PASS",json.dumps(receipt_out,sort_keys=True),flush=True)

if __name__ == "__main__": run()
