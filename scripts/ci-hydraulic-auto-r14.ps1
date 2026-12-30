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
    # R13 is authentic, and only the impacted GDScript scheduling inputs changed.
    $r13='6e1f3f077d26ffc6ebc75dededd5809203c22936'
    git merge-base --is-ancestor $r13 HEAD
    if ($LASTEXITCODE -ne 0) { throw 'R13 not ancestral' }
    $allowed=@('godot/scripts/hydraulics/hydraulic_auto_session.gd','godot/scripts/hydraulics/hydraulic_scout_lab.gd','godot/tests/test_hydraulic_auto_session.gd','godot/tests/test_hydraulic_post_outlet_archive.gd')
    $delta=@(git diff --name-only $r13 HEAD -- native third_party godot extension_api.json tests)
    if ($LASTEXITCODE -ne 0 -or @($delta | Where-Object {$_ -notin $allowed}).Count -ne 0 -or @($allowed | Where-Object {$_ -notin $delta}).Count -ne 0) { throw "Unexpected R14 qualification input changes: $delta" }
    $reuse=Join-Path $root 'ci-hydraulic-r13-reuse'
    $expected=@{
        'source.txt'='5341eba3c9d6677945df38f8a386397af166bf52c9881499f34d9cf837652ce3'
        'native_base.txt'='de0e8a3c2215aff21a60719e875d0b719dfc9acc966bba65104d6c5978725476'
        'engine.txt'='0574eaa75f65ea86eca4ee30ac4fe9ca76e8803d33254647a1a6db4a67bf3b2a'
        'dll.txt'='cf2ca5a7863c1e11dc8f3db2bbc50ad50a71259d46825ceedb8af990cbb9db87'
        'r12_reuse.txt'='db652c6cd5c1c30f505359975ab2cfcf92586245c2c5fd0c6f2064ee9685b341'
        'runtime_summary.log'='5410993c5494ac0bbae2d242c4d46d142c91108a757e56cfef64b43fa8766519'
        'post_merge_audit.log'='f02f331792bb0b4b8c757383978d0f74615465b2f26c49854d88f8784fd04edb'
        'timings.log'='04826648835d1d5c2d9c5f1f60d6115082a6cf546e0f3165b03928453e0e2fa4'
        'runtime.log'='d5165a80942c1b310c907dff79badccc3c9c5664941ece3edc5eb45394464631'
        'network_history.bin'='2e54cfe3012f625eda77fc19e034246d30ef0c64f9dd71d2976257ca5d9536d6'
    }
    foreach ($file in $expected.Keys) {
        if ((Get-FileHash -LiteralPath (Join-Path $reuse $file) -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected[$file]) { throw "R13 receipt hash mismatch: $file" }
    }
    if ((Get-Content "$reuse/source.txt" -First 1).Trim() -ne $r13) { throw 'R13 receipt source mismatch' }
    Check-Marker "$reuse/post_merge_audit.log" '^HYD R13 POST_MERGE_GROWTH PASS'
    Check-Marker "$reuse/r12_reuse.txt" '^HYD CI R12 REUSE PASS'
    foreach ($item in @(@{Name='engine';Path=$GodotExe},@{Name='dll';Path=$sourceDll})) {
        $hash=[regex]::Matches((Get-Content -Raw "$reuse/$($item.Name).txt"),'(?i)\b[0-9a-f]{64}\b')
        if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "R13 $($item.Name) hash mismatch" }
    }
    'HYD CI R13 REUSE PASS run=52807772210 artifact=18266061143 source=6e1f3f077d26ffc6ebc75dededd5809203c22936 native_unchanged=true prior_qualification_reused=true auto_session_retested=true' | Tee-Object -FilePath "$out/r13_reuse.txt"
    Run-Godot 'import' @('--headless','--editor','--path','godot','--import') 90000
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
    Get-Content "$out/runtime.log" | Where-Object { $_ -match '^HYD_LAB (CI_REPLAY_END|CI_REPLAY_CHECKPOINT|AUTO_BACKGROUND_|AUTO_CONTROL_TIMING|AUTO_FIRST_DELIVERY PASS|GEOMETRIC_SCOUT_RESULT|GEOMETRIC_SCOUT_FALLBACK|AUTO_BASIN PASS|AUTO_LINK PASS|AUTO_DOM_|AUTO_RECIPROCAL|VARIABLE_LOWER_CAPTURE|VARIABLE_SUBBAND_|VARIABLE_BANK_FIRST_CRESTS|VARIABLE_BANK_CREST|VARIABLE_CUT_PREFIX_|AUTO_CONTROL PASS|AUTO_CONTROL_PENDING|AUTO_CONTROL_PREFETCH|AUTO_DISCOVERY_QUEUED|VARIABLE_OUTLET_NOMINATION|VARIABLE_EXTENSION_NOMINATION|VARIABLE_PORT_OBSERVATION_PENDING|AUTO_MERGE|AUTO_SPLIT|AUTO_EXTENDED_CASCADE_CLOSE|AUTO_SESSION|AUTO_HISTORY|AUTO_CREST_CACHE_)|^V3_RUNTIME_CLEAN_CLOSE_PASS' } | Tee-Object -FilePath "$out/runtime_summary.log"
    Check-Marker "$out/runtime.log" '^HYD_LAB CI_REPLAY_END'
    Check-Marker "$out/runtime.log" '^V3_RUNTIME_CLEAN_CLOSE_PASS'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_HISTORY PASS .*conserved=true'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_SESSION PASS .*conserved=true .*no_authority=true'
    Check-Marker "$out/runtime.log" '^HYD_LAB AUTO_EXTENDED_CASCADE_CLOSE PASS .*conserved=true'
    # Qualification of the final measured 100s window, not a speculative replay.
    try {
        Run-Godot 'post_outlet_audit' @('--headless','--path','godot','--script','res://tests/test_hydraulic_post_outlet_archive.gd','--',"$out/network_history.bin","$out/runtime.log") 60000
        Check-Marker "$out/post_outlet_audit.log" '^HYD R14 POST_OUTLET PASS .*conserved=true'
    } finally {
        if (Test-Path "$out/post_outlet_audit.log") { Get-Content "$out/post_outlet_audit.log" | Tee-Object -FilePath "$out/runtime_summary.log" -Append }
    }
} finally { Timing 'total' $clock.ElapsedMilliseconds }
