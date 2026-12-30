# R15 Native recovery: authenticate the approved Core, preserve the original replay gate.
# Isolated runner: no engine rebuild, no changes to owner's worktree.
param([string]$OwnerRoot='C:\Dev\sandbox-self-godot-voxel-fluids\sandbox_v3_clean',
      [string]$GodotExe='C:\Dev\sandbox-self-godot-voxel-fluids\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe')
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$out=Join-Path $root 'ci-hydraulic-r15-evidence'
New-Item -ItemType Directory -Force $out | Out-Null
$base='3315243e7f0dac50b35d475229c0740b0c4282ac'
$r14='b98828973ef1e1d8a4ff28974bc563166b7e261b'
$head=(git rev-parse HEAD).Trim()
$head | Set-Content "$out/source.txt"
$base | Set-Content "$out/native_base.txt"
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
    git merge-base --is-ancestor $r14 HEAD
    if ($LASTEXITCODE -ne 0) { throw 'R14 not ancestral' }
    $allowed=@('native/src/clean_hydraulics/implicit_basin.hpp','tests/clean_hydraulics/test_hydraulic_variable_discharge.cpp','godot/tests/test_hydraulic_bank_recovery.gd')
    $delta=@(git diff --name-only $r14 HEAD -- native third_party godot extension_api.json tests)
    if ($LASTEXITCODE -ne 0 -or @($delta | Where-Object {$_ -notin $allowed}).Count -ne 0 -or @($allowed | Where-Object {$_ -notin $delta}).Count -ne 0) { throw "Unexpected R15 qualification input changes: $delta" }
    $reuse=Join-Path $root 'ci-hydraulic-r14-reuse'
    $expected=@{
        'source.txt'='905bcd58bb7268e352c406f50ca15b46101cfb225c11974492563043cf6820e2'
        'native_base.txt'='de0e8a3c2215aff21a60719e875d0b719dfc9acc966bba65104d6c5978725476'
        'r13_reuse.txt'='16bc76735978cbfeae573d1c8d026e8d489770d56d41a8d84e4c46192f090bb2'
        'engine.txt'='0574eaa75f65ea86eca4ee30ac4fe9ca76e8803d33254647a1a6db4a67bf3b2a'
        'dll.txt'='cf2ca5a7863c1e11dc8f3db2bbc50ad50a71259d46825ceedb8af990cbb9db87'
        'import.log'='b2d506016368e46c122b4f02adb350670bd74e7beb42b770dbe76c6fad389529'
        'import.stderr.log'='e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855'
        'auto_session.log'='9c63955047b591d1bfc01b2631d7c117ce5ea18fc478171c403d2ef92450b5ef'
        'auto_session.stderr.log'='e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855'
        'audit_focal.log'='825dee7b07e5c6f6c06a5c48433997ea6afa20965a5c992dca1598344a61c0ac'
        'audit_focal.stderr.log'='e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855'
        'runtime.log'='9ce0f3d6e8ff4841f286b8f2b387756cc82d01984ed8207f0d185c0a84ec7e50'
        'runtime.stderr.log'='e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855'
        'runtime_summary.log'='804bf4b23e79f3b53a4d5a2ff0ef66fbdb28a8a75344bfe97feaf9618fe0da82'
        'network_history.bin'='ff9e1a85065afb050caddb48aaa92a26eded88c5ee6817e7bfcbf97e0f1fa3b0'
        'post_outlet_audit.log'='26e94050449ac499c5207e3345e3013244ec646af7176fa6a9a0373c30c5ca94'
        'post_outlet_audit.stderr.log'='e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855'
        'timings.log'='c61683ee8bd0e53558dee91dd18e52cbe4bc24031afdc5f1c26055bd982e6135'
    }
    foreach ($file in $expected.Keys) {
        if ((Get-FileHash -LiteralPath (Join-Path $reuse $file) -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected[$file]) { throw "R14 receipt hash mismatch: $file" }
    }
    if ((Get-Content "$reuse/source.txt" -First 1).Trim() -ne $r14) { throw 'R14 receipt source mismatch' }
    Check-Marker "$reuse/recovery.txt" '^HYD R14 RECOVERY PASS original_run=52813343230'
    Check-Marker "$reuse/post_outlet_audit.log" '^HYD R14 POST_OUTLET INCONCLUSIVE reason=PENDING_D_OR_E_EXPANSION_NOT_PUBLISHED'
    Check-Marker "$reuse/runtime.log" '^HYD_LAB VARIABLE_NATIVE_BOUNDARY reason=RECIPROCAL_PORTAL_MISSING'
    Check-Marker "$reuse/runtime.log" '^V3_RUNTIME_CLEAN_CLOSE_PASS'
    $engineHash=(Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256).Hash
    if ($engineHash -ne '87A84A78114103E28CB15EB35C5D7BEE896405155ECA258720CD63C63E01D7C3') { throw 'R14 engine hash mismatch' }
    Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256 | Out-File "$out/engine.txt"
    'HYD CI R14 ORIGINAL REUSE PASS run=52813343230 recovery_run=52818212862 artifact=18267573694 files=18 prior_qualification=inconclusive engine_unchanged=true' | Tee-Object -FilePath "$out/r14_reuse.txt"
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'MSVC missing' }
        & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
    }
    # Reuse original cross-compiler Core qualification, not a rerun.
    $approved='087558490ce34bae3e1b7b425834f90a47f93725'
    git merge-base --is-ancestor $approved HEAD
    if ($LASTEXITCODE -ne 0) { throw 'R15 approved Core not ancestral' }
    git diff --quiet $approved HEAD -- native third_party godot extension_api.json tests
    if ($LASTEXITCODE -ne 0) { throw 'R15 Core-qualified sources changed' }
    $coreReuse=Join-Path $root 'ci-hydraulic-r15-core-reuse'
    $coreHashes=@{
        'core.log'='2afbfd8ecb84b0f4169eabe42591813dc4be5954412c4f20d93d1ddf73370036'
        'core_verdict.txt'='31151d0d55ed9023b2b0f0e31552b831cfe106b850c2b69dc02852cd57834e28'
        'source.txt'='85708af58303c16ff77d79174a98e30034bd2a065425c85935a1d30fd8cde078'
        'native_dependencies.txt'='5bc3be6656b039b06fa6efb19fbca65b76d83fde24dfe4e1b9219f82cb17f9a2'
        'timings.log'='3577d8a609a878b3ce08ac51efbbc8e91b96d168bbc82ff4adb0baab99a5008d'
    }
    $original=Join-Path $out 'r15_core_original'
    New-Item -ItemType Directory -Force $original | Out-Null
    foreach ($file in $coreHashes.Keys) {
        $receipt=Join-Path $coreReuse $file
        if ((Get-FileHash -LiteralPath $receipt -Algorithm SHA256).Hash.ToLowerInvariant() -ne $coreHashes[$file]) { throw "R15 receipt hash mismatch: $file" }
        Copy-Item -LiteralPath $receipt -Destination $original -Force
    }
    if ((Get-Content "$original/source.txt" -First 1).Trim() -ne $approved) { throw 'R15 receipt source mismatch' }
    Check-Marker "$original/core_verdict.txt" '^HYD R15 CORE PASS$'
    if (@(Select-String -LiteralPath "$original/core.log" -Pattern '^HYD VARIABLE NEAR LATTICE PORTAL CORE PASS').Count -ne 4) { throw 'Near-lattice Core receipts missing' }
    foreach ($m in @('LOWER POCKET CORE','FRACTIONAL TERMINAL CORE','FINITE RESUME CORE','FINITE CUT CORE','FINITE OWNERSHIP CORE','FINITE COPLANAR CORE','FINITE OBLIQUE CORE','NATIVE CUT RECEIPT CORE','NATIVE BOUNDARY FOCAL','DISCHARGE CORE')) { Check-Marker "$original/core.log" "^HYD VARIABLE $m PASS" }
    'HYD R15 CORE REUSED PASS run=52820780024 artifact=18270207241 unchanged=true receipts=5 core_not_repeated=true' | Tee-Object -FilePath "$out/core_verdict.txt"
    Set-Location $root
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
    'HYD R15 NATIVE BUILD PASS candidate=true engine_unchanged=true prebuilt_godot_cpp=true' | Tee-Object -FilePath "$out/native_verdict.txt"
    Run-Godot 'import' @('--headless','--editor','--path','godot','--import') 90000
    Run-Godot 'bank_recovery' @('--headless','--path','godot','--script','res://tests/test_hydraulic_bank_recovery.gd','--','--native') 60000
    foreach ($m in @('NATIVE BOUNDARY','FINITE CUT','FINITE RESUME','FRACTIONAL TERMINAL','NEAR LATTICE PORTAL')) { Check-Marker "$out/bank_recovery.log" "^HYD AUTO $m BINDING PASS" }
    Get-Content "$out/bank_recovery.log" | Where-Object { $_ -match '^HYD AUTO .*PASS' }
    # R14 GDScript scheduling and archive gate retained. Check the native-
    # dependent adapter again before running the same natural replay.
    Run-Godot 'auto_session' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_session.gd') 60000
    foreach ($m in @('BACKGROUND GROWTH','RECIPROCAL PREFETCH','MERGED PREFETCH','CAPACITY PREFETCH','RETAINED DOM','REBOUND CUT','NATIVE GEOMETRIC REUSE','DOM CONTROL SEED','CREST CACHE POLICY','ADAPTER')) { Check-Marker "$out/auto_session.log" "^HYD AUTO $m FOCAL PASS" }
    Run-Godot 'audit_focal' @('--headless','--path','godot','--script','res://tests/test_hydraulic_post_outlet_archive.gd','--','--self-test') 60000
    Check-Marker "$out/audit_focal.log" '^HYD R14 AUDIT FOCAL PASS'
    Get-Content "$out/auto_session.log" | Where-Object { $_ -match '^HYD AUTO .*FOCAL PASS' }
    Get-Content "$out/audit_focal.log"
    # Same natural seed, scripted initial launch and 10x source cadence; no GPU or interactive input.
    $flags=@{
        HYD_LAB_AUTO_NETWORK='1'; HYD_LAB_GEOMETRIC_SCOUT='1'
        HYD_LAB_AUTO_HISTORY=(Join-Path $out 'network_history.bin')
        HYD_LAB_BASIN_PRODUCER='implicit'; HYD_LAB_NETWORK='1'
        HYD_LAB_ADAPTIVE_MOUTH='0'; HYD_LAB_LOCAL_MOUTH='0'; HYD_LAB_STORAGE_REVISION='1'
        HYD_LAB_VARIABLE_DISCHARGE='1'; HYD_LAB_VARIABLE_REPLAY_LAST='1'; HYD_SCOUT_PACING='batch'
        HYD_LAB_PHYSICAL_RATING='0'; HYD_LAB_PHYSICAL_SURCHARGE='0'; HYD_LAB_PHYSICAL_NETWORK='0'
        HYD_LAB_PHYSICAL_HEAD_SWEEP='0'; HYD_LAB_EXPANDED_SHORELINE='0'; HYD_LAB_BACKWATER='0'
        HYD_LAB_DYNAMIC_NETWORK='0'; HYD_LAB_NETWORK_FIXTURE='0'; HYD_LAB_NETWORK_MERGE_FIXTURE='0'
        HYD_LAB_NETWORK_MULTILINK_FIXTURE='0'; HYD_LAB_NETWORK_AUTORUN='0'; HYD_LAB_FOCAL='0'
        HYD_IMPLICIT_VIEW_ONLY='0'; HYD_PROCEDURAL_WORLD_SEED='20261119'
        HYD_LAB_CI_REPLAY_MS='840000'; HYD_LAB_CI_REPLAY_TICKS='66000'
    }
    foreach ($k in $flags.Keys) { [Environment]::SetEnvironmentVariable($k,$flags[$k],'Process') }
    Run-Godot 'runtime' @('--headless','--rendering-method','gl_compatibility','--max-fps','60','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') 930000
    Get-Content "$out/runtime.log" | Where-Object { $_ -match '^HYD_LAB (CI_REPLAY_END|CI_REPLAY_CHECKPOINT|AUTO_BACKGROUND_|AUTO_CONTROL_TIMING|AUTO_FIRST_DELIVERY PASS|GEOMETRIC_SCOUT_RESULT|GEOMETRIC_SCOUT_FALLBACK|AUTO_BASIN PASS|AUTO_LINK PASS|AUTO_DOM_|AUTO_RECIPROCAL|VARIABLE_LOWER_CAPTURE|VARIABLE_SUBBAND_|VARIABLE_BANK_FIRST_CRESTS|VARIABLE_BANK_CREST|VARIABLE_CUT_PREFIX_|VARIABLE_NATIVE_BOUNDARY|VARIABLE_CUT_REJECT|AUTO_CONTROL PASS|AUTO_CONTROL_PENDING|AUTO_CONTROL_PREFETCH|AUTO_DISCOVERY_QUEUED|VARIABLE_OUTLET_NOMINATION|VARIABLE_EXTENSION_NOMINATION|VARIABLE_PORT_OBSERVATION_PENDING|AUTO_MERGE|AUTO_SPLIT|AUTO_EXTENDED_CASCADE_CLOSE|AUTO_SESSION|AUTO_HISTORY|AUTO_CREST_CACHE_)|^V3_RUNTIME_CLEAN_CLOSE_PASS' } | Tee-Object -FilePath "$out/runtime_summary.log"
    Check-Marker "$out/runtime.log" '^HYD_LAB CI_REPLAY_END'
    Check-Marker "$out/runtime.log" '^V3_RUNTIME_CLEAN_CLOSE_PASS'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_HISTORY PASS .*conserved=true'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_SESSION PASS .*conserved=true .*no_authority=true'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_EXTENDED_CASCADE_CLOSE PASS .*conserved=true'
    # Qualification of the final measured 100s window, not a speculative replay.
    try {
        Run-Godot 'post_outlet_audit' @('--headless','--path','godot','--script','res://tests/test_hydraulic_post_outlet_archive.gd','--',"$out/network_history.bin","$out/runtime.log") 60000
        Check-Marker "$out/post_outlet_audit.log" '^HYD R14 POST_OUTLET PASS .*conserved=true'
        'HYD R15 POST_OUTLET PASS same_R14_gate=true conserved=true' | Tee-Object -FilePath "$out/r15_verdict.txt"
    } finally {
        if (Test-Path "$out/post_outlet_audit.log") { Get-Content "$out/post_outlet_audit.log" | Tee-Object -FilePath "$out/runtime_summary.log" -Append }
    }
} finally { Timing 'total' $clock.ElapsedMilliseconds }
