# Isolated runner: no engine rebuild, no changes to owner's worktree.
param([string]$OwnerRoot='C:\Dev\sandbox-self-godot-voxel-fluids\sandbox_v3_clean',
      [string]$GodotExe='C:\Dev\sandbox-self-godot-voxel-fluids\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe')
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$out=Join-Path $root 'ci-hydraulic-r9-evidence'
New-Item -ItemType Directory -Force $out | Out-Null
$base='3315243e7f0dac50b35d475229c0740b0c4282ac'
$prior=Join-Path $OwnerRoot 'worlds/scout_certifications/hydraulic_network_auto_20261230_074629_995'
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
    git merge-base --is-ancestor $base HEAD
    if ($LASTEXITCODE -ne 0) { throw 'R8 not ancestral' }
    $changes=@(git diff --name-only $base HEAD -- native third_party godot/bin godot/project.godot extension_api.json)
    if ($LASTEXITCODE -ne 0 -or $changes.Count -ne 0) { throw 'R8 Native fingerprint inputs changed; do not reuse DLL' }
    if ((Get-Content "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong R8 evidence' }
    Check-Marker "$prior/core_verdict.txt" '^HYD AUTO NATIVE BOUNDARY CORE PASS'
    Check-Marker "$prior/native_verdict.txt" '^HYD AUTO NATIVE INCREMENTAL BUILD PASS'
    $sourceDll=Join-Path $OwnerRoot 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
    foreach ($item in @(@{Name='engine';Path=$GodotExe},@{Name='dll';Path=$sourceDll})) {
        $hash=[regex]::Matches((Get-Content -Raw "$prior/$($item.Name).txt"),'(?i)\b[0-9a-f]{64}\b')
        if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "R8 $($item.Name) hash mismatch" }
        Get-FileHash -LiteralPath $item.Path -Algorithm SHA256 | Out-File "$out/$($item.Name).txt"
    }
    $dest=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
    New-Item -ItemType Directory -Force (Split-Path $dest) | Out-Null
    Copy-Item -LiteralPath $sourceDll -Destination $dest -Force
    if ((Get-FileHash $dest).Hash -ne (Get-FileHash $sourceDll).Hash) { throw 'DLL copy mismatch' }
    Write-Host 'HYD CI R8 NATIVE ENGINE REUSE PASS'
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'MSVC missing' }
        & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
    }
    Push-Location $out
    try {
        $sw=[Diagnostics.Stopwatch]::StartNew()
        & cl.exe /nologo /Dsmall=char /std:c++20 /EHsc /O2 /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_variable_discharge.cpp" /Fe:variable_discharge.exe *> core.build.log
        $rc=$LASTEXITCODE; Timing 'core_build' $sw.ElapsedMilliseconds
        if ($rc -ne 0) { Get-Content core.build.log; throw 'MSVC core compile failed' }
        $sw.Restart()
        & .\variable_discharge.exe *> core.log
        $rc=$LASTEXITCODE; Timing 'core_run' $sw.ElapsedMilliseconds
        Get-Content core.log
        if ($rc -ne 0) { throw 'Core failed' }
        foreach ($m in @('LOWER POCKET CORE','FRACTIONAL TERMINAL CORE','FINITE RESUME CORE','FINITE CUT CORE','FINITE OWNERSHIP CORE','FINITE COPLANAR CORE','FINITE OBLIQUE CORE','NATIVE CUT RECEIPT CORE','NATIVE BOUNDARY FOCAL','DISCHARGE CORE')) { Check-Marker "$out/core.log" "^HYD VARIABLE $m PASS" }
    } finally { Pop-Location }
    Run-Godot 'import' @('--headless','--editor','--path','godot','--import') 90000
    foreach ($case in @(
        @{Name='auto_network';Markers=@('RECIPROCAL PAIR','REVERSIBLE MERGE','STREAMING CACHE','EXTENDED CASCADE','INTERFACE')},
        @{Name='auto_session';Markers=@('RETAINED DOM','REBOUND CUT','NATIVE GEOMETRIC REUSE','DOM CONTROL SEED','CREST CACHE POLICY','ADAPTER')},
        @{Name='bank_recovery';Markers=@('LOWER CAPTURE','BANK SECTION','NATIVE BOUNDARY RECOVERY');Native=$true},
        @{Name='cut_recovery';Markers=@('DEFERRED NOMINATION','SUBBAND RECONCILIATION','COMMITTED EXTENSION')},
        @{Name='geometric_scout';Markers=@()},
        @{Name='scout_batch';Markers=@()}
    )) {
        $a=@('--headless','--path','godot','--script',('res://tests/test_hydraulic_'+$case.Name+'.gd'))
        if ($case.Native) { $a+=@('--','--native') }
        Run-Godot $case.Name $a 60000
        foreach ($m in $case.Markers) { Check-Marker "$out/$($case.Name).log" "^HYD AUTO $m FOCAL PASS" }
        if ($case.Native) { foreach ($m in @('NATIVE BOUNDARY','FINITE CUT','FINITE RESUME','FRACTIONAL TERMINAL')) { Check-Marker "$out/$($case.Name).log" "^HYD AUTO $m BINDING PASS" } }
        if ($case.Name -eq 'geometric_scout') { Check-Marker "$out/geometric_scout.log" '^HYD GEOMETRIC SCOUT VALLEY PASS'; Check-Marker "$out/geometric_scout.log" '^HYD GEOMETRIC SCOUT GUARDS PASS' }
        if ($case.Name -eq 'scout_batch') { Check-Marker "$out/scout_batch.log" '^HYD SCOUT BATCH POLICY FOCAL PASS'; Check-Marker "$out/scout_batch.log" '^HYD SCOUT BATCH MOTION FOCAL PASS'; Check-Marker "$out/scout_batch.log" '^HYD SCOUT COLLIDER WAIT FOCAL PASS' }
        Get-Content "$out/$($case.Name).log" | Where-Object { $_ -match '^HYD (AUTO|GEOMETRIC|SCOUT).* PASS' }
    }
    Write-Host 'HYD CI FOCALS PASS'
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
        HYD_LAB_CI_REPLAY_MS='420000'; HYD_LAB_CI_REPLAY_TICKS='35000'
    }
    foreach ($k in $flags.Keys) { [Environment]::SetEnvironmentVariable($k,$flags[$k],'Process') }
    Run-Godot 'runtime' @('--headless','--rendering-method','gl_compatibility','--max-fps','60','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') 510000
    Get-Content "$out/runtime.log" | Where-Object { $_ -match '^HYD_LAB (CI_REPLAY_END|GEOMETRIC_SCOUT_RESULT|GEOMETRIC_SCOUT_FALLBACK|AUTO_BASIN PASS|AUTO_LINK PASS|AUTO_DOM_|AUTO_RECIPROCAL|VARIABLE_LOWER_CAPTURE|VARIABLE_SUBBAND_COMMITTED|AUTO_MERGE|AUTO_EXTENDED_CASCADE_CLOSE|AUTO_SESSION|AUTO_HISTORY|AUTO_CREST_CACHE_)|^V3_RUNTIME_CLEAN_CLOSE_PASS' } | Tee-Object -FilePath "$out/runtime_summary.log"
    Check-Marker "$out/runtime.log" '^HYD_LAB CI_REPLAY_END'
    Check-Marker "$out/runtime.log" '^V3_RUNTIME_CLEAN_CLOSE_PASS'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_HISTORY PASS .*conserved=true'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_SESSION PASS .*conserved=true .*no_authority=true'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_EXTENDED_CASCADE_CLOSE PASS .*conserved=true'
    # Cascade is separate from revised geometry and actual steady-state qualification.
    Write-Host 'HYD CI REAL HEADLESS CASCADE PASS (not general network qualification)'
} finally { Timing 'total' $clock.ElapsedMilliseconds }
