# Isolated runner: no engine rebuild, no changes to owner's worktree.
param([string]$OwnerRoot='C:\Dev\sandbox-self-godot-voxel-fluids\sandbox_v3_clean',
      [string]$GodotExe='C:\Dev\sandbox-self-godot-voxel-fluids\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe')
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$out=Join-Path $root 'ci-hydraulic-auto-edit-mouth-evidence'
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
    $prior='3163b99f06524d4e2c9f031e5674ac920830faec'
    git merge-base --is-ancestor $prior HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Approved R1 not ancestral' }
    $reuse=Join-Path $root 'ci-hydraulic-auto-edit-r1-qualified'
    $hashes=@{
        'source.txt'='e97c411096ef4c8f49400d0e82b7764e509344a1626f507eedffdae47e2645df'
        'verdict.txt'='6a8118c2056ed3754894e59c3bce2078cd10474bfac7fad9417b4a05bb0e1484'
        'edit_native_session.log'='58dc61eb75e1ae55a5cd82ae4d99ff075f8bcfcbe37faf6bb05eddc34e196999'
        'core_verdict.txt'='cf4dc48d2315fe9f96b098275984ddb690e83edfb4a22c061eac9ac3e7d09c6d'
        'native_verdict.txt'='0de953ceb9f68c0b4729fac3a8b17936493694295bcc7213ffa922cbbf1abdf6'
        'auto_network.log'='2bc132e91bf9ab3ff8be1cbac79ab7147c951b08dcb0cd510cfcd95d6af62079'
    }
    foreach ($file in $hashes.Keys) {
        if ((Get-FileHash -LiteralPath (Join-Path $reuse $file)).Hash.ToLowerInvariant() -ne $hashes[$file]) { throw "Prior R1 receipt mismatch: $file" }
    }
    if ((Get-Content "$reuse/source.txt" -First 1).Trim() -ne $prior) { throw 'Prior R1 source mismatch' }
    Check-Marker "$reuse/verdict.txt" '^HYD AUTO EDIT R1 FOCALS PASS'
    Check-Marker "$reuse/edit_native_session.log" '^HYD AUTO EDIT NATIVE SESSION PASS .*rebind_complete=true'
    Check-Marker "$reuse/auto_network.log" '^HYD AUTO REVERSIBLE MERGE FOCAL PASS'
    'HYD AUTO EDIT MOUTH PRIOR R1 PASS source=3163b99f06524d4e2c9f031e5674ac920830faec artifact=18291705991' | Tee-Object -FilePath "$out/prior.txt"
    $engineHash=(Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256).Hash
    if ($engineHash -ne '87A84A78114103E28CB15EB35C5D7BEE896405155ECA258720CD63C63E01D7C3') { throw 'R14 engine hash mismatch' }
    Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256 | Out-File "$out/engine.txt"
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'MSVC missing' }
        & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
    }

    # Core headers changed: run only the directly dependent geometry/storage
    # gates plus the new local cut oracle, not historical full suites.
    Push-Location $out
    try {
        foreach ($test in @('test_hydraulic_auto_edit_mouth','test_hydraulic_auto_edit','test_hydraulic_storage_revision','test_hydraulic_variable_discharge')) {
            $sw=[Diagnostics.Stopwatch]::StartNew()
            & cl.exe /nologo /Dsmall=char /std:c++20 /EHsc /O2 /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\$test.cpp" "/Fe:$test.exe" *> "$test.build.log"
            $rc=$LASTEXITCODE; Timing "$test-build" $sw.ElapsedMilliseconds
            if ($rc -ne 0) { Get-Content "$test.build.log"; throw "$test build failed" }
            $sw.Restart()
            & ".\$test.exe" *> "$test.log"
            $rc=$LASTEXITCODE; Timing "$test-run" $sw.ElapsedMilliseconds
            if ($rc -ne 0) { Get-Content "$test.log"; throw "$test failed" }
        }
        if (@(Select-String test_hydraulic_auto_edit_mouth.log -Pattern '^HYD AUTO EDIT MOUTH CORE PASS').Count -ne 3) { throw 'Mouth focal counts' }
        if (@(Select-String test_hydraulic_auto_edit.log -Pattern '^HYD AUTO EDIT CUT CORE PASS').Count -ne 2) { throw 'Cut focal counts' }
        Check-Marker test_hydraulic_storage_revision.log '^HYD STORAGE REVISION CORE PASS'
        Check-Marker test_hydraulic_variable_discharge.log '^HYD VARIABLE DISCHARGE CORE PASS'
        Get-Content test_hydraulic_auto_edit_mouth.log
        'HYD AUTO EDIT MOUTH CORE GATE PASS' | Tee-Object -FilePath "$out/core_verdict.txt"
    } finally { Pop-Location }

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
    Run-Godot 'bank_recovery' @('--headless','--path','godot','--script','res://tests/test_hydraulic_bank_recovery.gd','--','--native') 60000
    foreach ($m in @('NATIVE BOUNDARY','FINITE CUT','FINITE RESUME','FRACTIONAL TERMINAL','NEAR LATTICE PORTAL')) { Check-Marker "$out/bank_recovery.log" "^HYD AUTO $m BINDING PASS" }
    Get-Content "$out/bank_recovery.log" | Where-Object { $_ -match '^HYD AUTO .*PASS' }
    # R14 GDScript scheduling and archive gate retained. Check the native-
    # dependent adapter again before running the same natural replay.
    Run-Godot 'auto_session' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_session.gd') 60000
    foreach ($m in @('BACKGROUND GROWTH','RECIPROCAL PREFETCH','MERGED PREFETCH','CAPACITY PREFETCH','RETAINED DOM','REBOUND CUT','NATIVE GEOMETRIC REUSE','DOM CONTROL SEED','CREST CACHE POLICY','ADAPTER')) { Check-Marker "$out/auto_session.log" "^HYD AUTO $m FOCAL PASS" }

    Run-Godot 'edit_router' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit.gd') 60000
    Check-Marker "$out/edit_router.log" '^HYD AUTO EDIT ROUTER FOCAL PASS'
    Run-Godot 'edit_native_session' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_native.gd') 60000
    Check-Marker "$out/edit_native_session.log" '^HYD AUTO EDIT NATIVE SESSION PASS .*rebind_complete=true'
    Run-Godot 'edit_mouth_native' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_mouth.gd') 60000
    Check-Marker "$out/edit_mouth_native.log" '^HYD AUTO EDIT MOUTH NATIVE PASS .*conserved=true'
    Get-Content "$out/edit_mouth_native.log" | Where-Object { $_ -match '^HYD AUTO EDIT MOUTH NATIVE PASS|^HYD_LAB AUTO_EDIT_MOUTH PASS' }
    Run-Godot 'auto_network' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_network.gd') 60000
    Check-Marker "$out/auto_network.log" '^HYD AUTO REVERSIBLE MERGE FOCAL PASS'
    'HYD AUTO EDIT R2 MOUTH FOCALS PASS fixed_plane_dry_bank_envelope=true edited_route_reconciliation_pending=true widened_bank_topology_pending=true natural_edited_cascade_pending=true' | Tee-Object -FilePath "$out/verdict.txt"
} finally { Timing 'total' $clock.ElapsedMilliseconds }
