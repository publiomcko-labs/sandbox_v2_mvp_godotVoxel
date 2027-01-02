# Isolated runner: no engine rebuild, no changes to owner's worktree.
param([string]$OwnerRoot='C:\Dev\sandbox-self-godot-voxel-fluids\sandbox_v3_clean',
      [string]$GodotExe='C:\Dev\sandbox-self-godot-voxel-fluids\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe')
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$out=Join-Path $root 'ci-hydraulic-auto-edit-r6b10-evidence'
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
    if ($p.ExitCode -ne 0 -or (Get-Item -LiteralPath $err).Length -ne 0 -or (Select-String -LiteralPath @($log,$err) -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL|HYD AUTO .*FAIL|HYD SCOUT BATCH FAIL' -Quiet)) {
        Get-Content $log -Tail 30; Get-Content $err -Tail 30
        throw "$name failed exit=$($p.ExitCode)"
    }
}
try {
    $prior='c463f6715947abcb90b61a63b0535aba9fc4fc33'
    git merge-base --is-ancestor $prior HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Approved R6B9 not ancestral' }
    $reuse=Join-Path $root 'ci-hydraulic-auto-edit-r6b9-qualified'
    $hashes=@{
        'source.txt'='c5b6f60fabc0bcc8c0c0f271a4b5bffc77a45d53d7b003c08c6a3f6acd25e914'
        'verdict.txt'='4c0134b8930bd1796f8fc0a7d0ca587f9e07a8bd413d1ede432136014ac3d246'
        'core_verdict.txt'='83557e6f1b5c504a56236b7e8383170c9fa122d45115daaef7cd4292938e7c29'
        'native_verdict.txt'='0de953ceb9f68c0b4729fac3a8b17936493694295bcc7213ffa922cbbf1abdf6'
        'native_dependencies.txt'='279a32728c2343cb1639016b6a9adc8d49aeaf3a7ce0c23eeb5774d909d03152'
        'wet_family.log'='f7a4e794856f393daaa76f487a28a4587119f0072e3a407d9e475737ba5bdda4'
        'wet_composite.log'='1fb2f1765d6a56ddfff8d026e6eb26d36ef8043b127c4ae3467a908ff0dc5ab8'
        'wet_saddle.log'='3b96b2b35f656f07a7dc893a0235b1ada59328b69cd6d5310180db1a6343093e'
        'cap_family.log'='fb3dc5411e9dec013dc348bad650014e2137e151ab177c16ca8ecbd2d45bee02'
        'test_hydraulic_variable_discharge.log'='2afbfd8ecb84b0f4169eabe42591813dc4be5954412c4f20d93d1ddf73370036'
        'test_hydraulic_geometric_seed.log'='b0995a1a9b3522de5ecc465ce893a51562fa93cb0885d9052a00470ce09b65e0'
        'test_hydraulic_dynamic_geometry.log'='a9c7de33ab072084d2cef25d25e92bd5391473102d9cc0b70b6080fc14dbf71c'
        'test_hydraulic_expanded_shoreline.log'='956fb073591606cac256552bea855178b28030c2122e34d948af0df139898a05'
        'test_hydraulic_implicit_basin.log'='aabe4ede99e14d457301fe6b55f3fa004fa6fa8d5a596dc8c2506616ddaa634c'
        'test_hydraulic_implicit_hierarchy.log'='09fd140ec687d4bbf997ed5efc6faaad7089c52818c3d870b651bcd038c54b99'
        'test_hydraulic_implicit_large_profile.log'='ff8d4d4a5eb2124e8fc0b83c5251cb13e80c3a16883356c247c2046bdc3dcc53'
        'test_hydraulic_implicit_merge.log'='1487220d97a2149e1cdfb2f5fe69378065182ff2554b282499287289b2078ca3'
        'test_hydraulic_implicit_quantized_merge.log'='a247ddfc4be9cf4c53540e6938130348ea6621831a9c82ff93bf86ff1d0d9153'
        'test_hydraulic_implicit_view.log'='e1b6d11333d7d110dd52327ddc95d79928e8c9d88493bea608a190b398b0e28a'
        'test_hydraulic_network_merge.log'='d8ae2cfef96d27a84c28a0b69501cd11adc939d768731affd43643ca25a077f3'
        'test_hydraulic_network_multilink.log'='5ea0f099a410c0253d36c74f7fbedd4463eef2a714c3e22339ea0456133562d3'
    }
    foreach ($file in $hashes.Keys) {
        if ((Get-FileHash -LiteralPath (Join-Path $reuse $file)).Hash.ToLowerInvariant() -ne $hashes[$file]) { throw "Prior R6B9 receipt mismatch: $file" }
    }
    if ((Get-Content "$reuse/source.txt" -First 1).Trim() -ne $prior) { throw 'Prior R6B9 source mismatch' }
    Check-Marker "$reuse/verdict.txt" '^HYD AUTO EDIT R6B9 CAP FAMILY RECONCILIATION FOCALS PASS'
    Check-Marker "$reuse/core_verdict.txt" '^HYD AUTO EDIT R6B9 CORE PASS affected=20 reused=0'
    'HYD AUTO EDIT R6B10 PRIOR R6B9 PASS artifact=18431585439' | Tee-Object -FilePath "$out/prior.txt"
    $engineHash=(Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256).Hash
    if ($engineHash -ne '87A84A78114103E28CB15EB35C5D7BEE896405155ECA258720CD63C63E01D7C3') { throw 'R14 engine hash mismatch' }
    Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256 | Out-File "$out/engine.txt"
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'MSVC missing' }
        & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
    }

    # Only retained storage, its binding and the new case may change.
    # The other 12 Core suites do not include the changed storage header.
    $changed=@(git diff --name-only $prior HEAD -- native tests/clean_hydraulics third_party)
    $allowed=@('native/src/clean_hydraulics/implicit_storage_revision.hpp','native/src/domain_snapshot_probe.cpp','tests/clean_hydraulics/test_hydraulic_auto_cap_family.cpp')
    foreach ($path in $changed) { if ($allowed -notcontains $path) { throw "Unexpected Core/native scope: $path" } }
    foreach ($test in @('test_hydraulic_variable_discharge','test_hydraulic_geometric_seed','test_hydraulic_dynamic_geometry','test_hydraulic_expanded_shoreline','test_hydraulic_implicit_basin','test_hydraulic_implicit_hierarchy','test_hydraulic_implicit_large_profile','test_hydraulic_implicit_merge','test_hydraulic_implicit_quantized_merge','test_hydraulic_implicit_view','test_hydraulic_network_merge','test_hydraulic_network_multilink')) {
        Copy-Item -LiteralPath "$reuse/$test.log" -Destination "$out/$test.log"
    }
    foreach ($test in @('test_hydraulic_auto_cap_family','test_hydraulic_auto_wet_saddle','test_hydraulic_auto_cap_rejoin','test_hydraulic_auto_cap_outlets','test_hydraulic_auto_cap_partition','test_hydraulic_auto_edit','test_hydraulic_auto_edit_mouth','test_hydraulic_storage_revision')) {
        $swCore=[Diagnostics.Stopwatch]::StartNew()
        & cl.exe /nologo /Dsmall=char /std:c++20 /EHsc /O2 /W4 /WX /I native/src "tests/clean_hydraulics/$test.cpp" "/Fo$out/$test.obj" "/Fe$out/$test.exe" *> "$out/$test.build.log"
        if ($LASTEXITCODE -ne 0) { Get-Content "$out/$test.build.log"; throw "Core build failed: $test" }
        & "$out/$test.exe" *> "$out/$test.log"
        $rc=$LASTEXITCODE; Timing $test $swCore.ElapsedMilliseconds
        if ($rc -ne 0) { Get-Content "$out/$test.log"; throw "Core failed: $test" }
        Remove-Item -LiteralPath "$out/$test.obj","$out/$test.exe" -Force
    }
    Check-Marker "$out/test_hydraulic_auto_cap_partition.log" '^HYD AUTO CAP PARTITION CORE PASS'
    Check-Marker "$out/test_hydraulic_auto_cap_partition.log" '^HYD AUTO CAP PARTITION GUARDS PASS'
    Check-Marker "$out/test_hydraulic_auto_edit.log" '^HYD AUTO EDIT CUT CORE PASS'
    Check-Marker "$out/test_hydraulic_auto_edit_mouth.log" '^HYD AUTO EDIT BANK CORE PASS'
    Check-Marker "$out/test_hydraulic_auto_edit_mouth.log" '^HYD AUTO EDIT NEW OUTLET CORE PASS'
    Check-Marker "$out/test_hydraulic_storage_revision.log" '^HYD STORAGE RECONCILE CORE PASS'
    Check-Marker "$out/test_hydraulic_storage_revision.log" '^HYD STORAGE WET PARTITION CORE PASS'
    Check-Marker "$out/test_hydraulic_variable_discharge.log" '^HYD VARIABLE DISCHARGE CORE PASS'
    Check-Marker "$out/test_hydraulic_geometric_seed.log" '^HYD GEOMETRIC DOM SEED CORE PASS'
    Check-Marker "$out/test_hydraulic_auto_cap_outlets.log" '^HYD AUTO CAP OUTLET CORE PASS plane=5 '
    Check-Marker "$out/test_hydraulic_auto_cap_outlets.log" '^HYD AUTO CAP OUTLET CORE PASS plane=5.125 '
    foreach ($plane in @('0','5','5.125')) { Check-Marker "$out/test_hydraulic_auto_cap_rejoin.log" "^HYD AUTO CAP REJOIN CORE PASS plane=$plane .*resplit=true .*submerged_saddle=true" }
    foreach ($axis in @(0,1)) { Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" "^HYD AUTO WET SADDLE CORE PASS transpose=$axis .*exact_curves=true exact_faces=true dry_ownership=true no_full_capture=true joint_edit_guard=true" }
    foreach ($axis in @(0,1)) { Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" "^HYD AUTO WET SADDLE LIFECYCLE CORE PASS transpose=$axis .*closed_reopened=true stock_preserved=true no_full_capture=true" }
    Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" '^HYD AUTO WET SADDLE DISPLACED GUARD PASS no_partial_commit=true'
    foreach ($grid in @(0,1)) {
        Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" "^HYD AUTO WET MULTI SUBMERGED CORE PASS grid=$grid stable_owners=true stock_room=true"
        Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" "^HYD AUTO WET MULTI CORE PASS grid=$grid .*exact_curves=true dry_ownership=true full_capture=false"
        Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" "^HYD AUTO WET MULTI LIFECYCLE CORE PASS grid=$grid .*selective_close_reopen=true exact_curves=true stock_preserved=true incomplete_family_guard=true"
    }
    foreach ($plane in @('4','4.125')) {
        Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" "^HYD AUTO WET OUTLET CORE PASS plane=$plane unique_owner=true joint_reedit=true close_reopen=true exact_outlet=true"
    }
    Get-Content "$out/test_hydraulic_auto_wet_saddle.log" | Where-Object { $_ -match '^HYD AUTO WET .*PASS' }
    foreach ($axis in @(0,1)) { Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" "^HYD AUTO WET INTERIOR DISPLACEMENT CORE PASS transpose=$axis .*displaced_ml=[1-9][0-9]* old_ownership=true exact_curves=true no_full_capture=true" }
    Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" '^HYD AUTO WET BENT GROW COMPRESSION CORE PASS exact_new_columns=true restored_geometry=true interior_displaced_ml=125000 preserved_stock=true'
    Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" '^HYD AUTO WET BENT FAMILY CORE PASS children=2 segments=3 .*exact_curves=true exhaustive_ownership=true joint_reedit=true no_full_capture=true'
    Check-Marker "$out/test_hydraulic_auto_wet_saddle.log" '^HYD AUTO WET CONTOUR FAMILY CORE PASS children=2 segments=4 .*annular_owner=true exact_curves=true joint_reedit=true no_full_capture=true'
    Check-Marker "$out/test_hydraulic_auto_cap_family.log" '^HYD AUTO CAP FAMILY CORE PASS .*nested_split=true lower_extension=true partial_rejoin=true independent_rejoins=true parallel_rejoins=true full_rejoin=true exact_curves=true lineage_guard=true low_saddle_guard=true slab_guard=true current_stocks=true no_full_capture=true'
    Check-Marker "$out/test_hydraulic_auto_cap_family.log" '^HYD IMPLICIT CAPACITY ROUNDING GUARDS PASS half_up=true outside_roundoff_band=true'
    Check-Marker "$out/test_hydraulic_dynamic_geometry.log" '^HYD DYNAMIC GEOMETRY CORE PASS'
    Check-Marker "$out/test_hydraulic_expanded_shoreline.log" '^HYD SHORELINE CORE PASS'
    Check-Marker "$out/test_hydraulic_implicit_basin.log" '^HYD IMPLICIT CORE PASS'
    Check-Marker "$out/test_hydraulic_implicit_hierarchy.log" '^HYD HIERARCHY CORE PASS'
    Check-Marker "$out/test_hydraulic_implicit_large_profile.log" '^HYD LARGE PROFILE CORE PASS'
    Check-Marker "$out/test_hydraulic_implicit_merge.log" '^HYD MERGE CORE PASS'
    Check-Marker "$out/test_hydraulic_implicit_quantized_merge.log" '^HYD QUANTIZED MERGE CORE PASS'
    Check-Marker "$out/test_hydraulic_implicit_view.log" '^HYD IMPLICIT VIEW CORE PASS'
    Check-Marker "$out/test_hydraulic_network_merge.log" '^HYD NETWORK MERGE CORE PASS'
    Check-Marker "$out/test_hydraulic_network_multilink.log" '^HYD NETWORK MULTILINK CORE PASS'
    foreach ($plane in @('9','9.125')) { Check-Marker "$out/test_hydraulic_auto_cap_family.log" "^HYD AUTO CAP FAMILY OUTLET CORE PASS plane=$plane .*nested_split=true partial_rejoin=true full_rejoin=true unique_apertures=true exact_curves=true exact_faces=true parallel_rejoins=true cut_edit_guard=true conserved=true" }
    'HYD AUTO EDIT R6B10 CORE PASS affected=8 reused=12 prior_artifact=18431585439'      | Tee-Object -FilePath "$out/core_verdict.txt"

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
    Run-Godot 'wet_saddle' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_wet_saddle.gd') 90000
    Check-Marker "$out/wet_saddle.log" '^HYD AUTO WET SADDLE APERTURE GUARD PASS no_partial_commit=true conserved=true'
    foreach ($kind in @('FOCAL','NATIVE')) {
        Check-Marker "$out/wet_saddle.log" "^HYD AUTO WET SADDLE $kind PASS .*independent=true rated_overflow=true quiet_merge=true forced_release=true joint_edit_guard=true full_recaptures=0 no_scout=true conserved=true"
    }
    foreach ($kind in @('FOCAL','NATIVE')) {
        Check-Marker "$out/wet_saddle.log" "^HYD AUTO WET SADDLE LIFECYCLE $kind PASS raise=true close=true reopen=true lower=true stable_ids=true stock_preserved=true full_recaptures=0"
    }
    Get-Content "$out/wet_saddle.log" | Where-Object { $_ -match '^HYD AUTO WET SADDLE .*PASS|^HYD_LAB AUTO_EDIT_WET_PARTITION ' }
    Run-Godot 'wet_family' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_wet_family.gd') 90000
    Check-Marker "$out/wet_family.log" '^HYD AUTO WET FAMILY GUARD PASS no_partial_commit=true'
    foreach ($kind in @('FOCAL','NATIVE')) {
        foreach ($grid in @('true','false')) {
            Check-Marker "$out/wet_family.log" "^HYD AUTO WET FAMILY $kind PASS grid=$grid .*selective_close_reopen=true stable_ids=true rated_flow=true no_scout=true full_recaptures=0 conserved=true"
        }
        Check-Marker "$out/wet_family.log" "^HYD AUTO WET FAMILY EXTERNAL $kind PASS incoming_ml=2350 outgoing_ml=1650 stable_endpoint=true stable_launch=true stable_due=true joint_reedit=true close_reopen=true no_scout=true full_recaptures=0 conserved=true"
    }
    foreach ($kind in @('FOCAL','NATIVE')) {
        foreach ($grid in @('true','false')) {
            Check-Marker "$out/wet_family.log" "^HYD AUTO WET FAMILY QUIET $kind PASS grid=$grid whole_merge=true forcing_release=true transport_release=true edited_split=true closed_components=true reopen=true remerged=true stable_ids=true conserved=true"
        }
    }
    Check-Marker "$out/wet_family.log" '^HYD AUTO WET INTERIOR DISPLACEMENT NATIVE PASS .*displaced_ml=[1-9][0-9]* delivered_ml=[1-9][0-9]* old_ownership=true rated_flow=true no_scout=true full_recaptures=0 conserved=true'
    Get-Content "$out/wet_family.log" | Where-Object { $_ -match '^HYD AUTO WET FAMILY .*PASS|^HYD AUTO WET INTERIOR DISPLACEMENT .*PASS|^HYD_LAB AUTO_WET_FAMILY_EDIT ' }
    Run-Godot 'wet_composite' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_wet_composite.gd') 90000
    foreach ($kind in @('FOCAL','NATIVE')) {
        Check-Marker "$out/wet_composite.log" "^HYD AUTO WET COMPOSITE $kind PASS ring=false links=3 .*selective_edit=true unique_ownership=true growth=true rated_flow=true quiet_merge=true atomic_release=true no_scout=true full_recaptures=0 conserved=true"
        Check-Marker "$out/wet_composite.log" "^HYD AUTO WET COMPOSITE $kind PASS ring=true links=4 .*selective_edit=true unique_ownership=true growth=false rated_flow=true quiet_merge=true atomic_release=true no_scout=true full_recaptures=0 conserved=true"
    }
    Check-Marker "$out/wet_composite.log" '^HYD AUTO WET COMPOSITE COMPRESSION NATIVE PASS .*displaced_ml=[1-9][0-9]* conserved=true'
    Get-Content "$out/wet_composite.log" | Where-Object { $_ -match '^HYD AUTO WET COMPOSITE .*PASS' }
    Run-Godot 'cap_family' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_cap_family.gd') 90000
    Check-Marker "$out/cap_family.log" '^HYD AUTO CAP FAMILY LEDGER GUARDS PASS duplicate_lineage=true stock_mismatch=true no_partial_commit=true'
    foreach ($kind in @('FOCAL','NATIVE')) {
        Check-Marker "$out/cap_family.log" "^HYD AUTO CAP FAMILY $kind PASS .*nested_split=true lower_extension=true partial_rejoin=true independent_rejoins=true full_rejoin=true retired_aliases=true delivered_ml=2000 stable_due=true full_recaptures=0 no_scout=true conserved=true"
    }
    Get-Content "$out/cap_family.log" | Where-Object { $_ -match '^HYD AUTO CAP FAMILY .*PASS' }
    Run-Godot 'cap_family_outlets' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_cap_family_outlets.gd') 90000
    Check-Marker "$out/cap_family_outlets.log" '^HYD AUTO CAP FAMILY EXTERNAL LEDGER GUARDS PASS missing_map=true foreign_parent=true changed_launch=true no_partial_commit=true'
    foreach ($kind in @('FOCAL','NATIVE')) {
        foreach ($mode in @('DISJOINT','PARALLEL')) {
            Check-Marker "$out/cap_family_outlets.log" "^HYD AUTO CAP FAMILY EXTERNAL $kind PASS mode=$mode dirty=false .*nested_split=true partial_rejoin=true full_rejoin=true incoming_ml=1750 outgoing_ml=4850 held_ml=0 stable_port=true stable_due=true current_debit=true no_scout=true full_recaptures=0 conserved=true"
        }
        Check-Marker "$out/cap_family_outlets.log" "^HYD AUTO CAP FAMILY EXTERNAL $kind PASS mode=DIRTY dirty=true .*nested_split=true partial_rejoin=true full_rejoin=false incoming_ml=1750 outgoing_ml=1500 held_ml=3350 stable_port=true stable_due=true current_debit=true no_scout=true full_recaptures=0 conserved=true"
    }
    Get-Content "$out/cap_family_outlets.log" | Where-Object { $_ -match '^HYD AUTO CAP FAMILY EXTERNAL .*PASS' }
    Run-Godot 'cap_rejoin'    @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_cap_rejoin.gd') 90000
    Check-Marker "$out/cap_rejoin.log" '^HYD AUTO CAP REJOIN LEDGER GUARDS PASS'
    foreach ($kind in @('FOCAL','NATIVE')) {
        Check-Marker "$out/cap_rejoin.log" "^HYD AUTO CAP REJOIN $kind PASS mode=DISJOINT .*incoming_ml=1750 outgoing_ml=4850 held_ml=0 .*conserved=true"
        Check-Marker "$out/cap_rejoin.log" "^HYD AUTO CAP REJOIN $kind PASS mode=DIRTY .*incoming_ml=1750 outgoing_ml=1500 held_ml=3350 .*conserved=true"
        Check-Marker "$out/cap_rejoin.log" "^HYD AUTO CAP REJOIN $kind GUARDS PASS wet_saddle=true no_partial_commit=true conserved=true"
    }
    Get-Content "$out/cap_rejoin.log" | Where-Object { $_ -match '^HYD AUTO CAP REJOIN .*PASS|^HYD_LAB AUTO_EDIT_CAP_REJOIN ' }
    Run-Godot 'cap_outlets' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_cap_outlets.gd') 90000
    Check-Marker "$out/cap_outlets.log" '^HYD AUTO CAP OUTLET GUARDS PASS'
    foreach ($kind in @('FOCAL','NATIVE')) {
        Check-Marker "$out/cap_outlets.log" "^HYD AUTO CAP OUTLET $kind PASS mode=DISJOINT .*delivered_ml=4650 held_ml=0 .*conserved=true"
        Check-Marker "$out/cap_outlets.log" "^HYD AUTO CAP OUTLET $kind PASS mode=DIRTY .*delivered_ml=1000 held_ml=2650 .*conserved=true"
    }
    Get-Content "$out/cap_outlets.log" | Where-Object { $_ -match '^HYD AUTO CAP OUTLET .*PASS|^HYD_LAB AUTO_EDIT_CAP_PARTITION ' }
    Run-Godot 'cap_arrivals' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_cap_arrivals.gd') 90000
    Check-Marker "$out/cap_arrivals.log" '^HYD AUTO CAP ARRIVAL GUARDS PASS'
    Check-Marker "$out/cap_arrivals.log" '^HYD AUTO CAP ARRIVAL UNKNOWN PASS native=false'
    Check-Marker "$out/cap_arrivals.log" '^HYD AUTO CAP ARRIVAL UNKNOWN PASS native=true'
    foreach ($kind in @('FOCAL','NATIVE')) {
        Check-Marker "$out/cap_arrivals.log" "^HYD AUTO CAP ARRIVAL $kind PASS mode=DISJOINT .*delivered_ml=3650 held_ml=0 .*conserved=true"
        Check-Marker "$out/cap_arrivals.log" "^HYD AUTO CAP ARRIVAL $kind PASS mode=DIRTY .*delivered_ml=1650 held_ml=2000 .*conserved=true"
        Check-Marker "$out/cap_arrivals.log" "^HYD AUTO CAP ARRIVAL $kind PASS mode=DIRTY_NEW .*delivered_ml=2000 held_ml=1650 .*conserved=true"
    }
    Get-Content "$out/cap_arrivals.log" | Where-Object { $_ -match '^HYD AUTO CAP ARRIVAL .*PASS|^HYD_LAB AUTO_EDIT_CAP_PARTITION ' }
    Run-Godot 'cap_partition' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_cap_partition.gd') 90000
    foreach ($marker in @('LEDGER GUARDS','FOCAL','NATIVE')) { Check-Marker "$out/cap_partition.log" "^HYD AUTO CAP PARTITION $marker PASS" }
    Get-Content "$out/cap_partition.log" | Where-Object { $_ -match '^HYD AUTO CAP PARTITION .*PASS|^HYD_LAB AUTO_EDIT_CAP_PARTITION ' }
    Run-Godot 'auto_session' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_session.gd') 60000
    foreach ($m in @('BACKGROUND GROWTH','RECIPROCAL PREFETCH','MERGED PREFETCH','CAPACITY PREFETCH','RETAINED DOM','REBOUND CUT','NATIVE GEOMETRIC REUSE','DOM CONTROL SEED','CREST CACHE POLICY','ADAPTER')) { Check-Marker "$out/auto_session.log" "^HYD AUTO $m FOCAL PASS" }

    Run-Godot 'edit_interface' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_interface.gd') 90000
    foreach ($m in @('FOCAL','GUARDS','LEGACY','NATIVE')) { Check-Marker "$out/edit_interface.log" "^HYD AUTO EDIT INTERFACE $m PASS" }
    Get-Content "$out/edit_interface.log" | Where-Object { $_ -match '^HYD AUTO EDIT INTERFACE .*PASS|^HYD_LAB AUTO_EDIT_INTERFACE ' }
    Run-Godot 'edit_router' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit.gd') 60000
    Check-Marker "$out/edit_router.log" '^HYD AUTO EDIT ROUTER FOCAL PASS'
    Run-Godot 'edit_native_session' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_native.gd') 60000
    Run-Godot 'edit_mouth_native' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_edit_mouth.gd') 60000
    Check-Marker "$out/edit_native_session.log" '^HYD AUTO EDIT NATIVE SESSION PASS .*rebind_complete=true'
    Check-Marker "$out/edit_mouth_native.log" '^HYD AUTO EDIT MOUTH NATIVE PASS .*conserved=true'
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
    Check-Marker "$out/edit_mouth_native.log" '^HYD AUTO EDIT BANK NATIVE PASS .*conserved=true'
    Run-Godot 'edit_stranded_dom' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_stranded_dom.gd') 60000
    Check-Marker "$out/edit_stranded_dom.log" '^HYD AUTO EDIT STRANDED DOM NATIVE PASS .*conserved=true'
    Check-Marker "$out/edit_mouth_native.log" '^HYD AUTO EDIT NEW OUTLET NATIVE PASS .*conserved=true'
    Run-Godot 'edit_stranded_route' @('--headless','--path','godot','--script','res://tests/test_hydraulic_auto_stranded_route.gd') 90000
    Check-Marker "$out/edit_stranded_route.log" '^HYD AUTO EDIT STRANDED ROUTE GUARDS PASS'
    Check-Marker "$out/edit_stranded_route.log" '^HYD AUTO EDIT STRANDED ROUTE FOCAL PASS new_receiver=false moved_ml=2000'
    Check-Marker "$out/edit_stranded_route.log" '^HYD AUTO EDIT STRANDED ROUTE REEDIT PASS frozen_ml=2000'
    Check-Marker "$out/edit_stranded_route.log" '^HYD AUTO EDIT STRANDED ROUTE NATIVE PASS new_receiver=false moved_ml=2000'
    Check-Marker "$out/edit_stranded_route.log" '^HYD AUTO EDIT STRANDED ROUTE NATIVE PASS new_receiver=true moved_ml=2000'
    Get-Content "$out/edit_stranded_route.log" | Where-Object { $_ -match '^HYD AUTO EDIT STRANDED ROUTE .*PASS|^HYD_LAB AUTO_STRANDED_ROUTE' }
    'HYD AUTO EDIT R6B10 EXTERNAL CAP FAMILY FOCALS PASS nested_cap_split=true partial_cap_union=true concurrent_unions=true stable_cut_ownership=true incoming_outgoing_lineage=true dirty_route_retained=true current_debit=true stock_conserved=true generalized_wet_repartition_pending=true natural_edited_cascade_pending=true' | Tee-Object -FilePath "$out/verdict.txt"
} finally { Timing 'total' $clock.ElapsedMilliseconds }


