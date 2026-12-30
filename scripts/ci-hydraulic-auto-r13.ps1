# Isolated runner: no engine rebuild, no changes to owner's worktree.
param([string]$OwnerRoot='C:\Dev\sandbox-self-godot-voxel-fluids\sandbox_v3_clean',
      [string]$GodotExe='C:\Dev\sandbox-self-godot-voxel-fluids\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe')
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$out=Join-Path $root 'ci-hydraulic-r13-evidence'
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
    # Authenticate every reused R12 receipt. Only the read-only auditor is new.
    $r12='2cad1c67b56763888dc8f3e36a54aa457f1adb79'
    git merge-base --is-ancestor $r12 HEAD
    if ($LASTEXITCODE -ne 0) { throw 'R12 not ancestral' }
    $delta=@(git diff --name-only $r12 HEAD -- native third_party godot extension_api.json tests | Where-Object { $_ -ne 'godot/tests/test_hydraulic_post_merge_archive.gd' })
    if ($LASTEXITCODE -ne 0 -or $delta.Count -ne 0) { throw "R12 qualification inputs changed: $delta" }
    $reuse=Join-Path $root 'ci-hydraulic-r12-reuse'
    $expected=@{
        'source.txt'='b9f2f3d8e9c8049d46b88d6d9fbb60e31af2da5720ad133a18c87195a44f7493'
        'native_base.txt'='de0e8a3c2215aff21a60719e875d0b719dfc9acc966bba65104d6c5978725476'
        'engine.txt'='0574eaa75f65ea86eca4ee30ac4fe9ca76e8803d33254647a1a6db4a67bf3b2a'
        'dll.txt'='cf2ca5a7863c1e11dc8f3db2bbc50ad50a71259d46825ceedb8af990cbb9db87'
        'core.log'='a99d4caae897e03512383a1908f092d7a797d395da7437b1cc0962f890a3ee73'
        'auto_network.log'='2bc132e91bf9ab3ff8be1cbac79ab7147c951b08dcb0cd510cfcd95d6af62079'
        'auto_session.log'='214b497ba98e8b7425c938c55faf79e69fb885bf519df5b7d47591840b81e286'
        'bank_recovery.log'='c45f290b099a6700494ef831f3833a5c197a0ce06f00677f21bafaa04abb79f5'
        'cut_recovery.log'='aada0f4f27e0241bf1cb401767977c857022bd1e16b4ba1a77069c7c44db7054'
        'geometric_scout.log'='edc523bea952a76d3ad462da270fc4bf1ba8e65052239e4022c7d1ff0f916451'
        'scout_batch.log'='c94ca16f16422b35c4c2e0844cb63c2c07982e7d6dea35db1f8f4a7f6a2dd468'
        'runtime_summary.log'='b078cb466eee9345e570205acfb09584c0f6efb0ca63d8a38e7f68798a6c83fe'
        'timings.log'='9b50f988bf2536cc89cd4c770bf84b5f388d8d654d733edf6bbb51b0a8544841'
        'network_history.bin'='17e1dd579a7b2454a944885048ce6f597514994c6cf87b0a8d931d1b58b6de93'
    }
    foreach ($file in $expected.Keys) {
        $path=Join-Path $reuse $file
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected[$file]) { throw "R12 receipt hash mismatch: $file" }
    }
    if ((Get-Content "$reuse/source.txt" -First 1).Trim() -ne $r12) { throw 'R12 receipt source mismatch' }
    foreach ($item in @(@{Name='engine';Path=$GodotExe},@{Name='dll';Path=$sourceDll})) {
        $hash=[regex]::Matches((Get-Content -Raw "$reuse/$($item.Name).txt"),'(?i)\b[0-9a-f]{64}\b')
        if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "R12 $($item.Name) hash mismatch" }
    }
    'HYD CI R12 REUSE PASS run=52800266890 artifact=18261612656 source=2cad1c67b56763888dc8f3e36a54aa457f1adb79 unchanged_runtime=true core_and_six_focals_reused=true' | Tee-Object -FilePath "$out/r12_reuse.txt"
    Run-Godot 'import' @('--headless','--editor','--path','godot','--import') 90000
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
        HYD_LAB_CI_REPLAY_MS='660000'; HYD_LAB_CI_REPLAY_TICKS='52000'
    }
    foreach ($k in $flags.Keys) { [Environment]::SetEnvironmentVariable($k,$flags[$k],'Process') }
    Run-Godot 'runtime' @('--headless','--rendering-method','gl_compatibility','--max-fps','60','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') 750000
    Get-Content "$out/runtime.log" | Where-Object { $_ -match '^HYD_LAB (CI_REPLAY_END|GEOMETRIC_SCOUT_RESULT|GEOMETRIC_SCOUT_FALLBACK|AUTO_BASIN PASS|AUTO_LINK PASS|AUTO_DOM_|AUTO_RECIPROCAL|VARIABLE_LOWER_CAPTURE|VARIABLE_SUBBAND_|VARIABLE_BANK_FIRST_CRESTS|VARIABLE_BANK_CREST|VARIABLE_CUT_PREFIX_|AUTO_CONTROL PASS|AUTO_CONTROL_PENDING|AUTO_CONTROL_PREFETCH|AUTO_DISCOVERY_QUEUED|VARIABLE_OUTLET_NOMINATION|VARIABLE_EXTENSION_NOMINATION|VARIABLE_PORT_OBSERVATION_PENDING|AUTO_MERGE|AUTO_SPLIT|AUTO_EXTENDED_CASCADE_CLOSE|AUTO_SESSION|AUTO_HISTORY|AUTO_CREST_CACHE_)|^V3_RUNTIME_CLEAN_CLOSE_PASS' } | Tee-Object -FilePath "$out/runtime_summary.log"
    Check-Marker "$out/runtime.log" '^HYD_LAB CI_REPLAY_END'
    Check-Marker "$out/runtime.log" '^V3_RUNTIME_CLEAN_CLOSE_PASS'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_HISTORY PASS .*conserved=true'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_SESSION PASS .*conserved=true .*no_authority=true'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_EXTENDED_CASCADE_CLOSE PASS .*conserved=true'
    # Independent read-only check of live publication, post-publication flow, and retained merge history.
    try {
        Run-Godot 'post_merge_audit' @('--headless','--path','godot','--script','res://tests/test_hydraulic_post_merge_archive.gd','--',"$out/network_history.bin","$out/runtime.log") 60000
        Check-Marker "$out/post_merge_audit.log" '^HYD R13 POST_MERGE_GROWTH PASS .*conserved=true'
    } finally {
        if (Test-Path "$out/post_merge_audit.log") { Get-Content "$out/post_merge_audit.log" | Tee-Object -FilePath "$out/runtime_summary.log" -Append }
    }
} finally { Timing 'total' $clock.ElapsedMilliseconds }
