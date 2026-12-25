param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseHierarchyEvidence = ".\worlds\scout_certifications\hydraulic_implicit_lab_20261225_052243_728",
    [int]$WorldSeed = 20261119
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$base = 'fe73cdefd6fcbe7a81fb49bf7112ea7dcb37e120'
$prior=(Resolve-Path -LiteralPath $ReuseHierarchyEvidence).Path
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong hierarchy owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Hierarchy receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_overflow_launch.gd',
    'godot/tests/test_hydraulic_implicit_overflow.gd',
    'scripts/hydraulic-implicit-lab.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since hierarchy owner receipt' }
foreach ($entry in @(
    @{ File='reuse_verdict.txt'; Pattern='^HYD HIERARCHY DELIVERY 5 CORE NATIVE DYNAMICS AND ENGINE REUSED PASS' },
    @{ File='hierarchy_core.log'; Pattern='^HYD HIERARCHY CORE PASS merges=2 source_identity=1 source_group=5 final_ml=183655274\s*$' },
    @{ File='native_verdict.txt'; Pattern='^HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS\s*$' },
    @{ File='focal.log'; Pattern='^HYD HIERARCHY RIM FOCAL PASS\s*$' },
    @{ File='focal.log'; Pattern='^HYD HIERARCHY NATIVE RIM JOIN PASS\s*$' },
    @{ File='focal.log'; Pattern='^HYD HIERARCHY NATIVE PASS\s*$' },
    @{ File='runtime.log'; Pattern='^HYD_LAB WORLD_NORMAL PASS .*fixture=0' },
    @{ File='runtime.log'; Pattern='^HYD_LAB IMPLICIT_CASCADE_FULL PASS .*basins=2 links=1 total_ml=129259842 input_ml=129259842 transit_ml=0 pending_ml=0 conserved=true\s*$' },
    @{ File='runtime.log'; Pattern='^HYD_LAB INCONCLUSIVE scenario=1 reason=Receptor sobreposto' },
    @{ File='runtime.log'; Pattern='V3_RUNTIME_CLEAN_CLOSE_PASS' },
    @{ File='verdict.txt'; Pattern='^HYD HIERARCHY WATER OBSERVED; MERGE INCONCLUSIVE\s*$' }
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing hierarchy owner receipt marker $($entry.File)" }
}
if (Select-String -LiteralPath (Join-Path $prior 'runtime.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach ($entry in @(@{ File='engine.txt'; Binary=$godot },@{ File='dll.txt'; Binary=$dll })) {
    $hash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior $entry.File)),'(?i)\b[0-9a-f]{64}\b')
    if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $entry.Binary -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "Hierarchy binary hash mismatch: $($entry.Binary)" }
}
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_implicit_lab_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_hierarchy.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD OVERFLOW HIERARCHY CORE NATIVE DYNAMICS AND ENGINE REUSED PASS (real merge inconclusive; no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
'HYD OVERFLOW NATIVE DLL REUSED PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
Remove-Item Env:HYD_IMPLICIT_VIEW_ONLY,Env:HYD_LAB_FOCAL -ErrorAction SilentlyContinue
$focalLog="$out/focal.log"
$focalErr="$out/focal.stderr.log"
$f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_implicit_overflow.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(90000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD OVERFLOW FOCAL TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD OVERFLOW FOCAL PASS ' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'HYD OVERFLOW FOCAL FAIL' }

$env:HYD_LAB_BASIN_PRODUCER='implicit'
$env:HYD_PROCEDURAL_WORLD_SEED=[string]$WorldSeed
$log="$out/runtime.log"
$err="$out/runtime.stderr.log"
$run=-1
try {
    $p=Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline=(Get-Date).AddSeconds(60)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'HYD IMPLICIT STARTUP TIMEOUT' }
    if (-not $p.HasExited) {
        Write-Host 'HYD OVERFLOW INTERACTIVE READY: saida jusante 2.4/3.2/3.5 m/s; ate 6 despachos/frame, atrito -1/3; F9 lance; WASD/EQ + mouse camera livre; C busca clara, agua escura; P encher/pausar/emitir Scout ou fundir em soleira compartilhada; P retoma apos CADA fusao ate a proxima bacia/soleira; +/- 100 L/s; F8 1x/10x/100x; X raio-X; F10 cancelar/voltar. Feche para salvar evidencias.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    Remove-Item Env:HYD_LAB_BASIN_PRODUCER,Env:HYD_PROCEDURAL_WORLD_SEED -ErrorAction SilentlyContinue
}
# Bounded, concise terminal output. Full trace/replay remains on disk.
$summary="$out/runtime_summary.log"
$lines=@(Get-Content -LiteralPath $log | ForEach-Object {
    if ($_ -match '^(HYD_LAB SCOUT_RESULT scenario=\d+ status=\S+ steps=\S+)') { $Matches[1] }
    elseif ($_ -match '^(HYD_LAB (WORLD_NORMAL PASS|BASIN_PRODUCER|LAUNCH PASS|SCOUT_FAILURE|REST_CANDIDATE PASS|RIM_NOMINATED|IMPLICIT_STOP|DOM_SEARCH_METRICS|IMPLICIT_FINAL|IMPLICIT_BASIN_VIEW|IMPLICIT_SCENARIO|IMPLICIT_FILL_READY|IMPLICIT_WATER_VISIBLE|IMPLICIT_MOUTH_PAUSE|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|IMPLICIT_OVERFLOW_REJECT|IMPLICIT_OVERFLOW_PAUSED|IMPLICIT_OVERFLOW_ROUTE|IMPLICIT_LINK_READY|IMPLICIT_FLOW PASS|IMPLICIT_CASCADE_FULL|IMPLICIT_CASCADE PASS|IMPLICIT_TAIL_LIMIT|IMPLICIT_MERGE_BEGIN|IMPLICIT_MERGE_UPSTREAM_BOUND|IMPLICIT_MERGE_HIERARCHY|IMPLICIT_MERGE_COMMIT|IMPLICIT_MERGE_CONTINUED|SCOUT_SPEED|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)\b') { $_ }
})
@($lines | Where-Object { $_ -match "IMPLICIT_MERGE_(BEGIN|UPSTREAM_BOUND|HIERARCHY|COMMIT|CONTINUED)" } | Select-Object -Last 12) + @($lines | Select-Object -Last 60) | Select-Object -Unique | ForEach-Object { if ($_.Length -gt 600) { $_.Substring(0,600)+' ... [runtime.log]' } else { $_ } } | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB BASIN_PRODUCER IMPLICIT_SDF_AFFINE\s*$' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$flow=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_FLOW PASS scenario=\d+ .*conserved=true camera=true no_authority=true\s*$' -Quiet
$water=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_WATER_VISIBLE PASS scenario=\d+' -Quiet
$cascade=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_CASCADE PASS scenario=\d+ basins=([3-9]|[1-9]\d+) links=([2-9]|[1-9]\d+) .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$' -Quiet
$committed=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_MERGE_COMMIT PASS scenario=\d+ .*conserved=true no_authority=true\s*$' -Quiet
$continued=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=\d+ .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$' -Quiet
$hierarchy=$false
$first=@{}
foreach ($line in (Get-Content -LiteralPath $log)) {
    if ($line -match '^HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=(\d+) .*merge_count=1 source_identity=1 source_group=1 .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true$') {
        $first[$Matches[1]]=$true
    }
    if ($line -match '^HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=(\d+) .*merge_count=([2-9]|[1-9]\d+) source_identity=1 source_group=([2-9]|[1-9]\d+) .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true$') {
        if ($first.ContainsKey($Matches[1])) { $hierarchy=$true }
    }
}
# Require two distinct accepted overflow links in one scenario and a
# subsequent full, conserved cascade. A launch or rejected retry is not PASS.
$departures=@{}
$links=@{}
$overflow=$false
foreach ($line in (Get-Content -LiteralPath $log)) {
    if ($line -match '^HYD_LAB IMPLICIT_OVERFLOW_DEPARTURE PASS scenario=(\d+) basin=(\d+) .*outside=true\s*$') {
        $departures["$($Matches[1]):$($Matches[2])"]=$true
    } elseif ($line -match '^HYD_LAB IMPLICIT_LINK_READY PASS scenario=(\d+) link=(\d+) ') {
        $key="$($Matches[1]):$($Matches[2])"
        if ($departures.ContainsKey($key)) { $links[$key]=$true }
    } elseif ($line -match '^HYD_LAB IMPLICIT_CASCADE_FULL PASS scenario=(\d+) basins=([3-9]|[1-9]\d+) links=([2-9]|[1-9]\d+) .*transit_ml=0 pending_ml=0 conserved=true\s*$') {
        if ($links.ContainsKey("$($Matches[1]):1") -and $links.ContainsKey("$($Matches[1]):2")) { $overflow=$true }
    }
}
$overflowVerdict=if ($ok -and $overflow) { 'HYD OVERFLOW TWO OUTLETS REAL PASS (provisional; distinct receivers and conserved full cascade)' } elseif ($ok) { 'HYD OVERFLOW REAL INCONCLUSIVE (inspect departure/retry markers)' } else { 'HYD OVERFLOW RUNTIME FAIL' }
$overflowVerdict | Tee-Object -FilePath "$out/overflow_verdict.txt"
$verdict=if (-not $ok) { "HYD HIERARCHY LAB CANDIDATE FAIL exit=$run" } elseif ($hierarchy -and $committed) { 'HYD HIERARCHY NORMAL WORLD STAGED MERGE REAL PASS (source preserved; provisional)' } elseif ($committed -and $continued) { 'HYD HIERARCHY FIRST MERGE AND FILL OBSERVED; SOURCE MERGE INCONCLUSIVE' } elseif ($committed) { 'HYD HIERARCHY MERGE OBSERVED; CONTINUATION INCONCLUSIVE' } elseif ($cascade) { 'HYD HIERARCHY CASCADE OBSERVED; MERGE INCONCLUSIVE' } elseif ($flow -or $water) { 'HYD HIERARCHY WATER OBSERVED; MERGE INCONCLUSIVE' } else { 'HYD HIERARCHY INCONCLUSIVE (inspect runtime_summary.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not ($overflow -and $committed -and $hierarchy)) { exit 2 }
