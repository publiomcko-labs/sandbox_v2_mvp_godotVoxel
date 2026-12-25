param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseNetworkEvidence = ".\worlds\scout_certifications\hydraulic_network_lab_20261225_065902_065",
    [string]$ReuseFixtureEvidence = ".\worlds\scout_certifications\hydraulic_network_synthetic_20261225_072915_974",
    [switch]$Manual
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$base='b26f2c72c2e906db5b1d8edc77a8f2aa3aa886e9'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head=(git rev-parse HEAD).Trim()
$prior=(Resolve-Path -LiteralPath $ReuseNetworkEvidence).Path
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong network owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Network receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/terrain_sdf.gd',
    'godot/scripts/scout_native_backend.gd',
    'godot/scripts/hydraulics/hybrid_scout_job.gd',
    'godot/tests/test_hydraulic_scout_spatial_rest.gd',
    'godot/scripts/hydraulics/hydraulic_network_fixture.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/tests/test_hydraulic_network_fixture_geometry.gd',
    'scripts/hydraulic-network-synthetic.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected source changes since network receipt; rebuild/requalify separately' }
foreach ($entry in @(
    @{ File='core_verdict.txt'; Pattern='^HYD NETWORK CORE FULL PASS \(6/6;' },
    @{ File='native_verdict.txt'; Pattern='^HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS\s*$' },
    @{ File='focal_verdict.txt'; Pattern='^HYD NETWORK FOCALS PASS \(6/6\)\s*$' },
    @{ File='runtime.log'; Pattern='^HYD_LAB WORLD_NORMAL PASS .*fixture=0' },
    @{ File='runtime.log'; Pattern='^HYD_LAB NETWORK_LINK PASS ' },
    @{ File='runtime.log'; Pattern='V3_RUNTIME_CLEAN_CLOSE_PASS' },
    @{ File='verdict.txt'; Pattern='^HYD NETWORK (REAL INCONCLUSIVE|NORMAL WORLD BRANCH REAL PASS)' }
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing prior network marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach ($item in @(@{File=$godot;Receipt='engine.txt'},@{File=$dll;Receipt='dll.txt'})) {
    $hash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior $item.Receipt)),'(?i)\b[0-9a-f]{64}\b')
    if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $item.File -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "Receipt mismatch $($item.Receipt)" }
}
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_network_synthetic_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_network.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD NETWORK SYNTHETIC PRIOR CORE NATIVE FOCALS AND ENGINE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
# The previous synthetic run passed native geometry, found both A mouths,
# and closed cleanly; do not rebuild or rerun those qualified components.
if ($ReuseFixtureEvidence) {
    $fixtureBase='d8559bb14129c921f7e089f86240c2e51f3d66be'
    $fixturePrior=(Resolve-Path -LiteralPath $ReuseFixtureEvidence).Path
    if ((Get-Content -LiteralPath "$fixturePrior/source.txt" -First 1).Trim() -ne $fixtureBase) { throw 'Wrong fixture geometry owner receipt' }
    git merge-base --is-ancestor $fixtureBase HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Fixture geometry receipt not ancestral' }
    $restAllowed=@(
        'docs/CLEAN_HYDRAULICS_HANDOFF.md',
        'godot/scripts/scout_native_backend.gd',
        'godot/scripts/hydraulics/hybrid_scout_job.gd',
        'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
        'godot/tests/test_hydraulic_scout_spatial_rest.gd',
        'scripts/hydraulic-network-synthetic.ps1'
    )
    $fixtureDiff=@(git diff --name-only $fixtureBase HEAD)
    if ($LASTEXITCODE -ne 0 -or @($fixtureDiff | Where-Object { $_ -notin $restAllowed }).Count -ne 0) { throw 'Fixture geometry or other dependencies changed; requalify separately' }
    foreach ($entry in @(
        @{File='focal_verdict.txt';Pattern='^HYD NETWORK SYNTHETIC GEOMETRY FOCAL PASS\s*$'},
        @{File='geometry.focal.log';Pattern='^HYD FIXTURE NATIVE GEOMETRY PASS\s*$'},
        @{File='runtime.log';Pattern='^HYD_LAB WORLD_SYNTHETIC PASS fixture=DIAMOND '},
        @{File='runtime.log';Pattern='^HYD_LAB NETWORK_MOUTHS scenario=1 count=2 .*partial=false certified=false\s*$'},
        @{File='runtime.log';Pattern='^HYD_LAB SYNTHETIC_BASIN A index=1 '},
        @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'},
        @{File='verdict.txt';Pattern='^HYD NETWORK SYNTHETIC INCONCLUSIVE'}
    )) {
        if (-not (Select-String -LiteralPath (Join-Path $fixturePrior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing fixture receipt $($entry.File)" }
    }
    foreach ($item in @(@{File=$godot;Receipt='engine.txt'},@{File=$dll;Receipt='dll.txt'})) {
        $hash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $fixturePrior $item.Receipt)),'(?i)\b[0-9a-f]{64}\b')
        if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $item.File -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "Fixture receipt mismatch $($item.Receipt)" }
    }
    foreach ($file in @('geometry.focal.stderr.log','runtime.stderr.log')) {
        if (Select-String -LiteralPath (Join-Path $fixturePrior $file) -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw "Fixture receipt errors $file" }
    }
    $fixturePrior | Set-Content "$out/reuse_fixture.txt"
    'HYD NETWORK SYNTHETIC GEOMETRY REUSED PASS (owner native focal and A mouth inventory)' | Tee-Object -FilePath "$out/focal_verdict.txt"
} else {
    $f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_network_fixture_geometry.gd','--','--native') -WorkingDirectory $root -RedirectStandardOutput "$out/geometry.focal.log" -RedirectStandardError "$out/geometry.focal.stderr.log" -PassThru
    if (-not $f.WaitForExit(180000)) { $f.Kill(); $f.WaitForExit(); throw 'Fixture geometry preflight timed out' }
    Get-Content "$out/geometry.focal.log"
    if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath "$out/geometry.focal.log" -Pattern '^HYD FIXTURE NATIVE GEOMETRY PASS\s*$' -Quiet) -or (Select-String -LiteralPath "$out/geometry.focal.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
        Get-Content "$out/geometry.focal.stderr.log" -Tail 50
        throw 'Synthetic fixture native geometry failed'
    }
    'HYD NETWORK SYNTHETIC GEOMETRY FOCAL PASS' | Tee-Object -FilePath "$out/focal_verdict.txt"
}
# Only affected motion criteria; no native build or unrelated regression suite.
foreach ($case in @(
    @{Name='spatial_rest';Script='test_hydraulic_scout_spatial_rest.gd';Marker='^HYD SCOUT SPATIAL REST FOCAL PASS\s*$'},
    @{Name='dynamics';Script='test_hydraulic_scout_lab_dynamics.gd';Marker='^HYD LAB DYNAMICS FOCAL PASS\s*$'}
)) {
    $motionLog="$out/$($case.Name).focal.log"
    $motionErr="$out/$($case.Name).focal.stderr.log"
    $f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script',("res://tests/"+$case.Script)) -WorkingDirectory $root -RedirectStandardOutput $motionLog -RedirectStandardError $motionErr -PassThru
    if (-not $f.WaitForExit(60000)) { $f.Kill(); $f.WaitForExit(); throw "Motion focal timeout $($case.Name)" }
    if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $motionLog -Pattern $case.Marker -Quiet) -or (Select-String -LiteralPath $motionErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
        Get-Content $motionLog -Tail 30
        Get-Content $motionErr -Tail 30
        throw "Motion focal failed $($case.Name)"
    }
    Get-Content $motionLog | Where-Object { $_ -match '(FOCAL PASS|REST CASE chatter PASS|REST CASE creep PASS|REST CASE drifting_jitter PASS)' }
}
'HYD NETWORK SYNTHETIC REST AND DYNAMICS FOCALS PASS (2/2)' | Tee-Object -FilePath "$out/rest_focal_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_NETWORK_FIXTURE='1'
    HYD_LAB_NETWORK_AUTORUN=$(if ($Manual) {'0'} else {'1'})
    HYD_LAB_FOCAL='0'
    HYD_IMPLICIT_VIEW_ONLY='0'
    HYD_PROCEDURAL_WORLD_SEED='20261119'
}
$old=@{}
foreach ($name in $flags.Keys) {
    $old[$name]=[Environment]::GetEnvironmentVariable($name,'Process')
    [Environment]::SetEnvironmentVariable($name,$flags[$name],'Process')
}
$log="$out/runtime.log"
$err="$out/runtime.stderr.log"
$run=-1
try {
    $p=Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline=(Get-Date).AddSeconds(90)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Synthetic lab startup timeout' }
    if (-not $p.HasExited) {
        if ($Manual) { Write-Host 'HYD NETWORK SYNTHETIC MANUAL: F9 preset, P encher/emitir o Scout, N alternar bocas, Enter fluxo. Mova a camera.' }
        else { Write-Host 'HYD NETWORK SYNTHETIC AUTO: lance e enchimento automaticos. Camera livre; aguarde 4 bacias/4 links e feche a janela para salvar.' }
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
$lines=@(Get-Content -LiteralPath $log | ForEach-Object {
    if ($_ -match '^(HYD_LAB SCOUT_RESULT scenario=\d+ status=\S+ steps=\S+)') { $Matches[1] }
    elseif ($_ -match '^(HYD NETWORK FIXTURE GENERATOR|HYD_LAB (WORLD_SYNTHETIC|BASIN_PRODUCER|LAUNCH PASS|SCOUT_REST_PROGRESS|SCOUT_REST_ACCEPTED|SCOUT_CHUNK|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|NETWORK_LINK|NETWORK_FULL|NETWORK_SYNTHETIC|SYNTHETIC_BASIN|SYNTHETIC_CAMERA|SYNTHETIC_SPLIT|SYNTHETIC_JOIN|SYNTHETIC_EDGE_MASS|IMPLICIT_FINAL|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|IMPLICIT_OVERFLOW_REJECT|IMPLICIT_OVERFLOW_PAUSED|IMPLICIT_PROFILE_DIAGNOSTIC|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)\b') { $_ }
})
$lines | Select-Object -Last 80 | ForEach-Object { if ($_.Length -gt 600) { $_.Substring(0,600)+' ... [runtime.log]' } else { $_ } } | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^HYD NETWORK FIXTURE GENERATOR DIAMOND\s*$' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC PASS fixture=DIAMOND ' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$pass=$false
if ($ok) {
    foreach ($line in (Get-Content -LiteralPath $log)) {
        if ($line -match '^HYD_LAB NETWORK_SYNTHETIC PASS scenario=(\d+) basins=4 links=4 edges=A>B,A>C,B>D,C>D split=true convergence=true reused=true total_ml=(\d+) input_ml=(\d+) transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$' -and $Matches[2] -eq $Matches[3]) { $pass=$true }
    }
}
$verdict=if (-not $ok) { "HYD NETWORK SYNTHETIC RUNTIME FAIL exit=$run" } elseif ($pass) { 'HYD NETWORK SYNTHETIC VISUAL DIAMOND PASS (provisional; real Scout and declared rates)' } else { 'HYD NETWORK SYNTHETIC INCONCLUSIVE (inspect runtime_summary.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD NETWORK NORMAL WORLD BRANCH REAL INCONCLUSIVE (not requalified by synthetic fixture)' | Tee-Object -FilePath "$out/normal_world_verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $pass) { exit 2 }
