# Isolated runner: no engine rebuild, no changes to owner's worktree.
param([string]$OwnerRoot='C:\Dev\sandbox-self-godot-voxel-fluids\sandbox_v3_clean',
      [string]$GodotExe='C:\Dev\sandbox-self-godot-voxel-fluids\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe')
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$out=Join-Path $root 'ci-hydraulic-auto-edit-recovery-evidence'
New-Item -ItemType Directory -Force $out | Out-Null
$head=(git rev-parse HEAD).Trim()
$head | Set-Content "$out/source.txt"
$clock=[Diagnostics.Stopwatch]::StartNew()
function Timing([string]$phase,[long]$ms) {
    "HYD CI TIMING phase=$phase elapsed_ms=$ms" | Tee-Object -FilePath "$out/timings.log" -Append
}
function Check-Marker([string]$file,[string]$marker) {
    if (-not (Select-String -LiteralPath $file -Pattern $marker -Quiet)) { throw "Missing $marker in $file" }
}
function Run-Godot([string]$name,[string[]]$arguments,[int]$timeout) {
    $sw=[Diagnostics.Stopwatch]::StartNew()
    $log=Join-Path $out "$name.log"
    $err=Join-Path $out "$name.stderr.log"
    $p=Start-Process -FilePath $GodotExe -ArgumentList $arguments -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    if (-not $p.WaitForExit($timeout)) { $p.Kill(); $p.WaitForExit(); Timing $name $sw.ElapsedMilliseconds; throw "$name timeout" }
    Timing $name $sw.ElapsedMilliseconds
    if ($p.ExitCode -ne 0 -or (Select-String -LiteralPath @($log,$err) -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL|HYD AUTO .*FAIL|HYD SCOUT BATCH FAIL' -Quiet)) {
        Get-Content $log -Tail 30; Get-Content $err -Tail 30
        throw "$name failed exit=$($p.ExitCode)"
    }
}
try {
    $prior='630f7181a37a51eea7c77d7a300921e6f873a7cc'
    git merge-base --is-ancestor $prior HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Approved R3 not ancestral' }
    git diff --quiet $prior HEAD -- native tests/clean_hydraulics third_party
    if ($LASTEXITCODE -ne 0) { throw 'Native/Core sources changed; cannot reuse R3' }
    $reuse=Join-Path $root 'ci-hydraulic-auto-edit-r3-qualified'
    $hashes=@{
        'source.txt'='729e3f0c1fe8513f991f2d923fee660f6ae89e8abb7451a9d60ecd9c8f791b8a'
        'verdict.txt'='0ce1af386a921f527b47926d57793d87f170c6d52436117c6ed30eb4392ab36b'
        'core_verdict.txt'='7ddd28329db7c1008ec962265ae6ff954f5a54c876515d55dbc87011760cefdc'
        'native_verdict.txt'='0de953ceb9f68c0b4729fac3a8b17936493694295bcc7213ffa922cbbf1abdf6'
        'edit_route.log'='0b51d300be9788350070a68a24ebd9b7bbd557d8b5de765e25db1097b328ddf1'
        'edit_route_native.log'='72af4dce3870e46e97152ee53ccaa9b136f670a6c262bc36e8de49c232ea2eca'
        'edit_mouth_native.log'='f51702d5c316aff20fcc9930add9846f308914c223dc9305642911203a2e3456'
    }
    foreach ($file in $hashes.Keys) {
        if ((Get-FileHash -LiteralPath (Join-Path $reuse $file)).Hash.ToLowerInvariant() -ne $hashes[$file]) { throw "Prior R3 receipt mismatch: $file" }
    }
    if ((Get-Content "$reuse/source.txt" -First 1).Trim() -ne $prior) { throw 'Prior R3 source mismatch' }
    Check-Marker "$reuse/verdict.txt" '^HYD AUTO EDIT R3 ROUTE FOCALS PASS'
    Check-Marker "$reuse/edit_route_native.log" '^HYD AUTO EDIT ROUTE NATIVE PASS .*conserved=true'
    Check-Marker "$reuse/core_verdict.txt" '^HYD AUTO EDIT ROUTE CORE REUSED PASS'
    'HYD AUTO EDIT RECOVERY PRIOR R3 PASS source=630f7181a37a51eea7c77d7a300921e6f873a7cc artifact=18326738411' | Tee-Object -FilePath "$out/prior.txt"
    'HYD AUTO EDIT RECOVERY CORE REUSED PASS unchanged_native_sources=true four_qualified_suites=true' | Tee-Object -FilePath "$out/core_verdict.txt"
    $engineHash=(Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256).Hash
    if ($engineHash -ne '87A84A78114103E28CB15EB35C5D7BEE896405155ECA258720CD63C63E01D7C3') { throw 'R14 engine hash mismatch' }
    Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256 | Out-File "$out/engine.txt"
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'MSVC missing' }
        & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
    }

    # Dependencies are the owner's existing build inputs, read-only.
    # Never compile or edit within the owner checkout or rebuild the engine.
    # Copy the prebuilt static godot-cpp lib and generated headers into the
    # isolated checkout. A dry run and the library hash guard prevent an
    # accidental cold dependency build.
    $sw=[Diagnostics.Stopwatch]::StartNew()
    $api=Join-Path $OwnerRoot 'extension_api.json'
    $cpp=Join-Path $OwnerRoot 'third_party/godot-cpp'
    $json=Join-Path $OwnerRoot 'third_party/nlohmann-json'
    $libRelative='bin/libgodot-cpp.windows.template_debug.x86_64.lib'
    $ownerLib=Join-Path $cpp $libRelative
    $localCpp=Join-Path $root 'third_party/godot-cpp'
    $localLib=Join-Path $localCpp $libRelative
    if (-not (Test-Path -LiteralPath $api) -or -not (Test-Path -LiteralPath $ownerLib) -or -not (Test-Path -LiteralPath "$cpp/gen/include/godot_cpp/classes") -or -not (Test-Path -LiteralPath "$json/single_include/nlohmann/json.hpp")) { throw 'Existing native build inputs unavailable; do not build engine or download replacements' }
    $apiHash=(Get-FileHash -LiteralPath $api).Hash
    $libHash=(Get-FileHash -LiteralPath $ownerLib).Hash
    if ($apiHash -ne '4AC922F62ABB7B323BFCEB72FE020073EDBA9FEB4C760EB6F0D476A787B838B6' -or $libHash -ne '1308FD0FFCD3D23659F067036B4C78FF0A34B035A5EBA4B98029E1616FEA6865') { throw 'R15 prebuilt inputs changed' }
    if ($apiHash -ne '4AC922F62ABB7B323BFCEB72FE020073EDBA9FEB4C760EB6F0D476A787B838B6' -or $libHash -ne '1308FD0FFCD3D23659F067036B4C78FF0A34B035A5EBA4B98029E1616FEA6865') { throw 'R15 qualified dependency hash mismatch' }
    Copy-Item -LiteralPath $api -Destination "$root/extension_api.json" -Force
    & robocopy $cpp $localCpp /E /XD .git __pycache__ /XF *.obj *.o *.os *.dblite /R:1 /W:1 /NFL /NDL /NP *> "$out/copy_cpp.log"
    if ($LASTEXITCODE -ge 8) { throw 'godot-cpp dependency copy failed' }
    & robocopy $json (Join-Path $root 'third_party/nlohmann-json') /E /XD .git /R:1 /W:1 /NFL /NDL /NP *> "$out/copy_json.log"
    if ($LASTEXITCODE -ge 8) { throw 'json dependency copy failed' }
    if ((Get-FileHash -LiteralPath "$root/extension_api.json").Hash -ne $apiHash -or (Get-FileHash -LiteralPath $localLib).Hash -ne $libHash) { throw 'Native dependency copy mismatch' }
    "api_sha256=$apiHash godot_cpp_lib_sha256=$libHash engine_sha256=$engineHash runner=$env:RUNNER_NAME" | Tee-Object -FilePath "$out/native_dependencies.txt"
    Timing 'native_dependencies' $sw.ElapsedMilliseconds
    $sw.Restart()
    $sconsCmd=$null
    $sconsPrefix=@()
    if ($env:HYD_R15_SCONS_EXE -and (Test-Path -LiteralPath $env:HYD_R15_SCONS_EXE)) {
        $candidate=$env:HYD_R15_SCONS_EXE
        & $candidate --version *> "$out/scons_probe.log"
        if ($LASTEXITCODE -eq 0) { $sconsCmd=$candidate }
    }
    if (-not $sconsCmd) {
        $python=$env:HYD_R15_PYTHON_EXE
        if (-not $python) { $python=(Get-Command python.exe -CommandType Application -ErrorAction Stop).Source }
        & $python -c 'import sys,struct; sys.exit(0 if sys.platform=="win32" and struct.calcsize("P")==8 else 1)'
        if ($LASTEXITCODE -ne 0) { throw 'Native x64 Windows Python unavailable' }
        & $python -c 'from SCons.Script import main; main()' --version *> "$out/scons_probe.log"
        if ($LASTEXITCODE -eq 0) {
            $sconsCmd=$python
            $sconsPrefix=@('-c','from SCons.Script import main; main()')
        } else {
            # Provision only within this runner job, never the owner/user/global environment.
            $venv=Join-Path $env:RUNNER_TEMP "hydraulic-r15-scons-$env:GITHUB_RUN_ID-$env:GITHUB_RUN_ATTEMPT"
            & $python -m venv $venv *> "$out/python_venv.log"
            if ($LASTEXITCODE -ne 0) { Get-Content "$out/python_venv.log"; throw 'Isolated Python venv creation failed' }
            $venvPython=Join-Path $venv 'Scripts/python.exe'
            & $venvPython -m pip --isolated install --disable-pip-version-check --no-input 'SCons==4.8.1' *> "$out/scons_install.log"
            if ($LASTEXITCODE -ne 0) { Get-Content "$out/scons_install.log"; throw 'Isolated SCons provisioning failed' }
            $sconsCmd=Join-Path $venv 'Scripts/scons.exe'
            $sconsPrefix=@()
        }
    }
    & $sconsCmd @sconsPrefix --version *> "$out/scons_version.log"
    if ($LASTEXITCODE -ne 0) { Get-Content "$out/scons_version.log"; throw 'Resolved SCons failed version probe' }
    Get-Content "$out/scons_version.log"
    "HYD R15 TOOLCHAIN PASS executable=$sconsCmd prefix=$sconsPrefix isolated_runner=true" | Tee-Object -FilePath "$out/toolchain_verdict.txt"
    Timing 'native_toolchain' $sw.ElapsedMilliseconds
    $sconsArgs=@('-C','native','platform=windows','target=template_debug',"custom_api_file=$root\extension_api.json",'build_library=no','-j8')
    $sw.Restart()
    & $sconsCmd @sconsPrefix @sconsArgs '-n' *> "$out/native_plan.log"
    $rc=$LASTEXITCODE; Timing 'native_plan' $sw.ElapsedMilliseconds
    if ($rc -ne 0 -or (Select-String -LiteralPath "$out/native_plan.log" -Pattern '(?i)^Compiling.*godot-cpp|^Linking Static Library.*godot-cpp' -Quiet)) {
        Get-Content "$out/native_plan.log" -Tail 60
        throw 'Native plan would fail or rebuild godot-cpp; no cold dependency build authorized'
    }
    $dest=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
    New-Item -ItemType Directory -Force (Split-Path $dest) | Out-Null
    if (Test-Path -LiteralPath $dest) { Remove-Item -LiteralPath $dest -Force }
    $sw.Restart()
    & $sconsCmd @sconsPrefix @sconsArgs *> "$out/native_build.log"
    $rc=$LASTEXITCODE; Timing 'native_build' $sw.ElapsedMilliseconds
    if ($rc -ne 0 -or -not (Test-Path -LiteralPath $dest) -or (Get-FileHash -LiteralPath $localLib).Hash -ne $libHash) { Get-Content "$out/native_build.log" -Tail 80; throw 'Candidate native build failed or dependency changed' }
    Get-FileHash -LiteralPath $dest -Algorithm SHA256 | Out-File "$out/dll.txt"
    'HYD AUTO EDIT NATIVE BUILD PASS candidate=true engine_unchanged=true prebuilt_godot_cpp=true' | Tee-Object -FilePath "$out/native_verdict.txt"
    Run-Godot 'import' @('--headless','--editor','--path','godot','--import') 90000
    Run-Godot 'auto_session' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_session.gd') 60000
    foreach ($m in @('BACKGROUND GROWTH','RECIPROCAL PREFETCH','MERGED PREFETCH','CAPACITY PREFETCH','RETAINED DOM','REBOUND CUT','NATIVE GEOMETRIC REUSE','DOM CONTROL SEED','CREST CACHE POLICY','ADAPTER')) { Check-Marker "$out/auto_session.log" "^HYD AUTO $m FOCAL PASS" }

    Run-Godot 'edit_router' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit.gd') 60000
    Check-Marker "$out/edit_router.log" '^HYD AUTO EDIT ROUTER FOCAL PASS'
    Run-Godot 'edit_native_session' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_native.gd') 60000
    Check-Marker "$out/edit_native_session.log" '^HYD AUTO EDIT NATIVE SESSION PASS .*rebind_complete=true'
    Run-Godot 'edit_mouth_native' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_mouth.gd') 60000
    Check-Marker "$out/edit_mouth_native.log" '^HYD AUTO EDIT MOUTH NATIVE PASS .*conserved=true'
    Get-Content "$out/edit_mouth_native.log" | Where-Object { $_ -match '^HYD AUTO EDIT MOUTH NATIVE PASS|^HYD_LAB AUTO_EDIT_MOUTH PASS' }
    Run-Godot 'edit_route' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_route.gd') 60000
    foreach ($m in @('GEOMETRY','LEDGER','SESSION')) { Check-Marker "$out/edit_route.log" "^HYD AUTO EDIT ROUTE $m FOCAL PASS" }
    Get-Content "$out/edit_route.log" | Where-Object { $_ -match '^HYD AUTO EDIT ROUTE .*PASS|^HYD_LAB AUTO_EDIT_ROUTE ' }
    Run-Godot 'edit_route_native' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_route_native.gd') 60000
    Check-Marker "$out/edit_route_native.log" '^HYD AUTO EDIT ROUTE NATIVE PASS .*conserved=true'
    Get-Content "$out/edit_route_native.log" | Where-Object { $_ -match '^HYD AUTO EDIT ROUTE NATIVE PASS|^HYD_LAB AUTO_EDIT_ROUTE ' }
    Run-Godot 'auto_network' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_network.gd') 60000
    Check-Marker "$out/auto_network.log" '^HYD AUTO REVERSIBLE MERGE FOCAL PASS'
    Run-Godot 'edit_recovery' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_recovery.gd') 60000
    foreach ($m in @('ALTERNATE','ALTERNATE ADAPTER','RETIRED','STRANDED OWNER','RETIRED REEDIT')) { Check-Marker "$out/edit_recovery.log" "^HYD AUTO EDIT $m FOCAL PASS" }
    Get-Content "$out/edit_recovery.log" | Where-Object { $_ -match '^HYD AUTO EDIT .*FOCAL PASS|^HYD_LAB AUTO_RETIRED_ROUTE ' }
    'HYD AUTO EDIT R4 RECOVERY FOCALS PASS local_alternate=true old_suffix=true rerouted_cohorts=true local_owner=true unresolved_anchor_pending=true autonomous_stranded_dom_pending=true merged_ownership_pending=true natural_edited_cascade_pending=true' | Tee-Object -FilePath "$out/verdict.txt"
} finally { Timing 'total' $clock.ElapsedMilliseconds }
